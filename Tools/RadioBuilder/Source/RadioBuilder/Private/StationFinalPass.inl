
namespace StationFinalPass {
using namespace StoryPilot;

void GameplayMusic(const FStoryAssets& S, const FString& Source)
{
 constexpr auto Function = TEXT("UpdateGameplayMusic");
 if (Graph(S.Manager, Function)) return;
 auto* Score = StationSound::Import(Source, TEXT("GameplayMusic"), true);
 Score->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
 Save(Score);
 auto* Audio = StationSound::AddLoop(S.Manager, TEXT("GameplayMusic"), Score, 0.f, false);
 Audio->bIsUISound = false;
 Variable(S.Manager, TEXT("GameplayMusicLevel"), StationBuild::Real(), TEXT("-1"));
 Declare(S.Manager, {Function});

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, Function, Exec);
 auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
 auto* Preferences = V(G, TEXT("Prefs"));
 Exec = Pin(Branch(G, Exec, And(G, V(G, TEXT("InGame")), Valid(G, Preferences))), TEXT("then"));
 auto* SoundComponent = V(G, TEXT("GameplayMusic"));
 auto Playing = [&](UEdGraphPin* Component)
 {
  return StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Component);
 };
 auto* T2 = And(G, V(G, TEXT("FinaleT2Started")), Not(G, V(G, TEXT("FinaleT2Heard"))));
 auto* TX = And(G, V(G, TEXT("StoryTXActive")), Not(G, V(G, TEXT("StoryTXReady"))));
 auto* Quiet = Or(G, Or(G, V(G, TEXT("StoryIntroActive")), V(G, TEXT("StoryResting"))),
  Or(G, Or(G, TX, T2), Or(G, V(G, TEXT("StorySOSRecording")),
   Or(G, V(G, TEXT("FinaleReportClosed")), Or(G, V(G, TEXT("FinaleRunning")), V(G, TEXT("FinaleCompleted")))))));
 auto* Thinking = Op(G, TEXT("Less_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StoryThoughtUntil")));
 auto* Radio = V(G, TEXT("Radio"));
 auto* Deck = V(G, TEXT("DeckReference"));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Radio), Valid(G, Deck))), TEXT("then"));
 auto* Receiver = Ext(G, S.Radio->GeneratedClass, TEXT("ReceiverAudio"), Radio);
 Exec = Pin(Branch(G, Exec, Valid(G, Receiver)), TEXT("then"));
 auto* Receiving = And(G, Playing(Receiver), Op(G, TEXT("Greater_DoubleDouble"),
   Ext(G, UAudioComponent::StaticClass(), TEXT("VolumeMultiplier"), Receiver), nullptr, TEXT(".025")));
 auto* TapePlaying = Ext(G, S.Deck->GeneratedClass, TEXT("Playing"), Deck);
 auto* Computer = Op(G, TEXT("Less_DoubleDouble"), WorldSeconds(G),
  Op(G, TEXT("Add_DoubleDouble"), V(G, TEXT("StoryPCStarted")), V(G, TEXT("StoryPCDuration"))));
 auto* UseLowVolume = Or(G, Receiving, Or(G, Thinking, Or(G, TapePlaying,
  Or(G, V(G, TEXT("StoryRecording")), Computer))));
 auto* Regular = Select(G, UseLowVolume, Scalar(G, TEXT(".12")), TEXT(".40"));
 auto* Level = Select(G, Quiet, Scalar(G, TEXT("0")), TEXT("0"));
 Link(Regular, Pin(Level->GetOwningNode(), TEXT("B")));
 auto* Target = Op(G, TEXT("Multiply_DoubleDouble"), Level,
  Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), Preferences));
 auto* Changed = Op(G, TEXT("Greater_DoubleDouble"),
  Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), Target, V(G, TEXT("GameplayMusicLevel")))), nullptr, TEXT(".001"));
 auto* AudioPlaying = Branch(G, Exec, Playing(SoundComponent));
 auto* Starting = Pin(Branch(G, Pin(AudioPlaying, TEXT("else")),
  Op(G, TEXT("Greater_DoubleDouble"), Target, nullptr, TEXT(".001"))), TEXT("then"));
 Flow(G, Starting, UAudioComponent::StaticClass(), TEXT("Play"), SoundComponent);
 auto* Update = Branch(G, Pin(AudioPlaying, TEXT("then")), Changed);
 auto* Merge = Node<UK2Node_ExecutionSequence>(G);
 Merge->AllocateDefaultPins();
 Link(Starting, Pin(Merge, TEXT("execute")));
 Link(Pin(Update, TEXT("then")), Pin(Merge, TEXT("execute")));
 Exec = Merge->GetThenPinGivenIndex(0);
 Assign(G, Exec, TEXT("GameplayMusicLevel"), Target);
 auto* Adjust = Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("AdjustVolume"), SoundComponent);
 Def(Adjust, TEXT("AdjustVolumeDuration"), TEXT(".65"));
 Link(V(G, TEXT("GameplayMusicLevel")), Pin(Adjust, TEXT("AdjustVolumeLevel")));
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Exec = Start;
 Invoke(S.Manager, G, Exec, Function);
 for (auto* Next : Tail) Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);
}

