namespace StationLiveRevision {
using namespace StoryPilot;

constexpr auto T0Instructions = TEXT("T0 лежит в лотке у деки. Приблизьтесь к деке и нажмите на кассету, чтобы вставить её. На ПК откройте «Записи», выберите «Кассета» и нажмите «Запись». Вернитесь к деке и нажмите PLAY. Когда лента закончится, файл T0 появится в архиве.");

void EditText(UEdGraph* G, const TCHAR* Old, const TCHAR* New)
{
 for (auto Node : G->Nodes)
  for (auto* Pin : Node->Pins)
  {
   if (Pin->DefaultTextValue.ToString().Contains(Old))
    Pin->DefaultTextValue = FText::FromString(Pin->DefaultTextValue.ToString().Replace(Old, New));
   if (Pin->DefaultValue.Contains(Old)) Pin->DefaultValue.ReplaceInline(Old, New);
  }
}

void FixT0Mail(const FStoryAssets& S)
{
 TArray<UEdGraph*> Graphs;
 S.Monitor->GetAllGraphs(Graphs);
 for (auto* G : Graphs)
  for (auto Node : G->Nodes)
   if (auto* Add = Cast<UK2Node_CallFunction>(Node); Add && Add->GetFunctionName() == TEXT("AddEmail"))
    if (auto* Title = Add->FindPin(TEXT("Title")); Title && Title->DefaultTextValue.ToString() == TEXT("Кассета T0"))
     Pin(Add, TEXT("Body"))->DefaultTextValue = FText::FromString(T0Instructions);
}

void DisplayT0Mail(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("OpenDocument"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Fields = Cast<UK2Node_BreakStruct>(Node))
  {
   UEdGraphPin* Title = nullptr;
   UEdGraphPin* Body = nullptr;
   for (auto* Field : Fields->Pins)
   {
    if (Field->PinName.ToString().StartsWith(TEXT("Title_"))) Title = Field;
    if (Field->PinName.ToString().StartsWith(TEXT("Body_"))) Body = Field;
   }
   if (!Title || !Body || !Body->LinkedTo.Num()) continue;
   auto* Convert = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
   Link(Title, Pin(Convert, TEXT("InText")));
   auto* Match = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
   Link(Pin(Convert, TEXT("ReturnValue")), Pin(Match, TEXT("A")));
   Def(Match, TEXT("B"), TEXT("Кассета T0"));
   auto* OldText = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
   const auto Readers = Body->LinkedTo;
   Body->BreakAllPinLinks();
   Link(Body, Pin(OldText, TEXT("InText")));
   auto* Choice = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
   Link(Pin(Match, TEXT("ReturnValue")), Pin(Choice, TEXT("bPickA")));
   Def(Choice, TEXT("A"), T0Instructions);
   Link(Pin(OldText, TEXT("ReturnValue")), Pin(Choice, TEXT("B")));
   auto* Corrected = Text(G, Pin(Choice, TEXT("ReturnValue")));
   for (auto* Reader : Readers) Link(Corrected, Reader);
   break;
  }
}

void FixMonitorExit(const FStoryAssets& S)
{
 Declare(S.Controller, {TEXT("ExitFocusedMonitor")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Controller, TEXT("ExitFocusedMonitor"), Exec);
 auto* Monitor = MenuBuild::Cast(G, S.Monitor->GeneratedClass, V(G, TEXT("ActiveInstrument")))->GetCastResultPin();
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Invoke(S.Controller, G, Exec, TEXT("ReturnToDesk"));

 G = Graph(S.Screen, TEXT("OnMouseButtonDown"));
 auto* Timer = LatestShiftIntegration::FindCall(G, TEXT("K2_SetTimer"));
 Def(Timer, TEXT("FunctionName"), TEXT("ExitFocusedMonitor"));
 Def(Timer, TEXT("Time"), TEXT(".01"));

 G = Graph(S.Controller, TEXT("FocusInstrument"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ActiveInstrument")), TEXT("execute"));
 Exec = UnlinkInput(Sink);
 auto* Clear = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"));
 Link(Self(G), Pin(Clear, TEXT("Object")));
 Def(Clear, TEXT("FunctionName"), TEXT("ExitFocusedMonitor"));
 Link(Exec, Sink);

 G = Graph(S.Controller, TEXT("UpdateCursor"));
 auto* Capture = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameOnly"));
 auto* Next = Pin(Capture, TEXT("then"));
 const auto Tail = Next->LinkedTo;
 Next->BreakAllPinLinks();
 Flow(G, Next, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetFocusToGameViewport"));
 for (auto* Previous : Tail) Link(Next, Previous);
 for (const auto* Name : {TEXT("ExitFocusedMonitor"), TEXT("FocusInstrument"), TEXT("UpdateCursor")})
  BlueprintReadability::Layout(*Graph(S.Controller, Name), true);
 BlueprintReadability::Layout(*Graph(S.Screen, TEXT("OnMouseButtonDown")), true);
}

void SosTuning(const FStoryAssets& S)
{
 Variable(S.Manager, TEXT("StorySOSTunedAt"), StationBuild::Real(), TEXT("-1"));
 Declare(S.Manager, {TEXT("WatchSOSTuning")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("QueueStationSOS"), Exec);
 auto* Available = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")),
  Not(G, Or(G, V(G, TEXT("StorySOS")), V(G, TEXT("StorySOSPending")))));
 Exec = Pin(Branch(G, Exec, Available), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSPending"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StorySOSTunedAt"), nullptr, TEXT("-1"));
 Notice(G, Exec, TEXT("Отчёт принят. Настройте радио на 153,450 МГц и дождитесь входящего вызова."));

 G = Reset(S.Manager, TEXT("WatchSOSTuning"), Exec);
 auto* InRange = Branch(G, Exec, And(G, V(G, TEXT("StorySOSPending")), IsTuned(S, G, TEXT("153450"))));
 auto* OutOfRange = Pin(InRange, TEXT("else"));
 Assign(G, OutOfRange, TEXT("StorySOSTunedAt"), nullptr, TEXT("-1"));
 auto* Tuned = V(G, TEXT("StorySOSTunedAt"));
 auto* Started = Branch(G, Pin(InRange, TEXT("then")), Op(G, TEXT("GreaterEqual_DoubleDouble"), Tuned, nullptr, TEXT("0")));
 auto* Begin = Pin(Started, TEXT("else"));
 Assign(G, Begin, TEXT("StorySOSTunedAt"), WorldSeconds(G));
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), Tuned);
 Exec = Pin(Branch(G, Pin(Started, TEXT("then")), Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, TEXT("10"))), TEXT("then"));
 Invoke(S.Manager, G, Exec, TEXT("StartStationSOS"));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("WatchSOSTuning"));
 Link(Exec, Original);
 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Assign(G, Exec, TEXT("StorySOSTunedAt"), nullptr, TEXT("-1"));
 Link(Exec, Original);
}

