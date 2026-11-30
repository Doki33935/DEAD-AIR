namespace SubmittedSfx {
using namespace StoryPilot;

USoundWave* ReplaceKnock(const FString& Source)
{
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Source / TEXT("SW_InspectorKnock.wav");
 Task->DestinationPath = TEXT("/Game/Story/Audio");
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 auto* Wave = Sound(TEXT("InspectorKnock"));
 check(FMath::IsNearlyEqual(Wave->Duration, 2.1f, .02f));
 Wave->bLooping = false;
 Save(Wave);
 return Wave;
}

void ReportReject(UBlueprint* Owner, const TCHAR* Function, USoundWave* Wave, USoundAttenuation* Range,
                  bool OnTerminal)
{
 auto* G = Graph(Owner, Function);
 int32 Hooks = 0;
 const auto Nodes = G->Nodes;
 for (auto N : Nodes)
  if (auto* Mail = Cast<UK2Node_CallFunction>(N); Mail && Mail->GetFunctionName() == TEXT("AddEmail"))
  {
   const FString Title = Pin(Mail, TEXT("Title"))->DefaultTextValue.ToString();
   const FString Body = Pin(Mail, TEXT("Body"))->DefaultTextValue.ToString();
   if (!(Body.Contains(TEXT("не совпал")) || Title.Contains(TEXT("Перепроверьте")) || Title.Contains(TEXT("Повторите проверку")))) continue;
   auto* Listener = OnTerminal ? Self(G) : Pin(Mail, TEXT("self"))->LinkedTo[0];
   auto* Location = StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Listener);
   StationSound::PlayAfter(G, Mail, Wave, true, Location, Range);
   ++Hooks;
  }
 UE_LOG(LogTemp, Display, TEXT("SUBMITTED SFX rejected reports %s: %d"), Function, Hooks);
 check(Hooks);
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("SubmittedSfxSource="), Source));
 const FStoryAssets S;
 auto* Notebook = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Computer/BP_NotebookInstrument"));
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 check(Notebook && Scene && Rig);

 auto* Room = StationSound::Import(Source, TEXT("RoomTone"), true);
 auto* ExistingRoom = CastChecked<UAudioComponent>(StationBuild::SCS(Rig, TEXT("StationRoomTone"))->ComponentTemplate);
 check(ExistingRoom->Sound == Room && ExistingRoom->bAutoActivate);
 auto* Knock = ReplaceKnock(Source);
 auto* Range = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/Audio/Station/SA_StationMechanism"));
 check(Range);
 auto* Reject = StationSound::Import(Source, TEXT("TerminalReject"), false);
 auto* Stand = StationSound::Import(Source, TEXT("ChairStand"), false);
 auto* Paper = StationSound::Import(Source, TEXT("NotebookOpen"), false);
 auto* Startup = StationSound::Import(Source, TEXT("DishStart"), false);
 auto* Rumble = StationSound::Import(Source, TEXT("MountainRumble"), false);

 ReportReject(S.Monitor, TEXT("InitializeReport"), Reject, Range, true);
 ReportReject(S.Manager, TEXT("SubmitStoryReserve"), Reject, Range, false);

 auto* G = Graph(S.Bed, TEXT("BeginRestCamera"));
 auto* CameraChange = LatestShiftIntegration::FindCall(G, TEXT("SetViewTargetWithBlend"));
 StationSound::PlayAfter(G, CameraChange, Stand, true, V(G, TEXT("StandStartPosition")), Range);
 BlueprintReadability::Layout(*G, true);

 G = InteractionRefactor::AnyGraph(Notebook, TEXT("SetInstrumentState"));
 if (!G->Nodes.ContainsByPredicate([&](UEdGraphNode* N)
 {
  auto* P = N->FindPin(TEXT("Sound"));
  return P && P->DefaultObject == Paper;
 }))
 {
  auto* Store = LatestShiftIntegration::FindStore(G, TEXT("ControlsEnabled"));
  auto* Continue = Pin(Store, TEXT("execute"));
  auto* Previous = UnlinkInput(Continue);
  auto* Opening = And(G, Pin(Entry(G), TEXT("Enabled")), Not(G, V(G, TEXT("ControlsEnabled"))));
  auto* Path = Branch(G, Previous, Opening);
  auto* Exec = Pin(Path, TEXT("then"));
  auto* PaperPlay = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"));
  Pin(PaperPlay, TEXT("Sound"))->DefaultObject = Paper;
  Pin(PaperPlay, TEXT("AttenuationSettings"))->DefaultObject = Range;
  Link(StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Self(G)), Pin(PaperPlay, TEXT("Location")));
  Link(Exec, Continue);
  Link(Pin(Path, TEXT("else")), Continue);
  BlueprintReadability::Layout(*G, true);
 }

 G = Graph(Scene, TEXT("StartDishTurn"));
 UK2Node_CallFunction* Motor = nullptr;
 for (auto N : G->Nodes)
  if (auto* Call = Cast<UK2Node_CallFunction>(N); Call && Call->GetFunctionName() == TEXT("PlaySoundAtLocation") &&
      Pin(Call, TEXT("Sound"))->DefaultObject == Sound(TEXT("DishTurn"))) Motor = Call;
 check(Motor);
 auto* Location = Pin(Motor, TEXT("Location"));
 check(Location->LinkedTo.Num() == 1);
 StationSound::PlayAfter(G, Motor, Startup, true, Location->LinkedTo[0], CastChecked<USoundAttenuation>(Pin(Motor, TEXT("AttenuationSettings"))->DefaultObject));
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("StartBadVoices"));
 auto* Voices = LatestShiftIntegration::FindCall(G, TEXT("PlaySoundAtLocation"));
 // The diffuse low-frequency bed follows the scene rather than the close voice position.
 StationSound::PlayAfter(G, Voices, Rumble, false);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("BeginFinale"));
 check(G->Nodes.ContainsByPredicate([&](UEdGraphNode* N)
 {
  auto* P = N->FindPin(TEXT("Sound"));
  return P && P->DefaultObject == Knock;
 }));
 for (auto* BP : {Notebook, Scene, S.Bed, S.Manager, S.Monitor})
 {
  Compile(BP);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("SUBMITTED SFX COMPLETE: 7 assets"));
}
}
