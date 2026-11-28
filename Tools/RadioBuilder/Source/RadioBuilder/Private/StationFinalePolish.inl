namespace StationFinalePolish {
using namespace StoryPilot;

void JournalEntryWording(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("OpenJournal"));
 auto* Refresh = LatestShiftIntegration::FindCall(G, TEXT("RefreshUI"));
 UEdGraphPin* Tail = nullptr;
 auto* Exec = After(Pin(Refresh, TEXT("then")), Tail);
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* HasStory = Branch(G, Exec, Valid(G, Manager));
 Exec = Pin(HasStory, TEXT("then"));
 auto* Ready = And(G, Ext(G, S.Manager->GeneratedClass, TEXT("StoryTXReady"), Manager),
  Ext(G, S.Manager->GeneratedClass, TEXT("FinaleT2Heard"), Manager));
 auto* Content = Call(G, UContentWidget::StaticClass(), TEXT("GetContent"));
 Link(Ext(G, S.Screen->GeneratedClass, TEXT("Zapischik_1"), V(G, TEXT("Widget_0"))), Pin(Content, TEXT("self")));
 auto* Label = MenuBuild::Cast(G, UTextBlock::StaticClass(), Pin(Content, TEXT("ReturnValue")))->GetCastResultPin();
 auto* HasLabel = Branch(G, Exec, Valid(G, Label));
 Exec = Pin(HasLabel, TEXT("then"));
 Link(Text(G, LabelChoice(G, Ready, TEXT("Итог смены"), TEXT("Открыть отчёт"))),
  Pin(Flow(G, Exec, UTextBlock::StaticClass(), TEXT("SetText"), Label), TEXT("InText")));
 Flow(G, Exec, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), V(G, TEXT("Actor_widget")));
 Link(Exec, Tail);
 Link(Pin(HasLabel, TEXT("else")), Tail);
 Link(Pin(HasStory, TEXT("else")), Tail);
}

void ReportWording(const FStoryAssets& S)
{
 auto Label = [&](const TCHAR* Name, const TCHAR* Value)
 {
  CastChecked<UTextBlock>(S.Screen->WidgetTree->FindWidget(Name))->SetText(FText::FromString(Value));
 };
 Label(TEXT("FinaleJournalHeading"), TEXT("ИТОГ СМЕНЫ"));
 Label(TEXT("FinaleRequestHelp_Text"), TEXT("Запросить помощь"));
 Label(TEXT("FinaleCloseReport_Text"), TEXT("Отправить итог"));
 auto* G = Graph(S.Manager, TEXT("RefreshFinalReport"));
 for (const auto& Item : {
  TPair<const TCHAR*, const TCHAR*>(TEXT("Отчёт закрыт. Прочитайте приказ в почте и выключите старое радио."),
   TEXT("Итог отправлен. В почте приказ базы. Прочитайте его и выключите старое радио.")),
  {TEXT("Выезд проверки подтверждён. Закрытие отчёта открывает приказ на отключение."),
   TEXT("База приняла запрос: спасателям передали вызов группы «Кедр-четыре», проверяющий едет на станцию. Отправьте итог смены, чтобы получить приказ об отключении." )},
  {TEXT("Вызов остался в местном журнале. Запрос на выезд не отправлен. До закрытия отчёта можно настоять на выезде."),
   TEXT("SOS группы «Кедр-четыре» у старой опоры остался в журнале. «Запросить помощь» передаст SOS спасателям и вызовет проверяющего на станцию. «Отправить итог» зафиксирует текущее решение." )},
  {TEXT("Вызов передан дежурному базы. На эту смену выезд отложен. До закрытия отчёта можно настоять на выезде."),
   TEXT("Дежурный базы отложил выезд. «Запросить помощь» напрямую попросит спасателей для группы «Кедр-четыре» и проверяющего на станцию. «Отправить итог» завершит смену с текущим решением." )}})
  StationLiveRevision::EditText(G, Item.Key, Item.Value);
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("AnnounceFinalReport")),
  TEXT("Соберите итоговый отчёт в «Журнале». До его закрытия можно направить прямой запрос помощи группе у старой опоры и проверки на пост."),
  TEXT("В «Журнале» откройте итог смены. Если помощь ещё не направили, можно попросить спасателей для группы «Кедр-четыре» у старой опоры и проверяющего на станцию. Отправьте итог, чтобы получить приказ об отключении."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("TrackFinaleTape")), TEXT("T2 прослушана. После ночной записи откройте итоговый отчёт в журнале."),
  TEXT("T2 прослушана. В журнале доступен итог смены. Проверьте, отправлен ли запрос помощи, и передайте итог базе."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("RequestFinalHelp")),
  TEXT("Запись вызова доставлена. Проверку направляем. Дождитесь сотрудника на посту."),
  TEXT("SOS группы «Кедр-четыре» передан спасателям. Проверяющий едет на станцию. Отправьте итог смены."));
}

