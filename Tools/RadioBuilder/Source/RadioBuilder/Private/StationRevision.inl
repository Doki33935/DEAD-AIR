namespace StationRevision {
using namespace StoryPilot;

void MenuPlayback(UBlueprint* Manager)
{
 auto* Movie = LoadObject<UMediaPlayer>(nullptr, TEXT("/Game/UI/Media/MP_MenuBackground"));
 check(Movie);
 auto* G = Graph(Manager, TEXT("StartMenuVideo"));
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto State = [&](const TCHAR* Method)
 {
  auto* Read = Call(G, UMediaPlayer::StaticClass(), Method);
  Pin(Read, TEXT("self"))->DefaultObject = Movie;
  return Pin(Read, TEXT("ReturnValue"));
 };
 auto* Loaded = Or(G, State(TEXT("IsReady")), State(TEXT("IsPreparing")));
 Link(Pin(Branch(G, Exec, Not(G, Or(G, V(G, TEXT("InGame")), Loaded))), TEXT("then")), Original);

 G = Graph(Manager, TEXT("ShowMain"));
 auto* Play = LatestShiftIntegration::FindCall(G, TEXT("Play"));
 const auto Tail = Pin(Play, TEXT("then"))->LinkedTo;
 Exec = UnlinkInput(Pin(Play, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(Manager, Play, true);
 for (auto* Next : Tail) Link(Exec, Next);
}

void OverviewCapture(UBlueprint* Controller)
{
 auto* G = Graph(Controller, TEXT("UpdateCursor"));
 auto* Captured = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameOnly"));
 auto* Exec = Pin(Captured, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Flow(G, Exec, APlayerController::StaticClass(), TEXT("ResetIgnoreLookInput"), Self(G));
 auto* Capture = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("SetViewportMouseCaptureMode"));
 Def(Capture, TEXT("MouseCaptureMode"), TEXT("CapturePermanently_IncludingInitialMouseDown"));
 Flow(G, Exec, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetFocusToGameViewport"));
 for (auto* Next : Tail) Link(Exec, Next);
}

void FrostAndSnow()
{
 using namespace WinterPass;
 auto* Glass = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Materials/M_RoomClearGlass"));
 check(Glass);
 auto* Frost = Cast<UMaterialExpressionCustom>(Glass->Opacity.Expression);
 if (!Frost || Frost->Description != TEXT("Window-edge frost"))
 {
  Frost = Expression<UMaterialExpressionCustom>(Glass);
  Frost->Description = TEXT("Window-edge frost");
  Frost->OutputType = CMOT_Float1;
  auto* CenterClass = LoadClass<UMaterialExpression>(nullptr, TEXT("/Script/Engine.MaterialExpressionObjectPositionWS"));
  auto* Center = NewObject<UMaterialExpression>(Glass, CenterClass);
  Glass->Expressions.Add(Center);
  Input(Frost, TEXT("Center"), Center);
  Input(Frost, TEXT("P"), Expression<UMaterialExpressionWorldPosition>(Glass));
 }
 Frost->Code = TEXT(R"shader(
struct WindowFrost {
 float ValueNoise(float2 p) {
  float2 cell = floor(p);
  float2 f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  float base = dot(cell, float2(127.1, 311.7));
  float4 corner = frac(sin(base + float4(0.0, 127.1, 311.7, 438.8)) * 43758.545);
  return lerp(lerp(corner.x, corner.y, f.x), lerp(corner.z, corner.w, f.x), f.y);
 }
};
WindowFrost pattern;
float u = Center.x > 520.0 ? P.y - Center.y : P.x - Center.x;
float v = P.z - Center.z;
float side = 95.0 - abs(u);
float top = 85.0 - v;
float bottom = v + 85.0;
float rise = min(side, min(top, bottom * .75));
float along = side <= min(top, bottom * .75) ? v : u;
float2 coords = float2(u, v);
float clusters = pattern.ValueNoise(coords * .14);
float warp = pattern.ValueNoise(coords * .23 + 17.0);
float grain = pattern.ValueNoise(coords * 1.65 + 7.0);
float plume = pattern.ValueNoise(float2((along + 2.1 * warp + rise * .31) * .46, rise * .17));
float needles = pattern.ValueNoise(float2((along + 2.8 * warp - rise * .48) * 1.06, rise * .30));
float crust = (1.0 - smoothstep(0.0, 4.0 + 5.0 * clusters, rise)) * (.22 + grain * .35);
float growth = 1.0 - smoothstep(1.0, 7.0 + 15.0 * clusters, rise);
float crystals = growth * smoothstep(.44, .87, plume * .63 + needles * .25 + grain * .12);
return .018 + .87 * saturate(crust + crystals * .75);
)shader");
 Glass->Opacity.Connect(0, Frost);
 if (auto* Tint = Cast<UMaterialExpressionConstant3Vector>(Glass->EmissiveColor.Expression))
  Tint->Constant = FLinearColor(.13f, .17f, .21f);
 else Glass->EmissiveColor.Connect(0, Color(Glass, FLinearColor(.13f, .17f, .21f)));
 Finish(Glass);

 auto* Snow = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Winter/M_FallingSnow"));
 check(Snow);
 if (auto* Alpha = Cast<UMaterialExpressionCustom>(Snow->Opacity.Expression))
  Alpha->Code.ReplaceInline(TEXT("lerp(0.34, 0.83, Seed.x)"), TEXT("lerp(0.47, 0.93, Seed.x)"));
 if (auto* Wind = Cast<UMaterialExpressionCustom>(Snow->WorldPositionOffset.Expression))
  Wind->Code.ReplaceInline(TEXT("lerp(0.48, 1.65, Seed.x * Seed.x)"), TEXT("lerp(0.54, 1.87, Seed.x * Seed.x)"));
 NightRoom::DimExterior(TEXT("/Game/RoomArt/Winter/M_FallingSnow"), .255f);
}

void TerminalAppearance(const FStoryAssets& S)
{
 using TerminalLook::Frame;
 using TerminalLook::Typography;
 auto* UI = S.Screen;
 UWidgetTree* Tree = UI->WidgetTree;
 auto Find = [&](const TCHAR* Name) { return Tree->FindWidget(Name); };
 const FLinearColor Header(.022, .045, .070, 1), Body(.039, .070, .089, 1), Card(.056, .102, .126, 1),
  TextColor(.81, .90, .89, 1), Muted(.52, .72, .73, 1), Accent(.22, .66, .55, 1);
 auto ColorBorder = [&](const TCHAR* Name, FLinearColor Color)
 {
  if (auto* Border = Cast<UBorder>(Find(Name))) Border->SetBrushColor(Color);
 };
 for (const auto* Name : {TEXT("DesktopPaper"), TEXT("MailPaper"), TEXT("JournalPaper"), TEXT("JournalPaper_2"), TEXT("RecordsPaper")}) ColorBorder(Name, Body);
 for (const auto* Name : {TEXT("OuterFrame"), TEXT("TerminalHeader"), TEXT("MailListHeader"), TEXT("MailDetailHeader")}) ColorBorder(Name, Header);
 for (const auto* Name : {TEXT("MailTitleBar"), TEXT("JournalTitleBar"), TEXT("RecordsTitleBar")})
  if (auto* Border = Cast<UBorder>(Find(Name))) { Border->SetBrush(FSlateColorBrush(Header)); Border->SetBrushColor(FLinearColor::White); }

 auto StyleButton = [&](UButton* Button, bool Primary)
 {
  auto Style = Button->WidgetStyle;
  Style.Normal = FSlateColorBrush(Primary ? FLinearColor(.10, .33, .29, 1) : Card);
  Style.Hovered = FSlateColorBrush(FLinearColor(.12, .27, .29, 1));
  Style.Pressed = FSlateColorBrush(FLinearColor(.065, .19, .19, 1));
  Button->SetStyle(Style);
  if (auto* Text = Cast<UTextBlock>(Button->GetContent())) Typography(Text, Text->Font.Size, TextColor);
 };
 TArray<UWidget*> Widgets;
 Tree->GetAllWidgets(Widgets);
 for (auto* Widget : Widgets)
 {
  if (auto* Text = Cast<UTextBlock>(Widget)) Typography(Text, Text->Font.Size, TextColor);
  if (auto* Button = Cast<UButton>(Widget))
   StyleButton(Button, Button->GetFName() == TEXT("StoryRecord") || Button->GetFName() == TEXT("StoryTrainingButton") ||
     Button->GetFName() == TEXT("CreateSendReport"));
 }
 auto* Records = CastChecked<UCanvasPanel>(Find(TEXT("RecordsPage")));
 auto Panel = [&](const TCHAR* Name, FLinearColor Color, double X, double Y, double W, double H)
 {
  auto* Border = Cast<UBorder>(Find(Name));
  if (!Border) Border = TerminalIntegration::Fill(UI, Records, Name, Color, X, Y, W, H);
  auto* Slot = CastChecked<UCanvasPanelSlot>(Border->Slot);
  Slot->SetPosition(FVector2D(X, Y));
  Slot->SetZOrder(-5);
 };
 CastChecked<UCanvasPanelSlot>(Find(TEXT("RecordsPaper"))->Slot)->SetZOrder(-10);
 Panel(TEXT("RecordStatusPanel"), Card, 30, 465, 910, 133);
 Panel(TEXT("RecordControlRule"), Accent, 38, 122, 838, 2);
 auto Label = [&](const TCHAR* Name, const TCHAR* Caption, int32 Size, FLinearColor Color)
 {
  auto* Text = CastChecked<UTextBlock>(Find(Name));
  Text->SetText(FText::FromString(Caption));
  Typography(Text, Size, Color);
 };
 Label(TEXT("StoryArchiveHeader"), TEXT("ИСТОЧНИК И ЗАПИСЬ"), 26, Accent);
 Frame(Find(TEXT("StoryArchiveHeader")), 38, 81, 830, 36);
 Label(TEXT("StoryFilesHeader"), TEXT("АРХИВ СМЕНЫ"), 25, Accent);
 Frame(Find(TEXT("StoryArchiveDetail")), 48, 477, 873, 117);
 Typography(CastChecked<UTextBlock>(Find(TEXT("StoryArchiveDetail"))), 21, Muted);
 Label(TEXT("StorySourceTape_Text"), TEXT("Источник: кассета"), 18, TextColor);
 Label(TEXT("StorySourceRadio_Text"), TEXT("Источник: радио"), 18, TextColor);
 Label(TEXT("StoryChangeTime_Text"), TEXT("Время таймера"), 19, TextColor);
 Label(TEXT("StoryArmTimer_Text"), TEXT("Таймер вкл./выкл."), 17, TextColor);

 auto* Journal = CastChecked<UCanvasPanel>(Find(TEXT("commonJournal")));
 if (!Find(TEXT("JournalReadingsHeading")))
 {
  auto* Heading = TerminalIntegration::Label(UI, Journal, TEXT("JournalReadingsHeading"), TEXT("СОСТОЯНИЕ ПРИБОРОВ"), 25, 38, 94, 800, 46, true);
  Typography(Heading, 25, Accent);
 }
 Frame(Find(TEXT("JournalScroll")), 38, 146, 875, 332);
 Frame(Find(TEXT("Zapischik_1")), 38, 550, 300, 66);
 Label(TEXT("CreateReportLabel"), TEXT("Открыть отчёт"), 23, TextColor);
 Typography(CastChecked<UTextBlock>(Find(TEXT("JournalBody"))), 24, TextColor);
 if (auto* Text = Cast<UTextBlock>(Find(TEXT("WarningsRep")))) Typography(Text, 21, FLinearColor(.96, .69, .40));

 auto IsUpdate = [](FName Name) { return Name == TEXT("UpdatePage") || Name == TEXT("UpdatePage_1") || Name == TEXT("UpdatePage_2"); };
 auto* Event = Events(UI);
 const auto Nodes = Event->Nodes;
 for (UEdGraphNode* Item : Nodes)
  if (auto* Click = Cast<UK2Node_ComponentBoundEvent>(Item); Click && IsUpdate(Click->ComponentPropertyName)) FBlueprintEditorUtils::RemoveNode(UI, Click, true);
 for (auto* Widget : Widgets) if (IsUpdate(Widget->GetFName())) Tree->RemoveWidget(Widget);
 for (UEdGraphNode* Node : Graph(S.Monitor, TEXT("ReadDeviceJournal"))->Nodes)
  if (auto* CallNode = Cast<UK2Node_CallFunction>(Node); CallNode && CallNode->GetFunctionName() == TEXT("Concat_StrStr") &&
      Pin(CallNode, TEXT("A"))->DefaultValue == TEXT("СОСТОЯНИЕ ПРИБОРОВ\n\nРадио: "))
   Def(CallNode, TEXT("A"), TEXT("Радио: "));
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(UI);
}

void Presentation()
{
 const FStoryAssets S;
 if (!S.Screen->WidgetTree->FindWidget(TEXT("RecordStatusPanel")))
 {
  MenuPlayback(S.Manager);
  OverviewCapture(S.Controller);
  for (auto* BP : {S.Manager, S.Controller}) { Compile(BP); Save(BP); }
 }
 TerminalAppearance(S);
 for (auto* BP : {S.Monitor, static_cast<UBlueprint*>(S.Screen)}) { Compile(BP); Save(BP); }
 FrostAndSnow();
 UE_LOG(LogTemp, Display, TEXT("STATION PRESENTATION COMPLETE"));
}
}
