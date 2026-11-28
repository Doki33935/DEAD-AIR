// Editor authoring for the first rest, the timed brief and the first SOS.
#include "Components/VerticalBoxSlot.h"
#include "K2Node_ExecutionSequence.h"

namespace StoryPilot {
using namespace ReceiverUpgrade;
using LatestShiftIntegration::UnlinkInput;

struct FStoryAssets
{
 static UBlueprint* Receiver()
 {
  auto* Integrated = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_RadioIntegrated"));
  if (Integrated && Integrated->ParentClass == AActor::StaticClass()) return Integrated;
  return LoadObject<UBlueprint>(nullptr, TEXT("/Game/RadioExample/BP_RadioExample"));
 }
 UBlueprint* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 UBlueprint* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 UWidgetBlueprint* Screen = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"));
 UBlueprint* Checkpoint = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_StationCheckpoint"));
 UBlueprint* Bed = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Bed_mechanic/BedBP"));
 UBlueprint* Radio = Receiver();
 UBlueprint* Deck = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_TapeDeckIntegrated"));
 UBlueprint* Cassette = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_CassetteIntegrated"));
 UBlueprint* Controller = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 UBlueprint* Session = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuGameInstance"));
 UWidgetBlueprint* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
};

constexpr const TCHAR* ProgressFlags[] = {
 TEXT("StoryT0Captured"), TEXT("StoryTimerArmed"), TEXT("StoryBriefCaptured"), TEXT("StoryRepeat"),
 TEXT("StorySOS"), TEXT("StorySOSCaptured"), TEXT("StoryT1Selected"), TEXT("StoryT1Captured")
};
constexpr const TCHAR* MailFlags[] = {TEXT("StoryOrdersIssued"), TEXT("StorySleepNoticeIssued")};
constexpr const TCHAR* Settings[] = {TEXT("StorySource"), TEXT("StoryTimerMinute")};

USoundWave* Sound(const TCHAR* Name)
{
 auto* Wave = LoadObject<USoundWave>(nullptr, *(FString(TEXT("/Game/Story/Audio/SW_")) + Name));
 checkf(Wave, TEXT("Missing story audio %s"), Name);
 return Wave;
}

UK2Node_CallFunction* CallTo(UEdGraph* G, UEdGraphPin*& Exec, UBlueprint* TargetClass, const TCHAR* Name, UEdGraphPin* Target)
{
 check(TargetClass && TargetClass->SkeletonGeneratedClass);
 return Flow(G, Exec, TargetClass->SkeletonGeneratedClass, Name, Target);
}

UEdGraphPin* And(UEdGraph* G, UEdGraphPin* A, UEdGraphPin* B) { return Op(G, TEXT("BooleanAND"), A, B); }
UEdGraphPin* Or(UEdGraph* G, UEdGraphPin* A, UEdGraphPin* B) { return Op(G, TEXT("BooleanOR"), A, B); }
UEdGraphPin* Not(UEdGraph* G, UEdGraphPin* A) { return Op(G, TEXT("Not_PreBool"), A); }
UEdGraphPin* Eq(UEdGraph* G, UEdGraphPin* A, const TCHAR* B) { return Op(G, TEXT("EqualEqual_IntInt"), A, nullptr, B); }

UEdGraphPin* Tape(const FStoryAssets& S, UEdGraph* G)
{
 return Ext(G, S.Deck->GeneratedClass, TEXT("CassetteReference"), V(G, TEXT("DeckReference")));
}

UEdGraphPin* After(UEdGraphPin* Exec, UEdGraphPin*& Original)
{
 check(Exec->LinkedTo.Num() == 1);
 Original = Exec->LinkedTo[0];
 Exec->BreakAllPinLinks();
 return Exec;
}

UEdGraphPin* Actor(UEdGraph* G, UEdGraphPin*& Exec, UBlueprint* Class)
{
 auto* Find = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"));
 Pin(Find, TEXT("ActorClass"))->DefaultObject = Class->GeneratedClass;
 return MenuBuild::Cast(G, Class->GeneratedClass, Pin(Find, TEXT("ReturnValue")))->GetCastResultPin();
}

void Notice(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* TextValue)
{
 Assign(G, Exec, TEXT("StoryStatus"), Text(G, String(G, TextValue)));
}

void Letter(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Monitor, const TCHAR* Subject, const TCHAR* Body)
{
 auto* Add = CallTo(G, Exec, S.Monitor, TEXT("AddEmail"), Monitor);
 if (auto* Page = Add->FindPin(TEXT("Page"))) Schema->TrySetDefaultValue(*Page, TEXT("1"));
 Pin(Add, TEXT("Title"))->DefaultTextValue = FText::FromString(Subject);
 Pin(Add, TEXT("Sender"))->DefaultTextValue = FText::FromString(TEXT("База"));
 Pin(Add, TEXT("Body"))->DefaultTextValue = FText::FromString(Body);
}

void Play2D(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Clip)
{
 auto* Play = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySound2D"));
 Pin(Play, TEXT("Sound"))->DefaultObject = Sound(Clip);
}

void NotifyPC(UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Monitor)
{
 auto* Location = Call(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
 Link(Monitor, Pin(Location, TEXT("self")));
 auto* Play = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"));
 Pin(Play, TEXT("Sound"))->DefaultObject = Sound(TEXT("NightMail"));
 Link(Pin(Location, TEXT("ReturnValue")), Pin(Play, TEXT("Location")));
}

UEdGraphPin* IsTuned(const FStoryAssets& S, UEdGraph* G, const TCHAR* Channel)
{
 auto* Rx = V(G, TEXT("Radio"));
 auto* Difference = Op(G, TEXT("Subtract_DoubleDouble"), Ext(G, S.Radio->GeneratedClass, TEXT("FineFrequencyKHz"), Rx), nullptr, Channel);
 return And(G, Ext(G, S.Radio->GeneratedClass, TEXT("Powered"), Rx),
  Op(G, TEXT("LessEqual_DoubleDouble"), Abs(G, Difference), nullptr, TEXT("1.4")));
}

void DefineProgram(const FStoryAssets& S)
{
 Variable(S.Radio, TEXT("StoryFrequency"), StationBuild::Real(), TEXT("153450"));
 Variable(S.Radio, TEXT("StoryCaptionProgram"), Type(UEdGraphSchema_K2::PC_String), TEXT("BaseControl_"));
 auto SoundType = Type(UEdGraphSchema_K2::PC_Object, USoundBase::StaticClass());
 TerminalIntegration::Function(S.Radio, TEXT("SetStoryProgram"), {
  {TEXT("Clip"), SoundType}, {TEXT("Channel"), StationBuild::Real()}, {TEXT("Duration"), StationBuild::Real()},
  {TEXT("CaptionKey"), Type(UEdGraphSchema_K2::PC_String)}
 });
 UEdGraphPin* Exec;
 auto* G = Reset(S.Radio, TEXT("SetStoryProgram"), Exec);
 Assign(G, Exec, TEXT("StoryFrequency"), Pin(Entry(G), TEXT("Channel")));
 Assign(G, Exec, TEXT("SignalClip"), Pin(Entry(G), TEXT("Clip")));
 Assign(G, Exec, TEXT("StoryCaptionProgram"), Pin(Entry(G), TEXT("CaptionKey")));
 Assign(G, Exec, TEXT("BroadcastDuration"), Pin(Entry(G), TEXT("Duration")));
 Assign(G, Exec, TEXT("AudioPhase"), nullptr, TEXT("0"));
 Assign(G, Exec, TEXT("HasAudioPhase"), nullptr, TEXT("false"));
 auto* Audio = V(G, TEXT("ReceiverAudio"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Audio);
 auto* SetSound = Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetSound"), Audio);
 Link(V(G, TEXT("SignalClip")), Pin(SetSound, TEXT("NewSound")));
 Exec = Pin(Branch(G, Exec, Valid(G, V(G, TEXT("SignalClip")))), TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), Audio);

 G = Graph(S.Radio, TEXT("UpdateAudioLevel"));
 auto* Volume = LatestShiftIntegration::FindCall(G, TEXT("SetVolumeMultiplier"));
 auto* Value = Pin(Volume, TEXT("NewVolumeMultiplier"));
 auto* Previous = UnlinkInput(Value);
 auto* FrequencyError = Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("FineFrequencyKHz")), V(G, TEXT("StoryFrequency")));
 auto* Gain = Clamp(G, Op(G, TEXT("Subtract_DoubleDouble"), Scalar(G, TEXT("1")),
   Op(G, TEXT("Divide_DoubleDouble"), Abs(G, FrequencyError), nullptr, TEXT("4"))), TEXT("0"), TEXT("1"));
 Link(Op(G, TEXT("Multiply_DoubleDouble"), Previous, Gain), Value);

