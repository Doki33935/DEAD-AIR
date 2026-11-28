namespace StationSpokenCaptions {
using namespace StoryPilot;

constexpr int32 SamplesPerSecond = 25;

UDataTable* BuildTable()
{
 auto* Model = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverCaptions"));
 check(Model);
 constexpr auto Path = TEXT("/Game/Story/DT_SpokenCaptions");
 auto* Table = LoadObject<UDataTable>(nullptr, Path);
 if (!Table)
 {
  Table = NewObject<UDataTable>(CreatePackage(Path), TEXT("DT_SpokenCaptions"), RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Table);
 }
 if (Table->GetRowStruct()) Table->EmptyTable();
 Table->RowStruct = const_cast<UScriptStruct*>(Model->GetRowStruct());
 TArray<FString> Lines;
 check(FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("SpokenCaptions/words.tsv"))));
 for (const auto& Line : Lines)
 {
  TArray<FString> Parts;
  Line.ParseIntoArray(Parts, TEXT("\t"), false);
  check(Parts.Num() == 4);
  const double First = FCString::Atod(*Parts[1]);
  const double Last = FCString::Atod(*Parts[2]);
  FStructOnScope Row(Table->GetRowStruct());
  for (TFieldIterator<FProperty> Field(Table->GetRowStruct()); Field; ++Field)
  {
   const auto Name = Field->GetName();
   auto* Value = Field->ContainerPtrToValuePtr<void>(Row.GetStructMemory());
   if (Name.StartsWith(TEXT("Start_"))) CastFieldChecked<FNumericProperty>(*Field)->SetFloatingPointPropertyValue(Value, First);
   if (Name.StartsWith(TEXT("End_"))) CastFieldChecked<FNumericProperty>(*Field)->SetFloatingPointPropertyValue(Value, Last);
   if (Name.StartsWith(TEXT("Caption_"))) CastFieldChecked<FTextProperty>(*Field)->SetPropertyValue(Value, FText::FromString(Parts[3]));
  }
  for (int32 I = FMath::CeilToInt(First * SamplesPerSecond); I < FMath::CeilToInt(Last * SamplesPerSecond); ++I)
   Table->AddRow(FName(*FString::Printf(TEXT("%s_%d"), *Parts[0], I)), *reinterpret_cast<FTableRowBase*>(Row.GetStructMemory()));
 }
 check(Table->GetRowNames().Num() > 2500);
 Save(Table);
 return Table;
}

void ReturnCaption(UEdGraph* G, UEdGraphPin* Exec, const TCHAR* Function, UEdGraphPin* Value = nullptr)
{
 InteractionRefactor::Return(G, Exec, Function, Type(UEdGraphSchema_K2::PC_Text), Value);
}

void CaptionLookup(const FStoryAssets& S, UDataTable* Table)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("FindSpokenCaption"), Exec);
 auto* EntryNode = Entry(G);
 auto* Bucket = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"));
 Link(Op(G, TEXT("Multiply_DoubleDouble"), Pin(EntryNode, TEXT("Seconds")), nullptr,
  *FString::FromInt(SamplesPerSecond)), Pin(Bucket, TEXT("A")));
 auto* Number = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Pin(Bucket, TEXT("ReturnValue")), Pin(Number, TEXT("InInt")));
 auto* RowName = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(MenuBuild::Join(G, Pin(EntryNode, TEXT("Program")), Pin(Number, TEXT("ReturnValue"))), Pin(RowName, TEXT("InString")));
 auto* Read = Node<UK2Node_GetDataTableRow>(G);
 Read->AllocateDefaultPins();
 Pin(Read, TEXT("DataTable"))->DefaultObject = Table;
 Read->PinDefaultValueChanged(Pin(Read, TEXT("DataTable")));
 Link(Pin(RowName, TEXT("ReturnValue")), Pin(Read, TEXT("RowName")));
 Link(Exec, Pin(Read, TEXT("execute")));
 auto* Fields = Node<UK2Node_BreakStruct>(G);
 Fields->StructType = const_cast<UScriptStruct*>(Table->GetRowStruct());
 Fields->AllocateDefaultPins();
 Link(Read->GetResultPin(), Pin(Fields, *Table->GetRowStruct()->GetName()));
 auto** TextPin = Fields->Pins.FindByPredicate([](const UEdGraphPin* Port)
  { return Port->Direction == EGPD_Output && Port->PinType.PinCategory == UEdGraphSchema_K2::PC_Text; });
 check(TextPin);
 ReturnCaption(G, Pin(Read, TEXT("then")), TEXT("FindSpokenCaption"), *TextPin);
 ReturnCaption(G, Pin(Read, TEXT("RowNotFound")), TEXT("FindSpokenCaption"));
 Compile(S.Manager);
}

UEdGraphPin* SoundProgram(UEdGraph* G, UEdGraphPin* Component)
{
 auto* Name = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"));
 Link(Ext(G, UAudioComponent::StaticClass(), TEXT("Sound"), Component), Pin(Name, TEXT("Object")));
 auto* Tail = Call(G, UKismetStringLibrary::StaticClass(), TEXT("RightChop"));
 Link(Pin(Name, TEXT("ReturnValue")), Pin(Tail, TEXT("SourceString")));
 Def(Tail, TEXT("Count"), TEXT("3"));
 return MenuBuild::Join(G, Pin(Tail, TEXT("ReturnValue")), String(G, TEXT("_")));
}

