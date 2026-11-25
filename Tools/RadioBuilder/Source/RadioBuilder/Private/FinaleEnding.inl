namespace StoryFinale {

void PlayOff(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Clip)
{
 PlayProgram(S, G, Exec, Clip, TEXT("153450"));
 Link(Ext(G, S.Radio->GeneratedClass, TEXT("FineFrequencyKHz"), V(G, TEXT("Radio"))), Pin(Exec->GetOwningNode(), TEXT("Channel")));
 CallTo(G, Exec, S.Radio, TEXT("UpdateAudioLevel"), V(G, TEXT("Radio")));
}

void SuppressAfterOFF(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("CloseFinalReport"), Exec);
 auto* Open = And(G, FinalReportReady(G), Not(G, V(G, TEXT("FinaleReportClosed"))));
 Exec = Pin(Branch(G, Exec, Open), TEXT("then"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleReportClosed"), nullptr, TEXT("true"));
 auto* Outcome = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"));
 Def(Outcome, TEXT("A"), TEXT("1"));
 Def(Outcome, TEXT("B"), TEXT("2"));
 Link(V(G, TEXT("StoryDispatch")), Pin(Outcome, TEXT("bPickA")));
 Assign(G, Exec, Ending, Pin(Outcome, TEXT("ReturnValue")));
 auto* Dispatch = Branch(G, Exec, V(G, TEXT("StoryDispatch")));
 auto* Good = Pin(Dispatch, TEXT("then"));
 Letter(S, G, Good, Monitor, TEXT("Выезд П-0210"),
  TEXT("Проверку направляем. Дождитесь сотрудника на посту. Номер выезда П-0210. Запрос группы зарегистрирован. Сведения переданы спасателям. Результат поиска пока неизвестен."));
 auto* Pending = Branch(G, Pin(Dispatch, TEXT("else")), Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("2")));
 auto* Refused = Pin(Pending, TEXT("then"));
 Letter(S, G, Refused, Monitor, TEXT("Решение дежурного"),
  TEXT("Сведения приняты. Выезд в эту смену не назначен. Запись передана на разбор."));
 auto* Orders = Call(G, S.Monitor->SkeletonGeneratedClass, TEXT("AddEmail"));
 Link(Monitor, Pin(Orders, TEXT("self")));
 Pin(Orders, TEXT("Title"))->DefaultTextValue = FText::FromString(TEXT("02:10. Приказ на отключение"));
 Pin(Orders, TEXT("Sender"))->DefaultTextValue = FText::FromString(TEXT("База"));
 Pin(Orders, TEXT("Body"))->DefaultTextValue = FText::FromString(TEXT("Цифровой резерв принят. Выключите старый радиоприёмник кнопкой питания. Дальнейшую работу на нём прекратить."));
 if (auto* Page = Orders->FindPin(TEXT("Page"))) Schema->TrySetDefaultValue(*Page, TEXT("1"));
 for (auto* Path : {Good, Refused, Pin(Pending, TEXT("else"))}) Link(Path, Pin(Orders, TEXT("execute")));
 Exec = Pin(Orders, TEXT("then"));
 NotifyPC(G, Exec, Monitor);
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("Powered"), V(G, TEXT("Radio")), nullptr, TEXT("true"));
 CallTo(G, Exec, S.Radio, TEXT("RefreshReception"), V(G, TEXT("Radio")));
 CallTo(G, Exec, S.Radio, TEXT("UpdatePresentation"), V(G, TEXT("Radio")));
 PlayOff(S, G, Exec, TEXT("OffPlea"));
 Notice(G, Exec, TEXT("02:10. Приказ получен. Выключите старое радио и отойдите от него."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("RefreshFinalReport"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Reset(S.Manager, TEXT("FinalRadioPower"), Exec);
 auto* Closed = And(G, V(G, TEXT("FinaleReportClosed")), Not(G, V(G, TEXT("FinaleCompleted"))));
 auto* SwitchedOff = Not(G, Ext(G, S.Radio->GeneratedClass, TEXT("Powered"), V(G, TEXT("Radio"))));
 Exec = Pin(Branch(G, Exec, And(G, Closed, And(G, SwitchedOff, Not(G, V(G, TEXT("FinaleRadioOff")))))), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleRadioOff"), nullptr, TEXT("true"));
 PlayProgram(S, G, Exec, nullptr, TEXT("153450"));
 Notice(G, Exec, TEXT("Радио выключено. ПКМ — отойти от приёмника."));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Graph(S.Radio, TEXT("TogglePower"));
 auto* Present = LatestShiftIntegration::FindCall(G, TEXT("UpdatePresentation"));
 Exec = Pin(Present, TEXT("then"));
 const auto Continuations = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* Ready = Branch(G, Exec, Valid(G, Manager));
 Exec = Pin(Ready, TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("FinalRadioPower"), Manager);
 for (auto* Sink : Continuations)
 {
  Link(Exec, Sink);
  Link(Pin(Ready, TEXT("else")), Sink);
 }
}

void EndingCameras(const FStoryAssets& S, UBlueprint* Scene, const TArray<FFinalCue>& Lines)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("WatchFinale"), Exec);
 Invoke(S.Manager, G, Exec, TEXT("StartT2Playback"));
 auto* Running = Branch(G, Exec, V(G, TEXT("FinaleRunning")));
 auto* Mid = Pin(Running, TEXT("then"));
 Mid = Pin(Branch(G, Mid, And(G, Eq(G, V(G, Ending), TEXT("2")),
  Op(G, TEXT("Greater_DoubleDouble"), V(G, TEXT("FinaleVoiceStart")), nullptr, TEXT("0")))), TEXT("then"));
 auto* At = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("FinaleVoiceStart")));
 Mid = Pin(Branch(G, Mid, Op(G, TEXT("Less_DoubleDouble"), At, nullptr, TEXT("9.20"))), TEXT("then"));
 Assign(G, Mid, TEXT("StoryThoughtCaption"), CueText(G, Lines, TEXT("BadVoices"), At));
 Assign(G, Mid, TEXT("StoryThoughtUntil"), Op(G, TEXT("Add_DoubleDouble"), WorldSeconds(G), nullptr, TEXT(".25")));

 Exec = Pin(Running, TEXT("else"));
 auto* Waiting = And(G, V(G, TEXT("FinaleReportClosed")), Not(G, V(G, TEXT("FinaleCompleted"))));
 Exec = Pin(Branch(G, Exec, Waiting), TEXT("then"));
 auto* RadioFocus = ActorEqual(G, CurrentDevice(S, G), V(G, TEXT("Radio")));
 auto* Off = Branch(G, Exec, V(G, TEXT("FinaleRadioOff")));
 Exec = Pin(Branch(G, Pin(Off, TEXT("then")), Not(G, RadioFocus)), TEXT("then"));
 Invoke(S.Manager, G, Exec, TEXT("BeginFinale"));
 auto* Approach = And(G, RadioFocus, Not(G, V(G, TEXT("FinaleThreatPlayed"))));
 Exec = Pin(Branch(G, Pin(Off, TEXT("else")), Approach), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleThreatPlayed"), nullptr, TEXT("true"));
 PlayOff(S, G, Exec, TEXT("OffWarning"));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("WatchFinale"));
 Link(Exec, Original);

 auto ScenePart = [&](const TCHAR* Name) { return Ext(G, Scene->GeneratedClass, Name, V(G, TEXT("FinaleScene"))); };
 G = Reset(S.Manager, TEXT("BeginFinale"), Exec);
 Exec = Pin(Branch(G, Exec, Valid(G, V(G, TEXT("FinaleScene")))), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleRunning"), nullptr, TEXT("true"));
 Put(G, Exec, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(G), nullptr, TEXT("false"));
 Put(G, Exec, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), PC(G), nullptr, TEXT("false"));
 SetShown(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("FinaleBoxLayer"), V(G, TEXT("View"))), false);
 auto* Archive = V(G, TEXT("StoryArchiveAudio"));
 auto* Playing = Branch(G, Exec, Valid(G, Archive));
 Exec = Pin(Playing, TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Archive);
 auto* Split = Branch(G, Exec, Eq(G, V(G, Ending), TEXT("1")));
 Link(Pin(Playing, TEXT("else")), Pin(Split, TEXT("execute")));
 for (const auto& Route : {TPair<UEdGraphPin*, const TCHAR*>(Pin(Split, TEXT("then")), TEXT("InspectorView")), {Pin(Split, TEXT("else")), TEXT("DishView")}})
 {
  auto* Framing = Route.Key;
  auto* Look = Flow(G, Framing, APlayerController::StaticClass(), TEXT("SetViewTargetWithBlend"), PC(G));
  Link(Ext(G, UChildActorComponent::StaticClass(), TEXT("ChildActor"), ScenePart(Route.Value)), Pin(Look, TEXT("NewViewTarget")));
  Def(Look, TEXT("BlendTime"), TEXT(".65"));
  Def(Look, TEXT("BlendFunc"), TEXT("VTBlend_Cubic"));
  if (Route.Key == Pin(Split, TEXT("then")))
  {
   for (const auto* Name : {TEXT("Inspector"), TEXT("TorchFill"), TEXT("TorchLens")})
    Def(Flow(G, Framing, USceneComponent::StaticClass(), TEXT("SetVisibility"), ScenePart(Name)), TEXT("bNewVisibility"), TEXT("true"));
   Spatial(G, Framing, TEXT("InspectorKnock"), Vec(G, 560, 390, 149));
   Timer(G, Framing, TEXT("ShowDeparture"), TEXT("4.40"));
   Timer(G, Framing, TEXT("FadeFinale"), TEXT("8.20"));
  }
  else
  {
   CallTo(G, Framing, Scene, TEXT("StartDishTurn"), V(G, TEXT("FinaleScene")));
   Timer(G, Framing, TEXT("StartBadVoices"), TEXT("1.45"));
   Timer(G, Framing, TEXT("FadeFinale"), TEXT("11.10"));
  }
 }

 G = Reset(S.Manager, TEXT("ShowDeparture"), Exec);
 for (const auto* Name : {TEXT("Inspector"), TEXT("TorchFill"), TEXT("TorchLens")})
  Def(Flow(G, Exec, USceneComponent::StaticClass(), TEXT("SetVisibility"), ScenePart(Name)), TEXT("bNewVisibility"), TEXT("false"));
 Spatial(G, Exec, TEXT("InspectorDeparture"), Vec(G, 540, 420, 145));
 StationRevision::PlayThought(G, Exec, TEXT("ThoughtDeparture"), TEXT("[Я] Всё. Можно уходить."));

 G = Reset(S.Manager, TEXT("StartBadVoices"), Exec);
 Assign(G, Exec, TEXT("FinaleVoiceStart"), WorldSeconds(G));
 Spatial(G, Exec, TEXT("BadVoices"), Vec(G, 543, 388, 159));

 G = Reset(S.Manager, TEXT("FadeFinale"), Exec);
 Assign(G, Exec, TEXT("StoryThoughtUntil"), nullptr, TEXT("0"));
 CameraFade(G, Exec, true);
 Timer(G, Exec, TEXT("FinishFinale"), TEXT(".84"));

 G = Reset(S.Manager, TEXT("FinishFinale"), Exec);
 auto* Good = Branch(G, Exec, Eq(G, V(G, Ending), TEXT("1")));
 auto* Safe = Pin(Good, TEXT("then"));
 Invoke(S.Manager, G, Safe, TEXT("PresentFinale"));
 Exec = Pin(Good, TEXT("else"));
 StationRevision::PlayThought(G, Exec, TEXT("HeroAck"), TEXT("[Я] Пост принял."));
 Timer(G, Exec, TEXT("PresentFinale"), TEXT("1.32"));

 G = Reset(S.Manager, TEXT("PresentFinale"), Exec);
 Assign(G, Exec, TEXT("FinaleCompleted"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("FinaleRunning"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StoryThoughtUntil"), nullptr, TEXT("0"));
 auto* View = V(G, TEXT("View"));
 auto* Success = Eq(G, V(G, Ending), TEXT("1"));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("FinaleTitle"),
  Text(G, LabelChoice(G, Success, TEXT("Вас услышали"), TEXT("Голос остался"))));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("FinaleExplanation"), Text(G, LabelChoice(G, Success,
  TEXT("Проверяющий приехал на пост. Вы сверили номер выезда П-0210 по письму, отключили станцию и уехали вместе.\n\nЗапрос группы у старой опоры передан спасателям. Результат поиска пока неизвестен."),
  TEXT("Проверка на пост не приехала. После отключения радио тарелка повернулась к станции. Из темноты прозвучал ваш голос.\n\n«Пост принял»."))));
 SetShown(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("FinaleEndLayer"), View), true);
 auto* Mode = Flow(G, Exec, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_UIOnlyEx"));
 Link(PC(G), Pin(Mode, TEXT("PlayerController")));
 Put(G, Exec, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), PC(G), nullptr, TEXT("true"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Graph(S.Manager, TEXT("HandlePauseKey"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Link(Pin(Branch(G, Exec, Not(G, Or(G, V(G, TEXT("FinaleRunning")), V(G, TEXT("FinaleCompleted"))))), TEXT("then")), Original);
}

void Build()
{
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("PresentFinale")))
 {
  auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
  FrameWindows(Scene);
  ConnectReportArrival(S);
  for (auto* BP : {Scene, S.Manager}) { Compile(BP); Save(BP); }
  UE_LOG(LogTemp, Display, TEXT("STORY FINALE COMPLETE"));
  return;
 }
 const auto Lyrics = Cues();
 auto* Scene = MakeScene();
 DeclareProgress(S, Scene);
 MenuLayers(S);
 TerminalPages(S);
 SceneGeometry(Scene);
 SceneInstrument(S, Scene);
 RegisterScene(S, Scene);
 ProgressPersistence(S);
 TapeAndCaptions(S, Lyrics);
 DiscoverT2(S);
 SelectAndListen(S);
 ConnectReportArrival(S);
 SelectEnding(S);
 SuppressAfterOFF(S);
 EndingCameras(S, Scene, Lyrics);
 ConnectWidgets(S);
 for (auto* BP : {Scene, S.Checkpoint, S.Manager, S.Radio, S.Deck, S.Monitor, static_cast<UBlueprint*>(S.Screen), static_cast<UBlueprint*>(S.Menu)}) Compile(BP);
 for (auto* BP : {Scene, S.Checkpoint, S.Manager, S.Radio, S.Deck, S.Monitor, static_cast<UBlueprint*>(S.Screen), static_cast<UBlueprint*>(S.Menu)}) Save(BP);
 UE_LOG(LogTemp, Display, TEXT("STORY FINALE COMPLETE"));
}
}