 G = Graph(S.Radio, TEXT("ScanCaption"));
 auto* Marker = LatestShiftIntegration::FindStore(G, TEXT("CurrentCaption"));
 auto* InRange = CastChecked<UK2Node_IfThenElse>(Pin(Marker, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 auto* Match = Pin(InRange, TEXT("Condition"));
 auto* WithinTime = UnlinkInput(Match);
 auto* RowName = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"));
 Link(ArrayItem(G, V(G, TEXT("CaptionRows")), V(G, TEXT("CaptionIndex"))), Pin(RowName, TEXT("InName")));
 auto* Prefix = Call(G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"));
 Link(Pin(RowName, TEXT("ReturnValue")), Pin(Prefix, TEXT("SourceString")));
 Link(V(G, TEXT("StoryCaptionProgram")), Pin(Prefix, TEXT("InPrefix")));
 auto* Error = Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("FineFrequencyKHz")), V(G, TEXT("StoryFrequency"))));
 auto* Heard = Op(G, TEXT("LessEqual_DoubleDouble"), Error, nullptr, TEXT("1.4"));
 Link(And(G, WithinTime, And(G, Pin(Prefix, TEXT("ReturnValue")), Heard)), Match);
 Compile(S.Radio);
 for (const TCHAR* Name : {TEXT("BaseControl"), TEXT("BaseReceipt"), TEXT("StationBrief"), TEXT("ClimberSOS")})
 {
  auto* Wave = Sound(Name);
  Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
  Save(Wave);
 }
 auto* Defaults = S.Radio->GeneratedClass->GetDefaultObject();
 FindFProperty<FObjectPropertyBase>(Defaults->GetClass(), TEXT("SignalClip"))->SetObjectPropertyValue_InContainer(Defaults, Sound(TEXT("BaseControl")));
 auto* Seconds = FindFProperty<FNumericProperty>(Defaults->GetClass(), TEXT("BroadcastDuration"));
 Seconds->SetFloatingPointPropertyValue(Seconds->ContainerPtrToValuePtr<void>(Defaults), Sound(TEXT("BaseControl"))->Duration);
 Save(S.Radio);
}

void PlayProgram(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Clip, const TCHAR* Hz)
{
 auto* Set = CallTo(G, Exec, S.Radio, TEXT("SetStoryProgram"), V(G, TEXT("Radio")));
 if (Clip) Pin(Set, TEXT("Clip"))->DefaultObject = Sound(Clip);
 Def(Set, TEXT("Channel"), Hz);
 Def(Set, TEXT("Duration"), FString::SanitizeFloat(Clip ? Sound(Clip)->Duration : 1.f));
 Def(Set, TEXT("CaptionKey"), Clip ? FString(Clip) + TEXT("_") : FString(TEXT("Silence_")));
}

void UpdateFrequency(const TCHAR* Name, double Frequency, double Filter)
{
 auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverProfiles"));
 check(Table);
 FStructOnScope Row(Table->GetRowStruct());
 for (TFieldIterator<FNumericProperty> P(Table->GetRowStruct()); P; ++P)
 {
  auto* Field = P->ContainerPtrToValuePtr<void>(Row.GetStructMemory());
  const auto Column = P->GetName();
  if (Column.StartsWith(TEXT("FrequencyKHz_"))) P->SetFloatingPointPropertyValue(Field, Frequency);
  else if (Column.StartsWith(TEXT("IdealFilter_"))) P->SetFloatingPointPropertyValue(Field, Filter);
  else if (Column.StartsWith(TEXT("WidthKHz_"))) P->SetFloatingPointPropertyValue(Field, 3.2);
 }
 Table->AddRow(Name, *reinterpret_cast<FTableRowBase*>(Row.GetStructMemory()));
 Save(Table);
 UE_LOG(LogTemp, Display, TEXT("STORY FREQUENCY %.0f SAVED"), Frequency);
}

void UpdateBriefFrequency() { UpdateFrequency(TEXT("StationBrief"), 153475, .62); }