void AutoSlot(const FStoryAssets& S)
{
 auto* Tree = S.Menu->WidgetTree.Get();
 if (Tree->FindWidget(TEXT("SlotAuto"))) return;
 auto* Manual = CastChecked<UButton>(Tree->FindWidget(TEXT("Slot1")));
 auto* Canvas = CastChecked<UCanvasPanel>(Manual->GetParent());
 auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SlotAuto"));
 Button->bIsVariable = true;
 Button->SetStyle(Manual->WidgetStyle);
 Button->SetVisibility(ESlateVisibility::Collapsed);
 auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SlotAuto_Text"));
 Label->bIsVariable = true;
 auto* TextStyle = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Slot1_Text")));
 auto* Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("SlotAuto_TextFit"));
 Fit->SetStretch(EStretch::ScaleToFit);
 Fit->SetStretchDirection(EStretchDirection::DownOnly);
 Label->SetFont(TextStyle->Font);
 Label->SetColorAndOpacity(TextStyle->ColorAndOpacity);
 Label->SetText(FText::FromString(TEXT("Автосохранение  ·  пусто")));
 Label->SetJustification(ETextJustify::Left);
 Button->AddChild(Fit);
 Fit->AddChild(Label);
 const auto* OldSlot = CastChecked<UButtonSlot>(Manual->GetContent()->Slot);
 auto* NewSlot = CastChecked<UButtonSlot>(Fit->Slot);
 NewSlot->SetPadding(OldSlot->Padding);
 NewSlot->SetHorizontalAlignment(OldSlot->HorizontalAlignment);
 NewSlot->SetVerticalAlignment(OldSlot->VerticalAlignment);
 auto* Place = Canvas->AddChildToCanvas(Button);
 const auto* Template = CastChecked<UCanvasPanelSlot>(Manual->Slot);
 Place->SetAnchors(Template->GetAnchors());
 Place->SetAlignment(Template->GetAlignment());
 Place->SetZOrder(Template->GetZOrder());
 MenuCursorFinish::SetRect(Place, {216, 234}, {1487, 142});
 for (int32 Index = 1; Index < 4; ++Index)
 {
  auto* Slot = MenuCursorFinish::Slot(Tree, *FString::Printf(TEXT("Slot%d"), Index));
  MenuCursorFinish::SetRect(Slot, {216, 234. + Index * 170.}, {1487, 142});
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);

 auto* G = Events(S.Menu);
 auto* Exec = TerminalIntegration::Click(S.Menu, TEXT("SlotAuto"), UButton::StaticClass());
 auto* Manager = V(G, TEXT("ManagerReference"));
 Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("ContinueSession"), Manager);
 Compile(S.Menu);
 Save(S.Menu);

 G = Graph(S.Manager, TEXT("RefreshSlots"));
 auto* Last = [&]()
 {
  UK2Node_CallFunction* End = nullptr;
  for (auto Node : G->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == TEXT("SetIsEnabled") &&
       Pin(Call, TEXT("then"))->LinkedTo.IsEmpty()) End = Call;
  return End;
 }();
 check(Last);
 Exec = Pin(Last, TEXT("then"));
 auto* View = V(G, TEXT("View"));
 auto* Auto = Ext(G, S.Menu->GeneratedClass, TEXT("SlotAuto"), View);
 auto* Available = V(G, TEXT("AutoAvailable"));
 auto* Enabled = Flow(G, Exec, UWidget::StaticClass(), TEXT("SetIsEnabled"), Auto);
 Link(Available, Pin(Enabled, TEXT("bInIsEnabled")));
 WidgetVisibility(G, Exec, Auto, Not(G, V(G, TEXT("Saving"))));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("SlotAuto_Text"), Text(G, LabelChoice(G, Available,
  TEXT("Автосохранение"), TEXT("Автосохранение  ·  пусто"))));
 BlueprintReadability::Layout(*G, true);
}

