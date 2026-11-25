namespace StoryFinale {

void MenuLayers(const FStoryAssets& S)
{
 using namespace TerminalIntegration;
 auto* Root = CastChecked<UCanvasPanel>(S.Menu->WidgetTree->RootWidget);
 auto Layer = [&](const TCHAR* Name, int32 Z)
 {
  auto* Panel = Widget<UCanvasPanel>(S.Menu, Name);
  auto* Slot = Root->AddChildToCanvas(Panel);
  Slot->SetAnchors(FAnchors(0, 0, 1, 1));
  Slot->SetOffsets(FMargin(0));
  Slot->SetZOrder(Z);
  Panel->SetVisibility(ESlateVisibility::Collapsed);
  return Panel;
 };
 auto* BoxLayer = Layer(TEXT("FinaleBoxLayer"), 68);
 auto* Box = InstrumentPresentation::MenuFrame(S.Menu->WidgetTree, BoxLayer, TEXT("FinaleBoxFrame"), EStretch::ScaleToFit, 1);
 auto* Back = Fill(S.Menu, Box, TEXT("FinaleBoxCard"), FLinearColor(.024,.037,.043,.95), 505, 785, 885, 207);
 Back->SetVisibility(ESlateVisibility::HitTestInvisible);
 Label(S.Menu, Box, TEXT("FinaleBoxTitle"), TEXT("БОКС 07"), 30, 531, 803, 765, 42, true);
 Label(S.Menu, Box, TEXT("FinaleBoxNote"), TEXT("Бирка на коробке совпадает с номером в инвентарном листе."), 20, 533, 855, 800, 43);
 Button(S.Menu, Box, TEXT("FinaleBoxAction"), TEXT("Открыть крышку"), 532, 918, 382, 51, 21);
 Button(S.Menu, Box, TEXT("FinaleBoxBack"), TEXT("Вернуться к столу"), 930, 918, 420, 51, 21);

 auto* EndLayer = Layer(TEXT("FinaleEndLayer"), 90);
 auto* Black = Widget<UBorder>(S.Menu, TEXT("FinaleBlack"));
 Black->SetBrush(FSlateColorBrush(FLinearColor::Black));
 auto* Shade = EndLayer->AddChildToCanvas(Black);
 Shade->SetAnchors(FAnchors(0,0,1,1));
 Shade->SetOffsets(FMargin(0));
 Black->SetVisibility(ESlateVisibility::HitTestInvisible);
 auto* End = InstrumentPresentation::MenuFrame(S.Menu->WidgetTree, EndLayer, TEXT("FinaleEndFrame"), EStretch::ScaleToFit, 1);
 Label(S.Menu, End, TEXT("FinaleTitle"), TEXT("Вас услышали"), 47, 505, 310, 880, 76, true);
 auto* Copy = Label(S.Menu, End, TEXT("FinaleExplanation"), TEXT(""), 24, 505, 417, 867, 365);
 Copy->SetAutoWrapText(true);
 Button(S.Menu, End, TEXT("FinaleToMenu"), TEXT("В главное меню"), 505, 824, 420, 62, 23);
 for (const auto* Name : {TEXT("FinaleBoxTitle"), TEXT("FinaleBoxNote"), TEXT("FinaleTitle"), TEXT("FinaleExplanation")})
 {
  auto* Text = CastChecked<UTextBlock>(S.Menu->WidgetTree->FindWidget(Name));
  Text->SetColorAndOpacity(FSlateColor(FLinearColor(.88, .89, .86)));
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);
}

void TerminalPages(const FStoryAssets& S)
{
 using namespace TerminalIntegration;
 auto* App = S.Screen;
 auto* Journal = CastChecked<UWidgetSwitcher>(App->WidgetTree->FindWidget(TEXT("JournalManager")));
 check(Journal->GetChildrenCount() == 2);
 auto* Final = Widget<UCanvasPanel>(App, TEXT("FinaleJournal"));
 Journal->AddChild(Final);
 auto* FillColor = Fill(App, Final, TEXT("FinaleJournalPaper"), FLinearColor(.039,.070,.089,1), 0, 0, 960, 640);
 FillColor->SetVisibility(ESlateVisibility::HitTestInvisible);
 Label(App, Final, TEXT("FinaleJournalHeading"), TEXT("ИТОГОВЫЙ ОТЧЁТ"), 32, 39, 106, 855, 53, true);
 Label(App, Final, TEXT("FinaleReportTime"), TEXT("01:00"), 25, 42, 170, 800, 45);
 auto* Status = Label(App, Final, TEXT("FinaleReportStatus"), TEXT(""), 25, 42, 241, 840, 215);
 Status->SetAutoWrapText(true);
 for (const auto* Name : {TEXT("FinaleJournalHeading"), TEXT("FinaleReportTime"), TEXT("FinaleReportStatus")})
  CastChecked<UTextBlock>(App->WidgetTree->FindWidget(Name))->SetColorAndOpacity(FSlateColor(FLinearColor(.81,.90,.89,1)));
 Button(App, Final, TEXT("FinaleRequestHelp"), TEXT("Настоять на выезде"), 42, 477, 407, 64, 24);
 Button(App, Final, TEXT("FinaleCloseReport"), TEXT("Закрыть отчёт"), 477, 477, 404, 64, 24);
 Button(App, Final, TEXT("FinaleReportBack"), TEXT("К журналу"), 42, 558, 407, 61, 22);

 auto* Records = CastChecked<UCanvasPanel>(App->WidgetTree->FindWidget(TEXT("RecordsPage")));
 auto* Hint = Button(App, Records, TEXT("FinaleFindHint"), TEXT("Подсказка поиска"), 38, 260, 262, 53, 20);
 auto* Tape = Button(App, Records, TEXT("FinaleSelectTape"), TEXT("T2 в лоток"), 326, 260, 262, 53, 20);
 for (auto* Button : {Hint, Tape}) Button->SetVisibility(ESlateVisibility::Collapsed);
 for (const auto* Name : {TEXT("FinaleRequestHelp"), TEXT("FinaleCloseReport"), TEXT("FinaleReportBack"), TEXT("FinaleFindHint"), TEXT("FinaleSelectTape")})
 {
  auto* B = CastChecked<UButton>(App->WidgetTree->FindWidget(Name));
  B->IsFocusable = false;
  const auto* Reference = CastChecked<UButton>(App->WidgetTree->FindWidget(TEXT("StoryRecord")));
  B->SetStyle(Reference->WidgetStyle);
  TerminalLook::Typography(CastChecked<UTextBlock>(B->GetContent()), CastChecked<UTextBlock>(B->GetContent())->Font.Size, FLinearColor(.81,.90,.89,1));
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(App);
 Compile(App);
}

void ConnectWidgets(const FStoryAssets& S)
{
 auto* G = Events(S.Menu);
 for (const auto& Pair : {TPair<const TCHAR*, const TCHAR*>(TEXT("FinaleBoxAction"), TEXT("InspectBox07")), {TEXT("FinaleToMenu"), TEXT("ReturnMainMenu")}})
 {
  auto* Exec = TerminalIntegration::Click(S.Menu, Pair.Key, UButton::StaticClass());
  CallTo(G, Exec, S.Manager, Pair.Value, V(G, TEXT("ManagerReference")));
 }
 auto* Exec = TerminalIntegration::Click(S.Menu, TEXT("FinaleBoxBack"), UButton::StaticClass());
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 CallTo(G, Exec, S.Controller, TEXT("ReturnToDesk"), Controller);

 G = Events(S.Screen);
 for (const auto& Pair : {TPair<const TCHAR*, const TCHAR*>(TEXT("FinaleFindHint"), TEXT("CycleFinaleHint")),
   {TEXT("FinaleSelectTape"), TEXT("SelectT2")}, {TEXT("FinaleRequestHelp"), TEXT("RequestFinalHelp")},
   {TEXT("FinaleCloseReport"), TEXT("CloseFinalReport")}})
 {
  Exec = TerminalIntegration::Click(S.Screen, Pair.Key, UButton::StaticClass());
  auto* Manager = Actor(G, Exec, S.Manager);
  Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
  CallTo(G, Exec, S.Manager, Pair.Value, Manager);
 }
 Exec = TerminalIntegration::Click(S.Screen, TEXT("FinaleReportBack"), UButton::StaticClass());
 CallTo(G, Exec, S.Monitor, TEXT("CloseReport"), V(G, TEXT("MonitorReference")));

 G = Graph(S.Manager, TEXT("RefreshStoryArchive"));
 auto* Update = LatestShiftIntegration::FindCall(G, TEXT("RequestRenderUpdate"));
 auto* Render = Pin(Update, TEXT("execute"));
 Exec = UnlinkInput(Render);
 auto* Monitor = Actor(G, Exec, S.Monitor);
 auto* UI = Ext(G, S.Monitor->GeneratedClass, TEXT("Widget_0"), Monitor);
 for (const auto& Pair : {TPair<const TCHAR*, const TCHAR*>(TEXT("FinaleFindHint"), TEXT("StoryTXReady")),
   {TEXT("FinaleSelectTape"), TEXT("FinaleTapeFound")}})
  WidgetVisibility(G, Exec, Ext(G, S.Screen->GeneratedClass, Pair.Key, UI), V(G, Pair.Value));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("FinaleSelectTape_Text"),
  Text(G, LabelChoice(G, V(G, TEXT("FinaleT2Selected")), TEXT("Убрать T2"), TEXT("T2 в лоток"))));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("FinaleFindHint_Text"),
  Text(G, LabelChoice(G, Eq(G, V(G, TEXT("FinaleHintStep")), TEXT("3")), TEXT("Осмотреть бокс 07"), TEXT("Подсказка поиска"))));
 Link(Exec, Render);
}

}