void UpdateVoiceCaptions(bool SecondShift = false)
{
 auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverCaptions"));
 check(Table);
 const auto* Struct = Table->GetRowStruct();
 struct FCue { const TCHAR* Name; double First, Last; const TCHAR* Words; };
 TArray<FCue> Cues = {
  {TEXT("BaseControl_Call"), .65, 3.16, TEXT("База. Контрольный сеанс.")},
  {TEXT("BaseControl_Check"), 3.56, 10.72, TEXT("Пост, проверка связи. Контрольный номер: двадцать семь. Повторите номер в журнале и передайте отчёт.")},
  {TEXT("BaseReceipt_Ack"), 1.30, 5.58, TEXT("Отчёт получил. До команды на отключение оставайтесь на приёме.")},
  {TEXT("BaseReceipt_Intro"), 6.28, 12.40, TEXT("В прошлую зиму я сам здесь дежурил. Если что-то покажется странным, сообщайте письмом.")},
  {TEXT("StationBrief_Begin"), .30, 6.55, TEXT("Сводка участка. Видимость: двести метров. Линия работает.")},
  {TEXT("StationBrief_Group"), 6.55, 13.86, TEXT("Контрольная группа: Анна. Борис. Три. Семь. Повтор: Анна. Борис. Три. Семь. Конец сводки.")},
  {TEXT("ClimberSOS_Call"), .80, 6.85, TEXT("Пост, приём. Кедр-четыре. Нас трое. Мы у старой опоры. Нужна помощь.")},
  {TEXT("ClimberSOS_Fog"), 6.85, 13.31, TEXT("Из тумана нас зовут. Нашими голосами. Мы стоим рядом. Никто из нас не говорит.")},
  {TEXT("ClimberSOS_Dish"), 14.51, 19.11, TEXT("Она смотрит на нас. Мы ушли ниже, а она опять повернулась.")},
  {TEXT("ClimberSOS_Echo"), 19.71, 21.28, TEXT("Я здесь.")},
  {TEXT("ClimberSOS_End"), 21.78, 29.59, TEXT("Вы слышали? Это не наш. Он идёт между нами. Пришлите кого-нибудь. Только скажите им… пусть не идут на голос.")},
 };
 if (SecondShift) Cues.Append({
  {TEXT("BaseReserve_Test"), 1.0, 5.2, TEXT("Проверка резервного канала. Контрольная группа: четыре, два.")},
  {TEXT("BaseReserve_Group"), 5.2, 10.0, TEXT("Повтор: четыре, два. Результат передайте через терминал.")}
 });
 Table->EmptyTable();
 for (const auto& Cue : Cues)
 {
  FStructOnScope Row(Struct);
  for (TFieldIterator<FProperty> P(Struct); P; ++P)
  {
   auto* Field = P->ContainerPtrToValuePtr<void>(Row.GetStructMemory());
   if (P->GetName().StartsWith(TEXT("Start_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, Cue.First);
   else if (P->GetName().StartsWith(TEXT("End_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, Cue.Last);
   else if (P->GetName().StartsWith(TEXT("Caption_"))) CastFieldChecked<FTextProperty>(*P)->SetPropertyValue(Field, FText::FromString(Cue.Words));
  }
  Table->AddRow(Cue.Name, *reinterpret_cast<FTableRowBase*>(Row.GetStructMemory()));
 }
 Save(Table);
}

void SyncProgram(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("SyncStoryProgram"), Exec);
 Exec = Pin(Branch(G, Exec, Valid(G, V(G, TEXT("Radio")))), TEXT("then"));
 auto* SOS = Branch(G, Exec, V(G, TEXT("StorySOS")));
 auto* Arm = Pin(SOS, TEXT("then"));
 PlayProgram(S, G, Arm, TEXT("ClimberSOS"), TEXT("153450"));
 auto* Intro = Branch(G, Pin(SOS, TEXT("else")), Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")));
 auto* Reported = Branch(G, Pin(Intro, TEXT("then")), V(G, TEXT("isShiftComplete")));
 Arm = Pin(Reported, TEXT("then"));
 PlayProgram(S, G, Arm, TEXT("BaseReceipt"), TEXT("153450"));
 Arm = Pin(Reported, TEXT("else"));
 PlayProgram(S, G, Arm, TEXT("BaseControl"), TEXT("153450"));
 auto* Repeat = Branch(G, Pin(Intro, TEXT("else")), V(G, TEXT("StoryRepeat")));
 Arm = Pin(Repeat, TEXT("then"));
 PlayProgram(S, G, Arm, TEXT("StationBrief"), TEXT("153475"));
 Arm = Pin(Repeat, TEXT("else"));
 PlayProgram(S, G, Arm, nullptr, TEXT("153475"));
}

FName UpdateTapeData(bool SecondShift = false)
{
 auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/StationIntegration/DT_Tapes"));
 check(Table && !Table->GetRowNames().IsEmpty());
 const auto* Structure = Table->GetRowStruct();
 FName Training = Table->GetRowNames()[0];
 for (auto Row : Table->GetRowNames())
  if (Row.ToString().Contains(TEXT("T0")) || Row.ToString().Contains(TEXT("train"))) Training = Row;
 const auto Set = [&](FName Row, const TCHAR* Play, const TCHAR* Reverse, const TCHAR* Title)
 {
  FStructOnScope Scope(Structure);
  for (TFieldIterator<FProperty> P(Structure); P; ++P)
  {
   const auto Name = P->GetName();
   auto* Field = P->ContainerPtrToValuePtr<void>(Scope.GetStructMemory());
   if (Name.StartsWith(TEXT("Clip_"))) CastFieldChecked<FObjectPropertyBase>(*P)->SetObjectPropertyValue(Field, Sound(Play));
   else if (Name.StartsWith(TEXT("ReverseClip_")) && Reverse) CastFieldChecked<FObjectPropertyBase>(*P)->SetObjectPropertyValue(Field, Sound(Reverse));
   else if (Name.StartsWith(TEXT("Duration_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, Sound(Play)->Duration);
   else if (Name.StartsWith(TEXT("Title_"))) CastFieldChecked<FTextProperty>(*P)->SetPropertyValue(Field, FText::FromString(Title));
   else if (Name.StartsWith(TEXT("ReadOnly_"))) CastFieldChecked<FBoolProperty>(*P)->SetPropertyValue(Field, true);
  }
  Table->AddRow(Row, *reinterpret_cast<FTableRowBase*>(Scope.GetStructMemory()));
 };
 Set(Training, TEXT("ControlTape"), SecondShift ? TEXT("ControlTapeReverse") : nullptr, TEXT("T0 — Контрольная запись"));
 Set(TEXT("StoryT1"), TEXT("TapeT1Reverse"), TEXT("TapeT1Forward"), TEXT("T1 — Не мой голос"));
 if (SecondShift) Set(TEXT("StoryTX"), TEXT("NightTX"), TEXT("NightTXReverse"), TEXT("TX — Ночная запись"));
 Save(Table);
 UE_LOG(LogTemp, Display, TEXT("STORY TAPES %s, StoryT1"), *Training.ToString());
 return Training;
}

void DeclareState(const FStoryAssets& S)
{
 for (auto* BP : {S.Manager, S.Checkpoint})
 {
  for (const auto* Field : ProgressFlags) Variable(BP, Field, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
  for (const auto* Field : MailFlags) Variable(BP, Field, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
  for (const auto* Field : Settings) Variable(BP, Field, Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 }
 for (const auto* Flag : {TEXT("StoryResting"), TEXT("StoryRecording"), TEXT("StoryIntroActive"), TEXT("StoryTapeFinished")})
  Variable(S.Manager, Flag, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Manager, TEXT("StoryRecordStarted"), StationBuild::Real(), TEXT("0"));
 Variable(S.Manager, TEXT("StoryStatus"), Type(UEdGraphSchema_K2::PC_Text));
 Variable(S.Manager, TEXT("StoryArchiveAudio"), Type(UEdGraphSchema_K2::PC_Object, UAudioComponent::StaticClass()));
 TerminalIntegration::Function(S.Manager, TEXT("StoryArchiveAction"), {{TEXT("Action"), Type(UEdGraphSchema_K2::PC_Int)}});
 TerminalIntegration::Function(S.Manager, TEXT("StoryDeckTransport"), {{TEXT("Completed"), Type(UEdGraphSchema_K2::PC_Boolean)}});
 Declare(S.Manager, {TEXT("RefreshStoryArchive"), TEXT("RefreshStoryReport"), TEXT("SyncStoryProgram"), TEXT("WakeStory"),
  TEXT("ToggleStoryRecording"), TEXT("WatchStoryRadio"), TEXT("CheckStoryOrders"), TEXT("CheckStorySleepMail"), TEXT("CloseStoryIntro")});
 Compile(S.Checkpoint);
 Save(S.Checkpoint);
}

void ChangeTape(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec, const FString& ID)
{
 auto* Prop = Tape(S, G);
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("TapeID"), V(G, TEXT("DeckReference")), nullptr, *ID);
 Put(G, Exec, S.Cassette->GeneratedClass, TEXT("StoredPosition"), Prop, nullptr, TEXT("0"));
}

void StoryPersistence(const FStoryAssets& S, FName InitialTape)
{
 auto* G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Write = LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox"));
 auto* Exec = UnlinkInput(Pin(Write, TEXT("execute")));
 for (const auto* Field : ProgressFlags) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 for (const auto* Field : Settings) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 Link(Exec, Pin(Write, TEXT("execute")));

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 auto* EntryFlow = Pin(Entry(G), TEXT("then"));
 UEdGraphPin* Continue = nullptr;
 Exec = After(EntryFlow, Continue);
 for (const auto* Field : ProgressFlags) Assign(G, Exec, Field, Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))));
 for (const auto* Field : Settings) Assign(G, Exec, Field, Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Notice(G, Exec, TEXT("Состояние архива восстановлено."));
 auto* Usable = Branch(G, Exec, And(G, Valid(G, V(G, TEXT("DeckReference"))), Valid(G, Tape(S, G))));
 auto* Choose = Branch(G, Pin(Usable, TEXT("then")), V(G, TEXT("StoryT1Selected")));
 auto* Path = Pin(Choose, TEXT("then"));
 ChangeTape(S, G, Path, TEXT("StoryT1"));
 Link(Path, Continue);
 Path = Pin(Choose, TEXT("else"));
 ChangeTape(S, G, Path, InitialTape.ToString());
 Link(Path, Continue);
 Link(Pin(Usable, TEXT("else")), Continue);
 auto* Restore = LatestShiftIntegration::FindCall(G, TEXT("RestoreDeskExtras"));
 const auto Tail = Pin(Restore, TEXT("then"))->LinkedTo;
 Exec = Pin(Restore, TEXT("then"));
 Exec->BreakAllPinLinks();
 Invoke(S.Manager, G, Exec, TEXT("SyncStoryProgram"));
 for (auto* Next : Tail) Link(Exec, Next);

 G = Graph(S.Manager, TEXT("ResetDeskExtras"));
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 for (const auto* Field : ProgressFlags) Assign(G, Exec, Field, nullptr, TEXT("false"));
 for (const auto* Field : Settings) Assign(G, Exec, Field, nullptr, TEXT("0"));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Notice(G, Exec, TEXT("Контрольная кассета T0 ждёт записи."));
 Link(Exec, Continue);
}

void SaveStoryMail(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 for (const auto* Field : MailFlags) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 Link(Exec, Sink);

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 UEdGraphPin* Continue = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 for (const auto* Field : MailFlags) Assign(G, Exec, Field, Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))));
 Link(Exec, Continue);

 G = Graph(S.Manager, TEXT("ResetDeskExtras"));
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 for (const auto* Field : MailFlags) Assign(G, Exec, Field, nullptr, TEXT("false"));
 Link(Exec, Continue);
}

void FinishCapture(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Condition,
                   const TCHAR* Flag, const TCHAR* Success, const TCHAR* Failure)
{
 auto* Result = Branch(G, Exec, Condition);
 auto* Accepted = Pin(Result, TEXT("then"));
 Assign(G, Accepted, Flag, nullptr, TEXT("true"));
 Notice(G, Accepted, Success);
 auto* Rejected = Pin(Result, TEXT("else"));
 Notice(G, Rejected, Failure);
 Exec = Accepted;
}

void StoryRecording(const FStoryAssets& S, bool SecondShift = false, bool StationRevision = false, bool ManualTape = false)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("ToggleStoryRecording"), Exec);
 if (SecondShift && !ManualTape)
 {
  auto* Available = Branch(G, Exec, Not(G, V(G, TEXT("StoryTrainingQueued"))));
  auto* Busy = Pin(Available, TEXT("else"));
  Notice(G, Busy, TEXT("Дека готовит кассету. Дождитесь завершения вставки или перемотки."));
  Exec = Pin(Available, TEXT("then"));
 }
 auto* DeckRef = V(G, TEXT("DeckReference"));
 auto* TapeSource = Eq(G, V(G, TEXT("StorySource")), TEXT("0"));
 auto* IsInserted = Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), DeckRef);
 auto* TapePosition = Ext(G, S.Deck->GeneratedClass, TEXT("PositionSeconds"), DeckRef);
 auto* AtStart = Op(G, TEXT("LessEqual_DoubleDouble"), TapePosition, nullptr, TEXT("1"));
 auto* SOSActive = V(G, TEXT("StorySOS"));
 auto* RightFrequency = Or(G, And(G, And(G, Not(G, SOSActive), V(G, TEXT("StoryRepeat"))), IsTuned(S, G, TEXT("153475"))),
  And(G, SOSActive, IsTuned(S, G, TEXT("153450"))));
 if (SecondShift) RightFrequency = And(G, RightFrequency, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0")));
 auto* Time = Pin(Call(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")), TEXT("ReturnValue"));
 auto* Active = Branch(G, Exec, V(G, TEXT("StoryRecording")));
 auto* Choice = Branch(G, Pin(Active, TEXT("else")), TapeSource);
 auto* Stopped = Eq(G, Ext(G, S.Deck->GeneratedClass, TEXT("TransportMode"), DeckRef), TEXT("0"));
 auto* CanRecordTape = And(G, And(G, IsInserted, AtStart), Stopped);
 if (ManualTape)
  CanRecordTape = And(G, CanRecordTape, And(G, Not(G, Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), DeckRef)),
    Or(G, Not(G, V(G, TEXT("StoryTXActive"))), V(G, TEXT("StoryTXReady")))));
 auto* TapeReady = Branch(G, Pin(Choice, TEXT("then")), CanRecordTape);
 auto* RadioReady = Branch(G, Pin(Choice, TEXT("else")), RightFrequency);
 for (const auto& Route : {TPair<UEdGraphPin*, const TCHAR*>(Pin(TapeReady, TEXT("then")), TEXT("ПК ждёт PLAY. Нажмите PLAY на деке. Готовая запись сохранится в конце ленты.")),
      {Pin(RadioReady, TEXT("then")), TEXT("Идёт запись эфира. Оставайтесь на канале до конца сообщения.")}})
 {
  auto* Start = Route.Key;
  Assign(G, Start, TEXT("StoryRecordStarted"), Time);
  Assign(G, Start, TEXT("StoryRecording"), nullptr, TEXT("true"));
  Assign(G, Start, TEXT("StoryTapeFinished"), nullptr, TEXT("false"));
  if (Route.Key == Pin(RadioReady, TEXT("then"))) Invoke(S.Manager, G, Start, StationRevision ? TEXT("ReplayStationSignal") : TEXT("SyncStoryProgram"));
  Notice(G, Start, Route.Value);
 }
 auto* Fail = Pin(TapeReady, TEXT("else"));
 Notice(G, Fail, TEXT("Вставьте кассету, перемотайте до начала и остановите деку перед записью."));
 Fail = Pin(RadioReady, TEXT("else"));
 Notice(G, Fail, TEXT("Включите радио и настройтесь на канал текущей передачи."));

 Exec = Pin(Active, TEXT("then"));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), Time, V(G, TEXT("StoryRecordStarted")));
 auto* Stop = Branch(G, Exec, TapeSource);
 auto* DeckDuration = Ext(G, S.Deck->GeneratedClass, TEXT("DurationSeconds"), DeckRef);
 auto* ReachedEnd = Op(G, TEXT("GreaterEqual_DoubleDouble"), TapePosition, Op(G, TEXT("Subtract_DoubleDouble"), DeckDuration, nullptr, TEXT(".4")));
 auto* TapeComplete = And(G, V(G, TEXT("StoryTapeFinished")), And(G, IsInserted, ReachedEnd));
 auto* TapePath = Pin(Stop, TEXT("then"));
 if (SecondShift)
 {
  auto* NightTape = Branch(G, TapePath, V(G, TEXT("StoryTXActive")));
  auto* SavedTX = Pin(NightTape, TEXT("then"));
  FinishCapture(S, G, SavedTX, And(G, TapeComplete, V(G, TEXT("StoryTXReady"))), TEXT("StoryTXCaptured"),
   TEXT("Копия TX в архиве. Выпишите первые буквы имён и две цифры из диктовки."), TEXT("Дождитесь конца TX и повторите запись с начала."));
  auto* SaveAfterTransportStops = Flow(G, SavedTX, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
  Link(Self(G), Pin(SaveAfterTransportStops, TEXT("Object")));
  Def(SaveAfterTransportStops, TEXT("FunctionName"), TEXT("SaveAuto"));
  Def(SaveAfterTransportStops, TEXT("Time"), TEXT("0.25"));
  TapePath = Pin(NightTape, TEXT("else"));
 }
 auto* Which = Branch(G, TapePath, V(G, TEXT("StoryT1Selected")));
 auto* Record = Pin(Which, TEXT("else"));
 FinishCapture(S, G, Record, TapeComplete, TEXT("StoryT0Captured"), TEXT("Контрольная запись T0 сохранена."), TEXT("Дождитесь конца кассеты и повторите запись с начала."));
 auto* PCMonitor = Actor(G, Record, S.Monitor);
 Record = Pin(Branch(G, Record, Valid(G, PCMonitor)), TEXT("then"));
 Letter(S, G, Record, PCMonitor, TEXT("Таймер сводки"), TEXT("T0 записана. На радиоприёмнике установите 153,475 МГц. В «Записях» выберите «Источник: радио», установите 23:10 и включите таймер. Извлеките кассету из деки."));
 NotifyPC(G, Record, PCMonitor);
 Invoke(S.Manager, G, Record, TEXT("CheckStorySleepMail"));
 Record = Pin(Which, TEXT("then"));
 FinishCapture(S, G, Record, TapeComplete, TEXT("StoryT1Captured"), TEXT("T1 сохранена. Попробуйте реверс в архиве."), TEXT("Дождитесь конца кассеты и повторите запись с начала."));

 auto* SOS = Branch(G, Pin(Stop, TEXT("else")), V(G, TEXT("StorySOS")));
 Record = Pin(SOS, TEXT("then"));
 FinishCapture(S, G, Record, And(G, RightFrequency, Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, *FString::SanitizeFloat(Sound(TEXT("ClimberSOS"))->Duration - .5f))),
  TEXT("StorySOSCaptured"), SecondShift ? TEXT("Вызов сохранён. Прослушайте SOS и выберите, что передать базе.") : TEXT("SOS группы «Кедр-четыре» сохранён."), TEXT("Оставьте радио на 153,450 до конца вызова и повторите."));
 if (SecondShift)
 {
  if (StationRevision) Invoke(S.Manager, G, Record, TEXT("ThoughtAfterSOS"));
  else Play2D(G, Record, TEXT("ThoughtSOS"));
  Invoke(S.Manager, G, Record, TEXT("SaveAuto"));
 }
 Record = Pin(SOS, TEXT("else"));
 FinishCapture(S, G, Record, And(G, RightFrequency, Op(G, TEXT("GreaterEqual_DoubleDouble"), Elapsed, nullptr, *FString::SanitizeFloat(Sound(TEXT("StationBrief"))->Duration - .5f))),
  TEXT("StoryBriefCaptured"), TEXT("Сводка сохранена. Прослушайте её и откройте журнал."), TEXT("Дождитесь полной сводки на 153,475 и повторите."));
}

void WakeStory(const FStoryAssets& S)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("WakeStory"), Exec);
 auto* Correct = And(G, And(G, Eq(G, V(G, TEXT("StorySource")), TEXT("1")), Eq(G, V(G, TEXT("StoryTimerMinute")), TEXT("10"))),
  IsTuned(S, G, TEXT("153475")));
 Assign(G, Exec, TEXT("StoryBriefCaptured"), Correct);
 Assign(G, Exec, TEXT("StoryTimerArmed"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StoryRepeat"), nullptr, TEXT("false"));
 Invoke(S.Manager, G, Exec, TEXT("SyncStoryProgram"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Letter(S, G, Exec, Monitor, TEXT("23:20 — Сводка участка"),
  TEXT("Проверьте результат таймера в архиве. Заполните отчёт по контрольной группе и передайте его. При ошибке нажмите «Повтор передачи» и запишите сводку на 153,475 МГц."));
 auto* Captured = Branch(G, Exec, V(G, TEXT("StoryBriefCaptured")));
 auto* Done = Pin(Captured, TEXT("then"));
 Notice(G, Done, TEXT("23:20. В архиве появилась сводка, записанная в 23:10."));
 auto* Missed = Pin(Captured, TEXT("else"));
 Notice(G, Missed, TEXT("23:20. Таймер не принял сводку. Проверьте источник, питание, время и частоту. Запросите повтор."));
}

void CameraFade(UEdGraph* G, UEdGraphPin*& Exec, bool Closing)
{
 auto* Camera = Call(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"));
 auto* Fade = Flow(G, Exec, APlayerCameraManager::StaticClass(), TEXT("StartCameraFade"), Pin(Camera, TEXT("ReturnValue")));
 Def(Fade, TEXT("FromAlpha"), Closing ? TEXT("0") : TEXT("1"));
 Def(Fade, TEXT("ToAlpha"), Closing ? TEXT("1") : TEXT("0"));
 Def(Fade, TEXT("Duration"), Closing ? TEXT("0.70") : TEXT("1.08"));
 Def(Fade, TEXT("bHoldWhenFinished"), Closing ? TEXT("true") : TEXT("false"));
}

void Delay(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Seconds)
{
 Def(Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("Delay")), TEXT("Duration"), Seconds);
}

UEdGraphPin* RestInstruction(const FStoryAssets& S, UEdGraph* G, UEdGraphPin* Manager)
{
 auto Choose = [&](UEdGraphPin* Condition, const TCHAR* IfTrue, UEdGraphPin* IfFalse)
 {
  auto* Selection = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Link(Condition, Pin(Selection, TEXT("bPickA")));
  Def(Selection, TEXT("A"), IfTrue);
  Link(IfFalse, Pin(Selection, TEXT("B")));
  return Pin(Selection, TEXT("ReturnValue"));
 };
 auto Get = [&](const TCHAR* Name) { return Ext(G, S.Manager->GeneratedClass, Name, Manager); };
 auto* Deck = Get(TEXT("DeckReference"));
 auto* Hint = Choose(Or(G, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck), Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), Deck)),
  TEXT("Перед отдыхом извлеките кассету."), String(G, TEXT("ЛКМ - Отдохнуть до 23:20")));
 Hint = Choose(Not(G, Get(TEXT("StoryTimerArmed"))), TEXT("Перед отдыхом включите таймер на ПК."), Hint);
 Hint = Choose(Not(G, Get(TEXT("StoryT0Captured"))), TEXT("Перед отдыхом запишите T0 на ПК."), Hint);
 Hint = Choose(Not(G, Get(TEXT("isShiftComplete"))), TEXT("Перед отдыхом отправьте отчёт базе."), Hint);
 return Text(G, Choose(Not(G, Eq(G, Get(TEXT("CurrentShift")), TEXT("0"))), TEXT("Проверьте задания текущей смены на ПК."), Hint));
}