void ReadCurrentSpeech(const FStoryAssets& S)
{
 constexpr auto Function = TEXT("ReadCurrentSpeech");
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, Function, Exec);
 auto Read = [&](UEdGraphPin* Lane, UEdGraphPin* Program, UEdGraphPin* At, const TCHAR* Source = nullptr)
 {
  auto* Find = CallTo(G, Lane, S.Manager, TEXT("FindSpokenCaption"), Self(G));
  Link(Program, Pin(Find, TEXT("Program")));
  Link(At, Pin(Find, TEXT("Seconds")));
  auto* Caption = Pin(Find, TEXT("ReturnValue"));
  if (Source)
  {
   auto* Convert = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
   Link(Caption, Pin(Convert, TEXT("InText")));
   auto* Line = Pin(Convert, TEXT("ReturnValue"));
   auto* Empty = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
   Link(Line, Pin(Empty, TEXT("A")));
   auto* HasLine = Branch(G, Lane, Not(G, Pin(Empty, TEXT("ReturnValue"))));
   ReturnCaption(G, Pin(HasLine, TEXT("else")), Function);
   Lane = Pin(HasLine, TEXT("then"));
   auto* Prefix = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
   Def(Prefix, TEXT("A"), Source);
   Link(Line, Pin(Prefix, TEXT("B")));
   Caption = Text(G, Pin(Prefix, TEXT("ReturnValue")));
  }
  ReturnCaption(G, Lane, Function, Caption);
 };
 auto TimeSince = [&](const TCHAR* Field) { return Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, Field)); };
 auto Playing = [&](UEdGraphPin* Component) { return StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Component); };

 auto* FinaleVoice = V(G, TEXT("FinaleVoiceStart"));
 auto* StoryEnd = Branch(G, Exec, And(G, V(G, TEXT("FinaleRunning")), And(G, Eq(G, V(G, TEXT("FinaleEnding")), TEXT("2")),
  And(G, Op(G, TEXT("Greater_DoubleDouble"), FinaleVoice, nullptr, TEXT("0")),
   Op(G, TEXT("Less_DoubleDouble"), TimeSince(TEXT("FinaleVoiceStart")), nullptr, TEXT("8.40"))))));
 Read(Pin(StoryEnd, TEXT("then")), String(G, TEXT("BadVoices_")), TimeSince(TEXT("FinaleVoiceStart")));
 auto* Thought = Branch(G, Pin(StoryEnd, TEXT("else")), Op(G, TEXT("Less_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StoryThoughtUntil"))));
 auto* Program = V(G, TEXT("StoryThoughtProgram"));
 auto* Spoken = Branch(G, Pin(Thought, TEXT("then")),
  Op(G, TEXT("GreaterEqual_DoubleDouble"), V(G, TEXT("StoryThoughtStarted")), nullptr, TEXT("0")));
 Read(Pin(Spoken, TEXT("then")), Program, TimeSince(TEXT("StoryThoughtStarted")));
 ReturnCaption(G, Pin(Spoken, TEXT("else")), Function, V(G, TEXT("StoryThoughtCaption")));

 auto* Playback = V(G, TEXT("StoryArchiveAudio"));
 auto* HasArchive = Branch(G, Pin(Thought, TEXT("else")), Valid(G, Playback));
 auto* HearArchive = Branch(G, Pin(HasArchive, TEXT("then")), Playing(Playback));
 auto* ArchiveTime = Op(G, TEXT("Add_DoubleDouble"), TimeSince(TEXT("StoryPCStarted")), V(G, TEXT("StoryPCOffset")));
 Read(Pin(HearArchive, TEXT("then")), SoundProgram(G, Playback), ArchiveTime, TEXT("[Компьютер] "));

 auto* Join = Node<UK2Node_ExecutionSequence>(G);
 Join->AllocateDefaultPins();
 Link(Pin(HearArchive, TEXT("else")), Pin(Join, TEXT("execute")));
 Link(Pin(HasArchive, TEXT("else")), Pin(Join, TEXT("execute")));
 auto* Deck = V(G, TEXT("DeckReference"));
 auto DeckField = [&](const TCHAR* Name) { return Ext(G, S.Deck->GeneratedClass, Name, Deck); };
 auto* HasDeck = Branch(G, Pin(Join, TEXT("then_0")), Valid(G, Deck));
 auto* HearTape = Branch(G, Pin(HasDeck, TEXT("then")), And(G, DeckField(TEXT("Playing")), Eq(G, DeckField(TEXT("TransportMode")), TEXT("1"))));
 Read(Pin(HearTape, TEXT("then")), SoundProgram(G, DeckField(TEXT("player_mp3"))), DeckField(TEXT("PositionSeconds")), TEXT("[Дека] "));

 auto* Radio = V(G, TEXT("Radio"));
 auto Rx = [&](const TCHAR* Name) { return Ext(G, S.Radio->GeneratedClass, Name, Radio); };
 auto* HasRadio = Branch(G, Pin(HearTape, TEXT("else")), Valid(G, Radio));
 Link(Pin(HasDeck, TEXT("else")), Pin(HasRadio, TEXT("execute")));
 ReturnCaption(G, Pin(HasRadio, TEXT("else")), Function);
 auto* Error = Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), Rx(TEXT("FineFrequencyKHz")), Rx(TEXT("StoryFrequency"))));
 auto* Tuned = Op(G, TEXT("LessEqual_DoubleDouble"), Error, nullptr, TEXT("1.4"));
 auto* Audible = And(G, Tuned, And(G, Rx(TEXT("Powered")), And(G, Rx(TEXT("Receiving")), Playing(Rx(TEXT("ReceiverAudio"))))));
 auto* HearRadio = Branch(G, Pin(HasRadio, TEXT("then")), Audible);
 ReturnCaption(G, Pin(HearRadio, TEXT("else")), Function);
 auto* Time = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), Rx(TEXT("StorySignalStarted")));
 auto* Duration = Op(G, TEXT("FMax"), Rx(TEXT("BroadcastDuration")), nullptr, TEXT(".01"));
 auto* Fraction = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Fraction"));
 Link(Op(G, TEXT("Divide_DoubleDouble"), Time, Duration), Pin(Fraction, TEXT("A")));
 auto* PositionInLoop = Op(G, TEXT("Multiply_DoubleDouble"), Pin(Fraction, TEXT("ReturnValue")), Duration);
 Read(Pin(HearRadio, TEXT("then")), Rx(TEXT("StoryCaptionProgram")), PositionInLoop, TEXT("[Радио] "));
}

