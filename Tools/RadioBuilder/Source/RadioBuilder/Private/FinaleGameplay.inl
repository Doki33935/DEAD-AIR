namespace StoryFinale {

UEdGraphPin* ActorEqual(UEdGraph* G, UEdGraphPin* A, UEdGraphPin* B)
{
 return Op(G, TEXT("EqualEqual_ObjectObject"), A, B);
}

UEdGraphPin* CurrentDevice(const FStoryAssets& S, UEdGraph* G)
{
 auto* Operator = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 return Ext(G, S.Controller->GeneratedClass, TEXT("ActiveInstrument"), Operator);
}

void DiscoverT2(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("ShowBox07"), Exec);
 auto* View = V(G, TEXT("View"));
 Exec = Pin(Branch(G, Exec, Valid(G, View)), TEXT("then"));
 auto* Show = Branch(G, Exec, Pin(Entry(G), TEXT("Show")));
 Exec = Pin(Show, TEXT("else"));
 SetShown(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("FinaleBoxLayer"), View), false);
 Exec = Pin(Show, TEXT("then"));
 auto* Visible = Flow(G, Exec, UWidget::StaticClass(), TEXT("SetVisibility"), Ext(G, S.Menu->GeneratedClass, TEXT("FinaleBoxLayer"), View));
 Def(Visible, TEXT("InVisibility"), TEXT("SelfHitTestInvisible"));
 auto* Found = Branch(G, Exec, V(G, TEXT("FinaleTapeFound")));
 Exec = Pin(Found, TEXT("then"));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("FinaleBoxNote"), Text(G, String(G, TEXT("T2 уже у вас. Выберите её в «Записях»."))));
 SetShown(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("FinaleBoxAction"), View), false);
 Exec = Pin(Found, TEXT("else"));
 auto* Opened = V(G, TEXT("FinaleBoxOpen"));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("FinaleBoxNote"),
  Text(G, LabelChoice(G, Opened, TEXT("Под крышкой лежит тканевая подкладка."), TEXT("На бирке номер 07."))));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("FinaleBoxAction_Text"),
  Text(G, LabelChoice(G, Opened, TEXT("Поднять подкладку"), TEXT("Открыть крышку"))));
 SetShown(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("FinaleBoxAction"), View), true);

 G = Reset(S.Manager, TEXT("InspectBox07"), Exec);
 auto* AtBox = ActorEqual(G, CurrentDevice(S, G), V(G, TEXT("FinaleScene")));
 Exec = Pin(Branch(G, Exec, And(G, AtBox, Not(G, V(G, TEXT("FinaleTapeFound"))))), TEXT("then"));
 auto* Open = Branch(G, Exec, V(G, TEXT("FinaleBoxOpen")));
 auto* Reveal = Pin(Open, TEXT("else"));
 Assign(G, Reveal, TEXT("FinaleBoxOpen"), nullptr, TEXT("true"));
 StationRevision::PlayThought(G, Reveal, TEXT("ThoughtBox"), TEXT("[Я] Седьмой. Значит, не послышалось."));
 Def(CallTo(G, Reveal, S.Manager, TEXT("ShowBox07"), Self(G)), TEXT("Show"), TEXT("true"));
 Exec = Pin(Open, TEXT("then"));
 Assign(G, Exec, TEXT("FinaleTapeFound"), nullptr, TEXT("true"));
 Notice(G, Exec, TEXT("Найдена T2. Освободите деку и выберите «T2 в лоток» в «Записях» на ПК. Вставьте кассету и прослушайте её целиком."));
 Def(CallTo(G, Exec, S.Manager, TEXT("ShowBox07"), Self(G)), TEXT("Show"), TEXT("true"));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Reset(S.Manager, TEXT("CycleFinaleHint"), Exec);
 auto* Step = V(G, TEXT("FinaleHintStep"));
 auto* Inspect = Branch(G, Exec, Eq(G, Step, TEXT("3")));
 Exec = Pin(Inspect, TEXT("then"));
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 auto* Focus = CallTo(G, Exec, S.Controller, TEXT("FocusInstrument"), Controller);
 Link(V(G, TEXT("FinaleScene")), Pin(Focus, TEXT("Instrument")));
 Exec = Pin(Inspect, TEXT("else"));
 constexpr const TCHAR* Hints[] = {
  TEXT("Таблица букв. Возьмите первые буквы четырёх имён из TX, затем запишите две услышанные цифры."),
  TEXT("Инвентарный лист. Бокс 07: зимние вещи, под койкой."),
  TEXT("Осмотрите коробку с биркой 07 под койкой и поднимите подкладку.")
 };
 for (int32 I = 0; I < 3; ++I)
 {
  auto* Pick = Branch(G, Exec, Eq(G, Step, *FString::FromInt(I)));
  auto* Hint = Pin(Pick, TEXT("then"));
  Notice(G, Hint, Hints[I]);
  Assign(G, Hint, TEXT("FinaleHintStep"), nullptr, *FString::FromInt(I + 1));
  Invoke(S.Manager, G, Hint, TEXT("RefreshStoryArchive"));
  Exec = Pin(Pick, TEXT("else"));
 }
}