void NightDeck(const FStoryAssets& S)
{
 constexpr auto Function = TEXT("LoadQueuedNightTape");
 if (Graph(S.Deck, Function)) return;
 constexpr auto SavedDayTape = TEXT("NightDayTapeSelected");
 Variable(S.Checkpoint, SavedDayTape, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Compile(S.Checkpoint);
 Save(S.Checkpoint);
 Variable(S.Deck, TEXT("QueuedNightTape"), Type(UEdGraphSchema_K2::PC_Object, S.Cassette->GeneratedClass), TEXT("None"));
 Declare(S.Deck, {Function});

 auto* G = Graph(S.Deck, TEXT("UsePhysicalCassette"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Field = Cast<UK2Node_VariableGet>(Node); Field && Field->GetVarName() == TEXT("StoryTXActive"))
  {
   const auto Users = Pin(Field, TEXT("StoryTXActive"))->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Deck, Field, true);
   auto* Writing = V(G, TEXT("StoryTXWriting"));
   for (auto* User : Users) Link(Writing, User);
  }
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Pickup = Pin(Entry(G), TEXT("Pickup"));
 auto* DayTape = Or(G, StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("StoryOriginalTape"))),
  StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("StoryPhysicalT1"))));
 auto* TX = And(G, V(G, TEXT("HasCassette")), StoryFinale::ActorEqual(G,
  V(G, TEXT("CassetteReference")), V(G, TEXT("StoryPhysicalTX"))));
 auto* Queue = Branch(G, Exec, And(G, And(G, V(G, TEXT("ControlsEnabled")), Valid(G, Pickup)), And(G, DayTape, TX)));
 Link(Pin(Queue, TEXT("else")), Original);
 Exec = Pin(Queue, TEXT("then"));
 Assign(G, Exec, TEXT("QueuedNightTape"), Pickup);
 Assign(G, Exec, TEXT("StatusText"), Text(G, String(G, TEXT("Кассета в очереди. TX сначала закончит запись."))));
 BlueprintReadability::Layout(*G, true);

 G = Reset(S.Deck, Function, Exec);
 auto* Pending = V(G, TEXT("QueuedNightTape"));
 auto* Ready = And(G, Valid(G, Pending), And(G, V(G, TEXT("ControlsEnabled")),
  Not(G, Or(G, V(G, TEXT("StoryTXWriting")), V(G, TEXT("CassetteMoving"))))));
 Exec = Pin(Branch(G, Exec, Ready), TEXT("then"));
 auto* Full = Branch(G, Exec, V(G, TEXT("HasCassette")));
 Exec = Pin(Branch(G, Pin(Full, TEXT("then")), StoryFinale::ActorEqual(G,
  V(G, TEXT("CassetteReference")), V(G, TEXT("StoryPhysicalTX")))), TEXT("then"));
 Invoke(S.Deck, G, Exec, TEXT("BeginCassetteEject"));
 Exec = Pin(Full, TEXT("else"));
 auto* Choose = CallTo(G, Exec, S.Deck, TEXT("UsePhysicalCassette"), Self(G));
 Link(Pending, Pin(Choose, TEXT("Pickup")));
 Assign(G, Exec, TEXT("QueuedNightTape"), nullptr, TEXT("None"));
 BlueprintReadability::Layout(*G, true);
 Compile(S.Deck);
 Save(S.Deck);

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto* Present = Branch(G, Exec, Valid(G, Deck));
 Exec = Pin(Present, TEXT("then"));
 CallTo(G, Exec, S.Deck, Function, Deck);
 Link(Exec, Original);
 Link(Pin(Present, TEXT("else")), Original);

 G = Graph(S.Manager, TEXT("RestoreStoryCassettes"));
 auto* Restore = LatestShiftIntegration::FindCall(G, TEXT("RestorePhysicalT1"));
 auto* T1 = Pin(Restore, TEXT("UseT1"));
 T1->BreakAllPinLinks();
 Link(V(G, TEXT("StoryT1Selected")), T1);
 G = Graph(S.Manager, TEXT("RestoreFinaleTapes"));
 auto* SelectTX = LatestShiftIntegration::FindCall(G, TEXT("SelectPhysicalTX"));
 auto* Start = Pin(SelectTX, TEXT("execute"));
 Exec = UnlinkInput(Start);
 auto* WasTX = Branch(G, Exec, Not(G, Ext(G, S.Checkpoint->GeneratedClass, SavedDayTape, V(G, TEXT("Data")))));
 Link(Pin(WasTX, TEXT("then")), Start);
 Exec = Pin(WasTX, TEXT("else"));
 CallTo(G, Exec, S.Deck, TEXT("SpawnPhysicalTX"), V(G, TEXT("DeckReference")));
 for (auto* Tail : Pin(SelectTX, TEXT("then"))->LinkedTo) Link(Exec, Tail);

 G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Write = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 Exec = UnlinkInput(Write);
 auto* DeckRef = V(G, TEXT("DeckReference"));
 auto* HasDeck = Branch(G, Exec, Valid(G, DeckRef));
 Exec = Pin(HasDeck, TEXT("then"));
 auto* Key = Ext(G, S.Deck->GeneratedClass, TEXT("TapeID"), DeckRef);
 auto* DaySelected = And(G, V(G, TEXT("StoryTXActive")),
  Or(G, StoryFinale::TapeIDIs(G, Key, TEXT("TEST_LINK")), StoryFinale::TapeIDIs(G, Key, TEXT("StoryT1"))));
 Put(G, Exec, S.Checkpoint->GeneratedClass, SavedDayTape, V(G, TEXT("Data")), DaySelected);
 Link(Exec, Write);
 Link(Pin(HasDeck, TEXT("else")), Write);

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 for (auto Node : G->Nodes)
  if (auto* Choice = Cast<UK2Node_CallFunction>(Node); Choice && Choice->GetFunctionName() == TEXT("SelectString") &&
      Pin(Choice, TEXT("A"))->DefaultValue == TEXT("StoryTX"))
  {
   auto* In = Pin(Choice, TEXT("bPickA"));
   auto* Previously = UnlinkInput(In);
   Link(And(G, Previously, Not(G, Ext(G, S.Checkpoint->GeneratedClass, SavedDayTape, V(G, TEXT("Data"))))), In);
   break;
  }
}