void InsertPlea(const FStoryAssets& S)
{
 for (auto* BP : {S.Checkpoint, S.Manager})
  Variable(BP, TEXT("FinalePleaPlayed"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Manager, TEXT("FinalePleaUntil"), StationBuild::Real(), TEXT("0"));
 Compile(S.Checkpoint);
 Declare(S.Manager, {TEXT("PlayFinalePlea")});
 auto* G = Graph(S.Manager, TEXT("CloseFinalReport"));
 auto* Plea = LatestShiftIntegration::FindCall(G, TEXT("SetStoryProgram"));
 check(Pin(Plea, TEXT("Clip"))->DefaultObject == Sound(TEXT("OffPlea")));
 StationManual::RemoveCall(S.Manager, Plea);
 StationManual::RemoveCall(S.Manager, LatestShiftIntegration::FindCall(G, TEXT("UpdateAudioLevel")));
 StationLiveRevision::EditText(G, TEXT("02:10. Приказ получен. Выключите старое радио и отойдите от него."),
  TEXT("02:10. Прочитайте приказ в почте. ПКМ — отойти от компьютера. Выключите старое радио его кнопкой питания."));

 UEdGraphPin* Exec = nullptr;
 G = Reset(S.Manager, TEXT("PlayFinalePlea"), Exec);
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 auto* Camera = Ext(G, S.Controller->GeneratedClass, TEXT("CameraRig"), Controller);
 auto* Monitor = V(G, TEXT("UnreadMailMonitor"));
 auto* AtMonitor = StoryFinale::ActorEqual(G, StoryFinale::CurrentDevice(S, G), Monitor);
 auto* Settled = Not(G, Ext(G, Rig->GeneratedClass, TEXT("Transitioning"), Camera));
 auto* Pending = And(G, V(G, TEXT("FinaleReportClosed")), Not(G, Or(G, V(G, TEXT("FinaleRadioOff")),
   Or(G, V(G, TEXT("FinalePleaPlayed")), V(G, TEXT("FinaleThreatPlayed"))))));
 Exec = Pin(Branch(G, Exec, And(G, Pending, And(G, Valid(G, Monitor), And(G, Settled, Not(G, AtMonitor))))), TEXT("then"));
 Assign(G, Exec, TEXT("FinalePleaPlayed"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("FinalePleaUntil"), Op(G, TEXT("Add_DoubleDouble"), WorldSeconds(G), nullptr, *FString::SanitizeFloat(Sound(TEXT("OffPlea"))->Duration)));
 Invoke(S.Manager, G, Exec, TEXT("StopComputerArchive"));
 StoryFinale::PlayOff(S, G, Exec, TEXT("OffPlea"));

 G = Graph(S.Manager, TEXT("WatchFinale"));
 auto* Warning = LatestShiftIntegration::FindStore(G, TEXT("FinaleThreatPlayed"));
 auto* Approach = Pin(Pin(Warning, TEXT("execute"))->LinkedTo[0]->GetOwningNode(), TEXT("Condition"));
 auto* AfterPlea = And(G, V(G, TEXT("FinalePleaPlayed")), Op(G, TEXT("GreaterEqual_DoubleDouble"), WorldSeconds(G), V(G, TEXT("FinalePleaUntil"))));
 // Old slots can already be beyond the warning. They are handled by FinaleThreatPlayed.
 Link(And(G, UnlinkInput(Approach), AfterPlea), Approach);
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Invoke(S.Manager, G, Exec, TEXT("PlayFinalePlea"));
 Link(Exec, Tail);

 G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 Exec = UnlinkInput(Sink);
 Put(G, Exec, S.Checkpoint->GeneratedClass, TEXT("FinalePleaPlayed"), V(G, TEXT("Data")), V(G, TEXT("FinalePleaPlayed")));
 Link(Exec, Sink);
 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  const bool Load = FCString::Strcmp(Name, TEXT("RestoreWorkstation")) == 0;
  G = Graph(S.Manager, Name);
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  Assign(G, Exec, TEXT("FinalePleaPlayed"), Load ? Ext(G, S.Checkpoint->GeneratedClass, TEXT("FinalePleaPlayed"), V(G, TEXT("Data"))) : nullptr,
   Load ? nullptr : TEXT("false"));
  Assign(G, Exec, TEXT("FinalePleaUntil"), nullptr, TEXT("0"));
  Link(Exec, Tail);
 }
}

void RestoreThoughtVoice(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("TrackFinaleTape"));
 auto* Caption = LatestShiftIntegration::FindStore(G, TEXT("StoryThoughtCaption"));
 auto* Sink = Pin(Caption, TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 Play2D(G, Exec, TEXT("ThoughtT2"));
 Link(Exec, Sink);
 auto* Until = Pin(LatestShiftIntegration::FindStore(G, TEXT("StoryThoughtUntil")), TEXT("StoryThoughtUntil"));
 auto* Add = CastChecked<UK2Node_CallFunction>(Until->LinkedTo[0]->GetOwningNode());
 Def(Add, TEXT("B"), FString::SanitizeFloat(FMath::Max(2.0f, Sound(TEXT("ThoughtT2"))->Duration + .2f)));
}
}
