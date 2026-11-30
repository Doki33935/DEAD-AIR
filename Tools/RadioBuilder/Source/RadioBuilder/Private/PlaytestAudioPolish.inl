namespace PlaytestAudioPolish {
using namespace StoryPilot;

constexpr auto PencilComponent = TEXT("PencilAudio");
constexpr auto SustainPencil = TEXT("SustainPencilSound");
constexpr auto StopPencil = TEXT("StopPencilSound");
constexpr auto PlayBed = TEXT("PlayBedSettle");

void SleepFoley(const FStoryAssets& S, const FString& Source)
{
 auto* Chair = StationSound::Import(Source, TEXT("ChairStand"), false);
 auto* Bed = LoadObject<USoundWave>(nullptr, TEXT("/Game/Story/Audio/Station/SW_BedSettle"));
 check(Bed);
 Declare(S.Bed, {PlayBed});
 Compile(S.Bed);

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Bed, PlayBed, Exec);
 Pin(Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySound2D")), TEXT("Sound"))->DefaultObject = Bed;
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Bed, TEXT("BeginRestCamera"));
 auto* Stand = LatestShiftIntegration::FindCall(G, TEXT("PlaySoundAtLocation"));
 check(Pin(Stand, TEXT("Sound"))->DefaultObject == Chair);
 UEdGraphPin* Next = nullptr;
 Exec = After(Pin(Stand, TEXT("then")), Next);
 StoryFinale::Timer(G, Exec, PlayBed, *FString::SanitizeFloat(Chair->Duration));
 Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);

 G = Events(S.Bed);
 auto* Previous = LatestShiftIntegration::FindCall(G, TEXT("PlaySound2D"));
 check(Pin(Previous, TEXT("Sound"))->DefaultObject == Bed);
 StationManual::RemoveCall(S.Bed, Previous);
 BlueprintReadability::Layout(*G, true);
}

void Pencil(const FString& Source)
{
 auto* Paper = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));
 check(Paper);
 auto* Scratch = StationSound::Import(Source, TEXT("PencilStroke"), true);
 Variable(Paper, PencilComponent, Type(UEdGraphSchema_K2::PC_Object, UAudioComponent::StaticClass()));
 Declare(Paper, {SustainPencil, StopPencil});
 Compile(Paper);

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Paper, SustainPencil, Exec);
 auto* Running = Branch(G, Exec, Valid(G, V(G, PencilComponent)));
 Exec = Pin(Running, TEXT("else"));
 auto* Spawn = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("SpawnSound2D"));
 Pin(Spawn, TEXT("Sound"))->DefaultObject = Scratch;
 Def(Spawn, TEXT("VolumeMultiplier"), TEXT(".75"));
 Assign(G, Exec, PencilComponent, Pin(Spawn, TEXT("ReturnValue")));
 auto* Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 Link(Pin(Running, TEXT("then")), Pin(Timer, TEXT("execute")));
 StationRevision::ConnectTimer(G, Timer, StopPencil);
 Def(Timer, TEXT("Time"), TEXT(".17"));
 BlueprintReadability::Layout(*G, true);

 G = Reset(Paper, StopPencil, Exec);
 auto* Clear = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"));
 StationRevision::ConnectTimer(G, Clear, StopPencil);
 Exec = Pin(Branch(G, Exec, Valid(G, V(G, PencilComponent))), TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), V(G, PencilComponent));
 Assign(G, Exec, PencilComponent, nullptr, TEXT("None"));
 BlueprintReadability::Layout(*G, true);

 G = Graph(Paper, TEXT("OnMouseMove"));
 auto* Segment = LatestShiftIntegration::FindCall(G, TEXT("Array_Add"));
 const auto* Target = Pin(Segment, TEXT("TargetArray"));
 check(Target->LinkedTo.Num() == 1);
 auto* Read = CastChecked<UK2Node_VariableGet>(Target->LinkedTo[0]->GetOwningNode());
 check(Read->GetVarName() == TEXT("Segments"));
 auto* Start = Pin(Segment, TEXT("then"));
 const auto Next = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Exec = Start;
 Invoke(Paper, G, Exec, SustainPencil);
 for (auto* Input : Next) Link(Exec, Input);
 BlueprintReadability::Layout(*G, true);

 for (const auto* Name : {TEXT("OnMouseButtonUp"), TEXT("TakeEraser"), TEXT("PutAwayEraser")})
 {
  G = Graph(Paper, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  Invoke(Paper, G, Exec, StopPencil);
  Link(Exec, Tail);
  BlueprintReadability::Layout(*G, true);
 }
 Compile(Paper);
 check(Paper->Status != BS_Error);
 Save(Paper);
}