void TapeLine(const FString& Source)
{
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Source / TEXT("SW_TapeT2.wav");
 Task->DestinationPath = TEXT("/Game/Story/Audio");
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 auto* T2 = Sound(TEXT("TapeT2"));
 checkf(FMath::IsNearlyEqual(T2->Duration, 63.05f, .05f), TEXT("The T2 duration must match existing save data"));
 T2->bLooping = false;
 T2->PostEditChange();
 Save(T2);
 auto* Captions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Story/DT_SpokenCaptions"));
 check(Captions);
 for (auto& Row : Captions->GetRowMap())
 {
  const FString Key = Row.Key.ToString();
  if (!Key.StartsWith(TEXT("TapeT2_"))) continue;
  const int32 Sample = FCString::Atoi(*Key.RightChop(7));
  if (Sample < 1520 || Sample > 1565) continue;
  for (TFieldIterator<FProperty> Field(Captions->GetRowStruct()); Field; ++Field)
   if (auto* Caption = CastField<FTextProperty>(*Field))
   {
    auto* Value = Caption->ContainerPtrToValuePtr<FText>(Row.Value);
    *Value = FText::FromString(Sample < 1529 ? TEXT("[Предшественник] Это") :
     Sample < 1537 ? TEXT("[Предшественник] Это не") : TEXT("[Предшественник] Это не я…"));
   }
 }
 Save(Captions);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationFinalAudio="), Source));
 const FStoryAssets S;
 AutoSlot(S);
 NightDeck(S);
 GameplayMusic(S, Source);
 TapeLine(Source);
 Compile(S.Manager);
 check(S.Manager->Status != BS_Error);
 Save(S.Manager);
 UE_LOG(LogTemp, Display, TEXT("STATION FINAL PASS COMPLETE"));
}

