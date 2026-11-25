// These editor routines extend the existing story Blueprints in place.
constexpr const TCHAR* SecondFlags[] = {TEXT("StoryDispatch"), TEXT("StoryReservePassed"), TEXT("StoryTXActive"),
 TEXT("StoryTXReady"), TEXT("StoryTXCaptured")};

UEdGraphPin* SecondField(const FStoryAssets& S, UEdGraph* G, UEdGraphPin* Manager, const TCHAR* Name)
{
 return Ext(G, S.Manager->GeneratedClass, Name, Manager);
}

UEdGraphPin* WorldSeconds(UEdGraph* G)
{
 return Pin(Call(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")), TEXT("ReturnValue"));
}

void DeclareSecondShift(const FStoryAssets& S)
{
 for (auto* Blueprint : {S.Manager, S.Checkpoint})
 {
  for (auto* Field : SecondFlags) Variable(Blueprint, Field, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
  Variable(Blueprint, TEXT("StorySOSDecision"), Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 }
 Variable(S.Manager, TEXT("StoryTrainingQueued"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Manager, TEXT("StoryTapePrepareStarted"), StationBuild::Real(), TEXT("0"));
 Variable(S.Manager, TEXT("StoryTXWriteStarted"), StationBuild::Real(), TEXT("0"));
 Variable(S.Deck, TEXT("StoryTXWriting"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Deck, TEXT("StoryTrainingAssist"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 TerminalIntegration::Function(S.Manager, TEXT("ChooseStorySOS"), {{TEXT("Decision"), Type(UEdGraphSchema_K2::PC_Int)}});
 TerminalIntegration::Function(S.Manager, TEXT("SubmitStoryReserve"), {{TEXT("Code"), Type(UEdGraphSchema_K2::PC_String)}});
 Declare(S.Manager, {TEXT("StartStoryTX"), TEXT("AdvanceStoryTX"), TEXT("QueueTrainingTape"), TEXT("AdvanceTrainingTape"), TEXT("ListenStoryTX")});
 Compile(S.Checkpoint);
 Compile(S.Deck);
}

void SaveSecondShift(const FStoryAssets& S)
{
 constexpr auto* Decision = TEXT("StorySOSDecision");
 auto* G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 for (auto* Field : SecondFlags) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 Put(G, Exec, S.Checkpoint->GeneratedClass, Decision, V(G, TEXT("Data")), V(G, Decision));
 Link(Exec, Sink);

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 UEdGraphPin* Continue = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 for (auto* Field : SecondFlags) Assign(G, Exec, Field, Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))));
 Assign(G, Exec, Decision, Ext(G, S.Checkpoint->GeneratedClass, Decision, V(G, TEXT("Data"))));
 Assign(G, Exec, TEXT("StoryTrainingQueued"), nullptr, TEXT("false"));
 auto* ClearTX = Branch(G, Exec, Valid(G, V(G, TEXT("DeckReference"))));
 Exec = Pin(ClearTX, TEXT("then"));
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("StoryTXWriting"), V(G, TEXT("DeckReference")), nullptr, TEXT("false"));
 Link(Exec, Continue);
 Link(Pin(ClearTX, TEXT("else")), Continue);
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
  if (auto* Write = Cast<UK2Node_VariableSet>(Item); Write && Write->GetVarName() == TEXT("TapeID"))
  {
   auto* Slot = Pin(Write, TEXT("TapeID"));
   const FString Old = Slot->DefaultValue;
   auto* ToName = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
   Link(LabelChoice(G, V(G, TEXT("StoryTXActive")), TEXT("StoryTX"), *Old), Pin(ToName, TEXT("InString")));
   Link(Pin(ToName, TEXT("ReturnValue")), Slot);
  }

 G = Graph(S.Manager, TEXT("ResetDeskExtras"));
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 for (auto* Field : SecondFlags) Assign(G, Exec, Field, nullptr, TEXT("false"));
 Assign(G, Exec, Decision, nullptr, TEXT("0"));
 Link(Exec, Continue);

}

void SafeTXTransportCheckpoint(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("CaptureWorkstation"));
 auto* TXIsWriting = And(G, V(G, TEXT("StoryTXActive")), Not(G, V(G, TEXT("StoryTXReady"))));
 for (const auto* Field : {TEXT("DeckPlaying"), TEXT("DeckPaused"), TEXT("TapeTransport"), TEXT("TapeLatchedButton")})
 {
  auto* Store = LatestShiftIntegration::FindStore(G, Field, false);
  if (!Store) continue;
  auto* Input = Pin(Store, Field);
  if (Input->LinkedTo.IsEmpty()) continue;
  auto* Previous = UnlinkInput(Input);
  if (Input->PinType.PinCategory == UEdGraphSchema_K2::PC_Boolean)
   Link(And(G, Previous, Not(G, TXIsWriting)), Input);
  else
  {
   auto* Mode = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"));
   Link(TXIsWriting, Pin(Mode, TEXT("bPickA")));
   Link(Previous, Pin(Mode, TEXT("B")));
   Link(Pin(Mode, TEXT("ReturnValue")), Input);
  }
 }
}

void ProgramSecondShift(const FStoryAssets& S)
{
 UpdateFrequency(TEXT("BaseReserve"), 153500, .68);
 auto* G = Graph(S.Manager, TEXT("SyncStoryProgram"));
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Active = Branch(G, Exec, V(G, TEXT("StoryTXActive")));
 auto* Ready = Branch(G, Pin(Active, TEXT("then")), V(G, TEXT("StoryTXReady")));
 Exec = Pin(Ready, TEXT("else"));
 Invoke(S.Manager, G, Exec, TEXT("StartStoryTX"));
 Exec = Pin(Ready, TEXT("then"));
 PlayProgram(S, G, Exec, nullptr, TEXT("153450"));
 auto* Reserve = Branch(G, Pin(Active, TEXT("else")), Not(G, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0"))));
 Link(Pin(Reserve, TEXT("else")), Original);
 Exec = Pin(Reserve, TEXT("then"));
 PlayProgram(S, G, Exec, TEXT("BaseReserve"), TEXT("153500"));

 G = Graph(S.Radio, TEXT("UpdateAudioLevel"));
 auto* Volume = LatestShiftIntegration::FindCall(G, TEXT("SetVolumeMultiplier"));
 auto* Input = Pin(Volume, TEXT("NewVolumeMultiplier"));
 auto* Previous = UnlinkInput(Input);
 auto* IsReserve = Op(G, TEXT("Less_DoubleDouble"),
  Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("StoryFrequency")), nullptr, TEXT("153500"))), nullptr, TEXT("1"));
 auto* VoiceFactor = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
 Link(IsReserve, Pin(VoiceFactor, TEXT("bPickA")));
 Def(VoiceFactor, TEXT("B"), TEXT("1"));
 auto* Filter = Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("Filter")), nullptr, TEXT("0.42"));
 Link(Clamp(G, Op(G, TEXT("Multiply_DoubleDouble"), Filter, nullptr, TEXT("6")), TEXT(".02"), TEXT("1")), Pin(VoiceFactor, TEXT("A")));
 Link(Op(G, TEXT("Multiply_DoubleDouble"), Previous, Pin(VoiceFactor, TEXT("ReturnValue"))), Input);

 G = Graph(S.Radio, TEXT("ScanCaption"));
 auto* Found = LatestShiftIntegration::FindStore(G, TEXT("CurrentCaption"));
 auto* Gate = CastChecked<UK2Node_IfThenElse>(Pin(Found, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 auto* Condition = Pin(Gate, TEXT("Condition"));
 auto* Filtered = Op(G, TEXT("GreaterEqual_DoubleDouble"), V(G, TEXT("Filter")), nullptr, TEXT(".55"));
 auto* ReserveFrequency = Op(G, TEXT("Less_DoubleDouble"),
  Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("StoryFrequency")), nullptr, TEXT("153500"))), nullptr, TEXT("1"));
 Link(And(G, UnlinkInput(Condition), Or(G, Not(G, ReserveFrequency), Filtered)), Condition);
}