void BlockedRestHint(const FStoryAssets& S, UEdGraph* G, UK2Node_IfThenElse* Gate)
{
 auto* Blocked = Pin(Gate, TEXT("else"));
 const auto PreviousFeedback = Blocked->LinkedTo;
 Blocked->BreakAllPinLinks();
 auto* CurrentController = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 Put(G, Blocked, S.Controller->GeneratedClass, TEXT("InstrumentHint"), CurrentController, RestInstruction(S, G, V(G, TEXT("ManagerRef"))));
 for (auto* Next : PreviousFeedback) Link(Blocked, Next);
}

void RestBridge(const FStoryAssets& S)
{
 auto* G = Events(S.Bed);
 auto* ExistingFade = LatestShiftIntegration::FindCall(G, TEXT("UpdateScreenFade"));
 auto* Target = Pin(ExistingFade, TEXT("execute"));
 auto* OriginalGate = CastChecked<UK2Node_IfThenElse>(Target->LinkedTo[0]->GetOwningNode());
 auto* Manager = V(G, TEXT("ManagerRef"));
 auto* Deck = Ext(G, S.Manager->GeneratedClass, TEXT("DeckReference"), Manager);
 auto Read = [&](const TCHAR* Field) { return Ext(G, S.Manager->GeneratedClass, Field, Manager); };
 auto* Intro = Eq(G, Read(TEXT("CurrentShift")), TEXT("0"));
 auto* Ready = And(G, Read(TEXT("StoryT0Captured")), Read(TEXT("StoryTimerArmed")));
 Ready = And(G, Ready, Not(G, Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), Deck)));
 Ready = And(G, Ready, Not(G, Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), Deck)));
 auto* Condition = Pin(OriginalGate, TEXT("Condition"));
 Link(And(G, UnlinkInput(Condition), And(G, Intro, And(G, Ready, Not(G, Read(TEXT("StoryResting")))))), Condition);
 BlockedRestHint(S, G, OriginalGate);

 auto* Exec = UnlinkInput(Target);
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryResting"), Manager, nullptr, TEXT("true"));
 Put(G, Exec, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(G), nullptr, TEXT("false"));
 CameraFade(G, Exec, true);
 Delay(G, Exec, TEXT("0.86"));
 Link(Exec, Target);

 auto* SaveCall = LatestShiftIntegration::FindCall(G, TEXT("SaveAuto"));
 auto* SaveIn = Pin(SaveCall, TEXT("execute"));
 const auto SavePaths = SaveIn->LinkedTo;
 SaveIn->BreakAllPinLinks();
 for (auto* Path : SavePaths)
 {
  Exec = Path;
  CallTo(G, Exec, S.Manager, TEXT("WakeStory"), Manager);
  Link(Exec, SaveIn);
 }
 const auto AfterSave = Pin(SaveCall, TEXT("then"))->LinkedTo;
 Exec = Pin(SaveCall, TEXT("then"));
 Exec->BreakAllPinLinks();
 Delay(G, Exec, TEXT("0.45"));
 CameraFade(G, Exec, false);
 auto* HasPC = Branch(G, Exec, Valid(G, V(G, TEXT("MonitorRef"))));
 auto* SoundPath = Pin(HasPC, TEXT("then"));
 NotifyPC(G, SoundPath, V(G, TEXT("MonitorRef")));
 auto* AfterSound = Node<UK2Node_CallFunction>(G);
 AfterSound->SetFromFunction(UKismetSystemLibrary::StaticClass()->FindFunctionByName(TEXT("Delay")));
 AfterSound->AllocateDefaultPins();
 Def(AfterSound, TEXT("Duration"), TEXT("1.11"));
 Link(SoundPath, Pin(AfterSound, TEXT("execute")));
 Link(Pin(HasPC, TEXT("else")), Pin(AfterSound, TEXT("execute")));
 Exec = Pin(AfterSound, TEXT("then"));
 Put(G, Exec, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(G), nullptr, TEXT("true"));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryResting"), Manager, nullptr, TEXT("false"));
 for (auto* Next : AfterSave) Link(Exec, Next);
 BlueprintReadability::Layout(*G);
 Compile(S.Bed);
 Save(S.Bed);

 G = Graph(S.Manager, TEXT("HandlePauseKey"));
 UEdGraphPin* Continue = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Continue);
 auto* Live = Branch(G, Exec, Not(G, Or(G, V(G, TEXT("StoryResting")), V(G, TEXT("StoryIntroActive")))));
 Link(Pin(Live, TEXT("then")), Continue);
}

