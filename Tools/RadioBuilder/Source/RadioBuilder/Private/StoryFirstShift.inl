// Included inside StoryPilot. These graphs are authored into ordinary Blueprint assets.

void DeckRecordingRoutes(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("StoryDeckTransport"), Exec);
 Exec = Pin(Branch(G, Exec, And(G, V(G, TEXT("StoryRecording")), Eq(G, V(G, TEXT("StorySource")), TEXT("0")))), TEXT("then"));
 auto* End = Branch(G, Exec, Pin(Entry(G), TEXT("Completed")));
 auto* Completed = Pin(End, TEXT("then"));
 Assign(G, Completed, TEXT("StoryTapeFinished"), nullptr, TEXT("true"));
 Invoke(S.Manager, G, Completed, TEXT("ToggleStoryRecording"));
 Invoke(S.Manager, G, Completed, TEXT("RefreshStoryArchive"));
 auto* Interrupted = Pin(End, TEXT("else"));
 Assign(G, Interrupted, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Notice(G, Interrupted, TEXT("Запись прервана. Перемотайте кассету к началу и запишите её заново."));
 Invoke(S.Manager, G, Interrupted, TEXT("RefreshStoryArchive"));

 G = Graph(S.Deck, TEXT("FinishTape"));
 auto* Clearing = Pin(LatestShiftIntegration::FindStore(G, TEXT("TransportMode")), TEXT("execute"));
 Exec = UnlinkInput(Clearing);
 auto* EndOfPlay = Branch(G, Exec, Eq(G, V(G, TEXT("TransportMode")), TEXT("1")));
 Link(Pin(EndOfPlay, TEXT("else")), Clearing);
 Exec = Pin(EndOfPlay, TEXT("then"));
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* HasManager = Branch(G, Exec, Valid(G, Manager));
 Link(Pin(HasManager, TEXT("else")), Clearing);
 Exec = Pin(HasManager, TEXT("then"));
 Def(CallTo(G, Exec, S.Manager, TEXT("StoryDeckTransport"), Manager), TEXT("Completed"), TEXT("true"));
 Link(Exec, Clearing);

 for (const auto* Name : {TEXT("DeckStop"), TEXT("DeckFastForward"), TEXT("DeckRewind")})
 {
  G = Graph(S.Deck, Name);
  UEdGraphPin* Original = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  Manager = Actor(G, Exec, S.Manager);
  HasManager = Branch(G, Exec, Valid(G, Manager));
  Link(Pin(HasManager, TEXT("else")), Original);
  Exec = Pin(HasManager, TEXT("then"));
  CallTo(G, Exec, S.Manager, TEXT("StoryDeckTransport"), Manager);
  Link(Exec, Original);
 }
}