void ChooseSOS(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("ChooseStorySOS"), Exec);
 auto* Selection = Pin(Entry(G), TEXT("Decision"));
 auto* Allowed = Or(G, Eq(G, Selection, TEXT("1")), Or(G, Eq(G, Selection, TEXT("2")), Eq(G, Selection, TEXT("3"))));
 auto* Pending = And(G, V(G, TEXT("StorySOSCaptured")), Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0")));
 Exec = Pin(Branch(G, Exec, And(G, Allowed, Pending)), TEXT("then"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSDecision"), Selection);
 auto* Dispatch = Branch(G, Exec, Eq(G, Selection, TEXT("2")));
 auto* Delegate = Pin(Dispatch, TEXT("then"));
 auto* Coin = Call(G, UKismetMathLibrary::StaticClass(), TEXT("RandomBool"));
 Assign(G, Delegate, TEXT("StoryDispatch"), Pin(Coin, TEXT("ReturnValue")));
 auto* Direct = Pin(Dispatch, TEXT("else"));
 Assign(G, Direct, TEXT("StoryDispatch"), Eq(G, Selection, TEXT("1")));
 auto* Report = Branch(G, Direct, Eq(G, Selection, TEXT("3")));
 Link(Delegate, Pin(Report, TEXT("execute")));
 auto* Local = Pin(Report, TEXT("then"));
 Notice(G, Local, TEXT("SOS сохранён в местном журнале."));
 auto* Sent = Pin(Report, TEXT("else"));
 Letter(S, G, Sent, Monitor, TEXT("Вызов получен"), TEXT("Запись вызова приложена к обращению. База подтверждает доставку."));
 Notice(G, Sent, TEXT("Обращение с записью SOS доставлено."));
 auto* Join = Call(G, S.Manager->SkeletonGeneratedClass, TEXT("SyncStoryProgram"));
 Link(Local, Pin(Join, TEXT("execute")));
 Link(Sent, Pin(Join, TEXT("execute")));
 Exec = Pin(Join, TEXT("then"));
 Letter(S, G, Exec, Monitor, TEXT("Проверка резерва"), TEXT("Проверьте резервный канал 153,500 МГц. Поднимите фильтр речи до разборчивости сигнала и отправьте услышанную группу из «Журнала»."));
 NotifyPC(G, Exec, Monitor);
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));
}

