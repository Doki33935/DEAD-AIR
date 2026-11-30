namespace FinalAudioPass {
using namespace StoryPilot;
using LatestShiftIntegration::FindCall;
using LatestShiftIntegration::FindStore;

constexpr auto FwdMotor = TEXT("ForwardWindAudio");
constexpr auto RevMotor = TEXT("ReverseWindAudio");
constexpr auto Carrier = TEXT("HadCarrierLock");

void AddCaptions(const FString& Source)
{
 auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Story/DT_SpokenCaptions"));
 check(Table);
 for (const FName Key : Table->GetRowNames())
  if (Key.ToString().StartsWith(TEXT("ControlTape_"))) Table->RemoveRow(Key);
 TArray<FString> Lines;
 check(FFileHelper::LoadFileToStringArray(Lines, *(Source / TEXT("captions.tsv"))));
 for (const auto& Line : Lines)
 {
  TArray<FString> Parts;
  Line.ParseIntoArray(Parts, TEXT("\t"), false);
  check(Parts.Num() == 4);
  const auto Start = FCString::Atod(*Parts[1]);
  const auto End = FCString::Atod(*Parts[2]);
  FStructOnScope Row(Table->GetRowStruct());
  for (TFieldIterator<FProperty> Field(Table->GetRowStruct()); Field; ++Field)
  {
   const auto Name = Field->GetName();
   auto* Value = Field->ContainerPtrToValuePtr<void>(Row.GetStructMemory());
   if (Name.StartsWith(TEXT("Start_"))) CastFieldChecked<FNumericProperty>(*Field)->SetFloatingPointPropertyValue(Value, Start);
   if (Name.StartsWith(TEXT("End_"))) CastFieldChecked<FNumericProperty>(*Field)->SetFloatingPointPropertyValue(Value, End);
   if (Name.StartsWith(TEXT("Caption_"))) CastFieldChecked<FTextProperty>(*Field)->SetPropertyValue(Value, FText::FromString(Parts[3]));
  }
  constexpr auto Rate = StationSpokenCaptions::SamplesPerSecond;
  for (int32 Index = FMath::CeilToInt(Start * Rate); Index < FMath::CeilToInt(End * Rate); ++Index)
   Table->AddRow(FName(*FString::Printf(TEXT("%s_%d"), *Parts[0], Index)), *reinterpret_cast<FTableRowBase*>(Row.GetStructMemory()));
 }
 Save(Table);
}

void PlaySpatial(UEdGraph* G, UEdGraphPin*& Exec, USoundWave* Wave, USoundAttenuation* Range)
{
 auto* Play = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"));
 Pin(Play, TEXT("Sound"))->DefaultObject = Wave;
 Pin(Play, TEXT("AttenuationSettings"))->DefaultObject = Range;
 Link(StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Self(G)), Pin(Play, TEXT("Location")));
}

void Receiver(const FStoryAssets& S, const FString& Source, USoundAttenuation* Range)
{
 constexpr auto Update = TEXT("UpdateCarrierFoley");
 auto* On = StationSound::Import(Source, TEXT("RadioPowerOn"), false);
 auto* Off = StationSound::Import(Source, TEXT("RadioPowerOff"), false);
 auto* Auto = StationSound::Import(Source, TEXT("RadioPowerAuto"), false);
 auto* Drop = StationSound::Import(Source, TEXT("RadioCarrierDrop"), false);
 Variable(S.Radio, Carrier, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Declare(S.Radio, {Update});

 auto* G = Graph(S.Radio, TEXT("TogglePower"));
 auto* Exec = Pin(FindStore(G, TEXT("Powered")), TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Enabled = Branch(G, Exec, V(G, TEXT("Powered")));
 for (auto* Wave : {On, Off})
 {
  auto* Lane = Pin(Enabled, Wave == On ? TEXT("then") : TEXT("else"));
  PlaySpatial(G, Lane, Wave, Range);
  for (auto* Next : Tail) Link(Lane, Next);
 }
 BlueprintReadability::Layout(*G, true);

 G = Reset(S.Radio, Update, Exec);
 auto* Powered = Branch(G, Exec, V(G, TEXT("Powered")));
 auto* OffLane = Pin(Powered, TEXT("else"));
 Assign(G, OffLane, Carrier, nullptr, TEXT("false"));
 auto* Locked = Branch(G, Pin(Powered, TEXT("then")), V(G, Carrier));
 auto* ErrorKHz = Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("FineFrequencyKHz")), V(G, TEXT("StoryFrequency"))));
 auto* MovedAway = Op(G, TEXT("Greater_DoubleDouble"), ErrorKHz, nullptr, TEXT("1.6"));
 Exec = Pin(Branch(G, Pin(Locked, TEXT("then")), MovedAway), TEXT("then"));
 Assign(G, Exec, Carrier, nullptr, TEXT("false"));
 PlaySpatial(G, Exec, Drop, Range);
 auto* Tuned = Op(G, TEXT("LessEqual_DoubleDouble"), ErrorKHz, nullptr, TEXT(".9"));
 auto* Audible = And(G, V(G, TEXT("Receiving")), StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), V(G, TEXT("ReceiverAudio"))));
 Exec = Pin(Branch(G, Pin(Locked, TEXT("else")), And(G, Tuned, Audible)), TEXT("then"));
 Assign(G, Exec, Carrier, nullptr, TEXT("true"));
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Radio, TEXT("UpdateReceiverDynamics"));
 UEdGraphPin* Next = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Next);
 Invoke(S.Radio, G, Exec, Update);
 Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("StartStoryTX"));
 auto* Place = StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), V(G, TEXT("Radio")));
 StationSound::PlayAfter(G, FindStore(G, TEXT("Powered")), Auto, true, Place, Range);
 BlueprintReadability::Layout(*G, true);
}