void StyleCaption(const FStoryAssets& S)
{
 auto* Label = CastChecked<UTextBlock>(S.Menu->WidgetTree->FindWidget(TEXT("SubtitleText")));
 auto Font = Label->Font;
 Font.Size = 23;
 Label->SetFont(Font);
 Label->SetAutoWrapText(false);
 Label->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void Apply(const FStoryAssets& S)
{
 Variable(S.Manager, TEXT("StoryThoughtStarted"), StationBuild::Real(), TEXT("-1"));
 Variable(S.Manager, TEXT("StoryThoughtProgram"), Type(UEdGraphSchema_K2::PC_String));
 TerminalIntegration::Function(S.Manager, TEXT("FindSpokenCaption"), {
  {TEXT("Program"), Type(UEdGraphSchema_K2::PC_String)}, {TEXT("Seconds"), StationBuild::Real()}});
 Declare(S.Manager, {TEXT("ReadCurrentSpeech")});
 CaptionLookup(S, BuildTable());
 ReadCurrentSpeech(S);

 TArray<UEdGraph*> Graphs;
 S.Manager->GetAllGraphs(Graphs);
 for (auto* G : Graphs)
 {
  const auto Nodes = G->Nodes;
  for (auto Node : Nodes)
  {
   auto* Play = Cast<UK2Node_CallFunction>(Node);
   if (!Play || Play->GetFunctionName() != TEXT("PlaySound2D")) continue;
   auto* SoundPin = Play->FindPin(TEXT("Sound"));
   const FString Name = GetNameSafe(SoundPin ? SoundPin->DefaultObject.Get() : nullptr);
   if (!Name.StartsWith(TEXT("SW_Thought")) && Name != TEXT("SW_HeroAck")) continue;
   auto* Sink = Pin(Play, TEXT("execute"));
   auto* Exec = UnlinkInput(Sink);
   Assign(G, Exec, TEXT("StoryThoughtStarted"), WorldSeconds(G));
   Assign(G, Exec, TEXT("StoryThoughtProgram"), String(G, *(Name.RightChop(3) + TEXT("_"))));
   Link(Exec, Sink);
  }
 }
 auto* Night = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(Night, TEXT("StoryThoughtCaption")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 Assign(Night, Exec, TEXT("StoryThoughtStarted"), nullptr, TEXT("-1"));
 Link(Exec, Sink);
 Compile(S.Manager);

 auto* G = Graph(S.Menu, TEXT("ReadSubtitle"));
 UK2Node_IfThenElse* Gate = nullptr;
 for (auto Node : G->Nodes)
  if (auto* Get = Cast<UK2Node_VariableGet>(Node); Get && Get->GetVarName() == TEXT("Subtitles"))
   Gate = CastChecked<UK2Node_IfThenElse>(Pin(Get, TEXT("Subtitles"))->LinkedTo[0]->GetOwningNode());
 check(Gate);
 Exec = Pin(Gate, TEXT("then"));
 Exec->BreakAllPinLinks();
 auto* Read = CallTo(G, Exec, S.Manager, TEXT("ReadCurrentSpeech"), V(G, TEXT("ManagerReference")));
 ReturnCaption(G, Exec, TEXT("ReadSubtitle"), Pin(Read, TEXT("ReturnValue")));
 InteractionRefactor::PruneGraph(S.Menu, G);
 StyleCaption(S);
}
}