void ControlMail(UEdGraph* G)
{
 for (UEdGraphNode* Item : G->Nodes)
 {
  auto* Mail = Cast<UK2Node_CallFunction>(Item);
  if (!Mail || Mail->GetFunctionName() != TEXT("AddEmail")) continue;
  auto* Title = Pin(Mail, TEXT("Title"));
  auto* Body = Pin(Mail, TEXT("Body"));
  const auto OldBody = Body->DefaultTextValue.ToString();
  if (Title->DefaultTextValue.ToString() == TEXT("Квитанция") || OldBody.Contains(TEXT("иди поспи")))
   Body->DefaultTextValue = FText::FromString(TEXT("Контрольный сеанс подтверждён. Отчёт принят. До команды на отключение оставайтесь на приёме."));
  else if (OldBody.Contains(TEXT("Отправь ещё раз")))
   Body->DefaultTextValue = FText::FromString(TEXT("Контрольный номер не совпал. Переслушайте передачу на 153,450 МГц и отправьте отчёт повторно."));
  else if (Title->DefaultTextValue.ToString() == TEXT("Подготовка к отдыху"))
  {
   Title->DefaultTextValue = FText::FromString(TEXT("Кассета T0"));
   Body->DefaultTextValue = FText::FromString(TEXT("Вставьте контрольную кассету T0. На компьютере откройте «Записи», выберите «Источник: кассета» и нажмите «Запись». Затем нажмите PLAY на деке. Дайте ленте дойти до конца."));
  }
 }
}