void Deck(const FStoryAssets& S, const FString& Source, USoundAttenuation* Range)
{
 constexpr auto Update = TEXT("UpdateWindMotor");
 auto* Forward = StationSound::Import(Source, TEXT("DeckWindForward"), true);
 auto* Reverse = StationSound::Import(Source, TEXT("DeckWindReverse"), true);
 const auto* Transport = CastChecked<UAudioComponent>(StationBuild::SCS(S.Deck, TEXT("TransportKeyAudio"))->ComponentTemplate);
 for (const auto& Entry : {TPair<const TCHAR*, USoundWave*>(FwdMotor, Forward), {RevMotor, Reverse}})
 {
  auto* Audio = StationSound::AddLoop(S.Deck, Entry.Key, Entry.Value, .72f, false);
  Audio->SetRelativeLocation(Transport->GetRelativeLocation());
  Audio->bAllowSpatialization = true;
  Audio->AttenuationSettings = Range;
 }
 Declare(S.Deck, {Update});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Deck, Update, Exec);
 auto* Steps = Node<UK2Node_ExecutionSequence>(G);
 Steps->AllocateDefaultPins();
 Link(Exec, Pin(Steps, TEXT("execute")));
 for (int32 Index = 0; Index < 2; ++Index)
 {
  auto* Component = V(G, Index == 0 ? FwdMotor : RevMotor);
  auto* Mode = Eq(G, V(G, TEXT("TransportMode")), Index == 0 ? TEXT("2") : TEXT("3"));
  auto* Ready = And(G, V(G, TEXT("HasCassette")), Not(G, V(G, TEXT("CassetteMoving"))));
  auto* WantsMotor = Branch(G, Steps->GetThenPinGivenIndex(Index), And(G, Mode, Ready));
  auto* Playing = StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Component);
  auto* Start = Pin(Branch(G, Pin(WantsMotor, TEXT("then")), Playing), TEXT("else"));
  auto* Fade = Flow(G, Start, UAudioComponent::StaticClass(), TEXT("FadeIn"), Component);
  Def(Fade, TEXT("FadeInDuration"), TEXT(".09"));
  Def(Fade, TEXT("FadeVolumeLevel"), TEXT("1"));
  auto* Stop = Pin(Branch(G, Pin(WantsMotor, TEXT("else")), Playing), TEXT("then"));
  Flow(G, Stop, UAudioComponent::StaticClass(), TEXT("Stop"), Component);
 }
 BlueprintReadability::Layout(*G, true);

 G = Events(S.Deck);
 UK2Node_Event* Tick = nullptr;
 for (UEdGraphNode* Node : G->Nodes)
  if (auto* Event = Cast<UK2Node_Event>(Node); Event && Event->EventReference.GetMemberName() == TEXT("ReceiveTick")) Tick = Event;
 check(Tick);
 Exec = Pin(Tick, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Invoke(S.Deck, G, Exec, Update);
 for (auto* Next : Tail) Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);
}

