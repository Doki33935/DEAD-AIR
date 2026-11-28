namespace StationPresentationRevision {
using namespace StoryPilot;

constexpr auto ComputerHint = TEXT("Включите компьютер");

void MonitorExit(const FStoryAssets& S)
{
 Declare(S.Controller, {TEXT("RestoreDeskMouse")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Controller, TEXT("RestoreDeskMouse"), Exec);
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 auto* Overview = Eq(G, Ext(G, Rig->GeneratedClass, TEXT("CameraMode"), V(G, TEXT("CameraRig"))), TEXT("0"));
 Exec = Pin(Branch(G, Exec, And(G, Overview, InteractionRefactor::CanInput(G))), TEXT("then"));
 Invoke(S.Controller, G, Exec, TEXT("UpdateCursor"));

 G = Graph(S.Controller, TEXT("ReturnToDesk"));
 auto* Cursor = LatestShiftIntegration::FindCall(G, TEXT("UpdateCursor"));
 Exec = UnlinkInput(Pin(Cursor, TEXT("execute")));
 const auto Ends = Pin(Cursor, TEXT("then"))->LinkedTo;
 // An event delivered to the monitor can release the viewport capture later in the same frame.
 // Reacquire after the event has drained and only if the player still owns the desk view.
 for (auto* End : Ends)
  if (auto* Timer = Cast<UK2Node_CallFunction>(End->GetOwningNode()); Timer && Timer->GetFunctionName() == TEXT("K2_SetTimer"))
   FBlueprintEditorUtils::RemoveNode(S.Controller, Timer, true);
 FBlueprintEditorUtils::RemoveNode(S.Controller, Cursor, true);
 StoryFinale::Timer(G, Exec, TEXT("RestoreDeskMouse"), TEXT(".08"));

 G = Graph(S.Controller, TEXT("UpdateCursor"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* CallNode = Cast<UK2Node_CallFunction>(Node); CallNode && CallNode->GetFunctionName() == TEXT("SetFocusToGameViewport"))
  {
   auto* Input = UnlinkInput(Pin(CallNode, TEXT("execute")));
   const auto Tail = Pin(CallNode, TEXT("then"))->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Controller, CallNode, true);
   for (auto* Next : Tail) Link(Input, Next);
  }
 // GameOnly sets focus and mouse capture in one Slate reply. A separate focus reply can replace it.
 auto* Captured = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameOnly"));
 Exec = Pin(Captured, TEXT("then"));
 UEdGraphPin* Tail = nullptr;
 if (Exec->LinkedTo.Num()) Exec = After(Exec, Tail);
 Def(Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("SetViewportMouseCaptureMode")),
  TEXT("MouseCaptureMode"), TEXT("CapturePermanently_IncludingInitialMouseDown"));
 if (Tail) Link(Exec, Tail);
}

void MailBadge(const FStoryAssets& S)
{
 auto* Root = CastChecked<UCanvasPanel>(S.Menu->WidgetTree->RootWidget);
 auto* Badge = TerminalIntegration::Widget<UCanvasPanel>(S.Menu, TEXT("StoryMailBadge"));
 Badge->SetVisibility(ESlateVisibility::Collapsed);
 auto* Anchor = Root->AddChildToCanvas(Badge);
 Anchor->SetAnchors(FAnchors(1, 0));
 Anchor->SetAlignment(FVector2D(1, 0));
 Anchor->SetPosition(FVector2D(-30, 30));
 Anchor->SetSize(FVector2D(450, 44));
 Anchor->SetZOrder(75);

 auto* Icon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Computer/Art/Mail_icon.Mail_icon"));
 check(Icon);
 auto* Envelope = TerminalIntegration::Widget<UImage>(S.Menu, TEXT("StoryMailEnvelope"));
 Envelope->SetBrushFromTexture(Icon);
 Envelope->SetVisibility(ESlateVisibility::HitTestInvisible);
 auto* IconSlot = Badge->AddChildToCanvas(Envelope);
 IconSlot->SetPosition(FVector2D(407, 5));
 IconSlot->SetSize(FVector2D(42, 35));
 auto* Hint = TerminalIntegration::Label(S.Menu, Badge, TEXT("StoryStartComputer"), ComputerHint, 17, 0, 9, 395, 30);
 Hint->SetJustification(ETextJustify::Right);
 Hint->SetColorAndOpacity(FSlateColor(FLinearColor(.87, .91, .83, 1)));
 CastChecked<UTextBlock>(S.Menu->WidgetTree->FindWidget(TEXT("StoryIntroText")))->SetText(FText::FromString(
  TEXT("Вы инженер связи. Вас прислали на горный пост провести последнюю смену перед отключением станции.\n\nДо команды базы держите дежурный канал. По прибытии включите компьютер кнопкой питания и откройте почту.")));
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);

 Variable(S.Manager, TEXT("UnreadMailMonitor"), Type(UEdGraphSchema_K2::PC_Object, S.Monitor->GeneratedClass), TEXT("None"));
 Declare(S.Manager, {TEXT("RefreshMailBadge")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("RefreshMailBadge"), Exec);
 auto* View = V(G, TEXT("View"));
 Exec = Pin(Branch(G, Exec, Valid(G, View)), TEXT("then"));
 auto* BadgeTarget = Ext(G, S.Menu->GeneratedClass, TEXT("StoryMailBadge"), View);
 auto* InRoom = And(G, V(G, TEXT("InGame")), Not(G, Or(G, V(G, TEXT("StoryIntroActive")),
  Or(G, V(G, TEXT("StoryResting")), Or(G, V(G, TEXT("FinaleRunning")), V(G, TEXT("FinaleCompleted")))))));
 auto* Active = Branch(G, Exec, And(G, InRoom, Ext(G, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(G))));
 auto* Hide = Pin(Active, TEXT("else"));
 StoryFinale::SetShown(G, Hide, BadgeTarget, false);

 auto* Monitor = V(G, TEXT("UnreadMailMonitor"));
 auto* Ready = Branch(G, Pin(Active, TEXT("then")), Valid(G, Monitor));
 auto* Find = Pin(Ready, TEXT("else"));
 auto* Found = Actor(G, Find, S.Monitor);
 Assign(G, Find, TEXT("UnreadMailMonitor"), Found);

 Exec = Pin(Ready, TEXT("then"));
 auto Field = [&](const TCHAR* Name) { return Ext(G, S.Monitor->GeneratedClass, Name, Monitor); };
 auto Length = [&](const TCHAR* Name)
 {
  return Pin(LatestShiftIntegration::ArrayOperation(G, TEXT("Array_Length"), Field(Name)), TEXT("ReturnValue"));
 };
 auto* Unread = Op(G, TEXT("Greater_IntInt"), Length(TEXT("ST_term_ref")), Length(TEXT("ReadMessages")));
 auto* NeedPower = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), Not(G, Field(TEXT("Powered"))));
 WidgetVisibility(G, Exec, BadgeTarget, Or(G, Unread, NeedPower), TEXT("HitTestInvisible"));
 WidgetVisibility(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("StoryStartComputer"), View), NeedPower, TEXT("HitTestInvisible"));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("RefreshMailBadge"));
 Link(Exec, Original);
}

void NightReaction(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("TrackFinaleTape"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Voice = Cast<UK2Node_CallFunction>(Node); Voice && Voice->GetFunctionName() == TEXT("PlaySound2D"))
  {
   auto* Exec = UnlinkInput(Pin(Voice, TEXT("execute")));
   const auto Ends = Pin(Voice, TEXT("then"))->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Manager, Voice, true);
   for (auto* End : Ends) Link(Exec, End);
  }
 StationLiveRevision::EditText(G, TEXT("Он тоже пытался выключить."), TEXT("Он слышал то же самое."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("AdvanceStoryTX")),
  TEXT("Радио и дека включились сами."), TEXT("Я даже не трогал питание. Чей это голос?"));
}
}