void StoryReports(const FStoryAssets& S)
{
 auto* G = Graph(S.Monitor, TEXT("InitializeReport"));
 ControlMail(G);
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Manager = Actor(G, Exec, S.Manager);
 Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
 auto* NewShift = Branch(G, Exec, Eq(G, Ext(G, S.Manager->GeneratedClass, TEXT("CurrentShift"), Manager), TEXT("0")));
 Link(Pin(NewShift, TEXT("then")), Original);

 auto* Complete = LatestShiftIntegration::FindStore(G, TEXT("isShiftComplete"));
 Exec = Pin(Complete, TEXT("then"));
 Play2D(G, Exec, TEXT("HeroAck"));
 CallTo(G, Exec, S.Manager, TEXT("SyncStoryProgram"), Manager);
 Letter(S, G, Exec, Self(G), TEXT("Кассета T0"),
  TEXT("Вставьте контрольную кассету T0. На компьютере откройте «Записи», выберите «Источник: кассета» и нажмите «Запись». Затем нажмите PLAY на деке. Дайте ленте дойти до конца."));
 NotifyPC(G, Exec, Self(G));
 CallTo(G, Exec, S.Manager, TEXT("CheckStorySleepMail"), Manager);

 // The existing button uses 27 as its key. Its second-shift label is АБ37.
 auto* Match = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
 Link(Pin(Entry(G), TEXT("Code")), Pin(Match, TEXT("A")));
 Def(Match, TEXT("B"), TEXT("27"));
 auto* Code = And(G, Ext(G, S.Manager->GeneratedClass, TEXT("StoryBriefCaptured"), Manager), Pin(Match, TEXT("ReturnValue")));
 auto* ValidReport = Branch(G, Pin(NewShift, TEXT("else")), And(G, Code, Not(G, Ext(G, S.Manager->GeneratedClass, TEXT("StorySOS"), Manager))));
 Exec = Pin(ValidReport, TEXT("then"));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StorySOS"), Manager, nullptr, TEXT("true"));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryRepeat"), Manager, nullptr, TEXT("false"));
 CallTo(G, Exec, S.Manager, TEXT("SyncStoryProgram"), Manager);
 Letter(S, G, Exec, Self(G), TEXT("Сводка принята"),
  TEXT("Сводка участка принята. Вернитесь на дежурный канал 153,450 МГц. При входящем вызове сохраните передачу через программу «Записи»."));
 NotifyPC(G, Exec, Self(G));
 Exec = Pin(ValidReport, TEXT("else"));
 auto* Already = Branch(G, Exec, Ext(G, S.Manager->GeneratedClass, TEXT("StorySOS"), Manager));
 Exec = Pin(Already, TEXT("else"));
 Letter(S, G, Exec, Self(G), TEXT("Перепроверьте сводку"),
  TEXT("Прослушайте записанную сводку и повторите контрольную группу. Если архив пуст, запросите повтор передачи."));
 BlueprintReadability::Layout(*G);
}

struct FArchiveButton { const TCHAR* Name; const TCHAR* Label; int X; int Y; };
constexpr FArchiveButton ArchiveButtons[] = {
 {TEXT("StorySourceTape"), TEXT("Источник: кассета"), 38, 128},
 {TEXT("StorySourceRadio"), TEXT("Источник: радио"), 326, 128},
 {TEXT("StoryChangeTime"), TEXT("Изменить время"), 614, 128},
 {TEXT("StoryArmTimer"), TEXT("Вкл. / выкл. таймер"), 38, 194},
 {TEXT("StoryRecord"), TEXT("Запись / стоп"), 326, 194},
 {TEXT("StoryRepeatRadio"), TEXT("Повтор передачи"), 614, 194},
 {TEXT("StoryListenT0"), TEXT("Слушать T0"), 38, 328},
 {TEXT("StoryListenBrief"), TEXT("Слушать сводку"), 326, 328},
 {TEXT("StoryPrepareT1"), TEXT("Выбрать кассету T1"), 614, 260},
 {TEXT("StoryReverseT1"), TEXT("T1 в реверсе"), 38, 394},
 {TEXT("StoryListenSOS"), TEXT("Слушать SOS"), 326, 394},
 {TEXT("StoryStopAudio"), TEXT("Остановить звук"), 614, 394},
};
constexpr const TCHAR* ReportKeys[] = {TEXT("Option"), TEXT("Option_1"), TEXT("Option_2"), TEXT("Option_3"), TEXT("Option_4"), TEXT("Option_5")};
constexpr const TCHAR* ReportCodes[] = {TEXT("17"), TEXT("27"), TEXT("57"), TEXT("007"), TEXT("67"), TEXT("0911")};
constexpr const TCHAR* BriefCodes[] = {TEXT("АБ73"), TEXT("АБ37"), TEXT("АВ37"), TEXT("БА37"), TEXT("АБ30"), TEXT("БВ73")};

TArray<FName> ArchiveTree(const FStoryAssets& S)
{
 auto* Page = CastChecked<UCanvasPanel>(S.Screen->WidgetTree->FindWidget(TEXT("RecordsPage")));
 auto* Files = S.Screen->WidgetTree->FindWidget(TEXT("StoryFilesHeader"));
 if (!Files)
 {
  for (const auto* Name : {TEXT("RecordsScroll"), TEXT("CreateRec"), TEXT("UpdatePage_2"), TEXT("ArchRecText")})
   if (auto* Old = S.Screen->WidgetTree->FindWidget(Name)) Old->SetVisibility(ESlateVisibility::Collapsed);
  TerminalIntegration::Label(S.Screen, Page, TEXT("StoryArchiveHeader"), TEXT("ЗАПИСЬ И ТАЙМЕР"), 28, 42, 72, 780, 46, true);
  Files = TerminalIntegration::Label(S.Screen, Page, TEXT("StoryFilesHeader"), TEXT("АРХИВ СМЕНЫ"), 25, 42, 279, 510, 40, true);
  TerminalIntegration::Label(S.Screen, Page, TEXT("StoryArchiveDetail"), TEXT("Смена 1 · 22:00"), 22, 43, 481, 850, 172);
 }
 Files->SetVisibility(ESlateVisibility::Collapsed);
 for (int32 I = 0; I < UE_ARRAY_COUNT(ArchiveButtons); ++I)
 {
  const auto& Button = ArchiveButtons[I];
  auto* Item = Cast<UButton>(S.Screen->WidgetTree->FindWidget(Button.Name));
  if (!Item) Item = TerminalIntegration::Button(S.Screen, Page, Button.Name, Button.Label, Button.X, Button.Y, 262, 53, 20);
  else if (I == 8) CastChecked<UCanvasPanelSlot>(Item->Slot)->SetPosition(FVector2D(Button.X, Button.Y));
  if (I >= 6) Item->SetVisibility(ESlateVisibility::Collapsed);
 }
 TArray<FName> Labels;
 for (const auto* Option : ReportKeys)
 {
  auto* Button = CastChecked<UButton>(S.Screen->WidgetTree->FindWidget(Option));
  auto* Label = CastChecked<UTextBlock>(Button->GetContent());
  Label->bIsVariable = true;
  Labels.Add(Label->GetFName());
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Screen);
 Compile(S.Screen);
 return Labels;
}

UEdGraphPin* LabelChoice(UEdGraph* G, UEdGraphPin* Condition, const TCHAR* Yes, const TCHAR* No)
{
 auto* Value = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Def(Value, TEXT("A"), Yes);
 Def(Value, TEXT("B"), No);
 Link(Condition, Pin(Value, TEXT("bPickA")));
 return Pin(Value, TEXT("ReturnValue"));
}

void SetLabel(UEdGraph* G, UEdGraphPin*& Exec, UClass* ScreenClass, UEdGraphPin* Widget, const TCHAR* Name, UEdGraphPin* Caption)
{
 auto* Change = Flow(G, Exec, UTextBlock::StaticClass(), TEXT("SetText"), Ext(G, ScreenClass, Name, Widget));
 Link(Caption, Pin(Change, TEXT("InText")));
}

void WidgetVisibility(UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Widget, UEdGraphPin* Show, const TCHAR* Visible = TEXT("Visible"))
{
 auto* Gate = Branch(G, Exec, Show);
 auto* Hidden = Pin(Gate, TEXT("else"));
 Def(Flow(G, Hidden, UWidget::StaticClass(), TEXT("SetVisibility"), Widget), TEXT("InVisibility"), TEXT("Collapsed"));
 auto* Shown = Pin(Gate, TEXT("then"));
 Def(Flow(G, Shown, UWidget::StaticClass(), TEXT("SetVisibility"), Widget), TEXT("InVisibility"), Visible);
 auto* Join = Node<UK2Node_ExecutionSequence>(G);
 Join->AllocateDefaultPins();
 Link(Hidden, Pin(Join, TEXT("execute")));
 Link(Shown, Pin(Join, TEXT("execute")));
 Exec = Pin(Join, TEXT("then_0"));
}

