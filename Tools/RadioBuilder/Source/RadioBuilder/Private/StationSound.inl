namespace StationSound {
using namespace StoryPilot;

constexpr auto Folder = TEXT("/Game/Story/Audio/Station");

USoundWave* Import(const FString& Input, const TCHAR* Name, bool Loop)
{
 const FString Asset = FString(TEXT("SW_")) + Name;
 const FString Source = Input / (Asset + TEXT(".wav"));
 checkf(FPaths::FileExists(Source), TEXT("Missing prepared audio: %s"), *Source);
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Source;
 Task->DestinationPath = Folder;
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 auto* Wave = LoadObject<USoundWave>(nullptr, *(FString(Folder) / Asset));
 checkf(Wave, TEXT("Sound wave was not imported: %s"), *Asset);
 Wave->bLooping = Loop;
 Wave->PostEditChange();
 Save(Wave);
 return Wave;
}

UAudioComponent* AddLoop(UBlueprint* Owner, const TCHAR* Name, USoundWave* Wave, float Volume, bool StartsPlaying)
{
 auto* ComponentNode = StationBuild::SCS(Owner, Name);
 if (!ComponentNode)
  ComponentNode = StationBuild::Part(Owner, Owner->SimpleConstructionScript->GetRootNodes()[0], Name, UAudioComponent::StaticClass());
 auto* Audio = CastChecked<UAudioComponent>(ComponentNode->ComponentTemplate);
 Audio->SetSound(Wave);
 Audio->SetVolumeMultiplier(Volume);
 Audio->bAutoActivate = StartsPlaying;
 Audio->bStopWhenOwnerDestroyed = true;
 Audio->bAllowSpatialization = false;
 return Audio;
}

void PlayAfter(UEdGraph* G, UEdGraphNode* Cue, USoundWave* Wave, bool Spatial,
               UEdGraphPin* Location = nullptr, USoundAttenuation* Attenuation = nullptr)
{
 auto* Exec = Pin(Cue, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 for (auto* Pin : Tail)
  if (auto* Existing = Cast<UK2Node_CallFunction>(Pin->GetOwningNode()); Existing)
   if (auto* Sound = Existing->FindPin(TEXT("Sound")); Sound && Sound->DefaultObject == Wave) return;
 Exec->BreakAllPinLinks();
 auto* Play = Flow(G, Exec, UGameplayStatics::StaticClass(), Spatial ? TEXT("PlaySoundAtLocation") : TEXT("PlaySound2D"));
 Pin(Play, TEXT("Sound"))->DefaultObject = Wave;
 if (Spatial)
 {
  Link(Location ? Location : StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Self(G)), Pin(Play, TEXT("Location")));
  Pin(Play, TEXT("AttenuationSettings"))->DefaultObject = Attenuation;
 }
 for (auto* Next : Tail) Link(Exec, Next);
}

USoundAttenuation* MechanismRange()
{
 constexpr auto Path = TEXT("/Game/Story/Audio/Station/SA_StationMechanism");
 auto* Range = LoadObject<USoundAttenuation>(nullptr, Path);
 if (!Range)
 {
  Range = NewObject<USoundAttenuation>(CreatePackage(Path), TEXT("SA_StationMechanism"), RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Range);
 }
 Range->Attenuation.bSpatialize = true;
 Range->Attenuation.AttenuationShapeExtents.X = 45;
 Range->Attenuation.FalloffDistance = 310;
 Save(Range);
 return Range;
}

void MenuLoop(const FStoryAssets& S, USoundWave* Music)
{
 const bool Exists = StationBuild::SCS(S.Manager, TEXT("MenuMusic")) != nullptr;
 auto* Audio = AddLoop(S.Manager, TEXT("MenuMusic"), Music, .56, false);
 Audio->bIsUISound = true;
 if (Exists) return;
 Compile(S.Manager);
 auto* G = Graph(S.Manager, TEXT("ShowMain"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 auto* Component = V(G, TEXT("MenuMusic"));
 auto* Playing = StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Component);
 auto* Sequence = Node<UK2Node_ExecutionSequence>(G);
 Sequence->AllocateDefaultPins();
 Link(Start, Pin(Sequence, TEXT("execute")));
 auto* Exec = Pin(Branch(G, Sequence->GetThenPinGivenIndex(0), And(G, Not(G, V(G, TEXT("InGame"))), Not(G, Playing))), TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), Component);
 for (auto* Next : Tail) Link(Sequence->GetThenPinGivenIndex(1), Next);
 BlueprintReadability::Layout(*G, true);
}

void AssignComputerSounds(UBlueprint* Monitor, USoundWave* ScreenClick, USoundWave* ButtonPress)
{
 auto Sound = [&](const TCHAR* Name, USoundWave* Wave, float Level)
 {
  auto* Node = StationBuild::SCS(Monitor, Name);
  auto* Component = CastChecked<UAudioComponent>(Node->ComponentTemplate);
  Component->SetSound(Wave);
  Component->SetVolumeMultiplier(Level);
 };
 Sound(TEXT("ComputerMouseClick"), ScreenClick, .60f);
 Sound(TEXT("ComputerRelay"), ButtonPress, .66f);
}

void UpdateComputerSounds()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationSoundSource="), Source));
 const FStoryAssets S;
 auto* Button = LoadObject<USoundWave>(nullptr, *(FString(Folder) / TEXT("SW_ComputerButton")));
 check(Button);
 AssignComputerSounds(S.Monitor, Import(Source, TEXT("ScreenClick"), false), Button);
 Compile(S.Monitor);
 Save(S.Monitor);
 UE_LOG(LogTemp, Display, TEXT("STATION COMPUTER SOUNDS COMPLETE"));
}

