namespace StationComputerAudio {
using namespace StoryPilot;

UEdGraphPin* ChooseSeconds(UEdGraph* G, UEdGraphPin* Computer, const TCHAR* Field)
{
 auto* Choose = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
 Link(V(G, TEXT("StoryPCReplay")), Pin(Choose, TEXT("bPickA")));
 Link(V(G, Field), Pin(Choose, TEXT("A")));
 Link(Computer, Pin(Choose, TEXT("B")));
 return Pin(Choose, TEXT("ReturnValue"));
}

void ComputerSpeaker(const FStoryAssets& S)
{
 auto* Root = S.Monitor->SimpleConstructionScript->GetRootNodes()[0];
 auto* Node = TerminalIntegration::Part(S.Monitor, Root, TEXT("ArchiveSpeaker"), UAudioComponent::StaticClass());
 auto* Speaker = CastChecked<UAudioComponent>(Node->ComponentTemplate);
 Speaker->bAutoActivate = false;
 Speaker->bAllowSpatialization = true;
 Speaker->bOverrideAttenuation = true;
 auto& Falloff = Speaker->AttenuationOverrides;
 Falloff.bSpatialize = true;
 Falloff.bAttenuate = true;
 Falloff.AttenuationShapeExtents = FVector(72, 0, 0);
 Falloff.FalloffDistance = 280;
 Compile(S.Monitor);

 for (const auto* Field : {TEXT("StoryPCStarted"), TEXT("StoryPCDuration"), TEXT("StoryPCOffset")})
  Variable(S.Manager, Field, StationBuild::Real(), TEXT("0"));
 Variable(S.Manager, TEXT("StoryPCReplay"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 TerminalIntegration::Function(S.Manager, TEXT("PlayComputerArchive"), {
  {TEXT("Clip"), Type(UEdGraphSchema_K2::PC_Object, USoundBase::StaticClass())},
  {TEXT("Offset"), StationBuild::Real()},
  {TEXT("Repeat"), Type(UEdGraphSchema_K2::PC_Boolean)},
  {TEXT("Duration"), StationBuild::Real()}});
 Declare(S.Manager, {TEXT("StopComputerArchive")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("PlayComputerArchive"), Exec);
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 auto* Part = Ext(G, S.Monitor->GeneratedClass, TEXT("ArchiveSpeaker"), Monitor);
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Part);
 Link(Pin(Entry(G), TEXT("Clip")), Pin(Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetSound"), Part), TEXT("NewSound")));
 Assign(G, Exec, TEXT("StoryArchiveAudio"), Part);
 Assign(G, Exec, TEXT("StoryPCReplay"), Pin(Entry(G), TEXT("Repeat")));
 Assign(G, Exec, TEXT("StoryPCStarted"), WorldSeconds(G));
 Assign(G, Exec, TEXT("StoryPCOffset"), Pin(Entry(G), TEXT("Offset")));
 Assign(G, Exec, TEXT("StoryPCDuration"), Pin(Entry(G), TEXT("Duration")));
 Link(Pin(Entry(G), TEXT("Offset")), Pin(Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), Part), TEXT("StartTime")));

 G = Reset(S.Manager, TEXT("StopComputerArchive"), Exec);
 Assign(G, Exec, TEXT("StoryPCReplay"), nullptr, TEXT("false"));
 auto* Playing = V(G, TEXT("StoryArchiveAudio"));
 Exec = Pin(Branch(G, Exec, Valid(G, Playing)), TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Playing);
}

void PowerLifecycle(const FStoryAssets& S)
{
 if (Graph(S.Manager, TEXT("OnComputerPoweredOff"))) return;
 Declare(S.Manager, {TEXT("OnComputerPoweredOff")});

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("OnComputerPoweredOff"), Exec);
 auto* Actions = Node<UK2Node_ExecutionSequence>(G);
 Actions->AllocateDefaultPins();
 Link(Exec, Pin(Actions, TEXT("execute")));
 auto* RecordingRepeat = And(G, V(G, TEXT("StoryPCReplay")),
   And(G, V(G, TEXT("StoryRecording")), Eq(G, V(G, TEXT("StorySource")), TEXT("1"))));
 auto* CancelCapture = Pin(Branch(G, Actions->GetThenPinGivenIndex(0), RecordingRepeat), TEXT("then"));
 Assign(G, CancelCapture, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Exec = Actions->GetThenPinGivenIndex(1);
 Invoke(S.Manager, G, Exec, TEXT("StopComputerArchive"));
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("PlayComputerArchive"));
 auto* BeforePlayback = LatestShiftIntegration::FindCall(G, TEXT("Stop"));
 auto* Speaker = Pin(BeforePlayback, TEXT("self"))->LinkedTo[0]->GetOwningNode();
 auto* Monitor = Pin(Speaker, TEXT("self"))->LinkedTo[0];
 auto* Start = Pin(BeforePlayback, TEXT("execute"));
 Exec = UnlinkInput(Start);
 auto* Powered = Ext(G, S.Monitor->GeneratedClass, TEXT("Powered"), Monitor);
 Link(Pin(Branch(G, Exec, Powered), TEXT("then")), Start);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Manager);

 G = Graph(S.Monitor, TEXT("TogglePower"));
 auto* Out = Pin(LatestShiftIntegration::FindCall(G, TEXT("ApplyPowerState")), TEXT("then"));
 const auto Tail = Out->LinkedTo;
 Out->BreakAllPinLinks();
 Actions = Node<UK2Node_ExecutionSequence>(G);
 Actions->AllocateDefaultPins();
 Link(Out, Pin(Actions, TEXT("execute")));
 Exec = Pin(Branch(G, Actions->GetThenPinGivenIndex(0), Not(G, V(G, TEXT("Powered")))), TEXT("then"));
 auto* Manager = Actor(G, Exec, S.Manager);
 Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("OnComputerPoweredOff"), Manager);
 for (auto* Next : Tail) Link(Actions->GetThenPinGivenIndex(1), Next);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Monitor);
 Save(S.Manager);
 Save(S.Monitor);
}