void SelectAndListen(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("SelectT2"), Exec);
 auto Field = [&](const TCHAR* Name) { return Ext(G, S.Deck->GeneratedClass, Name, V(G, TEXT("DeckReference"))); };
 auto* Free = Not(G, Or(G, Field(TEXT("HasCassette")), Field(TEXT("CassetteMoving"))));
 auto* Allowed = Or(G, Not(G, V(G, TEXT("StoryTXActive"))), V(G, TEXT("StoryTXReady")));
 auto* CanSelect = Branch(G, Exec, And(G, And(G, Allowed, V(G, TEXT("FinaleTapeFound"))), And(G, Free, Not(G, V(G, TEXT("StoryRecording"))))));
 auto* Explain = Pin(CanSelect, TEXT("else"));
 Notice(G, Explain, TEXT("Сначала закончите текущую запись и освободите деку."));
 Invoke(S.Manager, G, Explain, TEXT("RefreshStoryArchive"));
 auto* Switch = Branch(G, Pin(CanSelect, TEXT("then")), V(G, TEXT("FinaleT2Selected")));
 Exec = Pin(Switch, TEXT("else"));
 ChangeTape(S, G, Exec, TEXT("StoryT2"));
 Assign(G, Exec, TEXT("FinaleT2Selected"), nullptr, TEXT("true"));
 Notice(G, Exec, TEXT("T2 в лотке. Вставьте её мышью и нажмите PLAY. Сюжет продолжится после полного прослушивания."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));
 Exec = Pin(Switch, TEXT("then"));
 Assign(G, Exec, TEXT("FinaleT2Selected"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("false"));
 auto* Night = Branch(G, Exec, V(G, TEXT("StoryTXActive")));
 auto* Previous = Branch(G, Pin(Night, TEXT("else")), V(G, TEXT("StoryT1Selected")));
 for (const auto& Item : {TPair<UEdGraphPin*, const TCHAR*>(Pin(Night, TEXT("then")), TEXT("StoryTX")),
   {Pin(Previous, TEXT("then")), TEXT("StoryT1")}, {Pin(Previous, TEXT("else")), TEXT("TEST_LINK")}})
 {
  auto* Ready = Item.Key;
  ChangeTape(S, G, Ready, Item.Value);
  Notice(G, Ready, TEXT("Прежняя кассета возвращена в лоток."));
  Invoke(S.Manager, G, Ready, TEXT("RefreshStoryArchive"));
  Invoke(S.Manager, G, Ready, TEXT("SaveAuto"));
 }

 G = Reset(S.Manager, TEXT("StartT2Playback"), Exec);
 auto* AtStart = Op(G, TEXT("LessEqual_DoubleDouble"), Field(TEXT("PositionSeconds")), nullptr, TEXT(".45"));
 auto* Running = And(G, Eq(G, Field(TEXT("TransportMode")), TEXT("1")), Field(TEXT("HasCassette")));
 auto* IsT2 = TapeIDIs(G, Field(TEXT("TapeID")), TEXT("StoryT2"));
 Exec = Pin(Branch(G, Exec, And(G, V(G, TEXT("FinaleT2Selected")), And(G, IsT2, And(G, Running, AtStart)))), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("true"));

 G = Graph(S.Manager, TEXT("StoryDeckTransport"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Track = CallTo(G, Exec, S.Manager, TEXT("TrackFinaleTape"), Self(G));
 Link(Pin(Entry(G), TEXT("Completed")), Pin(Track, TEXT("Completed")));
 Link(Exec, Tail);

 G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Block = Branch(G, Exec, And(G, V(G, TEXT("FinaleT2Selected")), Eq(G, V(G, TEXT("StorySource")), TEXT("0"))));
 Link(Pin(Block, TEXT("else")), Tail);
 Exec = Pin(Block, TEXT("then"));
 Notice(G, Exec, TEXT("Прослушайте T2 на деке до конца. Цифровая копия для отчёта не нужна."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Graph(S.Manager, TEXT("StartStoryTX"));
 auto* Swap = LatestShiftIntegration::FindStore(G, TEXT("TapeID"));
 auto* Sink = Pin(Swap, TEXT("execute"));
 Exec = UnlinkInput(Sink);
 Assign(G, Exec, TEXT("FinaleT2Selected"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("false"));
 Link(Exec, Sink);
}

UEdGraphPin* FinalReportReady(UEdGraph* G)
{
 return And(G, V(G, TEXT("StoryTXReady")), V(G, TEXT("FinaleT2Heard")));
}

void ConnectReportArrival(const FStoryAssets& S)
{
 if (Graph(S.Manager, TEXT("AnnounceFinalReport"))) return;
 Declare(S.Manager, {TEXT("AnnounceFinalReport")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("AnnounceFinalReport"), Exec);
 Exec = Pin(Branch(G, Exec, FinalReportReady(G)), TEXT("then"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Letter(S, G, Exec, Monitor, TEXT("01:00. Итоговый отчёт"),
  TEXT("Соберите итоговый отчёт в «Журнале». До его закрытия можно направить прямой запрос помощи группе у старой опоры и проверки на пост."));
 NotifyPC(G, Exec, Monitor);
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Reset(S.Manager, TEXT("TrackFinaleTape"), Exec);
 Exec = Pin(Branch(G, Exec, And(G, V(G, TEXT("FinaleT2Started")), V(G, TEXT("FinaleT2Selected")))), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("false"));
 auto* End = Branch(G, Exec, And(G, Pin(Entry(G), TEXT("Completed")), Not(G, V(G, TEXT("FinaleT2Heard")))));
 Exec = Pin(End, TEXT("then"));
 Assign(G, Exec, TEXT("FinaleT2Heard"), nullptr, TEXT("true"));
 StationRevision::PlayThought(G, Exec, TEXT("ThoughtT2"), TEXT("[Я] Он тоже пытался выключить."));
 Notice(G, Exec, TEXT("T2 прослушана. После ночной записи откройте итоговый отчёт в журнале."));
 Invoke(S.Manager, G, Exec, TEXT("AnnounceFinalReport"));
 // FinishTape commits the stopped transport immediately after this call.
 Timer(G, Exec, TEXT("SaveAuto"), TEXT(".25"));

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* Ready = LatestShiftIntegration::FindStore(G, TEXT("StoryTXReady"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Ready, TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("AnnounceFinalReport"));
 Link(Exec, Original);
}

void SelectEnding(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("OpenFinalReport"), Exec);
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 auto* UI = Ext(G, S.Monitor->GeneratedClass, TEXT("Widget_0"), Monitor);
 auto* Switcher = Ext(G, S.Screen->GeneratedClass, TEXT("JournalManager"), UI);
 Def(Flow(G, Exec, UWidgetSwitcher::StaticClass(), TEXT("SetActiveWidgetIndex"), Switcher), TEXT("Index"), TEXT("2"));
 Invoke(S.Manager, G, Exec, TEXT("RefreshFinalReport"));

 G = Reset(S.Manager, TEXT("RefreshFinalReport"), Exec);
 Monitor = Actor(G, Exec, S.Monitor);
 UI = Ext(G, S.Monitor->GeneratedClass, TEXT("Widget_0"), Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, UI)), TEXT("then"));
 auto* Closed = V(G, TEXT("FinaleReportClosed"));
 auto* Dispatch = V(G, TEXT("StoryDispatch"));
 auto* Wording = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(Closed, Pin(Wording, TEXT("bPickA")));
 Def(Wording, TEXT("A"), TEXT("Отчёт закрыт. Прочитайте приказ в почте и выключите старое радио."));
 auto* Decision = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(Dispatch, Pin(Decision, TEXT("bPickA")));
 Def(Decision, TEXT("A"), TEXT("Выезд проверки подтверждён. Закрытие отчёта открывает приказ на отключение."));
 Link(LabelChoice(G, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("3")),
  TEXT("Вызов остался в местном журнале. Запрос на выезд не отправлен. До закрытия отчёта можно настоять на выезде."),
  TEXT("Вызов передан дежурному базы. На эту смену выезд отложен. До закрытия отчёта можно настоять на выезде.")), Pin(Decision, TEXT("B")));
 Link(Pin(Decision, TEXT("ReturnValue")), Pin(Wording, TEXT("B")));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("FinaleReportStatus"), Text(G, Pin(Wording, TEXT("ReturnValue"))));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("FinaleReportTime"),
  Text(G, LabelChoice(G, Closed, TEXT("02:10"), TEXT("01:00"))));
 WidgetVisibility(G, Exec, Ext(G, S.Screen->GeneratedClass, TEXT("FinaleRequestHelp"), UI), Not(G, Or(G, Closed, Dispatch)));
 WidgetVisibility(G, Exec, Ext(G, S.Screen->GeneratedClass, TEXT("FinaleCloseReport"), UI), Not(G, Closed));
 Flow(G, Exec, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), Ext(G, S.Monitor->GeneratedClass, TEXT("Actor_widget"), Monitor));

 G = Reset(S.Manager, TEXT("RequestFinalHelp"), Exec);
 auto* Pending = And(G, FinalReportReady(G), Not(G, Or(G, V(G, TEXT("FinaleReportClosed")), V(G, TEXT("StoryDispatch")))));
 Exec = Pin(Branch(G, Exec, Pending), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSDecision"), nullptr, TEXT("1"));
 Assign(G, Exec, TEXT("StoryDispatch"), nullptr, TEXT("true"));
 Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Letter(S, G, Exec, Monitor, TEXT("Прямой запрос принят"),
  TEXT("Запись вызова доставлена. Проверку направляем. Дождитесь сотрудника на посту."));
 NotifyPC(G, Exec, Monitor);
 Invoke(S.Manager, G, Exec, TEXT("RefreshFinalReport"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Graph(S.Monitor, TEXT("CreateReport"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* M = Actor(G, Exec, S.Manager);
 auto* Exists = Branch(G, Exec, Valid(G, M));
 Link(Pin(Exists, TEXT("else")), Original);
 auto* Ready = Branch(G, Pin(Exists, TEXT("then")), And(G,
  Ext(G, S.Manager->GeneratedClass, TEXT("StoryTXReady"), M),
  Ext(G, S.Manager->GeneratedClass, TEXT("FinaleT2Heard"), M)));
 Link(Pin(Ready, TEXT("else")), Original);
 Exec = Pin(Ready, TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("OpenFinalReport"), M);
}

}