void ManagePhysicalTX(const FStoryAssets& S)
{
 auto DeckState = [&](UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Name, const TCHAR* Value)
 {
  Put(G, Exec, S.Deck->GeneratedClass, Name, V(G, TEXT("DeckReference")), nullptr, Value);
 };
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("StartStoryTX"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto* Writing = Ext(G, S.Deck->GeneratedClass, TEXT("StoryTXWriting"), Deck);
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Deck), And(G, Not(G, Writing), Not(G, V(G, TEXT("StoryTXReady")))))), TEXT("then"));
 Assign(G, Exec, TEXT("StoryTXActive"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StoryTXWriteStarted"), WorldSeconds(G));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 ChangeTape(S, G, Exec, TEXT("StoryTX"));
 auto* HasTape = Branch(G, Exec, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck));
 auto* Load = Pin(HasTape, TEXT("else"));
 CallTo(G, Load, S.Deck, TEXT("InsertTape"), Deck);
 Exec = Pin(HasTape, TEXT("then"));
 auto* IsSeated = Branch(G, Exec, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck));
 Link(Load, Pin(IsSeated, TEXT("execute")));
 Exec = Pin(IsSeated, TEXT("then"));
 DeckState(G, Exec, TEXT("PositionSeconds"), TEXT("0"));
 DeckState(G, Exec, TEXT("StoryTXWriting"), TEXT("true"));
 DeckState(G, Exec, TEXT("Playing"), TEXT("true"));
 DeckState(G, Exec, TEXT("TransportMode"), TEXT("1"));
 DeckState(G, Exec, TEXT("LatchedButton"), TEXT("5"));
 CallTo(G, Exec, S.Deck, TEXT("UpdateDeckKeyLighting"), Deck);
 auto* Radio = V(G, TEXT("Radio"));
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("Powered"), Radio, nullptr, TEXT("true"));
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("FineFrequencyKHz"), Radio, nullptr, TEXT("153450"));
 PlayProgram(S, G, Exec, TEXT("NightTX"), TEXT("153450"));
 CallTo(G, Exec, S.Radio, TEXT("RefreshReception"), Radio);
 CallTo(G, Exec, S.Radio, TEXT("UpdatePresentation"), Radio);
 Notice(G, Exec, TEXT("Дека записывает входящий сигнал на TX. Подождите, пока погаснет REC."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Reset(S.Manager, TEXT("AdvanceStoryTX"), Exec);
 Deck = V(G, TEXT("DeckReference"));
 Exec = Pin(Branch(G, Exec, And(G, And(G, V(G, TEXT("StoryTXActive")), Not(G, V(G, TEXT("StoryTXReady")))),
  Ext(G, S.Deck->GeneratedClass, TEXT("StoryTXWriting"), Deck))), TEXT("then"));
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StoryTXWriteStarted")));
 const auto Duration = FString::SanitizeFloat(Sound(TEXT("NightTX"))->Duration);
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("PositionSeconds"), Deck, Clamp(G, Elapsed, TEXT("0"), *Duration));
 Exec = Pin(Branch(G, Exec, Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, *Duration)), TEXT("then"));
 DeckState(G, Exec, TEXT("StoryTXWriting"), TEXT("false"));
 DeckState(G, Exec, TEXT("Playing"), TEXT("false"));
 DeckState(G, Exec, TEXT("TransportMode"), TEXT("0"));
 DeckState(G, Exec, TEXT("LatchedButton"), TEXT("0"));
 DeckState(G, Exec, TEXT("PositionSeconds"), TEXT("0"));
 Assign(G, Exec, TEXT("StoryTXReady"), nullptr, TEXT("true"));
 CallTo(G, Exec, S.Deck, TEXT("UpdateDeckKeyLighting"), Deck);
 Play2D(G, Exec, TEXT("ThoughtTX"));
 Notice(G, Exec, TEXT("TX в деке. Для прослушивания нажмите PLAY. Для копии сначала выберите «Источник: кассета» и «Запись» на ПК."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 for (const auto* Name : {TEXT("DeckPlay"), TEXT("DeckStop"), TEXT("DeckFastForward"), TEXT("DeckRewind"), TEXT("BeginCassetteEject"), TEXT("EjectTape")})
 {
  G = Graph(S.Deck, Name);
  UEdGraphPin* Original = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  Link(Pin(Branch(G, Exec, Not(G, V(G, TEXT("StoryTXWriting")))), TEXT("then")), Original);
 }
 G = Reset(S.Deck, TEXT("DeckRecord"), Exec);
 auto* Idle = And(G, Not(G, V(G, TEXT("StoryTXWriting"))), Not(G, V(G, TEXT("CassetteMoving"))));
 Exec = Pin(Branch(G, Exec, Idle), TEXT("then"));
 Assign(G, Exec, TEXT("StatusText"), Text(G, LabelChoice(G, V(G, TEXT("HasCassette")),
  TEXT("Эта лента защищена. Для цифровой копии используйте «Записи» на ПК."), TEXT("Дека пуста."))));
}

void TrainingTapeFunctions(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("QueueTrainingTape"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto* Training = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), Not(G, V(G, TEXT("StoryT0Captured"))));
 auto* Night = And(G, V(G, TEXT("StoryTXReady")), Not(G, V(G, TEXT("StoryTXCaptured"))));
 auto* Allowed = Or(G, Training, Night);
 auto* Idle = Not(G, Or(G, V(G, TEXT("StoryTrainingQueued")), V(G, TEXT("StoryRecording"))));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Deck), And(G, Idle, Allowed))), TEXT("then"));
 Assign(G, Exec, TEXT("StoryTrainingQueued"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StoryTapePrepareStarted"), WorldSeconds(G));
 Assign(G, Exec, TEXT("StorySource"), nullptr, TEXT("0"));
 Notice(G, Exec, TEXT("Дека готовит кассету и начнёт воспроизведение с начала ленты."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 auto* Insert = Branch(G, Exec, Not(G, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck)));
 Exec = Pin(Insert, TEXT("then"));
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("StoryTrainingAssist"), Deck, nullptr, TEXT("true"));
 CallTo(G, Exec, S.Deck, TEXT("BeginCassetteInsert"), Deck);
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("StoryTrainingAssist"), Deck, nullptr, TEXT("false"));

 G = Reset(S.Manager, TEXT("AdvanceTrainingTape"), Exec);
 Deck = V(G, TEXT("DeckReference"));
 Exec = Pin(Branch(G, Exec, V(G, TEXT("StoryTrainingQueued"))), TEXT("then"));
 Exec = Pin(Branch(G, Exec, Not(G, Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), Deck))), TEXT("then"));
 auto* Inserted = Branch(G, Exec, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck));
 auto* Missing = Pin(Inserted, TEXT("else"));
 Assign(G, Missing, TEXT("StoryTrainingQueued"), nullptr, TEXT("false"));
 Notice(G, Missing, TEXT("Кассета в лотке у деки. Вставьте её мышью или попробуйте ещё раз."));
 Invoke(S.Manager, G, Missing, TEXT("RefreshStoryArchive"));
 auto* Transport = Ext(G, S.Deck->GeneratedClass, TEXT("TransportMode"), Deck);
 auto* PrepareTime = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StoryTapePrepareStarted")));
 auto* TimedOut = Op(G, TEXT("GreaterEqual_DoubleDouble"), PrepareTime, nullptr, TEXT("6"));
 auto* Rewinding = Branch(G, Pin(Inserted, TEXT("then")), And(G, Eq(G, Transport, TEXT("3")), Not(G, TimedOut)));
 Exec = Pin(Rewinding, TEXT("else"));
 auto* AtStart = Op(G, TEXT("LessEqual_DoubleDouble"), Ext(G, S.Deck->GeneratedClass, TEXT("PositionSeconds"), Deck), nullptr, TEXT(".06"));
 auto* Prepared = Branch(G, Exec, Or(G, AtStart, TimedOut));
 auto* Rewind = Pin(Prepared, TEXT("else"));
 CallTo(G, Rewind, S.Deck, TEXT("DeckRewind"), Deck);
 Exec = Pin(Prepared, TEXT("then"));
 Assign(G, Exec, TEXT("StoryTrainingQueued"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StorySource"), nullptr, TEXT("0"));
 CallTo(G, Exec, S.Deck, TEXT("DeckStop"), Deck);
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("PositionSeconds"), Deck, nullptr, TEXT("0"));
 Invoke(S.Manager, G, Exec, TEXT("ToggleStoryRecording"));
 CallTo(G, Exec, S.Deck, TEXT("DeckPlay"), Deck);
 Notice(G, Exec, TEXT("ПК копирует кассету. Запись сохранится автоматически после конца ленты."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
}

void TrainingTapeAssist(const FStoryAssets& S)
{
 TrainingTapeFunctions(S);
 auto* G = Graph(S.Deck, TEXT("BeginCassetteInsert"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
  if (auto* Read = Cast<UK2Node_VariableGet>(Item); Read && Read->GetVarName() == TEXT("ControlsEnabled"))
  {
   auto* Output = Pin(Read, TEXT("ControlsEnabled"));
   const auto Consumers = Output->LinkedTo;
   Output->BreakAllPinLinks();
   auto* Access = Or(G, Output, V(G, TEXT("StoryTrainingAssist")));
   for (auto* Consumer : Consumers) Link(Access, Consumer);
  }

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("AdvanceTrainingTape"));
 Invoke(S.Manager, G, Exec, TEXT("AdvanceStoryTX"));
 Link(Exec, Original);
}

void ReserveReportAndRest(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("SubmitStoryReserve"), Exec);
 auto* Phase = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")), Not(G, V(G, TEXT("StoryReservePassed"))));
 Exec = Pin(Branch(G, Exec, Phase), TEXT("then"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 auto* Code = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
 Link(Pin(Entry(G), TEXT("Code")), Pin(Code, TEXT("A")));
 Def(Code, TEXT("B"), TEXT("27")); // The second physical option is labelled 42 for the reserve form.
 auto* Filter = Ext(G, S.Radio->GeneratedClass, TEXT("Filter"), V(G, TEXT("Radio")));
 auto* Audible = And(G, IsTuned(S, G, TEXT("153500")), Op(G, TEXT("GreaterEqual_DoubleDouble"), Filter, nullptr, TEXT(".55")));
 auto* Heard = Branch(G, Exec, Audible);
 auto* NeedTune = Pin(Heard, TEXT("else"));
 Letter(S, G, NeedTune, Monitor, TEXT("Резерв не проверен"), TEXT("Оставьте радио включённым на 153,500 МГц и поднимите фильтр речи, затем отправьте услышанный номер."));
 NotifyPC(G, NeedTune, Monitor);
 auto* Correct = Branch(G, Pin(Heard, TEXT("then")), Pin(Code, TEXT("ReturnValue")));
 auto* Retry = Pin(Correct, TEXT("else"));
 Letter(S, G, Retry, Monitor, TEXT("Повторите проверку резерва"), TEXT("Контрольная группа не совпала. Переслушайте эфир и повторите отчёт."));
 NotifyPC(G, Retry, Monitor);
 Exec = Pin(Correct, TEXT("then"));
 Assign(G, Exec, TEXT("StoryReservePassed"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("isShiftComplete"), nullptr, TEXT("true"));
 Letter(S, G, Exec, Monitor, TEXT("Резерв подтверждён"), TEXT("Последний контроль принят. Извлеките кассету из деки и отдохните до 01:00. Оставайтесь на посту до распоряжения об отключении."));
 NotifyPC(G, Exec, Monitor);
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Graph(S.Monitor, TEXT("InitializeReport"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* Found = Branch(G, Exec, Valid(G, Manager));
 Exec = Pin(Found, TEXT("then"));
 auto* HasDecision = Branch(G, Exec, Not(G, Eq(G, SecondField(S, G, Manager, TEXT("StorySOSDecision")), TEXT("0"))));
 Link(Pin(HasDecision, TEXT("else")), Original);
 Exec = Pin(HasDecision, TEXT("then"));
 auto* Submit = CallTo(G, Exec, S.Manager, TEXT("SubmitStoryReserve"), Manager);
 Link(Pin(Entry(G), TEXT("Code")), Pin(Submit, TEXT("Code")));

 G = Graph(S.Manager, TEXT("WakeStory"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Night = Branch(G, Exec, Eq(G, V(G, TEXT("CurrentShift")), TEXT("2")));
 Link(Pin(Night, TEXT("else")), Original);
 Exec = Pin(Night, TEXT("then"));
 Invoke(S.Manager, G, Exec, TEXT("StartStoryTX"));

 G = Events(S.Bed);
 UEdGraphNode* Gate = LatestShiftIntegration::FindCall(G, TEXT("UpdateScreenFade"));
 while (Gate && !Gate->IsA<UK2Node_IfThenElse>())
 {
  auto* In = Gate->FindPin(TEXT("execute"));
  Gate = In && In->LinkedTo.Num() == 1 ? In->LinkedTo[0]->GetOwningNode() : nullptr;
 }
 check(Gate);
 Manager = V(G, TEXT("ManagerRef"));
 auto Read = [&](const TCHAR* Name) { return SecondField(S, G, Manager, Name); };
 auto* Deck = Read(TEXT("DeckReference"));
 auto* Free = Not(G, Or(G, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck), Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), Deck)));
 auto* Second = Eq(G, Read(TEXT("CurrentShift")), TEXT("1"));
 auto* CanSleep = And(G, Second, And(G, Read(TEXT("StoryReservePassed")), And(G, Free, Not(G, Read(TEXT("StoryResting"))))));
 auto* Condition = Pin(Gate, TEXT("Condition"));
 Link(Or(G, UnlinkInput(Condition), CanSleep), Condition);

 auto* SetHint = CastChecked<UK2Node_VariableSet>(Pin(Gate, TEXT("else"))->LinkedTo[0]->GetOwningNode());
 auto* InText = Pin(SetHint, TEXT("InstrumentHint"));
 auto* OldText = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
 Link(UnlinkInput(InText), Pin(OldText, TEXT("InText")));
 auto Choose = [&](UEdGraphPin* TakeMessage, UEdGraphPin* Message, UEdGraphPin* Fallback)
 {
  auto* Select = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Link(TakeMessage, Pin(Select, TEXT("bPickA")));
  Link(Message, Pin(Select, TEXT("A")));
  Link(Fallback, Pin(Select, TEXT("B")));
  return Pin(Select, TEXT("ReturnValue"));
 };
 auto* Message = LabelChoice(G, Free, TEXT("ЛКМ - Отдохнуть до 01:00"), TEXT("Перед отдыхом извлеките кассету."));
 Message = Choose(Not(G, Read(TEXT("StoryReservePassed"))), String(G, TEXT("Проверьте резерв 153,500 МГц и отправьте отчёт.")), Message);
 Message = Choose(Eq(G, Read(TEXT("StorySOSDecision")), TEXT("0")), String(G, TEXT("Сохраните SOS и выберите действие в «Записях».")), Message);
 Message = Choose(Not(G, Read(TEXT("StorySOS"))), String(G, TEXT("Перешлите сводку с контрольной группой в «Журнале».")), Message);
 Link(Text(G, Choose(Second, Message, Pin(OldText, TEXT("ReturnValue")))), InText);
}

void SecondShiftScreen(const FStoryAssets& S)
{
 constexpr FArchiveButton Buttons[] = {
  {TEXT("StoryTrainingButton"), TEXT("Оцифровать T0"), 614, 260},
  {TEXT("StoryListenTX"), TEXT("Слушать TX"), 614, 328},
  {TEXT("StorySOSHelp"), TEXT("Запросить помощь"), 38, 609},
  {TEXT("StorySOSDelegate"), TEXT("Решение за базой"), 326, 609},
  {TEXT("StorySOSLocal"), TEXT("Оставить в журнале"), 614, 609}
 };
 auto* Page = CastChecked<UCanvasPanel>(S.Screen->WidgetTree->FindWidget(TEXT("RecordsPage")));
 for (const auto& Button : Buttons)
  TerminalIntegration::Button(S.Screen, Page, Button.Name, Button.Label, Button.X, Button.Y, 262, 53, 19)->SetVisibility(ESlateVisibility::Collapsed);
 const auto Labels = ArchiveTree(S);
 ScreenFunctions(S, Labels, true);
 auto* G = Events(S.Screen);
 for (int32 I = 0; I < UE_ARRAY_COUNT(Buttons); ++I)
 {
  auto* Exec = TerminalIntegration::Click(S.Screen, Buttons[I].Name, UButton::StaticClass());
  auto* Manager = Actor(G, Exec, S.Manager);
  Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
  constexpr const TCHAR* Methods[] = {TEXT("QueueTrainingTape"), TEXT("ListenStoryTX"), TEXT("ChooseStorySOS")};
  auto* Action = CallTo(G, Exec, S.Manager, Methods[FMath::Min(I, 2)], Manager);
  if (I >= 2) Def(Action, TEXT("Decision"), FString::FromInt(I - 1));
 }
 UEdGraphPin* Exec;
 G = Reset(S.Manager, TEXT("ListenStoryTX"), Exec);
 auto* Refresh = Call(G, S.Manager->SkeletonGeneratedClass, TEXT("RefreshStoryArchive"));
 LoadArchiveAudio(G, Exec, V(G, TEXT("StoryTXCaptured")), Pin(Refresh, TEXT("execute")), TEXT("NightTX"), TEXT("Сначала оцифруйте кассету TX."));
 Link(Exec, Pin(Refresh, TEXT("execute")));

 G = Graph(S.Monitor, TEXT("InitializeReport"));
 for (UEdGraphNode* Item : G->Nodes)
  if (auto* Mail = Cast<UK2Node_CallFunction>(Item); Mail && Mail->GetFunctionName() == TEXT("AddEmail") &&
      Pin(Mail, TEXT("Title"))->DefaultTextValue.ToString() == TEXT("Кассета T0"))
   Pin(Mail, TEXT("Body"))->DefaultTextValue = FText::FromString(TEXT("На ПК откройте «Записи» и нажмите «Оцифровать T0». Дека сама вставит кассету, при необходимости перемотает её и запустит PLAY. Дождитесь появления T0 в архиве."));
}

void RouteReserveJournal(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("OpenJournal"));
 if (LatestShiftIntegration::FindCall(G, TEXT("CloseReport"), false)) return;
 auto* Exec = Pin(LatestShiftIntegration::FindCall(G, TEXT("RefreshUI")), TEXT("then"));
 const auto Previous = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Invoke(S.Monitor, G, Exec, TEXT("CloseReport"));
 for (auto* Next : Previous) Link(Exec, Next);

 G = Graph(S.Manager, TEXT("ChooseStorySOS"));
 auto* SaveSlot = Pin(LatestShiftIntegration::FindCall(G, TEXT("SaveAuto")), TEXT("execute"));
 Exec = UnlinkInput(SaveSlot);
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryReport"));
 Link(Exec, SaveSlot);
}

void FixSecondShiftRoutes()
{
 const FStoryAssets S;
 RouteReserveJournal(S);
 Variable(S.Manager, TEXT("StoryTapePrepareStarted"), StationBuild::Real(), TEXT("0"));
 Compile(S.Manager);
 StoryRecording(S, true);
 TrainingTapeFunctions(S);
 auto* Button = S.Screen->WidgetTree->FindWidget(TEXT("StoryTrainingButton"));
 CastChecked<UCanvasPanelSlot>(Button->Slot)->SetPosition(FVector2D(614, 260));
 ScreenFunctions(S, ArchiveTree(S), true);
 for (auto* Blueprint : {S.Manager, S.Monitor, static_cast<UBlueprint*>(S.Screen)}) { Compile(Blueprint); Save(Blueprint); }
 UE_LOG(LogTemp, Display, TEXT("STORY SECOND SHIFT ROUTES COMPLETE"));
}

void BuildSecondShift()
{
 const FStoryAssets S;
 check(S.Screen->WidgetTree->FindWidget(TEXT("StoryRecord")));
 if (S.Screen->WidgetTree->FindWidget(TEXT("StoryTrainingButton"))) return;
 DeclareSecondShift(S);
 UpdateTapeData(true);
 UpdateVoiceCaptions(true);
 SaveSecondShift(S);
 SafeTXTransportCheckpoint(S);
 ChooseSOS(S);
 ProgramSecondShift(S);
 ManagePhysicalTX(S);
 TrainingTapeAssist(S);
 StoryRecording(S, true);
 ReserveReportAndRest(S);
 SecondShiftScreen(S);
 RouteReserveJournal(S);
 for (auto* Blueprint : {S.Checkpoint, S.Manager, S.Radio, S.Deck, S.Bed, S.Monitor, static_cast<UBlueprint*>(S.Screen)}) Compile(Blueprint);
 for (auto* Blueprint : {S.Checkpoint, S.Manager, S.Radio, S.Deck, S.Bed, S.Monitor, static_cast<UBlueprint*>(S.Screen)}) Save(Blueprint);
 UE_LOG(LogTemp, Display, TEXT("STORY SECOND SHIFT COMPLETE"));
}