void ShiftMailAndRadioRecording(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("CheckStoryOrders"), Exec);
 auto* Initial = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), Not(G, V(G, TEXT("StoryOrdersIssued"))));
 Exec = Pin(Branch(G, Exec, Initial), TEXT("then"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Assign(G, Exec, TEXT("StoryOrdersIssued"), nullptr, TEXT("true"));
 Letter(S, G, Exec, Monitor, TEXT("Начало дежурства"),
  TEXT("Включите радиоприёмник и настройтесь на 153,450 МГц. Прослушайте контрольный сеанс. Затем в «Журнале» выберите услышанный номер и отправьте отчёт базе."));
 NotifyPC(G, Exec, Monitor);

 G = Reset(S.Manager, TEXT("CheckStorySleepMail"), Exec);
 Initial = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), Not(G, V(G, TEXT("StorySleepNoticeIssued"))));
 auto* Ready = And(G, V(G, TEXT("StoryT0Captured")), And(G, V(G, TEXT("isShiftComplete")), V(G, TEXT("StoryTimerArmed"))));
 Exec = Pin(Branch(G, Exec, And(G, Initial, Ready)), TEXT("then"));
 Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Assign(G, Exec, TEXT("StorySleepNoticeIssued"), nullptr, TEXT("true"));
 Letter(S, G, Exec, Monitor, TEXT("До следующей смены"),
  TEXT("Перед отдыхом проверьте три параметра: радио 153,475 МГц, источник «Радио», таймер 23:10. Оставьте приёмник включённым, извлеките кассету и ложитесь. После подъёма проверьте архив."));
 NotifyPC(G, Exec, Monitor);

 G = Reset(S.Manager, TEXT("WatchStoryRadio"), Exec);
 auto* RadioRecording = And(G, V(G, TEXT("StoryRecording")), Eq(G, V(G, TEXT("StorySource")), TEXT("1")));
 Exec = Pin(Branch(G, Exec, RadioRecording), TEXT("then"));
 auto* SOS = V(G, TEXT("StorySOS"));
 auto* Signal = Or(G, And(G, SOS, IsTuned(S, G, TEXT("153450"))),
   And(G, And(G, Not(G, SOS), V(G, TEXT("StoryRepeat"))), IsTuned(S, G, TEXT("153475"))));
 auto* Reception = Branch(G, Exec, Signal);
 auto* Lost = Pin(Reception, TEXT("else"));
 Assign(G, Lost, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Notice(G, Lost, TEXT("Сигнал потерян. Вернитесь на нужную частоту, запросите повтор и начните запись заново."));
 Invoke(S.Manager, G, Lost, TEXT("RefreshStoryArchive"));

 auto* Duration = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
 Def(Duration, TEXT("A"), FString::SanitizeFloat(Sound(TEXT("ClimberSOS"))->Duration + .15f));
 Def(Duration, TEXT("B"), FString::SanitizeFloat(Sound(TEXT("StationBrief"))->Duration + .15f));
 Link(SOS, Pin(Duration, TEXT("bPickA")));
 auto* Time = Pin(Call(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")), TEXT("ReturnValue"));
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), Time, V(G, TEXT("StoryRecordStarted")));
 Exec = Pin(Branch(G, Pin(Reception, TEXT("then")), Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, Pin(Duration, TEXT("ReturnValue")))), TEXT("then"));
 Invoke(S.Manager, G, Exec, TEXT("ToggleStoryRecording"));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Graph(S.Manager, TEXT("BindWorkstation"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Node : Nodes)
 {
  auto* Store = Cast<UK2Node_VariableSet>(Node);
  if (!Store || Store->GetVarName() != TEXT("DeckReference")) continue;
  auto* Next = Pin(Store, TEXT("then"));
  const auto Tail = Next->LinkedTo;
  Next->BreakAllPinLinks();
  auto* Timer = Flow(G, Next, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
  Link(Self(G), Pin(Timer, TEXT("Object")));
  Def(Timer, TEXT("FunctionName"), TEXT("WatchStoryRadio"));
  Def(Timer, TEXT("Time"), TEXT("0.12"));
  Def(Timer, TEXT("bLooping"), TEXT("true"));
  for (auto* Continuation : Tail) Link(Next, Continuation);
  break;
 }
 G = Graph(S.Monitor, TEXT("OpenMail"));
 auto* Refresh = LatestShiftIntegration::FindCall(G, TEXT("RefreshUI"));
 Exec = UnlinkInput(Pin(Refresh, TEXT("execute")));
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* HasManager = Branch(G, Exec, Valid(G, Manager));
 Exec = Pin(HasManager, TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("CheckStoryOrders"), Manager);
 Link(Exec, Pin(Refresh, TEXT("execute")));
 Link(Pin(HasManager, TEXT("else")), Pin(Refresh, TEXT("execute")));
}

void TidyCaptions(const FStoryAssets& S)
{
 auto* G = Graph(S.Menu, TEXT("ReadSubtitle"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
 {
  auto* Result = Cast<UK2Node_FunctionResult>(Item);
  if (!Result) continue;
  auto* Input = Pin(Result, TEXT("ReturnValue"));
  if (Input->LinkedTo.IsEmpty())
  {
   FString Plain = Input->DefaultTextValue.ToString();
   Plain.ReplaceInline(TEXT(" — "), TEXT(". "));
   Plain.ReplaceInline(TEXT("—"), TEXT(""));
   Plain.ReplaceInline(TEXT("–"), TEXT("-"));
   Input->DefaultTextValue = FText::FromString(Plain);
   continue;
  }
  auto* Stringify = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
  Link(UnlinkInput(Input), Pin(Stringify, TEXT("InText")));
  auto* Value = Pin(Stringify, TEXT("ReturnValue"));
  for (const auto& Token : {TPair<const TCHAR*, const TCHAR*>(TEXT(" — "), TEXT(". ")), {TEXT("— "), TEXT("" )}, {TEXT("—"), TEXT("")}, {TEXT("–"), TEXT("-")}})
  {
   auto* Replace = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"));
   Link(Value, Pin(Replace, TEXT("SourceString")));
   Def(Replace, TEXT("From"), Token.Key);
   Def(Replace, TEXT("To"), Token.Value);
   Value = Pin(Replace, TEXT("ReturnValue"));
  }
  Link(Text(G, Value), Input);
 }
}

void OpeningScreen(const FStoryAssets& S)
{
 Variable(S.Session, TEXT("StoryIntroPending"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Compile(S.Session);
 Save(S.Session);
 auto* Root = CastChecked<UCanvasPanel>(S.Menu->WidgetTree->RootWidget);
 auto* Layer = TerminalIntegration::Widget<UCanvasPanel>(S.Menu, TEXT("StoryIntro"));
 InstrumentPresentation::FillCanvas(Root, Layer, 120);
 Layer->SetVisibility(ESlateVisibility::Collapsed);
 auto* Black = TerminalIntegration::Widget<UBorder>(S.Menu, TEXT("StoryIntroBlack"));
 Black->SetBrushColor(FLinearColor::Black);
 Black->SetVisibility(ESlateVisibility::HitTestInvisible);
 InstrumentPresentation::FillCanvas(Layer, Black, 0);
 auto* Panel = InstrumentPresentation::MenuFrame(S.Menu->WidgetTree, Layer, TEXT("StoryIntroTextPanel"), EStretch::ScaleToFit, 1);
 auto* Title = TerminalIntegration::Label(S.Menu, Panel, TEXT("StoryIntroTitle"), TEXT("ДЕКАБРЬ 1999 ГОДА"), 32, 505, 340, 860, 57, true);
 auto* Body = TerminalIntegration::Label(S.Menu, Panel, TEXT("StoryIntroText"),
  TEXT("Вы инженер связи. Вас прислали на горный пост провести последнюю смену перед отключением станции.\n\nДо команды базы держите дежурный канал. Первое задание ждёт в почте на терминале."),
  28, 505, 415, 890, 365);
 Title->SetColorAndOpacity(FSlateColor(FLinearColor(.63, .68, .70, 1)));
 Body->SetColorAndOpacity(FSlateColor(FLinearColor(.87, .88, .85, 1)));
 auto* Button = TerminalIntegration::Button(S.Menu, Panel, TEXT("StoryIntroContinue"), TEXT("Войти на пост"), 505, 815, 285, 56, 24);
 Button->SetIsEnabled(true);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);

 auto* G = Graph(S.Manager, TEXT("StartNewGame"));
 auto* Open = Pin(LatestShiftIntegration::FindCall(G, TEXT("OpenLevel")), TEXT("execute"));
 auto* Exec = UnlinkInput(Open);
 Put(G, Exec, S.Session->GeneratedClass, TEXT("StoryIntroPending"), V(G, TEXT("Session")), nullptr, TEXT("true"));
 Link(Exec, Open);

 auto Input = [&](UEdGraph* Graph, UEdGraphPin*& Path, bool Show)
 {
  Put(Graph, Path, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), PC(Graph), nullptr, Show ? TEXT("true") : TEXT("false"));
  Put(Graph, Path, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(Graph), nullptr, Show ? TEXT("false") : TEXT("true"));
  auto* Mode = Flow(Graph, Path, UWidgetBlueprintLibrary::StaticClass(), Show ? TEXT("SetInputMode_GameAndUIEx") : TEXT("SetInputMode_GameOnly"));
  Link(PC(Graph), Pin(Mode, TEXT("PlayerController")));
 };

 G = Graph(S.Manager, TEXT("BeginDeskReveal"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Session = V(G, TEXT("Session"));
 auto* Intro = Branch(G, Exec, Ext(G, S.Session->GeneratedClass, TEXT("StoryIntroPending"), Session));
 Link(Pin(Intro, TEXT("else")), Original);
 Exec = Pin(Intro, TEXT("then"));
 Assign(G, Exec, TEXT("StoryIntroActive"), nullptr, TEXT("true"));
 Put(G, Exec, S.Session->GeneratedClass, TEXT("StoryIntroPending"), Session, nullptr, TEXT("false"));
 Def(Flow(G, Exec, UWidget::StaticClass(), TEXT("SetVisibility"), Ext(G, S.Menu->GeneratedClass, TEXT("StoryIntro"), V(G, TEXT("View")))), TEXT("InVisibility"), TEXT("Visible"));
 Input(G, Exec, true);

 G = Reset(S.Manager, TEXT("CloseStoryIntro"), Exec);
 Exec = Pin(Branch(G, Exec, V(G, TEXT("StoryIntroActive"))), TEXT("then"));
 Assign(G, Exec, TEXT("StoryIntroActive"), nullptr, TEXT("false"));
 Def(Flow(G, Exec, UWidget::StaticClass(), TEXT("SetVisibility"), Ext(G, S.Menu->GeneratedClass, TEXT("StoryIntro"), V(G, TEXT("View")))), TEXT("InVisibility"), TEXT("Collapsed"));
 Input(G, Exec, false);
 Invoke(S.Manager, G, Exec, TEXT("BeginDeskReveal"));
 Invoke(S.Manager, G, Exec, TEXT("CheckStoryOrders"));

 G = Events(S.Menu);
 Exec = TerminalIntegration::Click(S.Menu, TEXT("StoryIntroContinue"), UButton::StaticClass());
 CallTo(G, Exec, S.Manager, TEXT("CloseStoryIntro"), V(G, TEXT("ManagerReference")));
 TidyCaptions(S);
 Compile(S.Menu);
 Save(S.Menu);
}

void AddFirstShiftHints(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("InitializeReport"));
 ControlMail(G);
 for (UEdGraphNode* Node : G->Nodes)
 {
  auto* Add = Cast<UK2Node_CallFunction>(Node);
  if (!Add || Add->GetFunctionName() != TEXT("AddEmail") || Pin(Add, TEXT("Title"))->DefaultTextValue.ToString() != TEXT("Кассета T0")) continue;
  auto* Chime = LatestShiftIntegration::FindCall(G, TEXT("PlaySoundAtLocation"), false);
  if (!Chime) break;
  auto* Next = Pin(Chime, TEXT("then"));
  if (!Next->LinkedTo.IsEmpty()) break;
  auto* Manager = Actor(G, Next, S.Manager);
  Next = Pin(Branch(G, Next, Valid(G, Manager)), TEXT("then"));
  CallTo(G, Next, S.Manager, TEXT("CheckStorySleepMail"), Manager);
  break;
 }

 G = Events(S.Bed);
 UEdGraphNode* Previous = LatestShiftIntegration::FindCall(G, TEXT("UpdateScreenFade"));
 while (Previous && !Previous->IsA<UK2Node_IfThenElse>())
 {
  auto* In = Previous->FindPin(TEXT("execute"));
  Previous = In && In->LinkedTo.Num() == 1 ? In->LinkedTo[0]->GetOwningNode() : nullptr;
 }
 check(Previous);
 BlockedRestHint(S, G, CastChecked<UK2Node_IfThenElse>(Previous));
 BlueprintReadability::Layout(*G);
 Compile(S.Bed);
 Save(S.Bed);

 G = Graph(S.Manager, TEXT("HandlePauseKey"));
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Link(Pin(Branch(G, Exec, Not(G, V(G, TEXT("StoryIntroActive")))), TEXT("then")), Original);
}