void UpdateFinale(const FStoryAssets& S, const FString& Source)
{
 auto* Background = StationSound::Import(Source, TEXT("BadFinaleMusic"), true);
 auto* Trailer = LoadObject<USoundWave>(nullptr, TEXT("/Game/Story/Audio/Station/SW_FinaleMusic"));
 auto* Ending = CastChecked<UAudioComponent>(StationBuild::SCS(S.Manager, TEXT("EndingMusic"))->ComponentTemplate);
 check(Trailer && Trailer->bLooping);
 Ending->SetSound(Background);
 Ending->SetVolumeMultiplier(.88f);

 auto* G = Graph(S.Manager, TEXT("BeginFinale"));
 auto* GoodCue = LatestShiftIntegration::FindCall(G, TEXT("SetSound"));
 Pin(GoodCue, TEXT("NewSound"))->DefaultObject = Trailer;
 auto* Fade = LatestShiftIntegration::FindCall(G, TEXT("FadeIn"));
 auto* GoodGain = Pin(Fade, TEXT("FadeVolumeLevel"))->LinkedTo[0]->GetOwningNode();
 Def(GoodGain, TEXT("B"), TEXT(".55"));

 G = Graph(S.Manager, TEXT("ApplyPreferences"));
 bool Changed = false;
 for (auto N : G->Nodes)
  if (auto* Call = Cast<UK2Node_CallFunction>(N); Call && Call->GetFunctionName() == TEXT("SetVolumeMultiplier"))
  {
   auto* ComponentPin = Pin(Call, TEXT("self"));
   if (ComponentPin->LinkedTo.IsEmpty()) continue;
   auto* Read = Cast<UK2Node_VariableGet>(ComponentPin->LinkedTo[0]->GetOwningNode());
   if (!Read || Read->GetVarName() != TEXT("EndingMusic")) continue;
   auto* BadGain = Pin(Call, TEXT("NewVolumeMultiplier"))->LinkedTo[0]->GetOwningNode();
   Def(BadGain, TEXT("B"), TEXT(".88"));
   Changed = true;
   break;
  }
 check(Changed);

 G = Graph(S.Manager, TEXT("InspectBox07"));
 auto* Status = LatestShiftIntegration::FindStore(G, TEXT("StoryStatus"));
 auto* Before = UnlinkInput(Pin(Status, TEXT("execute")));
 const auto Next = Pin(Status, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(S.Manager, Status, true);
 for (auto* Input : Next) Link(Before, Input);
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("PlaytestAudioSource="), Source));
 const FStoryAssets S;
 for (auto* Name : {TEXT("NightTX"), TEXT("NightTXReverse"), TEXT("TapeT2"), TEXT("DishTurn")})
  StationSoundRevision::EditAudio(Source, Name);
 StationSound::Import(Source, TEXT("RoomTone"), true);
 auto* Detents = CastChecked<UAudioComponent>(StationBuild::SCS(S.Radio, TEXT("KnobDetentAudio"))->ComponentTemplate);
 Detents->SetVolumeMultiplier(.91f);
 StationRelease::VaryKnobs(S, Source);
 SleepFoley(S, Source);
 UE_LOG(LogTemp, Display, TEXT("PLAYTEST AUDIO SLEEP AND RECEIVER READY"));
 Pencil(Source);
 UE_LOG(LogTemp, Display, TEXT("PLAYTEST AUDIO PENCIL READY"));
 UpdateFinale(S, Source);
 for (auto* BP : {S.Bed, S.Manager})
 {
  Compile(BP);
  check(BP->Status != BS_Error);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("PLAYTEST AUDIO POLISH COMPLETE"));
}
}