UEdGraphPin* LivePosition(UEdGraph* G, const FStoryAssets& S)
{
 return Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G),
  Ext(G, S.Radio->GeneratedClass, TEXT("StorySignalStarted"), V(G, TEXT("Radio"))));
}

void LiveRecording(const FStoryAssets& S)
{
 constexpr const TCHAR* Fields[] = {TEXT("StorySOSOffset"), TEXT("StoryBriefOffset")};
 for (auto* BP : {S.Checkpoint, S.Manager})
  for (const auto* Field : Fields) Variable(BP, Field, StationBuild::Real(), TEXT("0"));
 Variable(S.Manager, TEXT("StoryLiveOffset"), StationBuild::Real(), TEXT("0"));
 Compile(S.Checkpoint);
 Compile(S.Manager);

 auto* G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 auto* Replay = LatestShiftIntegration::FindCall(G, TEXT("ReplayStationSignal"));
 auto* AfterReplay = Pin(Replay, TEXT("then"))->LinkedTo[0];
 auto* Prior = UnlinkInput(Pin(Replay, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Manager, Replay, true);
 Link(Prior, AfterReplay);
 auto* First = Prior->GetOwningNode();
 // The three setters before playback initialize the capture state.
 for (int32 I = 0; I < 2; ++I) First = Pin(First, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 auto* Sink = Pin(First, TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 auto* Rx = V(G, TEXT("Radio"));
 auto* Audio = Ext(G, S.Radio->GeneratedClass, TEXT("ReceiverAudio"), Rx);
 auto* Live = StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Audio);
 auto* Duration = Ext(G, S.Radio->GeneratedClass, TEXT("BroadcastDuration"), Rx);
 auto* Remaining = Op(G, TEXT("Subtract_DoubleDouble"), Duration, LivePosition(G, S));
 auto* Enough = Op(G, TEXT("GreaterEqual_DoubleDouble"), Remaining, nullptr, TEXT("2"));
 auto* CanRecord = Branch(G, Exec, And(G, Live, Enough));
 Exec = Pin(CanRecord, TEXT("then"));
 Assign(G, Exec, TEXT("StoryLiveOffset"), LivePosition(G, S));
 Link(Exec, Sink);
 Exec = Pin(CanRecord, TEXT("else"));
 Notice(G, Exec, TEXT("Передача закончилась или почти закончилась. Запросите повтор передачи и включите запись, пока она звучит."));

 for (const auto& Item : {TPair<const TCHAR*, const TCHAR*>(TEXT("StorySOSCaptured"), Fields[0]), {TEXT("StoryBriefCaptured"), Fields[1]}})
 {
  auto* Captured = LatestShiftIntegration::FindStore(G, Item.Key);
  auto* Condition = Pin(Pin(Captured, TEXT("execute"))->LinkedTo[0]->GetOwningNode(), TEXT("Condition"));
  auto* AndNode = Condition->LinkedTo[0]->GetOwningNode();
  auto* TimeTest = CastChecked<UK2Node_CallFunction>(Pin(AndNode, TEXT("B"))->LinkedTo[0]->GetOwningNode());
  auto* Limit = Pin(TimeTest, TEXT("B"));
  const FString Seconds = Limit->DefaultValue;
  Link(Op(G, TEXT("Subtract_DoubleDouble"), Scalar(G, *Seconds), V(G, TEXT("StoryLiveOffset"))), Limit);
  UEdGraphPin* Original = nullptr;
  Exec = After(Pin(Captured, TEXT("then")), Original);
  Assign(G, Exec, Item.Value, V(G, TEXT("StoryLiveOffset")));
  Link(Exec, Original);
 }

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Fn = Cast<UK2Node_CallFunction>(Node); Fn && Fn->GetFunctionName() == TEXT("Subtract_DoubleDouble"))
  {
   auto* B = Fn->FindPin(TEXT("B"));
   if (!B || B->LinkedTo.Num() != 1) continue;
   auto* Read = Cast<UK2Node_VariableGet>(B->LinkedTo[0]->GetOwningNode());
   if (!Read || Read->GetVarName() != TEXT("StoryRecordStarted")) continue;
   auto* Output = Pin(Fn, TEXT("ReturnValue"));
   const auto Readers = Output->LinkedTo;
   Output->BreakAllPinLinks();
   auto* Elapsed = LivePosition(G, S);
   for (auto* Reader : Readers) Link(Elapsed, Reader);
   FBlueprintEditorUtils::RemoveNode(S.Manager, Fn, true);
  }

 G = Graph(S.Manager, TEXT("StoryArchiveAction"));
 const auto ArchiveNodes = G->Nodes;
 for (auto Node : ArchiveNodes)
  if (auto* Fn = Cast<UK2Node_CallFunction>(Node); Fn && Fn->GetFunctionName() == TEXT("SpawnSound2D"))
  {
   auto* Clip = Pin(Fn, TEXT("Sound"))->DefaultObject.Get();
   const TCHAR* Offset = Clip == Sound(TEXT("ClimberSOS")) ? Fields[0] : Clip == Sound(TEXT("StationBrief")) ? Fields[1] : nullptr;
   if (Offset) Link(V(G, Offset), Pin(Fn, TEXT("StartTime")));
  }

 G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 Exec = UnlinkInput(Sink);
 for (const auto* Field : Fields) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 Link(Exec, Sink);
 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  const bool Restore = FCString::Strcmp(Name, TEXT("RestoreWorkstation")) == 0;
  G = Graph(S.Manager, Name);
  UEdGraphPin* Original = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  for (const auto* Field : Fields)
   Assign(G, Exec, Field, Restore ? Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))) : nullptr,
    Restore ? nullptr : TEXT("0"));
  Link(Exec, Original);
 }
}

void BriefOffsetOnWake(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("WakeStory"));
 if (auto* Old = LatestShiftIntegration::FindStore(G, TEXT("StoryBriefOffset"), false))
 {
  auto* Before = UnlinkInput(Pin(Old, TEXT("execute")));
  const auto Ends = Pin(Old, TEXT("then"))->LinkedTo;
  FBlueprintEditorUtils::RemoveNode(S.Manager, Old, true);
  for (auto* End : Ends) Link(Before, End);
 }
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("StoryBriefCaptured")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 Assign(G, Exec, TEXT("StoryBriefOffset"), nullptr, TEXT("0"));
 Link(Exec, Sink);
}
}