void DeckKeySounds(const FStoryAssets& S, USoundWave* Wave)
{
 constexpr auto ComponentName = TEXT("TransportKeyAudio");
 if (StationBuild::SCS(S.Deck, ComponentName)) return;
 auto* MiddleKey = StationBuild::SCS(S.Deck, TEXT("button_3"));
 check(MiddleKey);
 auto* Audio = AddLoop(S.Deck, ComponentName, Wave, .68f, false);
 Audio->SetRelativeLocation(CastChecked<USceneComponent>(MiddleKey->ComponentTemplate)->GetRelativeLocation());
 Audio->bAllowSpatialization = true;
 Audio->AttenuationSettings = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/Audio/Station/SA_StationMechanism"));
 check(Audio->AttenuationSettings);
 Compile(S.Deck);

 auto* G = Events(S.Deck);
 int BoundKeys = 0;
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
  if (auto* Press = Cast<UK2Node_ComponentBoundEvent>(Item); Press &&
    (Press->ComponentPropertyName == TEXT("button_1") || Press->ComponentPropertyName == TEXT("button_2") ||
     Press->ComponentPropertyName == TEXT("button_3") || Press->ComponentPropertyName == TEXT("button_4") ||
     Press->ComponentPropertyName == TEXT("button_5")))
  {
   auto* Out = Pin(Press, TEXT("then"));
   const auto Tail = Out->LinkedTo;
   Out->BreakAllPinLinks();
   auto* Actions = Node<UK2Node_ExecutionSequence>(G);
   Actions->AllocateDefaultPins();
   Link(Out, Pin(Actions, TEXT("execute")));
   auto* Enabled = And(G, V(G, TEXT("ControlsEnabled")), Not(G, V(G, TEXT("CassetteMoving"))));
   auto* Exec = Pin(Branch(G, Actions->GetThenPinGivenIndex(0), Enabled), TEXT("then"));
   auto* Component = V(G, ComponentName);
   Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Component);
   Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), Component);
   for (auto* Next : Tail) Link(Actions->GetThenPinGivenIndex(1), Next);
   ++BoundKeys;
  }
 check(BoundKeys == 5);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Deck);
 Save(S.Deck);
}