void ScreenFunctions(const FStoryAssets& S, const TArray<FName>& Labels, bool SecondShift = false, bool ManualTape = false)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("RefreshStoryArchive"), Exec);
 auto* Monitor = Actor(G, Exec, S.Monitor);
 auto* UI = Ext(G, S.Monitor->GeneratedClass, TEXT("Widget_0"), Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, UI)), TEXT("then"));
 auto* Status = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
 Link(V(G, TEXT("StoryStatus")), Pin(Status, TEXT("InText")));
 auto* Minute = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(V(G, TEXT("StoryTimerMinute")), Pin(Minute, TEXT("InInt")));
 auto* Time = MenuBuild::Join(G, LabelChoice(G, Eq(G, V(G, TEXT("StoryTimerMinute")), TEXT("0")), TEXT("23:0"), TEXT("23:")), Pin(Minute, TEXT("ReturnValue")));
 auto* Heading = LabelChoice(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), TEXT("22:00 | 1-я смена\n"), TEXT("23:20 | 2-я смена\n"));
 if (SecondShift)
 {
  auto* Timing = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Def(Timing, TEXT("A"), TEXT("НОЧНОЙ ЭФИР\n"));
  Link(V(G, TEXT("StoryTXActive")), Pin(Timing, TEXT("bPickA")));
  Link(Heading, Pin(Timing, TEXT("B")));
  Heading = Pin(Timing, TEXT("ReturnValue"));
 }
 auto* Source = LabelChoice(G, Eq(G, V(G, TEXT("StorySource")), TEXT("0")), TEXT("Кассета | Таймер "), TEXT("Радио | Таймер "));
 auto* Mode = LabelChoice(G, V(G, TEXT("StoryTimerArmed")), TEXT(" включён (30 с)\n"), TEXT(" выключен\n"));
 auto* Line = MenuBuild::Join(G, MenuBuild::Join(G, Heading, Source), MenuBuild::Join(G, Time, Mode));
 Line = MenuBuild::Join(G, Line, Pin(Status, TEXT("ReturnValue")));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("StoryArchiveDetail"), Text(G, Line));
 auto* T0 = V(G, TEXT("StoryT0Captured"));
 auto* Brief = V(G, TEXT("StoryBriefCaptured"));
 auto* T1 = V(G, TEXT("StoryT1Captured"));
 auto* SOSSaved = V(G, TEXT("StorySOSCaptured"));
 auto* Archive = Or(G, Or(G, T0, Brief), Or(G, T1, SOSSaved));
 if (SecondShift) Archive = Or(G, Archive, V(G, TEXT("StoryTXCaptured")));
 auto Widget = [&](const TCHAR* Name) { return Ext(G, S.Screen->GeneratedClass, Name, UI); };
 WidgetVisibility(G, Exec, Widget(TEXT("StoryFilesHeader")), Archive, TEXT("HitTestInvisible"));
 auto* CanSelectT1 = Not(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")));
 if (SecondShift) CanSelectT1 = And(G, CanSelectT1, Not(G, V(G, TEXT("StoryTXActive"))));
 UEdGraphPin* Available[] = {T0, Brief, CanSelectT1, T1, SOSSaved, Archive};
 for (int32 Index = 0; Index < UE_ARRAY_COUNT(Available); ++Index)
  WidgetVisibility(G, Exec, Widget(ArchiveButtons[6 + Index].Name), Available[Index]);
 if (SecondShift)
 {
  if (!ManualTape)
  {
   auto* Tutorial = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0")), Not(G, T0));
   auto* Night = And(G, V(G, TEXT("StoryTXReady")), Not(G, V(G, TEXT("StoryTXCaptured"))));
   auto* AvailableForCapture = And(G, Or(G, Tutorial, Night), Not(G, Or(G, V(G, TEXT("StoryTrainingQueued")), V(G, TEXT("StoryRecording")))));
   WidgetVisibility(G, Exec, Widget(TEXT("StoryTrainingButton")), AvailableForCapture);
   SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("StoryTrainingButton_Text"),
    Text(G, LabelChoice(G, V(G, TEXT("StoryTXReady")), TEXT("Оцифровать TX"), TEXT("Оцифровать T0"))));
  }
  WidgetVisibility(G, Exec, Widget(TEXT("StoryListenTX")), V(G, TEXT("StoryTXCaptured")));
  auto* Choice = And(G, SOSSaved, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0")));
  for (auto* Name : {TEXT("StorySOSHelp"), TEXT("StorySOSDelegate"), TEXT("StorySOSLocal")})
   WidgetVisibility(G, Exec, Widget(Name), Choice);
 }
 auto* RecordLabel = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Def(RecordLabel, TEXT("A"), TEXT("Стоп записи"));
 Link(V(G, TEXT("StoryRecording")), Pin(RecordLabel, TEXT("bPickA")));
 Link(LabelChoice(G, Eq(G, V(G, TEXT("StorySource")), TEXT("0")), TEXT("Запись"), TEXT("Записать эфир")), Pin(RecordLabel, TEXT("B")));
 SetLabel(G, Exec, S.Screen->GeneratedClass, UI, TEXT("StoryRecord_Text"), Text(G, Pin(RecordLabel, TEXT("ReturnValue"))));
 Flow(G, Exec, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), Ext(G, S.Monitor->GeneratedClass, TEXT("Actor_widget"), Monitor));

 G = Reset(S.Manager, TEXT("RefreshStoryReport"), Exec);
 Monitor = Actor(G, Exec, S.Monitor);
 UI = Ext(G, S.Monitor->GeneratedClass, TEXT("Widget_0"), Monitor);
 Exec = Pin(Branch(G, Exec, Valid(G, UI)), TEXT("then"));
 auto* Initial = Eq(G, V(G, TEXT("CurrentShift")), TEXT("0"));
 constexpr const TCHAR* ReserveCodes[] = {TEXT("24"), TEXT("42"), TEXT("44"), TEXT("402"), TEXT("12"), TEXT("72")};
 for (int32 I = 0; I < Labels.Num(); ++I)
 {
  auto* Code = LabelChoice(G, Initial, ReportCodes[I], BriefCodes[I]);
  if (SecondShift)
  {
   auto* Reserve = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
   Def(Reserve, TEXT("A"), ReserveCodes[I]);
   Link(Not(G, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0"))), Pin(Reserve, TEXT("bPickA")));
   Link(Code, Pin(Reserve, TEXT("B")));
   Code = Pin(Reserve, TEXT("ReturnValue"));
  }
  SetLabel(G, Exec, S.Screen->GeneratedClass, UI, *Labels[I].ToString(), Text(G, Code));
 }
}

void LoadArchiveAudio(UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Available, UEdGraphPin* Update, const TCHAR* Clip, const TCHAR* Missing)
{
 auto* ValidFile = Branch(G, Exec, Available);
 auto* NoFile = Pin(ValidFile, TEXT("else"));
 Notice(G, NoFile, Missing);
 Link(NoFile, Update);
 Exec = Pin(ValidFile, TEXT("then"));
 auto* Previous = V(G, TEXT("StoryArchiveAudio"));
 auto* StopIt = Branch(G, Exec, Valid(G, Previous));
 Exec = Pin(StopIt, TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), Previous);
 auto* Start = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("SpawnSound2D"));
 Pin(Start, TEXT("Sound"))->DefaultObject = Sound(Clip);
 Link(Pin(StopIt, TEXT("else")), Pin(Start, TEXT("execute")));
 Assign(G, Exec, TEXT("StoryArchiveAudio"), Pin(Start, TEXT("ReturnValue")));
 Notice(G, Exec, TEXT("Файл воспроизводится."));
}