UWidgetBlueprint* Paper(const FString& Source)
{
 using namespace PlaytestAudioPolish;
 auto* Notes = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));
 auto* Rubber = StationSound::Import(Source, TEXT("EraserRub"), true);
 auto* Scratch = CastChecked<USoundWave>(Pin(FindCall(Graph(Notes, SustainPencil), TEXT("SpawnSound2D")), TEXT("Sound"))->DefaultObject);
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Notes, SustainPencil, Exec);
 auto* Running = Branch(G, Exec, Valid(G, V(G, PencilComponent)));
 auto* Erasing = Branch(G, Pin(Running, TEXT("else")), V(G, TEXT("bEraserHeld")));
 Exec = Pin(Running, TEXT("then"));
 auto* Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 StationRevision::ConnectTimer(G, Timer, StopPencil);
 Def(Timer, TEXT("Time"), TEXT(".17"));
 for (auto* Wave : {Rubber, Scratch})
 {
  Exec = Pin(Erasing, Wave == Rubber ? TEXT("then") : TEXT("else"));
  auto* Spawn = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("SpawnSound2D"));
  Pin(Spawn, TEXT("Sound"))->DefaultObject = Wave;
  Def(Spawn, TEXT("VolumeMultiplier"), Wave == Rubber ? TEXT(".59") : TEXT(".75"));
  Assign(G, Exec, PencilComponent, Pin(Spawn, TEXT("ReturnValue")));
  Link(Exec, Pin(Timer, TEXT("execute")));
 }
 BlueprintReadability::Layout(*G, true);

 G = Graph(Notes, TEXT("OnMouseMove"));
 Exec = Pin(FindCall(G, TEXT("SweepEraserTip")), TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Invoke(Notes, G, Exec, SustainPencil);
 for (auto* Next : Tail) Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);
 return Notes;
}

void StoryFoley(const FStoryAssets& S, UBlueprint* Scene, const FString& Source, USoundAttenuation* Range)
{
 auto* Dish = StationSound::Import(Source, TEXT("DishMotorStop"), false);
 auto* G = Graph(Scene, TEXT("AnimateDish"));
 auto* Exterior = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/SA_FinaleWindow"));
 check(Exterior);
 StationSound::PlayAfter(G, FindCall(G, TEXT("SetActorTickEnabled")), Dish, true, Vec(G, 550, 370, 160), Exterior);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("InspectBox07"));
 auto* Box = Ext(G, Scene->GeneratedClass, TEXT("Box"), V(G, TEXT("FinaleScene")));
 auto* Place = StoryFinale::Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Box);
 for (const auto& Item : {TPair<const TCHAR*, const TCHAR*>(TEXT("FinaleBoxOpen"), TEXT("Box07Lid")),
   {TEXT("FinaleTapeFound"), TEXT("Box07Lining")}})
  StationSound::PlayAfter(G, FindStore(G, Item.Key), StationSound::Import(Source, Item.Value, false), true, Place, Range);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* Thought = StationSound::Import(Source, TEXT("HeroAfterTX"), false);
 StationSound::PlayAfter(G, FindStore(G, TEXT("StoryThoughtCaption")), Thought, false);
 auto* Until = FindStore(G, TEXT("StoryThoughtUntil"));
 auto* Seconds = Pin(Until, TEXT("StoryThoughtUntil"));
 auto* Duration = Seconds->LinkedTo[0]->GetOwningNode();
 Def(Duration, TEXT("B"), *FString::SanitizeFloat(Thought->Duration + .12));
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("FinalAudioSource="), Source));
 const FStoryAssets S;
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 check(Scene);
 auto* Range = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/Audio/Station/SA_StationMechanism"));
 check(Range);
 for (auto* Name : {TEXT("ControlTape"), TEXT("ControlTapeReverse"), TEXT("TapeT1Forward"), TEXT("TapeT1Reverse"), TEXT("ClimberSOS"), TEXT("TapeT2")})
  StationSoundRevision::EditAudio(Source, Name);
 AddCaptions(Source);
 Receiver(S, Source, Range);
 Deck(S, Source, Range);
 auto* Notes = Paper(Source);
 StoryFoley(S, Scene, Source, Range);
 for (auto* BP : {S.Radio, S.Deck, static_cast<UBlueprint*>(Notes), Scene, S.Manager})
 {
  Compile(BP);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("FINAL AUDIO PASS COMPLETE"));
}
}