void Polish()
{
 const FStoryAssets S;
 auto* G = Graph(S.Manager, TEXT("ShowDeparture"));
 const auto Nodes = G->Nodes;
 for (auto N : Nodes)
  if (auto* Call = Cast<UK2Node_CallFunction>(N); Call && Call->GetFunctionName() == TEXT("SetVisibility") &&
      Pin(Call, TEXT("bNewVisibility"))->DefaultValue == TEXT("false"))
   StationManual::RemoveCall(S.Manager, Call);
 Compile(S.Manager);
 Save(S.Manager);

 auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
 Registry.SearchAllAssets(true);
 FARFilter Filter;
 Filter.PackagePaths.Add(TEXT("/Game"));
 Filter.bRecursivePaths = true;
 Filter.ClassNames.Add(UBlueprint::StaticClass()->GetFName());
 Filter.bRecursiveClasses = true;
 TArray<FAssetData> Assets;
 Registry.GetAssets(Filter, Assets);
 int32 Count = 0, Removed = 0;
 for (const auto& Asset : Assets)
 {
  auto* BP = Cast<UBlueprint>(Asset.GetAsset());
  if (!BP) continue;
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  bool Changed = false;
  for (auto* Graph : Graphs)
  {
   const auto BeforeNodes = Graph->Nodes;
   for (auto N : BeforeNodes)
   {
    const bool Pure = N->IsA<UK2Node_VariableGet>() || (N->IsA<UK2Node_CallFunction>() && CastChecked<UK2Node_CallFunction>(N)->IsNodePure());
    if (!Pure || N->Pins.ContainsByPredicate([](const UEdGraphPin* P) { return !P->LinkedTo.IsEmpty(); })) continue;
    FBlueprintEditorUtils::RemoveNode(BP, N, true);
    ++Removed;
    Changed = true;
   }
   if (Graph->Nodes.IsEmpty()) continue;
   const auto Logic = StoryBlueprintLayout::Logic(*Graph);
   const auto Coordinates = StoryBlueprintLayout::Presentation(*Graph);
   BlueprintReadability::Layout(*Graph, true);
   check(StoryBlueprintLayout::Logic(*Graph) == Logic);
   Changed |= StoryBlueprintLayout::Presentation(*Graph) != Coordinates;
  }
  if (!Changed) continue;
  Compile(BP);
  Save(BP);
  ++Count;
 }
 UE_LOG(LogTemp, Display, TEXT("STATION POLISH COMPLETE assets=%d removed=%d"), Count, Removed);
}

}