void UpdateDevicePlayback()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationSoundSource="), Source));
 const FStoryAssets S;
 StationComputerAudio::PowerLifecycle(S);
 StationFinish::KeepMailboxRows(S);
 DeckKeySounds(S, Import(Source, TEXT("DeckKey"), false));
 UE_LOG(LogTemp, Display, TEXT("STATION DEVICE PLAYBACK COMPLETE"));
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationSoundSource="), Source));
 const FStoryAssets S;
 StationComputerAudio::PowerLifecycle(S);
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 AddLoop(Rig, TEXT("StationRoomTone"), Import(Source, TEXT("RoomTone"), true), .63f, true);
 auto* Wind = AddLoop(Rig, TEXT("StationWindowWind"), Import(Source, TEXT("WindowWind"), true), .67f, true);
 Wind->SetAbsolute(true, false, false);
 Wind->SetRelativeLocation(FVector(559, 385, 165));
 Wind->bAllowSpatialization = true;
 Wind->bOverrideAttenuation = true;
 Wind->AttenuationOverrides.bSpatialize = true;
 Wind->AttenuationOverrides.AttenuationShapeExtents.X = 50;
 Wind->AttenuationOverrides.FalloffDistance = 450;

 auto* ScreenClick = Import(Source, TEXT("ScreenClick"), false);
 auto* Press = Import(Source, TEXT("ComputerButton"), false);
 AssignComputerSounds(S.Monitor, ScreenClick, Press);
 auto* Mail = Import(Source, TEXT("MailClick"), false);
 auto* OriginalMail = Sound(TEXT("NightMail"));
 TArray<UEdGraph*> Graphs;
 S.Manager->GetAllGraphs(Graphs);
 int MailHooks = 0;
 for (auto* G : Graphs)
  for (UEdGraphNode* N : G->Nodes)
   if (auto* C = Cast<UK2Node_CallFunction>(N); C && C->GetFunctionName() == TEXT("PlaySoundAtLocation"))
    if (auto* P = Pin(C, TEXT("Sound")); P->DefaultObject == OriginalMail || P->DefaultObject == Mail)
    {
     P->DefaultObject = Mail;
     ++MailHooks;
    }
 check(MailHooks);

 auto* Range = MechanismRange();
 DeckKeySounds(S, Import(Source, TEXT("DeckKey"), false));
 for (const auto& Sound : {TPair<const TCHAR*, const TCHAR*>(TEXT("BeginCassetteInsert"), TEXT("CassetteInsert")),
                            {TEXT("BeginCassetteEject"), TEXT("CassetteEject")}})
 {
  auto* G = Graph(S.Deck, Sound.Key);
  auto* Wave = Import(Source, Sound.Value, false);
  auto* Moving = LatestShiftIntegration::FindStore(G, TEXT("CassetteMoving"));
  PlayAfter(G, Moving, Wave, true, nullptr, Range);
  BlueprintReadability::Layout(*G, true);
 }

 auto* Tumbler = Import(Source, TEXT("RadioTumbler"), false);
 Graphs.Reset();
 S.Radio->GetAllGraphs(Graphs);
 int TumblerHooks = 0;
 for (auto* G : Graphs)
 {
  const auto Nodes = G->Nodes;
  for (UEdGraphNode* N : Nodes)
   if (auto* Set = Cast<UK2Node_VariableSet>(N); Set && Set->GetVarName() == TEXT("DragMode"))
   {
    auto* Mode = Pin(Set, TEXT("DragMode"));
    if (Mode->LinkedTo.IsEmpty() && FCString::Atoi(*Mode->DefaultValue) > 0)
    {
     PlayAfter(G, Set, Tumbler, true, nullptr, Range);
     ++TumblerHooks;
    }
   }
 }
 check(TumblerHooks);

 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 auto* Accent = Import(Source, TEXT("FinaleAccent"), false);
 auto* G = Graph(Scene, TEXT("StartDishTurn"));
 auto* Dish = LatestShiftIntegration::FindCall(G, TEXT("PlaySoundAtLocation"));
 PlayAfter(G, Dish, Accent, true, Pin(Dish, TEXT("Location"))->LinkedTo.IsEmpty() ? Vec(G, 550, 370, 160) :
           Pin(Dish, TEXT("Location"))->LinkedTo[0], Range);
 BlueprintReadability::Layout(*G, true);
 MenuLoop(S, Import(Source, TEXT("MenuMusic"), true));
 for (auto* BP : {Rig, S.Monitor, S.Deck, S.Radio, Scene, S.Manager})
 {
  Compile(BP);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION SOUND COMPLETE: %d mail and %d radio controls"), MailHooks, TumblerHooks);
}
}
