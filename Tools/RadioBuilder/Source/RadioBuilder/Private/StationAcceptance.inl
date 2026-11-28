namespace StationAcceptance {
using namespace StoryPilot;

constexpr auto ShutdownOrder = TEXT("02:10. Приказ на отключение");
constexpr auto GoodEnding = TEXT("Вы сверили номер выезда П-0210, отключили станцию и уехали с проверяющим. Вызов у старой опоры передали спасателям.\n\nПо дороге вниз вы вспомнили голос предшественника. Сколько смен на этом посту заканчивалось так же? Вы до сих пор не уверены, чей голос услышали в последний раз.");

void GuardEntry(UEdGraph* G, UEdGraphPin* Condition)
{
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Next = Start->LinkedTo;
 Start->BreakAllPinLinks();
 auto* Allowed = Pin(Branch(G, Start, Condition), TEXT("then"));
 for (auto* Input : Next) Link(Allowed, Input);
}

void GuardStoryUpdates(const FStoryAssets& S)
{
 for (const auto& Check : {TPair<const TCHAR*, const TCHAR*>(TEXT("WatchSOSTuning"), TEXT("Radio")),
                           {TEXT("AdvanceStoryTX"), TEXT("DeckReference")},
                           {TEXT("StartT2Playback"), TEXT("DeckReference")}})
 {
  auto* G = Graph(S.Manager, Check.Key);
  GuardEntry(G, Valid(G, V(G, Check.Value)));
 }
 auto* G = Graph(S.Manager, TEXT("PlayFinalePlea"));
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 GuardEntry(G, Valid(G, Controller));
 auto* Ready = Pin(Entry(G), TEXT("then"))->LinkedTo[0]->GetOwningNode();
 auto* Next = Pin(Ready, TEXT("then"));
 const auto Tail = Next->LinkedTo;
 Next->BreakAllPinLinks();
 auto* Camera = Ext(G, S.Controller->GeneratedClass, TEXT("CameraRig"), Controller);
 auto* HasCamera = Pin(Branch(G, Next, Valid(G, Camera)), TEXT("then"));
 for (auto* Input : Tail) Link(HasCamera, Input);
}

void StabilizeNotebook(UBlueprint* Notebook)
{
 auto* Notes = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));
 check(Notes);
 CastChecked<UWidgetComponent>(StationBuild::SCS(Notebook, TEXT("PaperWidget"))->ComponentTemplate)->SetWidgetClass(Notes->GeneratedClass.Get());
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Notebook, TEXT("InitializeNotebook"), Exec);
 auto* Paper = V(G, TEXT("PaperWidget"));
 Exec = Pin(Branch(G, Exec, Valid(G, Paper)), TEXT("then"));
 auto* Read = Call(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
 Link(Paper, Pin(Read, TEXT("self")));
 auto* Widget = MenuBuild::Cast(G, Notes->GeneratedClass, Pin(Read, TEXT("ReturnValue")))->GetCastResultPin();
 auto* Existing = Branch(G, Exec, Valid(G, Widget));
 auto* Reuse = Pin(Existing, TEXT("then"));
 Assign(G, Reuse, TEXT("NotesWidget"), Widget);
 Invoke(Notebook, G, Reuse, TEXT("ApplyStoredNotes"));
 Exec = Pin(Existing, TEXT("else"));
 auto* Create = Flow(G, Exec, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"));
 Pin(Create, TEXT("WidgetType"))->DefaultObject = Notes->GeneratedClass;
 Link(PC(G), Pin(Create, TEXT("OwningPlayer")));
 auto* NewWidget = Pin(Create, TEXT("ReturnValue"));
 auto* Typed = MenuBuild::Cast(G, Notes->GeneratedClass, NewWidget)->GetCastResultPin();
 Exec = Pin(Branch(G, Exec, Valid(G, Typed)), TEXT("then"));
 auto* Set = Flow(G, Exec, UWidgetComponent::StaticClass(), TEXT("SetWidget"), Paper);
 Link(NewWidget, Pin(Set, TEXT("Widget")));
 Assign(G, Exec, TEXT("NotesWidget"), Typed);
 Invoke(Notebook, G, Exec, TEXT("ApplyStoredNotes"));

 G = Graph(Notebook, TEXT("EraseNotebook"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Next = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Exec = Pin(Branch(G, Start, V(G, TEXT("ControlsEnabled"))), TEXT("then"));
 Invoke(Notebook, G, Exec, TEXT("InitializeNotebook"));
 for (auto* Input : Next) Link(Exec, Input);
}

void FitReport(const FStoryAssets& S)
{
 auto Find = [&](const TCHAR* Name) { return S.Screen->WidgetTree->FindWidget(Name); };
 auto* Detail = CastChecked<UTextBlock>(Find(TEXT("StoryArchiveDetail")));
 Detail->SetAutoWrapText(true);
 Detail->SetClipping(EWidgetClipping::ClipToBounds);
 auto Font = Detail->Font;
 Font.Size = 18;
 Detail->SetFont(Font);
 auto* DetailSlot = CastChecked<UCanvasPanelSlot>(Detail->Slot);
 DetailSlot->SetPosition(FVector2D(43, 456));
 DetailSlot->SetSize(FVector2D(850, 143));
 for (const auto* Name : {TEXT("StorySOSHelp"), TEXT("StorySOSDelegate"), TEXT("StorySOSLocal")})
 {
  auto* Slot = CastChecked<UCanvasPanelSlot>(Find(Name)->Slot);
  Slot->SetPosition(FVector2D(Slot->GetPosition().X, 604));
  Slot->SetSize(FVector2D(Slot->GetSize().X, 51));
 }
}

void AnimateMoon()
{
 auto* Sky = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Winter/M_WinterExterior"));
 check(Sky);
 auto* Moon = CastChecked<UMaterialExpressionCustom>(Sky->EmissiveColor.Expression);
 const FString Original = TEXT("float2 moonXY = float2(atan2(sin(azimuth - 0.733), cos(azimuth - 0.733)) * 0.94, elevation - 0.37);");
 if (!Moon->Code.Contains(Original)) return;
 Moon->Code.ReplaceInline(*Original, TEXT("float progress = saturate(Clock / 1500.0);\n")
  TEXT("float moonAzimuth = 0.733 + 0.075 * progress;\n")
  TEXT("float moonElevation = 0.37 + 0.023 * progress;\n")
  TEXT("float azimuthDelta = azimuth - moonAzimuth;\n")
  TEXT("float2 moonXY = float2(atan2(sin(azimuthDelta), cos(azimuthDelta)) * 0.94, elevation - moonElevation);"));
 WinterPass::Finish(Sky);
}

void MarkMailRows(const FStoryAssets& S, UWidgetBlueprint* EntryWidget)
{
 auto* Refresh = Graph(S.Monitor, TEXT("RefreshUI"));
 auto* Caption = CastChecked<UTextBlock>(EntryWidget->WidgetTree->FindWidget(TEXT("EntryTitle")));
 auto* Set = [&]() -> UK2Node_CallFunction*
 {
  for (auto Node : Refresh->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == TEXT("SetText"))
   {
    auto* Target = Pin(Call, TEXT("self"));
    if (Target->LinkedTo.Num() != 1) continue;
    auto* Get = Cast<UK2Node_VariableGet>(Target->LinkedTo[0]->GetOwningNode());
    if (Get && Get->GetVarName() == Caption->GetFName()) return Call;
   }
  return nullptr;
 }();
 check(Set);
 auto* Row = Pin(Set, TEXT("self"))->LinkedTo[0]->GetOwningNode()->FindPin(TEXT("self"));
 check(Row && Row->LinkedTo.Num() == 1);
 auto* Index = Ext(Refresh, EntryWidget->GeneratedClass, TEXT("DocumentID"), Row->LinkedTo[0]);
 auto* StringIndex = Call(Refresh, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Index, Pin(StringIndex, TEXT("InInt")));
 auto* NameIndex = Call(Refresh, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(Pin(StringIndex, TEXT("ReturnValue")), Pin(NameIndex, TEXT("InString")));
 auto* Read = LatestShiftIntegration::ArrayOperation(Refresh, TEXT("Array_Contains"), V(Refresh, TEXT("ReadMessages")));
 Link(Pin(NameIndex, TEXT("ReturnValue")), Pin(Read, TEXT("ItemToFind")));
 auto* Input = Pin(Set, TEXT("InText"));
 auto* ToString = Call(Refresh, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
 Link(UnlinkInput(Input), Pin(ToString, TEXT("InText")));
 auto* Label = Call(Refresh, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
 Link(LabelChoice(Refresh, Pin(Read, TEXT("ReturnValue")), TEXT(""), TEXT("* ")), Pin(Label, TEXT("A")));
 Link(Pin(ToString, TEXT("ReturnValue")), Pin(Label, TEXT("B")));
 Link(Text(Refresh, Pin(Label, TEXT("ReturnValue"))), Input);
 auto* Open = Graph(S.Monitor, TEXT("OpenDocument"));
 auto* Exec = Pin(LatestShiftIntegration::FindCall(Open, TEXT("Array_AddUnique")), TEXT("then"));
 Invoke(S.Monitor, Open, Exec, TEXT("RefreshUI"));
}

void BlinkMail(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("RefreshMailBadge"));
 UK2Node_CallFunction* Visibility = nullptr;
 for (auto Node : G->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == TEXT("SetVisibility"))
    if (auto* Target = Pin(Call, TEXT("self")); Target->LinkedTo.Num() == 1)
     if (auto* Get = Cast<UK2Node_VariableGet>(Target->LinkedTo[0]->GetOwningNode()); Get && Get->GetVarName() == TEXT("StoryStartComputer"))
      Visibility = Call;
 check(Visibility);
 auto* StartHint = Pin(Visibility, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 auto* Start = Pin(StartHint, TEXT("execute"));
 auto* Exec = UnlinkInput(Start);
 if (auto* Existing = LatestShiftIntegration::FindCall(G, TEXT("SetRenderOpacity"), false))
 {
  auto* Before = Pin(Existing, TEXT("execute"));
  auto* After = Pin(Existing, TEXT("then"));
  auto* Previous = UnlinkInput(Before);
  const auto Tail = After->LinkedTo;
  After->BreakAllPinLinks();
  for (auto* Input : Tail) Link(Previous, Input);
  Link(Exec, Before);
  Link(After, Start);
  return;
 }
 auto* Alpha = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Fraction"));
 Link(WorldSeconds(G), Pin(Alpha, TEXT("A")));
 auto* Pulse = Op(G, TEXT("Less_DoubleDouble"), Pin(Alpha, TEXT("ReturnValue")), nullptr, TEXT(".5"));
 auto* Opacity = Flow(G, Exec, UWidget::StaticClass(), TEXT("SetRenderOpacity"),
  Ext(G, S.Menu->GeneratedClass, TEXT("StoryMailEnvelope"), V(G, TEXT("View"))));
 Link(Select(G, Pulse, Scalar(G, TEXT("1")), TEXT(".28")), Pin(Opacity, TEXT("InOpacity")));
 Link(Exec, Start);
}

void RestrictCassetteMotion(const FStoryAssets& S)
{
 auto* G = Graph(S.Cassette, TEXT("AnimateReels"));
 auto* FirstReel = LatestShiftIntegration::FindCall(G, TEXT("K2_AddLocalRotation"));
 auto* Input = Pin(FirstReel, TEXT("execute"));
 auto* Exec = UnlinkInput(Input);
 auto* Loaded = Ext(G, S.Deck->GeneratedClass, TEXT("CassetteReference"), V(G, TEXT("DeckReference")));
 Link(Pin(Branch(G, Exec, StoryFinale::ActorEqual(G, Self(G), Loaded)), TEXT("then")), Input);
}

bool ConnectSpawnedT1(const FStoryAssets& S)
{
 auto* G = Graph(S.Deck, TEXT("SpawnPhysicalT1"));
 auto* Spawn = LatestShiftIntegration::FindCall(G, TEXT("FinishSpawningActor"));
 auto* Spawned = Pin(Spawn, TEXT("then"))->LinkedTo[0]->GetOwningNode();
 auto* IsValid = Pin(Spawned, TEXT("Condition"))->LinkedTo[0]->GetOwningNode();
 auto* Actor = Pin(IsValid, TEXT("Object"));
 if (!Actor->LinkedTo.IsEmpty()) return false;
 Link(Pin(Spawn, TEXT("ReturnValue")), Actor);
 BlueprintReadability::Layout(*G, true);
 return true;
}

bool RestoreTapeBeforeRadio(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 auto* Sync = LatestShiftIntegration::FindCall(G, TEXT("SyncStoryProgram"));
 auto* Input = Pin(Sync, TEXT("execute"));
 if (Cast<UK2Node_ExecutionSequence>(Input->LinkedTo[0]->GetOwningNode())) return false;
 auto* Before = UnlinkInput(Input);
 auto* Output = Pin(Sync, TEXT("then"));
 const auto Transport = Output->LinkedTo;
 Output->BreakAllPinLinks();
 auto* Sequence = Node<UK2Node_ExecutionSequence>(G);
 Sequence->AllocateDefaultPins();
 Link(Before, Pin(Sequence, TEXT("execute")));
 for (auto* Next : Transport) Link(Pin(Sequence, TEXT("then_0")), Next);
 // The restored stopped transport must be in place before a pending TX starts recording again.
 Link(Pin(Sequence, TEXT("then_1")), Input);
 BlueprintReadability::Layout(*G, true);
 return true;
}

bool RepairTimerMinutes(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("StoryArchiveAction"));
 auto* Store = LatestShiftIntegration::FindStore(G, TEXT("StoryTimerMinute"));
 auto* Remainder = Pin(Store, TEXT("StoryTimerMinute"))->LinkedTo[0]->GetOwningNode();
 auto* Increment = Pin(Remainder, TEXT("A"))->LinkedTo[0]->GetOwningNode();
 auto* Minute = Pin(Increment, TEXT("A"));
 auto* Previous = Cast<UK2Node_CallFunction>(Minute->LinkedTo[0]->GetOwningNode());
 if (Previous && Previous->GetFunctionName() == TEXT("Multiply_IntInt")) return false;
 UnlinkInput(Minute);
 // Old saves can contain 12 from the broken wiring. Return them to the ten-minute cycle.
 auto* Slot = Op(G, TEXT("Divide_IntInt"), V(G, TEXT("StoryTimerMinute")), nullptr, TEXT("10"));
 Link(Op(G, TEXT("Multiply_IntInt"), Slot, nullptr, TEXT("10")), Minute);
 BlueprintReadability::Layout(*G, true);
 return true;
}

void FitEraser(UBlueprint* Notebook)
{
 auto* Eraser = CastChecked<UStaticMeshComponent>(StationBuild::SCS(Notebook, TEXT("Eraser"))->ComponentTemplate);
 UStaticMesh* Mesh = Eraser->GetStaticMesh();
 auto* Body = Mesh->GetBodySetup();
 check(Body);
 // The imported rubber is 3.8 x 1.7 x .75 cm with its origin at the bottom of the rubber.
 FKBoxElem Box;
 Box.Center = FVector(0, 0, .375);
 Box.X = 3.8;
 Box.Y = 1.7;
 Box.Z = .75;
 Body->Modify();
 Body->AggGeom = FKAggregateGeom();
 Body->AggGeom.BoxElems.Add(Box);
 Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
 Body->InvalidatePhysicsData();
 Body->CreatePhysicsMeshes();
 Mesh->MarkPackageDirty();
 Save(Mesh);
}

void LabelMonitor(const FStoryAssets& S)
{
 using namespace TerminalIntegration;
 auto* Root = S.Monitor->SimpleConstructionScript->GetRootNodes()[0];
 auto* Surface = CastChecked<USceneComponent>(StationBuild::SCS(S.Monitor, TEXT("Actor_widget"))->ComponentTemplate);
 auto* Toggle = CastChecked<USceneComponent>(StationBuild::SCS(S.Monitor, TEXT("Toggle"))->ComponentTemplate);
 auto* Label = CastChecked<UTextRenderComponent>(Part(S.Monitor, Root, TEXT("MonitorPowerLabel"), UTextRenderComponent::StaticClass())->ComponentTemplate);
 const FRotator Facing = Surface->GetRelativeRotation();
 const FRotationMatrix Axes(Facing);
 Label->SetRelativeLocation(Toggle->GetRelativeLocation() + Axes.GetUnitAxis(EAxis::X) * 1.6 + Axes.GetUnitAxis(EAxis::Z) * 1.45);
 Label->SetRelativeRotation(Facing);
 Label->SetHorizontalAlignment(EHTA_Center);
 Label->SetVerticalAlignment(EVRTA_TextCenter);
 Label->SetWorldSize(.8f);
 Label->SetTextRenderColor(FColor(224, 214, 194));
 Label->SetText(FText::FromString(TEXT("ON / OFF")));
}

void Briefing(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("InitializeReport"));
 for (auto Node : G->Nodes)
  if (auto* Check = Cast<UK2Node_CallFunction>(Node); Check && Check->GetFunctionName() == TEXT("BooleanAND"))
  {
   auto* First = Pin(Check, TEXT("A"));
   auto* Second = Pin(Check, TEXT("B"));
   if (Second->LinkedTo.Num() != 1) continue;
   auto* Capture = Cast<UK2Node_VariableGet>(Second->LinkedTo[0]->GetOwningNode());
   if (!Capture || Capture->GetVarName() != TEXT("StoryBriefCaptured")) continue;
   const auto Consumers = Pin(Check, TEXT("ReturnValue"))->LinkedTo;
   auto* Code = UnlinkInput(First);
   FBlueprintEditorUtils::RemoveNode(S.Monitor, Check, true);
   for (auto* Target : Consumers) Link(Code, Target);
   break;
  }

 G = Graph(S.Manager, TEXT("WakeStory"));
 auto* Captured = Pin(LatestShiftIntegration::FindStore(G, TEXT("StoryBriefCaptured")), TEXT("StoryBriefCaptured"));
 Link(And(G, UnlinkInput(Captured), V(G, TEXT("StoryTimerArmed"))), Captured);
 StationLiveRevision::EditText(G, TEXT("запросите повтор в «Записях» и запишите её с компьютера."),
  TEXT("запросите повтор в «Записях». Он автоматически появится в архиве."));
 G = Graph(S.Manager, TEXT("StoryArchiveAction"));
 auto* Repeat = LatestShiftIntegration::FindStore(G, TEXT("StoryRepeat"));
 auto* Exec = Pin(Repeat, TEXT("then"));
 const auto Next = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Assign(G, Exec, TEXT("StoryBriefOffset"), nullptr, TEXT("0"));
 Assign(G, Exec, TEXT("StoryBriefCaptured"), nullptr, TEXT("true"));
 for (auto* Input : Next) Link(Exec, Input);
 StationLiveRevision::EditText(G, TEXT("Компьютер воспроизводит повтор сводки. Выберите «Радио» и включите запись, пока она звучит."),
  TEXT("Повтор сводки звучит с компьютера. Сводка сохранена в архиве."));

 G = Graph(S.Manager, TEXT("RefreshStoryArchive"));
 auto* Set = LatestShiftIntegration::FindCall(G, TEXT("SetText"));
 Exec = Pin(Set, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Detail = Pin(Set, TEXT("self"))->LinkedTo[0]->GetOwningNode();
 auto* Screen = Pin(Detail, TEXT("self"))->LinkedTo[0];
 auto* BriefPhase = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")),
  Not(G, Or(G, V(G, TEXT("StorySOS")), Eq(G, V(G, TEXT("StorySource")), TEXT("0")))));
 WidgetVisibility(G, Exec, Ext(G, S.Screen->GeneratedClass, TEXT("StoryRecord"), Screen), Not(G, BriefPhase));
 for (auto* Input : Tail) Link(Exec, Input);
}

void RestFlow(const FStoryAssets& S)
{
 auto* G = Events(S.Bed);
 auto* Lock = LatestShiftIntegration::FindStore(G, TEXT("StoryResting"));
 auto* RestBranch = Pin(Lock, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 auto* Condition = Pin(RestBranch, TEXT("Condition"));
 auto* Manager = V(G, TEXT("ManagerRef"));
 auto* Shift = Ext(G, S.Manager->GeneratedClass, TEXT("CurrentShift"), Manager);
 auto* Radio = Ext(G, S.Manager->GeneratedClass, TEXT("Radio"), Manager);
 auto* Powered = Ext(G, S.Radio->GeneratedClass, TEXT("Powered"), Radio);
 auto* BlockSecondRest = And(G, Eq(G, Shift, TEXT("1")), Powered);
 Link(And(G, UnlinkInput(Condition), Not(G, BlockSecondRest)), Condition);
 auto* Hint = Pin(LatestShiftIntegration::FindStore(G, TEXT("InstrumentHint")), TEXT("InstrumentHint"));
 auto* Existing = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
 Link(UnlinkInput(Hint), Pin(Existing, TEXT("InText")));
 auto* Prompt = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(And(G, BlockSecondRest, Ext(G, S.Manager->GeneratedClass, TEXT("StoryReservePassed"), Manager)), Pin(Prompt, TEXT("bPickA")));
 Def(Prompt, TEXT("A"), TEXT("Перед отдыхом выключите радио."));
 Link(Pin(Existing, TEXT("ReturnValue")), Pin(Prompt, TEXT("B")));
 Link(Text(G, Pin(Prompt, TEXT("ReturnValue"))), Hint);

 auto* Save = LatestShiftIntegration::FindCall(G, TEXT("SaveAuto"));
 auto* SaveIn = Pin(Save, TEXT("execute"));
 auto* SaveOut = Pin(Save, TEXT("then"));
 const auto Wake = SaveIn->LinkedTo;
 const auto Fade = SaveOut->LinkedTo;
 SaveIn->BreakAllPinLinks();
 SaveOut->BreakAllPinLinks();
 for (auto* Source : Wake)
  for (auto* Target : Fade) Link(Source, Target);
 UK2Node_VariableSet* Unlock = nullptr;
 for (auto Node : G->Nodes)
  if (auto* Store = Cast<UK2Node_VariableSet>(Node); Store && Store->GetVarName() == TEXT("StoryResting") && Store != Lock)
   Unlock = Store;
 check(Unlock);
 auto* Rested = Pin(Unlock, TEXT("then"));
 const auto Tail = Rested->LinkedTo;
 Rested->BreakAllPinLinks();
 Link(Rested, SaveIn);
 for (auto* Input : Tail) Link(SaveOut, Input);
 G = Graph(S.Manager, TEXT("ShowNightShiftT1"));
 // WakeStory runs 1.56 seconds before the player regains control.
 Def(LatestShiftIntegration::FindCall(G, TEXT("K2_SetTimer")), TEXT("Time"), TEXT("3.56"));
}

void ReadShutdownOrder(const FStoryAssets& S)
{
 constexpr auto Function = TEXT("HasReadShutdownOrder");
 Declare(S.Monitor, {Function});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Monitor, Function, Exec);
 auto* Inbox = V(G, TEXT("ST_term_ref"));
 auto* Loop = InteractionRefactor::Each(G, Exec, Inbox);
 auto* Break = Node<UK2Node_BreakStruct>(G);
 Break->StructType = CastChecked<UScriptStruct>(Inbox->PinType.PinSubCategoryObject.Get());
 Break->AllocateDefaultPins();
 auto* Message = Break->Pins.FindByPredicate([](const UEdGraphPin* P) { return P->Direction == EGPD_Input; });
 Link(Pin(Loop, TEXT("Array Element")), *Message);
 auto* Title = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
 Link(TerminalIntegration::RecordField(Break, TEXT("Title")), Pin(Title, TEXT("InText")));
 auto* Match = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
 Link(Pin(Title, TEXT("ReturnValue")), Pin(Match, TEXT("A")));
 Def(Match, TEXT("B"), ShutdownOrder);
 auto* Found = Branch(G, Pin(Loop, TEXT("LoopBody")), Pin(Match, TEXT("ReturnValue")));
 auto* Index = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Pin(Loop, TEXT("Array Index")), Pin(Index, TEXT("InInt")));
 auto* Key = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(Pin(Index, TEXT("ReturnValue")), Pin(Key, TEXT("InString")));
 auto* Read = LatestShiftIntegration::ArrayOperation(G, TEXT("Array_Contains"), V(G, TEXT("ReadMessages")));
 Link(Pin(Key, TEXT("ReturnValue")), Pin(Read, TEXT("ItemToFind")));
 auto Bool = Type(UEdGraphSchema_K2::PC_Boolean);
 InteractionRefactor::Return(G, Pin(Found, TEXT("then")), Function, Bool, Pin(Read, TEXT("ReturnValue")));
 InteractionRefactor::Return(G, Pin(Loop, TEXT("Completed")), Function, Bool, nullptr, TEXT("false"));
 Compile(S.Monitor);

 G = Graph(S.Manager, TEXT("PlayFinalePlea"));
 auto* Start = Pin(LatestShiftIntegration::FindStore(G, TEXT("FinalePleaPlayed")), TEXT("execute"));
 Exec = UnlinkInput(Start);
 auto* ReadOrder = CallTo(G, Exec, S.Monitor, Function, V(G, TEXT("UnreadMailMonitor")));
 Link(Pin(Branch(G, Exec, Pin(ReadOrder, TEXT("ReturnValue"))), TEXT("then")), Start);
}

void Finale(const FStoryAssets& S)
{
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("AnnounceFinalReport")),
  TEXT("В «Журнале» откройте итог смены. Если помощь ещё не направили, можно попросить спасателей для группы «Кедр-четыре» у старой опоры и проверяющего на станцию. Отправьте итог, чтобы получить приказ об отключении."),
  TEXT("Заполните итог смены в «Журнале» и передайте его базе. После отправки дождитесь приказа об отключении."));
 auto* Ending = Graph(S.Manager, TEXT("PresentFinale"));
 for (auto Node : Ending->Nodes)
  for (auto* Port : Node->Pins)
   if (Port->DefaultValue.StartsWith(TEXT("Проверяющий приехал на пост."))) Port->DefaultValue = GoodEnding;
 auto* G = Graph(S.Manager, TEXT("CloseFinalReport"));
 auto* Reception = LatestShiftIntegration::FindCall(G, TEXT("RefreshReception"));
 auto* Before = Pin(Reception, TEXT("execute"));
 auto* Exec = UnlinkInput(Before);
 StoryFinale::PlayOff(S, G, Exec, nullptr);
 Link(Exec, Before);
 ReadShutdownOrder(S);
}

void RestoreInteraction(const FStoryAssets& S, UBlueprint* Notebook)
{
 auto* G = Graph(S.Manager, TEXT("ResumeGame"));
 if (LatestShiftIntegration::FindCall(G, TEXT("ApplyInstrumentStates"), false)) return;
 auto* Enable = LatestShiftIntegration::FindStore(G, TEXT("bEnableClickEvents"));
 auto* Exec = Pin(Enable, TEXT("then"));
 const auto Next = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 auto* HasController = Branch(G, Exec, Valid(G, Controller));
 auto* Camera = Ext(G, S.Controller->GeneratedClass, TEXT("CameraRig"), Controller);
 auto* HasCamera = Branch(G, Pin(HasController, TEXT("then")), Valid(G, Camera));
 Exec = Pin(HasCamera, TEXT("then"));
 CallTo(G, Exec, S.Controller, TEXT("ApplyInstrumentStates"), Controller);
 CallTo(G, Exec, S.Controller, TEXT("UpdateCursor"), Controller);
 for (auto* Input : Next)
 {
  Link(Exec, Input);
  Link(Pin(HasController, TEXT("else")), Input);
  Link(Pin(HasCamera, TEXT("else")), Input);
 }
 BlueprintReadability::Layout(*G, true);

 G = InteractionRefactor::AnyGraph(Notebook, TEXT("SetInstrumentState"));
 auto* EnablePaper = [&]() -> UK2Node_CallFunction*
 {
  for (auto Node : G->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == TEXT("SetCollisionEnabled") &&
       Pin(Call, TEXT("NewType"))->DefaultValue == TEXT("QueryOnly")) return Call;
  return nullptr;
 }();
 check(EnablePaper);
 Exec = Pin(EnablePaper, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Invoke(Notebook, G, Exec, TEXT("InitializeNotebook"));
 for (auto* Input : Tail) Link(Exec, Input);
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 const FStoryAssets S;
 auto* Notebook = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Computer/BP_NotebookInstrument"));
 auto* EntryWidget = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 const TArray<UBlueprint*> Assets{S.Manager, S.Bed, S.Cassette, S.Deck, S.Monitor, S.Screen, Notebook};
 if (Graph(S.Monitor, TEXT("HasReadShutdownOrder")))
 {
  bool ChangedMonitor = false;
  auto* Inbox = Graph(S.Monitor, TEXT("RefreshUI"));
  for (auto Node : Inbox->Nodes)
   for (auto* Input : Node->Pins)
    if (Input->DefaultValue == TEXT("● "))
    {
     Input->DefaultValue = TEXT("* ");
     ChangedMonitor = true;
    }
  const bool ChangedTape = ConnectSpawnedT1(S);
  bool ChangedManager = RestoreTapeBeforeRadio(S);
  ChangedManager |= RepairTimerMinutes(S);
  if (!LatestShiftIntegration::FindCall(Graph(S.Manager, TEXT("ResumeGame")), TEXT("ApplyInstrumentStates"), false))
  {
   LabelMonitor(S);
   BlinkMail(S);
   BlueprintReadability::Layout(*Graph(S.Manager, TEXT("RefreshMailBadge")), true);
   RestoreInteraction(S, Notebook);
   Compile(Notebook);
   Save(Notebook);
   ChangedMonitor = true;
   ChangedManager = true;
  }
  if (ChangedMonitor) { Compile(S.Monitor); Save(S.Monitor); }
  if (ChangedTape) { Compile(S.Deck); Save(S.Deck); }
  if (ChangedManager) { Compile(S.Manager); Save(S.Manager); }
  UE_LOG(LogTemp, Display, TEXT("STATION ACCEPTANCE PATCH COMPLETE"));
  return;
 }
 TMap<FString, FString> Original;
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs) Original.Add(G->GetPathName(), StoryBlueprintLayout::Logic(*G));
 }
 MarkMailRows(S, EntryWidget);
 BlinkMail(S);
 LabelMonitor(S);
 GuardStoryUpdates(S);
 StabilizeNotebook(Notebook);
 RestrictCassetteMotion(S);
 ConnectSpawnedT1(S);
 RestoreTapeBeforeRadio(S);
 RepairTimerMinutes(S);
 Briefing(S);
 RestFlow(S);
 FitReport(S);
 Finale(S);
 StationSpokenCaptions::ReadCurrentSpeech(S);
 RestoreInteraction(S, Notebook);
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   if (Original.FindRef(G->GetPathName()) != StoryBlueprintLayout::Logic(*G))
    BlueprintReadability::Layout(*G, true);
  Compile(BP);
  checkf(BP->Status != BS_Error, TEXT("Compilation failed: %s"), *BP->GetPathName());
 }
 for (auto* BP : Assets) Save(BP);
 FitEraser(Notebook);
 AnimateMoon();
 UE_LOG(LogTemp, Display, TEXT("STATION ACCEPTANCE PATCH COMPLETE"));
}

}