void Routing(const FStoryAssets& S)
{
 for (const auto* Name : {TEXT("StoryArchiveAction"), TEXT("ListenStoryTX")})
 {
  auto* G = Graph(S.Manager, Name);
  if (!G) continue;
  const auto Nodes = G->Nodes;
  for (auto Node : Nodes)
   if (auto* Old = Cast<UK2Node_CallFunction>(Node); Old && Old->GetFunctionName() == TEXT("SpawnSound2D"))
   {
    const auto Inputs = Pin(Old, TEXT("execute"))->LinkedTo;
    auto* Store = Pin(Old, TEXT("then"))->LinkedTo[0]->GetOwningNode();
    auto* Offset = Pin(Old, TEXT("StartTime"));
    const auto After = Pin(Store, TEXT("then"))->LinkedTo;
    auto* Clip = CastChecked<USoundWave>(Pin(Old, TEXT("Sound"))->DefaultObject.Get());
    auto* Start = Call(G, S.Manager->SkeletonGeneratedClass, TEXT("PlayComputerArchive"));
    Pin(Start, TEXT("Clip"))->DefaultObject = Clip;
    if (!Offset->LinkedTo.IsEmpty()) Link(Offset->LinkedTo[0], Pin(Start, TEXT("Offset")));
    Def(Start, TEXT("Duration"), FString::SanitizeFloat(Clip->Duration));
    FBlueprintEditorUtils::RemoveNode(S.Manager, Old, true);
    FBlueprintEditorUtils::RemoveNode(S.Manager, Store, true);
    for (auto* In : Inputs) Link(In, Pin(Start, TEXT("execute")));
    for (auto* Next : After) Link(Pin(Start, TEXT("then")), Next);
   }
 }

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("ReplayStationSignal"), Exec);
 auto* Rx = V(G, TEXT("Radio"));
 auto* Voice = Ext(G, S.Radio->GeneratedClass, TEXT("ReceiverAudio"), Rx);
 auto* ValidVoice = Branch(G, Exec, Valid(G, Voice));
 auto* Stop = Pin(ValidVoice, TEXT("then"));
 Flow(G, Stop, UAudioComponent::StaticClass(), TEXT("Stop"), Voice);
 auto* SOS = Branch(G, Stop, V(G, TEXT("StorySOS")));
 Link(Pin(ValidVoice, TEXT("else")), Pin(SOS, TEXT("execute")));
 for (const auto& Part : {TPair<const TCHAR*, UEdGraphPin*>(TEXT("ClimberSOS"), Pin(SOS, TEXT("then"))),
   {TEXT("StationBrief"), Pin(SOS, TEXT("else"))}})
 {
  Exec = Part.Value;
  auto* Wave = Sound(Part.Key);
  auto* Playback = CallTo(G, Exec, S.Manager, TEXT("PlayComputerArchive"), Self(G));
  Pin(Playback, TEXT("Clip"))->DefaultObject = Wave;
  Def(Playback, TEXT("Duration"), FString::SanitizeFloat(Wave->Duration));
  Def(Playback, TEXT("Repeat"), TEXT("true"));
 }
 G = Graph(S.Manager, TEXT("StoryArchiveAction"));
 auto* Brief = LatestShiftIntegration::FindCall(G, TEXT("SyncStoryProgram"));
 auto* From = UnlinkInput(Pin(Brief, TEXT("execute")));
 const auto Tail = Pin(Brief, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(S.Manager, Brief, true);
 Invoke(S.Manager, G, From, TEXT("ReplayStationSignal"));
 for (auto* Next : Tail) Link(From, Next);
 StationLiveRevision::EditText(G, TEXT("Повтор SOS на 153,450 МГц."), TEXT("Компьютер воспроизводит повтор SOS. Для записи выберите «Радио»."));
 StationLiveRevision::EditText(G, TEXT("Повтор сводки на 153,475 МГц. Выберите источник «Радио» и запишите передачу."),
  TEXT("Компьютер воспроизводит повтор сводки. Выберите «Радио» и включите запись, пока она звучит."));
 for (const auto* Name : {TEXT("WakeStory"), TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras"), TEXT("StartStationSOS")})
 {
  G = Graph(S.Manager, Name);
  UEdGraphPin* Next = nullptr;
  auto* Entrance = Pin(Entry(G), TEXT("then"));
  if (FCString::Strcmp(Name, TEXT("StartStationSOS")) == 0)
   Entrance = Pin(LatestShiftIntegration::FindStore(G, TEXT("StorySOS")), TEXT("then"));
  Exec = After(Entrance, Next);
  Invoke(S.Manager, G, Exec, TEXT("StopComputerArchive"));
  Link(Exec, Next);
 }
}

void CaptureFromComputer(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 auto* Playing = LatestShiftIntegration::FindCall(G, TEXT("IsPlaying"));
 auto* FromRadio = UnlinkInput(Pin(Playing, TEXT("self")));
 auto* Device = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectObject"));
 Link(V(G, TEXT("StoryPCReplay")), Pin(Device, TEXT("bSelectA")));
 Link(V(G, TEXT("StoryArchiveAudio")), Pin(Device, TEXT("A")));
 Link(FromRadio, Pin(Device, TEXT("B")));
 auto* Source = MenuBuild::Cast(G, UAudioComponent::StaticClass(), Pin(Device, TEXT("ReturnValue")))->GetCastResultPin();
 Link(Source, Pin(Playing, TEXT("self")));
 auto* Offset = LatestShiftIntegration::FindStore(G, TEXT("StoryLiveOffset"));
 auto* CanRecord = Pin(Offset, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 auto* Tuned = Pin(CanRecord, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 auto* Gate = Pin(Tuned, TEXT("Condition"))->LinkedTo[0];
 auto* Replay = And(G, V(G, TEXT("StoryPCReplay")), Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0")));
 auto* Either = Or(G, Gate, Replay);
 for (auto* To : TArray<UEdGraphPin*>(Gate->LinkedTo))
  if (To->GetOwningNode() != Either->GetOwningNode())
  {
   Gate->BreakLinkTo(To);
   Link(Either, To);
  }
 StationLiveRevision::EditText(G, TEXT("Идёт запись эфира. Оставайтесь на канале до конца сообщения."),
  TEXT("Идёт запись. Дождитесь конца передачи."));
 StationLiveRevision::EditText(G, TEXT("Дождитесь полной сводки на 153,475 и повторите."),
  TEXT("Дождитесь конца сводки. При необходимости запросите её повтор."));
 StationLiveRevision::EditText(G, TEXT("Оставьте радио на 153,450 до конца вызова и повторите."),
  TEXT("Дождитесь конца SOS. При необходимости запросите его повтор."));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 auto* Abort = LatestShiftIntegration::FindStore(G, TEXT("StoryRecording"));
 auto* Continue = Pin(Pin(Abort, TEXT("execute"))->LinkedTo[0]->GetOwningNode(), TEXT("Condition"));
 Link(Or(G, UnlinkInput(Continue), V(G, TEXT("StoryPCReplay"))), Continue);
 for (const auto* Name : {TEXT("ToggleStoryRecording"), TEXT("WatchStoryRadio")})
 {
  G = Graph(S.Manager, Name);
  const auto Nodes = G->Nodes;
  for (auto Node : Nodes)
   if (auto* Field = Cast<UK2Node_VariableGet>(Node); Field && (Field->GetVarName() == TEXT("StorySignalStarted") || Field->GetVarName() == TEXT("BroadcastDuration")))
   {
    auto* Value = Field->FindPin(Field->GetVarName());
    // Capture the current readers before the selector is also connected to this output.
    const auto Readers = Value->LinkedTo;
    auto* Choice = ChooseSeconds(G, Value, Field->GetVarName() == TEXT("StorySignalStarted") ? TEXT("StoryPCStarted") : TEXT("StoryPCDuration"));
    for (auto* To : Readers)
    {
     Value->BreakLinkTo(To);
     Link(Choice, To);
    }
   }
 }
}
}
