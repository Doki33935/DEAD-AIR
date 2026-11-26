namespace StationRevision {

constexpr const TCHAR* SpeechFlags[] = {
 TEXT("StoryReceiptPlayed"), TEXT("StorySOSPending"), TEXT("StorySOSThoughtHeard"), TEXT("StoryT1ThoughtHeard")
};

void DeclareSpeech(const FStoryAssets& S)
{
 for (auto* BP : {S.Manager, S.Checkpoint})
  for (const auto* Flag : SpeechFlags)
   Variable(BP, Flag, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 for (const auto* Time : {TEXT("StoryArchiveT1Started"), TEXT("StoryThoughtUntil")})
  Variable(S.Manager, Time, StationBuild::Real(), TEXT("0"));
 for (const auto* Caption : {TEXT("StoryArchiveCaption"), TEXT("StoryThoughtCaption")})
  Variable(S.Manager, Caption, Type(UEdGraphSchema_K2::PC_Text), TEXT(""));
 Variable(S.Manager, TEXT("StoryArchiveT1Active"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Declare(S.Manager, {TEXT("QueueStationSOS"), TEXT("StartStationSOS"), TEXT("PlayStationReceipt"),
  TEXT("ReplayStationSignal"), TEXT("ThoughtAfterSOS"), TEXT("ThoughtAfterTX"), TEXT("RefreshStorySpeech")});
 Compile(S.Checkpoint);
}

void ConnectTimer(UEdGraph* G, UK2Node_CallFunction* Timer, const TCHAR* Function)
{
 Link(Self(G), Pin(Timer, TEXT("Object")));
 Def(Timer, TEXT("FunctionName"), Function);
}

void SaveSpeech(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* SaveInbox = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 auto* Exec = UnlinkInput(SaveInbox);
 for (const auto* Flag : SpeechFlags)
  Put(G, Exec, S.Checkpoint->GeneratedClass, Flag, V(G, TEXT("Data")), V(G, Flag));
 Link(Exec, SaveInbox);

 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  G = Graph(S.Manager, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  const bool Restoring = FCString::Strcmp(Name, TEXT("RestoreWorkstation")) == 0;
  ConnectTimer(G, Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer")), TEXT("StartStationSOS"));
  for (const auto* Flag : SpeechFlags)
   Assign(G, Exec, Flag, Restoring ? Ext(G, S.Checkpoint->GeneratedClass, Flag, V(G, TEXT("Data"))) : nullptr,
    Restoring ? nullptr : TEXT("false"));
  Assign(G, Exec, TEXT("StoryArchiveT1Active"), nullptr, TEXT("false"));
  Assign(G, Exec, TEXT("StoryArchiveCaption"), Text(G, String(G, TEXT(""))));
  Assign(G, Exec, TEXT("StoryThoughtUntil"), nullptr, TEXT("0"));
  Link(Exec, Tail);
 }
}

void PlayThought(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Clip, const TCHAR* Caption)
{
 Play2D(G, Exec, Clip);
 Assign(G, Exec, TEXT("StoryThoughtCaption"), Text(G, String(G, Caption)));
 Assign(G, Exec, TEXT("StoryThoughtUntil"), Op(G, TEXT("Add_DoubleDouble"), WorldSeconds(G),
  nullptr, *FString::SanitizeFloat(FMath::Max(2.0f, Sound(Clip)->Duration + .25f))));
}

bool MigrateReceipt(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 auto* Receipt = LatestShiftIntegration::FindStore(G, TEXT("StoryReceiptPlayed"));
 auto* Value = Pin(Receipt, TEXT("StoryReceiptPlayed"));
 check(Value->LinkedTo.Num() == 1);
 if (!Cast<UK2Node_VariableGet>(Value->LinkedTo[0]->GetOwningNode())) return false;
 auto* SavedReceipt = UnlinkInput(Value);
 auto* SavedCheckpoint = V(G, TEXT("Data"));
 auto* Complete = Ext(G, S.Checkpoint->GeneratedClass, TEXT("isShiftComplete"), SavedCheckpoint);
 auto* Shift = Ext(G, S.Checkpoint->GeneratedClass, TEXT("CurrentShift"), SavedCheckpoint);
 Link(Or(G, SavedReceipt, Or(G, Complete, Not(G, Eq(G, Shift, TEXT("0"))))), Value);
 return true;
}

void SignalSchedule(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("QueueStationSOS"), Exec);
 auto* Running = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_IsTimerActive"));
 ConnectTimer(G, Running, TEXT("StartStationSOS"));
 auto* CanQueue = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")), Not(G, V(G, TEXT("StorySOS"))));
 Exec = Pin(Branch(G, Exec, And(G, CanQueue, Not(G, Pin(Running, TEXT("ReturnValue"))))), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSPending"), nullptr, TEXT("true"));
 auto* Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 ConnectTimer(G, Timer, TEXT("StartStationSOS"));
 Def(Timer, TEXT("Time"), TEXT("6"));

 G = Reset(S.Manager, TEXT("StartStationSOS"), Exec);
 auto* Start = And(G, V(G, TEXT("StorySOSPending")), Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")));
 Exec = Pin(Branch(G, Exec, And(G, Start, Valid(G, V(G, TEXT("Radio"))))), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSPending"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StorySOS"), nullptr, TEXT("true"));
 PlayProgram(S, G, Exec, TEXT("ClimberSOS"), TEXT("153450"));
 Notice(G, Exec, TEXT("Входящий вызов на 153,450 МГц. Сохраните его через «Записи»."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Reset(S.Manager, TEXT("PlayStationReceipt"), Exec);
 Exec = Pin(Branch(G, Exec, Not(G, V(G, TEXT("StoryReceiptPlayed")))), TEXT("then"));
 Assign(G, Exec, TEXT("StoryReceiptPlayed"), nullptr, TEXT("true"));
 PlayThought(G, Exec, TEXT("HeroAck"), TEXT("[Я] Пост принял."));
 PlayProgram(S, G, Exec, TEXT("BaseReceipt"), TEXT("153450"));

 G = Reset(S.Manager, TEXT("ReplayStationSignal"), Exec);
 auto* SOS = Branch(G, Exec, V(G, TEXT("StorySOS")));
 Exec = Pin(Branch(G, Pin(SOS, TEXT("then")), Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0"))), TEXT("then"));
 PlayProgram(S, G, Exec, TEXT("ClimberSOS"), TEXT("153450"));
 Exec = Pin(SOS, TEXT("else"));
 Invoke(S.Manager, G, Exec, TEXT("SyncStoryProgram"));

 G = Graph(S.Manager, TEXT("SyncStoryProgram"));
 for (UEdGraphNode* Node : G->Nodes)
  if (auto* CallNode = Cast<UK2Node_CallFunction>(Node); CallNode && CallNode->GetFunctionName() == TEXT("SetStoryProgram"))
  {
   auto* Clip = Pin(CallNode, TEXT("Clip"));
   if (Clip->DefaultObject != Sound(TEXT("BaseReceipt")) && Clip->DefaultObject != Sound(TEXT("ClimberSOS"))) continue;
   Clip->DefaultObject = nullptr;
   Def(CallNode, TEXT("Duration"), TEXT("1"));
   Def(CallNode, TEXT("CaptionKey"), TEXT("Silence_"));
  }
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Pending = Branch(G, Exec, V(G, TEXT("StorySOSPending")));
 Exec = Pin(Pending, TEXT("then"));
 Invoke(S.Manager, G, Exec, TEXT("QueueStationSOS"));
 Link(Exec, Tail);
 Link(Pin(Pending, TEXT("else")), Tail);

 for (const auto* Clip : {TEXT("BaseReceipt"), TEXT("ClimberSOS")})
 {
  auto* Wave = Sound(Clip);
  Wave->bLooping = false;
  Save(Wave);
 }
}

void SpeechReports(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("InitializeReport"));
 auto* Ack = LatestShiftIntegration::FindCall(G, TEXT("PlaySound2D"));
 auto* ReceiptSync = CastChecked<UK2Node_CallFunction>(Pin(Ack, TEXT("then"))->LinkedTo[0]->GetOwningNode());
 auto* Manager = Pin(ReceiptSync, TEXT("self"))->LinkedTo[0];
 auto* Tail = Pin(ReceiptSync, TEXT("then"))->LinkedTo[0];
 auto* Exec = UnlinkInput(Pin(Ack, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Monitor, Ack, true);
 FBlueprintEditorUtils::RemoveNode(S.Monitor, ReceiptSync, true);
 CallTo(G, Exec, S.Manager, TEXT("PlayStationReceipt"), Manager);
 Link(Exec, Tail);

 auto* SetSOS = LatestShiftIntegration::FindStore(G, TEXT("StorySOS"));
 auto* Accepted = CastChecked<UK2Node_IfThenElse>(Pin(SetSOS, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 auto* Condition = Pin(Accepted, TEXT("Condition"));
 auto* Pending = Ext(G, S.Manager->GeneratedClass, TEXT("StorySOSPending"), Manager);
 Link(And(G, UnlinkInput(Condition), Not(G, Pending)), Condition);
 // A duplicate submission while the call is pending keeps the accepted report.
 auto* Recheck = Pin(Accepted, TEXT("else"))->LinkedTo[0];
 Exec = UnlinkInput(Recheck);
 Link(Pin(Branch(G, Exec, Pending), TEXT("else")), Recheck);
 auto* Repeat = Pin(SetSOS, TEXT("then"))->LinkedTo[0];
 auto* ReportSync = CastChecked<UK2Node_CallFunction>(Pin(Repeat->GetOwningNode(), TEXT("then"))->LinkedTo[0]->GetOwningNode());
 Tail = Pin(ReportSync, TEXT("then"))->LinkedTo[0];
 Exec = UnlinkInput(Pin(SetSOS, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Monitor, SetSOS, true);
 Link(Exec, Repeat);
 Exec = UnlinkInput(Pin(ReportSync, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Monitor, ReportSync, true);
 CallTo(G, Exec, S.Manager, TEXT("QueueStationSOS"), Manager);
 Link(Exec, Tail);
 BlueprintReadability::Layout(*G);
}

void ArchiveSpeech(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("ThoughtAfterSOS"), Exec);
 auto* First = And(G, V(G, TEXT("StorySOSCaptured")), Not(G, V(G, TEXT("StorySOSThoughtHeard"))));
 Exec = Pin(Branch(G, Exec, First), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSThoughtHeard"), nullptr, TEXT("true"));
 PlayThought(G, Exec, TEXT("ThoughtSOS"), TEXT("[Я] Если это правда, они всё ещё там."));

 G = Reset(S.Manager, TEXT("ThoughtAfterTX"), Exec);
 PlayThought(G, Exec, TEXT("ThoughtTX"), TEXT("[Я] Этой кассеты здесь не было."));
 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* OldTX = LatestShiftIntegration::FindCall(G, TEXT("PlaySound2D"));
 auto* Tail = Pin(OldTX, TEXT("then"))->LinkedTo[0];
 Exec = UnlinkInput(Pin(OldTX, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Manager, OldTX, true);
 Invoke(S.Manager, G, Exec, TEXT("ThoughtAfterTX"));
 Link(Exec, Tail);

 G = Reset(S.Manager, TEXT("RefreshStorySpeech"), Exec);
 Exec = Pin(Branch(G, Exec, V(G, TEXT("StoryArchiveT1Active"))), TEXT("then"));
 auto* Audio = V(G, TEXT("StoryArchiveAudio"));
 auto* IsPlaying = Call(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"));
 Link(Audio, Pin(IsPlaying, TEXT("self")));
 auto* Wave = Call(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"));
 Link(Ext(G, UAudioComponent::StaticClass(), TEXT("Sound"), Audio), Pin(Wave, TEXT("A")));
 Pin(Wave, TEXT("B"))->DefaultObject = Sound(TEXT("TapeT1Forward"));
 auto* IsListening = And(G, Pin(IsPlaying, TEXT("ReturnValue")), Pin(Wave, TEXT("ReturnValue")));
 auto* ValidAudio = Branch(G, Exec, Valid(G, Audio));
 auto* Listening = Branch(G, Pin(ValidAudio, TEXT("then")), IsListening);
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StoryArchiveT1Started")));
 struct FCaption { const TCHAR* Start; const TCHAR* End; const TCHAR* Line; };
 constexpr FCaption Lines[] = {
  {TEXT("4.25"), TEXT("10.82"), TEXT("[Предшественник] Ночью в помехах кто-то дышит. Я снимаю наушники, перестаёт. Надеваю, снова.")},
  {TEXT("11.35"), TEXT("16.41"), TEXT("[Предшественник] Вчера радио позвало меня моим голосом. Я стоял у окна. Рот был закрыт.")},
  {TEXT("16.92"), TEXT("20.56"), TEXT("[Предшественник] Тарелка опять смотрит на перевал. Я её туда не поворачивал.")},
  {TEXT("23.716"), TEXT("25.388"), TEXT("[Предшественник] Там кто-то есть.")},
  {TEXT("26.108"), TEXT("27.775"), TEXT("[Голос из радио] Там кто-то есть.")},
  {TEXT("28.395"), TEXT("29.701"), TEXT("[Предшественник] Это не я.")}
 };
 auto* NoCaption = String(G, TEXT(""));
 auto* Caption = NoCaption;
 for (const auto& Line : Lines)
 {
  auto* Started = Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, Line.Start);
  auto* NotEnded = Op(G, TEXT("Less_DoubleDouble"), Elapsed, nullptr, Line.End);
  auto* Choice = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Def(Choice, TEXT("A"), Line.Line);
  Link(Caption, Pin(Choice, TEXT("B")));
  Link(And(G, Started, NotEnded), Pin(Choice, TEXT("bPickA")));
  Caption = Pin(Choice, TEXT("ReturnValue"));
 }
 Exec = Pin(Listening, TEXT("then"));
 Assign(G, Exec, TEXT("StoryArchiveCaption"), Text(G, Caption));
 // Both becoming invalid on natural completion and explicit Stop clear the caption.
 auto* Clear = Set(G, TEXT("StoryArchiveT1Active"));
 Def(Clear, TEXT("StoryArchiveT1Active"), TEXT("false"));
 Link(Pin(Listening, TEXT("else")), Pin(Clear, TEXT("execute")));
 Link(Pin(ValidAudio, TEXT("else")), Pin(Clear, TEXT("execute")));
 Exec = Pin(Clear, TEXT("then"));
 Assign(G, Exec, TEXT("StoryArchiveCaption"), Text(G, NoCaption));
 const FString End = FString::SanitizeFloat(Sound(TEXT("TapeT1Forward"))->Duration - .25f);
 auto* HeardAll = Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, *End);
 First = And(G, HeardAll, Not(G, V(G, TEXT("StoryT1ThoughtHeard"))));
 Exec = Pin(Branch(G, Exec, First), TEXT("then"));
 Assign(G, Exec, TEXT("StoryT1ThoughtHeard"), nullptr, TEXT("true"));
 PlayThought(G, Exec, TEXT("ThoughtT1"), TEXT("[Я] Кому он ответил?"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Invoke(S.Manager, G, Exec, TEXT("RefreshStorySpeech"));
 Link(Exec, Tail);
}

void SpeechSubtitles(const FStoryAssets& S)
{
 auto* G = Graph(S.Menu, TEXT("ReadSubtitle"));
 UK2Node_IfThenElse* Enabled = nullptr;
 for (UEdGraphNode* Node : G->Nodes)
  if (auto* Read = Cast<UK2Node_VariableGet>(Node); Read && Read->GetVarName() == TEXT("Subtitles"))
   Enabled = CastChecked<UK2Node_IfThenElse>(Pin(Read, TEXT("Subtitles"))->LinkedTo[0]->GetOwningNode());
 check(Enabled);
 UEdGraphPin* Tail = nullptr;
 auto* Exec = After(Pin(Enabled, TEXT("then")), Tail);
 auto* Manager = V(G, TEXT("ManagerReference"));
 auto* Until = Ext(G, S.Manager->GeneratedClass, TEXT("StoryThoughtUntil"), Manager);
 auto* Thought = Branch(G, Exec, Op(G, TEXT("Less_DoubleDouble"), WorldSeconds(G), Until));
 auto* ThoughtText = Ext(G, S.Manager->GeneratedClass, TEXT("StoryThoughtCaption"), Manager);
 const auto TextType = Type(UEdGraphSchema_K2::PC_Text);
 InteractionRefactor::Return(G, Pin(Thought, TEXT("then")), TEXT("ReadSubtitle"), TextType, ThoughtText);
 auto* ArchiveText = Ext(G, S.Manager->GeneratedClass, TEXT("StoryArchiveCaption"), Manager);
 auto* Empty = Call(G, UKismetTextLibrary::StaticClass(), TEXT("TextIsEmpty"));
 Link(ArchiveText, Pin(Empty, TEXT("InText")));
 auto* Archive = Branch(G, Pin(Thought, TEXT("else")), Not(G, Pin(Empty, TEXT("ReturnValue"))));
 InteractionRefactor::Return(G, Pin(Archive, TEXT("then")), TEXT("ReadSubtitle"), TextType, ArchiveText);
 Link(Pin(Archive, TEXT("else")), Tail);

 G = Graph(S.Radio, TEXT("ScanCaption"));
 auto* Caption = LatestShiftIntegration::FindStore(G, TEXT("CurrentCaption"));
 auto* Gate = CastChecked<UK2Node_IfThenElse>(Pin(Caption, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 auto* Condition = Pin(Gate, TEXT("Condition"));
 auto* Playing = Call(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"));
 Link(V(G, TEXT("ReceiverAudio")), Pin(Playing, TEXT("self")));
 Link(And(G, UnlinkInput(Condition), Pin(Playing, TEXT("ReturnValue"))), Condition);
}

void Speech()
{
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("RefreshStorySpeech")))
 {
  if (MigrateReceipt(S)) { Compile(S.Manager); Save(S.Manager); }
  return;
 }
 DeclareSpeech(S);
 SaveSpeech(S);
 MigrateReceipt(S);
 SignalSchedule(S);
 SpeechReports(S);
 ArchiveSpeech(S);
 SpeechSubtitles(S);
 StoryRecording(S, true, true);
 ArchiveActions(S, true);
 UpdateVoiceCaptions(true);
 InstrumentRuntimePolish::TapeCaptions(S.Deck);
 UpdateTapeData(true);
 for (auto* BP : {S.Checkpoint, S.Radio, S.Deck, S.Manager, S.Monitor, static_cast<UBlueprint*>(S.Menu)}) Compile(BP);
 for (auto* BP : {S.Checkpoint, S.Radio, S.Deck, S.Manager, S.Monitor, static_cast<UBlueprint*>(S.Menu)}) Save(BP);
 UE_LOG(LogTemp, Display, TEXT("STATION SPEECH COMPLETE"));
}
}