void ArchiveActions(const FStoryAssets& S, bool StationRevision = false)
{
 UEdGraphPin* Exec;
 auto* G = Reset(S.Manager, TEXT("StoryArchiveAction"), Exec);
 auto* Button = Pin(Entry(G), TEXT("Action"));
 auto* Refresh = Call(G, S.Manager->SkeletonGeneratedClass, TEXT("RefreshStoryArchive"));
 auto* Update = Pin(Refresh, TEXT("execute"));
 auto LinkNotice = [&](UEdGraphPin* Path, const TCHAR* Message)
 {
  Notice(G, Path, Message);
  Link(Path, Update);
 };
 auto* Allowed = Branch(G, Exec, Or(G, Not(G, V(G, TEXT("StoryRecording"))), Eq(G, Button, TEXT("4"))));
 LinkNotice(Pin(Allowed, TEXT("else")), TEXT("Остановите текущую запись."));
 auto* Remaining = Pin(Allowed, TEXT("then"));
 auto Take = [&](const TCHAR* Key)
 {
  auto* Check = Branch(G, Remaining, Eq(G, Button, Key));
  Remaining = Pin(Check, TEXT("else"));
  return Pin(Check, TEXT("then"));
 };
 for (const auto* Source : {TEXT("0"), TEXT("1")})
 {
  Exec = Take(Source);
  Assign(G, Exec, TEXT("StorySource"), nullptr, Source);
  Link(Exec, Update);
 }
 Exec = Take(TEXT("2"));
 auto* Next = Op(G, TEXT("Add_IntInt"), V(G, TEXT("StoryTimerMinute")), nullptr, TEXT("10"));
 Assign(G, Exec, TEXT("StoryTimerMinute"), Op(G, TEXT("Percent_IntInt"), Next, nullptr, TEXT("30")));
 Link(Exec, Update);
 Exec = Take(TEXT("3"));
 Assign(G, Exec, TEXT("StoryTimerArmed"), Not(G, V(G, TEXT("StoryTimerArmed"))));
 Invoke(S.Manager, G, Exec, TEXT("CheckStorySleepMail"));
 Link(Exec, Update);
 Exec = Take(TEXT("4"));
 Invoke(S.Manager, G, Exec, TEXT("ToggleStoryRecording"));
 Link(Exec, Update);
 Exec = Take(TEXT("5"));
 if (StationRevision)
 {
  auto* Pending = Branch(G, Exec, V(G, TEXT("StorySOSPending")));
  LinkNotice(Pin(Pending, TEXT("then")), TEXT("Отчёт принят. Ожидайте входящий вызов на 153,450 МГц."));
  Exec = Pin(Pending, TEXT("else"));
 }
 auto* Night = Branch(G, Exec, Not(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0"))));
 LinkNotice(Pin(Night, TEXT("else")), TEXT("Сводка придёт в 23:10."));
 auto* SOS = Branch(G, Pin(Night, TEXT("then")), V(G, TEXT("StorySOS")));
 Exec = Pin(SOS, TEXT("then"));
 Invoke(S.Manager, G, Exec, StationRevision ? TEXT("ReplayStationSignal") : TEXT("SyncStoryProgram"));
 LinkNotice(Exec, TEXT("Повтор SOS на 153,450 МГц."));
 Exec = Pin(SOS, TEXT("else"));
 Assign(G, Exec, TEXT("StoryRepeat"), nullptr, TEXT("true"));
 Invoke(S.Manager, G, Exec, TEXT("SyncStoryProgram"));
 LinkNotice(Exec, TEXT("Повтор сводки на 153,475 МГц. Выберите источник «Радио» и запишите передачу."));

 for (const auto& Item : {TPair<const TCHAR*, const TCHAR*>(TEXT("6"), TEXT("ControlTape")),
      {TEXT("7"), TEXT("StationBrief")}})
 {
  Exec = Take(Item.Key);
  LoadArchiveAudio(G, Exec, V(G, Item.Key[0] == '6' ? TEXT("StoryT0Captured") : TEXT("StoryBriefCaptured")), Update, Item.Value, TEXT("Запись в архиве пока отсутствует."));
  Link(Exec, Update);
 }
 Exec = Take(TEXT("8"));
 auto* Inserted = Ext(G, S.Deck->GeneratedClass, TEXT("HasCassette"), V(G, TEXT("DeckReference")));
 auto* Moving = Ext(G, S.Deck->GeneratedClass, TEXT("CassetteMoving"), V(G, TEXT("DeckReference")));
 auto* SelectTape = Branch(G, Exec, And(G, Not(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("0"))),
  And(G, Not(G, V(G, TEXT("StoryT1Selected"))), And(G, Not(G, Inserted), Not(G, Moving)))));
 Exec = Pin(SelectTape, TEXT("then"));
 ChangeTape(S, G, Exec, TEXT("StoryT1"));
 Assign(G, Exec, TEXT("StoryT1Selected"), nullptr, TEXT("true"));
 LinkNotice(Exec, TEXT("Кассета «Не мой голос» из-под журнала теперь в лотке. Вставьте её в деку."));
 LinkNotice(Pin(SelectTape, TEXT("else")), TEXT("T1 доступна после отдыха. Извлеките T0, чтобы сменить кассету."));
 Exec = Take(TEXT("9"));
 LoadArchiveAudio(G, Exec, V(G, TEXT("StoryT1Captured")), Update, TEXT("TapeT1Forward"), TEXT("Сначала запишите кассету T1."));
 if (StationRevision)
 {
  auto* Time = Call(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
  Assign(G, Exec, TEXT("StoryArchiveT1Started"), Pin(Time, TEXT("ReturnValue")));
  Assign(G, Exec, TEXT("StoryArchiveT1Active"), nullptr, TEXT("true"));
 }
 Link(Exec, Update);
 Exec = Take(TEXT("10"));
 LoadArchiveAudio(G, Exec, V(G, TEXT("StorySOSCaptured")), Update, TEXT("ClimberSOS"), TEXT("Сначала сохраните вызов SOS."));
 Link(Exec, Update);
 auto* Stop = Branch(G, Take(TEXT("11")), Valid(G, V(G, TEXT("StoryArchiveAudio"))));
 Exec = Pin(Stop, TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), V(G, TEXT("StoryArchiveAudio")));
 LinkNotice(Exec, TEXT("Воспроизведение остановлено."));
 LinkNotice(Pin(Stop, TEXT("else")), TEXT("Архив готов к воспроизведению."));
 BlueprintReadability::Layout(*G);
}

void WireArchive(const FStoryAssets& S)
{
 auto* Event = Events(S.Screen);
 for (int32 I = 0; I < UE_ARRAY_COUNT(ArchiveButtons); ++I)
 {
  auto* Exec = TerminalIntegration::Click(S.Screen, ArchiveButtons[I].Name, UButton::StaticClass());
  auto* Target = Actor(Event, Exec, S.Manager);
  Exec = Pin(Branch(Event, Exec, Valid(Event, Target)), TEXT("then"));
  auto* EventCall = CallTo(Event, Exec, S.Manager, TEXT("StoryArchiveAction"), Target);
  Def(EventCall, TEXT("Action"), FString::FromInt(I));
 }
 BlueprintReadability::Layout(*Event);
 Compile(S.Screen);
 Save(S.Screen);

 for (const auto& Route : {TPair<const TCHAR*, const TCHAR*>(TEXT("OpenRecords"), TEXT("RefreshStoryArchive")),
      {TEXT("CreateReport"), TEXT("RefreshStoryReport")}})
 {
  auto* G = Graph(S.Monitor, Route.Key);
  auto* Last = LatestShiftIntegration::FindCall(G, Route.Key[0] == 'O' ? TEXT("RefreshUI") : TEXT("SetActiveWidgetIndex"));
  auto* Exec = Pin(Last, TEXT("then"));
  auto* Target = Actor(G, Exec, S.Manager);
  Exec = Pin(Branch(G, Exec, Valid(G, Target)), TEXT("then"));
  CallTo(G, Exec, S.Manager, Route.Value, Target);
 }
}

#include "StoryFirstShift.inl"
#include "StorySecondShift.inl"

void Build()
{
 const FStoryAssets S;
 check(S.Manager && S.Monitor && S.Screen && S.Checkpoint && S.Bed && S.Radio && S.Deck && S.Cassette && S.Controller && S.Menu && S.Session);
 if (S.Menu->WidgetTree->FindWidget(TEXT("StoryIntro"))) return;
 const bool Existing = Graph(S.Radio, TEXT("SetStoryProgram")) != nullptr;
 UpdateVoiceCaptions();
 FName InitialTape;
 if (!Existing)
 {
  UpdateBriefFrequency();
  InitialTape = UpdateTapeData();
  DefineProgram(S);
  UEdGraphPin* SilentTape;
  Reset(S.Deck, TEXT("ScanCaption"), SilentTape);
 }
 DeclareState(S);
 const auto Labels = ArchiveTree(S);
 StoryRecording(S);
 ScreenFunctions(S, Labels);
 ArchiveActions(S);
 SaveStoryMail(S);
 if (Existing) AddFirstShiftHints(S);
 else
 {
  SyncProgram(S);
  WakeStory(S);
  StoryPersistence(S, InitialTape);
  StoryReports(S);
  RestBridge(S);
  WireArchive(S);
 }
 DeckRecordingRoutes(S);
 ShiftMailAndRadioRecording(S);
 OpeningScreen(S);
 Compile(S.Manager);
 Save(S.Manager);
 Compile(S.Deck);
 Save(S.Deck);
 Compile(S.Monitor);
 Save(S.Monitor);
 Compile(S.Screen);
 Save(S.Screen);
 UE_LOG(LogTemp, Display, TEXT("STORY PILOT COMPLETE"));
}
}
