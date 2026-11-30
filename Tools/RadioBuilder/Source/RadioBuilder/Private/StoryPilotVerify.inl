#include "Curves/CurveVector.h"

namespace StoryPilotVerify {
using namespace MenuVerify;

void ClickSlatePointer(const FWidgetPath& Path, const FVector2D& Cursor, FKey Button)
{
 auto& Slate = FSlateApplication::Get();
 const auto Before = Slate.GetCursorPos();
 Slate.SetCursorPos(Cursor);
 const auto User = FSlateApplication::CursorUserIndex;
 const auto Pointer = FSlateApplication::CursorPointerIndex;
 const FModifierKeysState Modifiers;
 Slate.ProcessMouseMoveEvent(FPointerEvent(User, Pointer, Cursor, Before, {}, EKeys::Invalid, 0, Modifiers));
 Slate.ProcessMouseButtonDownEvent(Path.GetWindow()->GetNativeWindow(), FPointerEvent(User, Pointer, Cursor, Cursor, {Button}, Button, 0, Modifiers));
 Slate.ProcessMouseButtonUpEvent(FPointerEvent(User, Pointer, Cursor, Cursor, {}, Button, 0, Modifiers));
}

bool ClickInGameWindow(UButton* Button)
{
 auto& Slate = FSlateApplication::Get();
 const auto Widget = Button->GetCachedWidget();
 if (!Widget.IsValid()) return false;
 const auto Window = Slate.FindWidgetWindow(Widget.ToSharedRef());
 if (!Window.IsValid()) return false;
 Window->BringToFront(true);
 Slate.ReleaseAllPointerCapture();
 const auto Geometry = Button->GetCachedGeometry();
 const auto Cursor = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
 const auto Path = Slate.LocateWindowUnderMouse(Cursor, {Window.ToSharedRef()}, false, 0);
 if (!Path.IsValid() || !Path.ContainsWidget(Widget.Get())) return false;
 ClickSlatePointer(Path, Cursor, EKeys::LeftMouseButton);
 return true;
}

bool ClickTerminalWithSlate(UWorld* World, UWidgetComponent* Surface, UWidget* Widget, FKey Button)
{
 auto* Client = World->GetGameViewport();
 auto* Controller = UGameplayStatics::GetPlayerController(World, 0);
 const auto Viewport = Client->GetGameViewportWidget();
 const auto DrawGeometry = Widget->GetCachedGeometry();
 const auto PanelCenter = Surface->GetUserWidgetObject()->GetCachedGeometry().AbsoluteToLocal(
  DrawGeometry.LocalToAbsolute(DrawGeometry.GetLocalSize() * .5));
 FVector2D Pixel;
 if (!Controller->ProjectWorldLocationToScreen(TerminalVerify::WorldPixel(Surface, PanelCenter), Pixel)) return false;
 const auto Geometry = Viewport->GetCachedGeometry();
 const auto ViewSize = Client->Viewport->GetSizeXY();
 const auto Cursor = Geometry.LocalToAbsolute(Pixel * Geometry.GetLocalSize() / FVector2D(ViewSize));
 auto& Slate = FSlateApplication::Get();
 const auto Window = Slate.FindWidgetWindow(Viewport.ToSharedRef());
 if (!Window.IsValid()) return false;
 const auto Path = Slate.LocateWindowUnderMouse(Cursor, {Window.ToSharedRef()}, false, 0);
 if (!Path.IsValid() || !Path.ContainsWidget(Widget->GetCachedWidget().Get())) return false;
 ClickSlatePointer(Path, Cursor, Button);
 return true;
}

bool Tick()
{
 static int32 Stage = 0, Checks = 0, Failures = 0;
 static double At = 0, Started = FPlatformTime::Seconds();
 static double BeforeRecordExitLook = 0;
 static bool Dispatch = false;
 static int32 TimerAdjustments = 0;
 static FRotator IdleReel, ActiveReel;
 static TWeakObjectPtr<AActor> BeforeRestView;
 static double BeforeRestHeight = 0.;
 static TWeakObjectPtr<UWidgetInteractionComponent> Pointer;
 static const FString Prefix = FString::Printf(TEXT("DA_STORY_QA_%lld"), FDateTime::Now().GetTicks());
 const double Now = FPlatformTime::Seconds();
 auto Expect = [&](bool Pass, const TCHAR* Description)
 {
  ++Checks;
  if (!Pass) ++Failures;
  UE_LOG(LogTemp, Display, TEXT("STORY VERIFY %s %s"), Pass ? TEXT("PASS") : TEXT("FAIL"), Description);
 };
 auto Next = [&]() { ++Stage; At = Now; };
 auto Finish = [&]()
 {
  UE_LOG(LogTemp, Display, TEXT("STORY VERIFY COMPLETE: %d checks, %d failures"), Checks, Failures);
  GEditor->RequestEndPlayMap();
  Stage = 99;
  At = Now;
 };
 if (Stage == 99)
 {
  if (!GEditor->PlayWorld && Now > At + 1.5) { FPlatformMisc::RequestExitWithStatus(false, Failures ? 1 : 0); return false; }
  return true;
 }
 if (Now - Started > 245) { Expect(false, TEXT("Run finished before timeout")); Finish(); return true; }
 if (Stage == 0)
 {
  GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;
  FRequestPlaySessionParams Params;
  Params.GlobalMapOverride = TEXT("/Game/StationIntegration/StationIntegrationMap");
  GEditor->RequestPlaySession(Params);
  Next();
  return true;
 }
 UWorld* World = GEditor->PlayWorld;
 if (!World || World->GetTimeSeconds() < 3 || GShaderCompilingManager->IsCompiling() || Now < At + .35) return true;
 auto* Manager = InteractionAccess::Find(World, TEXT("BP_MenuManager_C"));
 auto* Monitor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
 auto* Deck = InteractionAccess::Find(World, TEXT("BP_TapeDeckIntegrated_C"));
 auto* Radio = InteractionAccess::Find(World, TEXT("BP_RadioIntegrated_C"));
 auto* Bed = InteractionAccess::Find(World, TEXT("BedBP_C"));
 auto* Rig = InteractionAccess::Find(World, TEXT("BP_DeskWorkstationRig_C"));
 auto* Player = InteractionAccess::Control(World);
 if (!Manager || !Monitor || !Deck || !Radio || !Bed || !Rig || !Player) return true;
 auto* Surface = CastChecked<UWidgetComponent>(Obj(Monitor, TEXT("Actor_widget")));
 auto* UI = Surface->GetUserWidgetObject();
 if (!UI) return true;
 auto* Receiver = CastChecked<UAudioComponent>(Obj(Radio, TEXT("ReceiverAudio")));
 auto Tap = [&](const TCHAR* Name) { auto* W = UI->GetWidgetFromName(Name); return W && TerminalVerify::Button(Pointer.Get(), Surface, W); };
 auto Shift = [&]() { return ReceiverVerify::Int(Manager, TEXT("CurrentShift")); };
 auto Story = [&](const TCHAR* FlagName) { return Flag(Manager, FlagName); };
 const bool SecondShift = Manager->FindFunction(TEXT("StartStoryTX")) != nullptr;
 const bool RevisedSpeech = Manager->FindFunction(TEXT("RefreshStorySpeech")) != nullptr;
 const bool ManualTape = Manager->FindFunction(TEXT("RecordNightTX")) != nullptr;
 const bool LiveFlow = Manager->FindFunction(TEXT("WatchSOSTuning")) != nullptr;
 const bool RestMotion = Bed->FindFunction(TEXT("BeginRestCamera")) != nullptr;
 const bool ShapedStand = Bed->FindFunction(TEXT("UpdateStandingPose")) != nullptr;
 const bool RestCameraOnly = FParse::Param(FCommandLine::Get(), TEXT("StoryRestCameraOnly"));
 const bool NightQueueOnly = FParse::Param(FCommandLine::Get(), TEXT("StoryNightQueueOnly"));
 const bool T1GateOnly = FParse::Param(FCommandLine::Get(), TEXT("StoryT1GateOnly"));
 const bool ReportOnly = FParse::Param(FCommandLine::Get(), TEXT("StoryReportOnly"));
 const bool AutoSOS = Manager->FindFunction(TEXT("WatchSOSArchive")) != nullptr;
 const bool T1GeometryOnly = FParse::Param(FCommandLine::Get(), TEXT("StoryT1GeometryOnly"));
 auto Press = [&](UObject* Actor, const TCHAR* Component)
 {
  auto* Button = CastChecked<UPrimitiveComponent>(Obj(Actor, Component));
  Button->OnClicked.Broadcast(Button, EKeys::LeftMouseButton);
 };
 auto Cassette = [&]() { return CastChecked<AActor>(Obj(Deck, TEXT("CassetteReference"))); };
 auto SpectrumReceiving = [&]()
 {
  Run(Radio, TEXT("UpdateBroadcastTrace"));
  auto* RadioScreen = CastChecked<UWidgetComponent>(Obj(Radio, TEXT("RadioScreen")));
  auto* Waveform = CastChecked<UImage>(RadioScreen->GetUserWidgetObject()->GetWidgetFromName(TEXT("Waveform")));
  float Live = -1.f;
  Waveform->GetDynamicMaterial()->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SpectrumReceiving")), Live);
  return Live;
 };
 auto PickedCode = [&]() { return FindFProperty<FStrProperty>(UI->GetClass(), TEXT("CurrentCode"))->GetPropertyValue_InContainer(UI); };
 auto Subtitle = [&]()
 {
  auto* HUD = Obj(Manager, TEXT("View"));
  auto* Read = HUD->FindFunctionChecked(TEXT("ReadSubtitle"));
  struct { FText ReturnValue; } Result;
  HUD->ProcessEvent(Read, &Result);
  return Result.ReturnValue.ToString();
 };
 const bool Spoken = Manager->FindFunction(TEXT("ReadCurrentSpeech")) != nullptr;
 auto ThoughtText = [&]()
 {
  return Spoken ? FindFProperty<FTextProperty>(Manager->GetClass(), TEXT("StoryThoughtCaption"))->GetPropertyValue_InContainer(Manager).ToString() : Subtitle();
 };
 auto Visible = [&](const TCHAR* Name) { return UI->GetWidgetFromName(Name)->GetVisibility() != ESlateVisibility::Collapsed; };
 auto Tune = [&](double Freq)
 {
  Number(Radio, TEXT("FineFrequencyKHz"), Freq);
  Run(Radio, TEXT("RefreshReception"));
  Run(Radio, TEXT("UpdateAudioLevel"));
 };
 auto Photo = [&](const TCHAR* Name, bool ShowUI = false)
 {
  const auto Dir = FPaths::ProjectSavedDir()/TEXT("StoryChecks");
  IFileManager::Get().MakeDirectory(*Dir, true);
  GScreenshotResolutionX = GScreenshotResolutionY = 0;
  FScreenshotRequest::RequestScreenshot(Dir/Name, ShowUI, false);
 };
 switch (Stage)
 {
 case 1:
 {
  String(Manager, TEXT("StoragePrefix"), Prefix);
  String(World->GetGameInstance(), TEXT("StoragePrefix"), Prefix);
  if (T1GateOnly)
  {
   Bool(Manager, TEXT("StoryIntroActive"), false);
   ReceiverVerify::Integer(Manager, TEXT("CurrentShift"), 1);
   Run(Manager, TEXT("WakeStory"));
   Bool(Monitor, TEXT("Powered"), true);
   Run(Monitor, TEXT("ApplyPowerState"));
   Bool(Manager, TEXT("StoryT1Captured"), true);
   Run(Manager, TEXT("ReleaseT1Orders"));
   Expect(!Story(TEXT("T1OrdersDelivered")), TEXT("The base follow-up waits for T1 listening after the first rest"));
   struct {FString Code;} Report{TEXT("27")};
   Monitor->ProcessEvent(Monitor->FindFunctionChecked(TEXT("InitializeReport")), &Report);
   Expect(!Story(TEXT("StorySOSPending")), TEXT("A brief report cannot skip unheard T1"));
   struct {int32 Action;} Play{9};
   Manager->ProcessEvent(Manager->FindFunctionChecked(TEXT("StoryArchiveAction")), &Play);
   Stage=160; At=Now; return true;
  }
  if (NightQueueOnly)
  {
   ReceiverVerify::Integer(Manager, TEXT("CurrentShift"), 1);
   Run(Deck, TEXT("SpawnPhysicalT1"));
   ReceiverVerify::Integer(Manager, TEXT("CurrentShift"), 2);
   Run(Manager, TEXT("StartStoryTX"));
   Expect(Flag(Deck, TEXT("StoryTXWriting")) && InteractionAccess::FocusActor(World, Deck),
    TEXT("The operator can approach the deck while TX is recording"));
   Stage=150; At=Now; return true;
  }
  if (RestCameraOnly)
  {
   if (!RestMotion) { Expect(false, TEXT("The station has the new rest camera")); Finish(); return true; }
   if (Manager->FindFunction(TEXT("RequiresShutdownMail")))
   {
    const auto* Offset = LoadObject<UCurveVector>(nullptr, TEXT("/Game/Bed_mechanic/CV_StandOffset"));
    Expect(Offset && FMath::IsNearlyEqual(Offset->GetVectorValue(1.20f).Z, 24., .2),
     TEXT("The stand stops at a 24 cm camera lift"));
   }
   Bool(Manager, TEXT("isShiftComplete"), true);
   Bool(Manager, TEXT("StoryT0Captured"), true);
   Bool(Manager, TEXT("StoryTimerArmed"), true);
   ReceiverVerify::Integer(Manager, TEXT("StorySource"), 1);
   ReceiverVerify::Integer(Manager, TEXT("StoryTimerMinute"), 10);
   Bool(Radio, TEXT("Powered"), true);
   Tune(153475);
   Stage = 7; At = Now; return true;
  }
  if (FParse::Param(FCommandLine::Get(), TEXT("StoryIntroOnly")))
  {
   Run(Manager, TEXT("StartNewGame"));
   Stage = 14; At = Now; return true;
  }
  if (T1GeometryOnly)
  {
   FindFProperty<FIntProperty>(Manager->GetClass(), TEXT("CurrentShift"))->SetPropertyValue_InContainer(Manager, 1);
   Run(Manager, TEXT("ShowNightShiftT1"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator can examine the two cassettes"));
   Stage = 112; At = Now; return true;
  }
  Bool(Radio, TEXT("Powered"), true);
  if (Manager->FindFunction(TEXT("RefreshMailBadge")))
  {
   auto* HUD = CastChecked<UUserWidget>(Obj(Manager, TEXT("View")));
   auto* Badge = HUD->GetWidgetFromName(TEXT("StoryMailBadge"));
   auto* Start = HUD->GetWidgetFromName(TEXT("StoryStartComputer"));
   Expect(Badge && Badge->IsVisible() && Start->IsVisible(), TEXT("New player sees an envelope and a physical power-button prompt"));
   Photo(TEXT("start-computer.png"), true);
  }
  Tune(153450);
  Expect(Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_BaseControl"), TEXT("Initial 153.450 program is the recorded control call"));
  Run(Bed, TEXT("BeginRest"));
  auto* Hint = FindFProperty<FTextProperty>(Player->GetClass(), TEXT("InstrumentHint"));
  Expect(!Story(TEXT("StoryResting")) && Hint->GetPropertyValue_InContainer(Player).ToString().Contains(TEXT("отчёт")),
    TEXT("Tuning alone keeps sleep locked and explains the missing report"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("Monitor focus opens real station controls"));
  break;
 }
 case 2:
  if (Now < At + .70) return true;
  {
   auto* Power = CastChecked<UPrimitiveComponent>(Obj(Monitor, TEXT("Toggle")));
   if (!Flag(Monitor, TEXT("Powered"))) Power->OnClicked.Broadcast(Power, EKeys::LeftMouseButton);
   Pointer = NewObject<UWidgetInteractionComponent>(Monitor);
   Pointer->InteractionSource = EWidgetInteractionSource::Custom;
   Pointer->VirtualUserIndex = 7;
   Pointer->RegisterComponentWithWorld(World);
   Expect(Tap(TEXT("JournalCaption")), TEXT("Journal UI remains reachable"));
   Photo(TEXT("station-journal.png"));
  }
  break;
 case 3:
  Expect(Tap(TEXT("Zapischik_1")), TEXT("The control report opens from the journal"));
  Stage = 30;
  At = Now;
  return true;
 case 30:
  if (ReportOnly)
  {
   Expect(Tap(TEXT("CreateSendReport")) && CastChecked<UWidgetSwitcher>(UI->GetWidgetFromName(TEXT("JournalManager")))->GetActiveWidgetIndex() == 1,
    TEXT("An incomplete report stays open for correction"));
   Expect(Tap(TEXT("Option")) && Tap(TEXT("CreateSendReport")) && !Story(TEXT("isShiftComplete")),
    TEXT("Wrong control code 17 leaves the task incomplete and allows a corrected report"));
  }
  Expect(Tap(TEXT("Option_1")) && Tap(TEXT("CreateSendReport")) && Story(TEXT("isShiftComplete")), TEXT("Control report 27 yields base confirmation"));
  {
   const auto* InboxField = FindFProperty<FArrayProperty>(Monitor->GetClass(), TEXT("ST_term_ref"));
   FScriptArrayHelper Inbox(InboxField, InboxField->ContainerPtrToValuePtr<void>(Monitor));
   const auto* MailStruct = CastFieldChecked<FStructProperty>(InboxField->Inner)->Struct;
   TArray<FString> Messages;
   for (TFieldIterator<FTextProperty> Field(MailStruct); Field; ++Field)
    if (Field->GetName().StartsWith(TEXT("Body_")))
     for (int32 I = 0; I < Inbox.Num(); ++I) Messages.Add(Field->GetPropertyValue_InContainer(Inbox.GetRawPtr(I)).ToString());
   Expect(Messages.ContainsByPredicate([](const FString& Body) { return Body.Contains(TEXT("Контрольный сеанс подтверждён")); }) &&
     !Messages.ContainsByPredicate([](const FString& Body) { return Body.Contains(TEXT("иди поспи")); }), TEXT("Control receipt uses the new professional wording"));
  }
  Expect(Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_BaseReceipt"), TEXT("Base receipt uses the supplied spoken response"));
  if (RevisedSpeech)
  {
   Expect(Story(TEXT("StoryReceiptPlayed")) && ThoughtText().Contains(TEXT("[Я] Пост принял")), TEXT("The receipt marks its one-time play and sets the protagonist caption"));
   const double Until = Num(Manager, TEXT("StoryThoughtUntil"));
   Run(Manager, TEXT("PlayStationReceipt"));
   Expect(Num(Manager, TEXT("StoryThoughtUntil")) == Until, TEXT("Re-entering the receipt does not start the acknowledgement again"));
  }
  Expect(!UI->GetWidgetFromName(TEXT("BJRepBack")) && !UI->GetWidgetFromName(TEXT("FinaleReportBack")) &&
    Tap(TEXT("JournalClose")), TEXT("A submitted report returns to the journal without either report back button"));
  if (ReportOnly) { Finish(); return true; }
  Stage = 4;
  At = Now;
  return true;
 case 4:
  Expect(Tap(TEXT("RecordsCaption")), TEXT("Recording and timer are part of the CRT app"));
  Expect(!Visible(TEXT("StoryFilesHeader")) && !Visible(TEXT("StoryListenT0")) && !Visible(TEXT("StoryListenBrief")) && !Visible(TEXT("StoryListenSOS")),
    TEXT("No file entries are shown in an empty shift archive"));
  if (ManualTape)
  {
   Expect(!UI->GetWidgetFromName(TEXT("StoryTrainingButton")) && Tap(TEXT("StoryRecord")) &&
    !Story(TEXT("StoryRecording")) && !Flag(Deck, TEXT("HasCassette")) && !Flag(Deck, TEXT("CassetteMoving")),
    TEXT("Recording on the monitor never inserts a cassette"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator moves to the deck to insert T0"));
   Stage = 40; At = Now; return true;
  }
  if (!Flag(Deck, TEXT("HasCassette"))) Run(Deck,TEXT("InsertTape"));
  Expect(Flag(Deck, TEXT("HasCassette")) && FMath::IsNearlyEqual(Num(Deck, TEXT("DurationSeconds")), 10.45, .15), TEXT("Physical deck reads T0 from the tape table"));
  break;
 case 40:
  if (Now < At + .75) return true;
  Press(Cassette(), TEXT("CassetteShell"));
  Expect(Flag(Deck, TEXT("CassetteMoving")) && !Flag(Deck, TEXT("HasCassette")), TEXT("The physical T0 click starts insertion"));
  Stage = 41; At = Now; return true;
 case 41:
  if (Now < At + 1.) return true;
  Expect(Flag(Deck, TEXT("HasCassette")) && FMath::IsNearlyEqual(Num(Deck, TEXT("DurationSeconds")),10.45,.15),
   TEXT("Manual T0 insertion loads the correct tape data"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("Monitor can be focused to arm T0 recording"));
  Stage = 42; At = Now; return true;
 case 42:
  if (Now < At + .75) return true;
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 5; At = Now; return true;
 case 5:
  Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording")), TEXT("Tape digitization can be armed while stopped"));
  Run(Deck, TEXT("DeckFastForward"));
  Expect(!Story(TEXT("StoryRecording")) && !Story(TEXT("StoryT0Captured")), TEXT("Fast forward interrupts capture without creating an archive file"));
  Run(Deck, TEXT("DeckStop"));
  if (SecondShift && !ManualTape)
  {
   Run(Deck, TEXT("EjectTape"));
   Expect(!Flag(Deck, TEXT("HasCassette")) && Tap(TEXT("StoryTrainingButton")) && Story(TEXT("StoryTrainingQueued")),
     TEXT("One action at the CRT queues insertion, playback and digital recording from an empty deck"));
   Stage = 49;
   At = Now;
   return true;
  }
  if (Player->FindFunction(TEXT("RestoreDeskMouse")))
  {
   // Allow the world widget to redraw its changed record button before routing a hardware event.
   Stage = 503; At = Now; return true;
  }
  Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording")), TEXT("The archive starts recording T0 from the mouse button"));
  Expect(InteractionAccess::FocusActor(World, Deck), TEXT("Recording continues while the player switches to the deck"));
  Stage = 50;
  At = Now;
  return true;
 case 503:
  {
   auto* Record = UI->GetWidgetFromName(TEXT("StoryRecord"));
   Expect(ClickTerminalWithSlate(World, Surface, Record, EKeys::LeftMouseButton) && Story(TEXT("StoryRecording")),
    TEXT("The hardware click activates T0 recording before leaving the monitor"));
   if (!Story(TEXT("StoryRecording"))) Tap(TEXT("StoryRecord"));
   Expect(ClickTerminalWithSlate(World, Surface, Record, EKeys::RightMouseButton),
    TEXT("RMB on the active Record control reaches the world monitor"));
  }
  Stage = 501; At = Now; return true;
 case 501:
  if (Now < At + .9) return true;
  {
   auto* Client = World->GetGameViewport();
   Expect(Story(TEXT("StoryRecording")) && !Obj(Player, TEXT("ActiveInstrument")) && !Player->bShowMouseCursor &&
    Client->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown,
    TEXT("Leaving the monitor releases its controls and reacquires the desk with recording still active"));
   BeforeRecordExitLook = Num(Rig, TEXT("LookFractionX"));
   Client->InputAxis(Client->Viewport, 0, EKeys::MouseX, 72, .016f, 1);
  }
  Stage = 502; At = Now; return true;
 case 502:
  Expect(FMath::Abs(Num(Rig, TEXT("LookFractionX")) - BeforeRecordExitLook) > .02,
   TEXT("Relative viewport mouse input actually moves the desk camera while recording"));
  Expect(InteractionAccess::FocusActor(World, Deck), TEXT("Recording continues while the player switches to the deck"));
  Stage = 50; At = Now; return true;
 case 49:
  if (Now < At + 3 && !Story(TEXT("StoryRecording"))) return true;
  Expect(Flag(Deck, TEXT("HasCassette")) && Flag(Deck, TEXT("Playing")) && Story(TEXT("StoryRecording")),
    TEXT("Assisted recording waits for physical insertion before pressing PLAY"));
  Stage = 51;
  At = Now;
  return true;
 case 50:
  if (Now < At + .75) return true;
  if (ManualTape) Press(Deck, TEXT("button_1"));
  else Run(Deck, TEXT("DeckPlay"));
  Stage = 51;
  At = Now;
  return true;
 case 51:
  if (Now < At + 15.0 && (Now < At + 11.0 || Num(Deck, TEXT("PositionSeconds")) < 10.05)) return true;
  UE_LOG(LogTemp, Display, TEXT("STORY VERIFY T0 position %.3f / %.3f recording=%d elapsed=%.3f"),
    Num(Deck, TEXT("PositionSeconds")), Num(Deck, TEXT("DurationSeconds")), Story(TEXT("StoryRecording")),
    World->GetTimeSeconds()-Num(Manager, TEXT("StoryRecordStarted")));
  Expect(InteractionAccess::Property(Player, TEXT("ActiveInstrument")) == Monitor || InteractionAccess::FocusActor(World, Monitor),
    TEXT("The monitor remains accessible after playback"));
  Stage = 6;
  At = Now;
  return true;
 case 6:
  if (Now < At + .85) return true;
  Expect(!Story(TEXT("StoryRecording")) && Story(TEXT("StoryT0Captured")) && Visible(TEXT("StoryFilesHeader")) &&
    Visible(TEXT("StoryListenT0")) && !Visible(TEXT("StoryListenBrief")), TEXT("T0 automatically appears in the archive on normal end of tape"));
  Run(Deck, TEXT("EjectTape"));
  Tune(153475);
  Expect(FMath::IsNearlyEqual(Num(Radio, TEXT("StationFrequencyKHz")),153475,.1), TEXT("The brief channel has its own receiver profile"));
  Expect(Tap(TEXT("StorySourceRadio")) && ReceiverVerify::Int(Manager, TEXT("StorySource")) == 1, TEXT("Radio source can be selected on the CRT"));
  Stage = 601;
  At = Now;
  return true;
 case 601:
  if (ReceiverVerify::Int(Manager, TEXT("StoryTimerMinute")) != 10 && TimerAdjustments < 3)
  {
   ++TimerAdjustments;
   Tap(TEXT("StoryChangeTime"));
   At = Now;
   return true;
  }
  Expect(ReceiverVerify::Int(Manager, TEXT("StoryTimerMinute")) == 10, TEXT("The CRT time button can select 23:10"));
  if (ManualTape)
  {
   Stage = 61; At = Now; return true;
  }
  Expect(Tap(TEXT("StoryArmTimer")) && Story(TEXT("StoryTimerArmed")), TEXT("The timer can be armed from the CRT"));
  Photo(TEXT("timer-ready.png"));
  InteractionAccess::Back(World);
  break;
 case 61:
  {
   auto* Timer = UI->GetWidgetFromName(TEXT("StoryArmTimer"));
   const bool Routed = ClickTerminalWithSlate(World, Surface, Timer, EKeys::LeftMouseButton);
   Expect(Routed && Story(TEXT("StoryTimerArmed")), TEXT("The hardware mouse click arms the timer"));
   if (!Story(TEXT("StoryTimerArmed"))) Tap(TEXT("StoryArmTimer"));
   Photo(TEXT("timer-ready.png"));
   Expect(ClickTerminalWithSlate(World, Surface, Timer, EKeys::RightMouseButton),
    TEXT("RMB on the timer button is routed through the hardware mouse path"));
  }
  Stage = 7; At = Now; return true;
 case 7:
  if (Now < At + .9) return true;
  if (ManualTape)
   Expect(!InteractionAccess::Property(Player, TEXT("ActiveInstrument")) && !Player->bShowMouseCursor &&
    World->GetGameViewport()->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown &&
    !Player->IsLookInputIgnored(), TEXT("Timer click and RMB on the same screen immediately restore overview camera input"));
  {
   auto* Turn = FindFProperty<FNumericProperty>(Rig->GetClass(), TEXT("RoomTurn"));
   Turn->SetFloatingPointPropertyValue(Turn->ContainerPtrToValuePtr<void>(Rig), 1.0);
   Run(Rig, TEXT("ApplyRoomTurnPose"));
   Rig->SetActorTickEnabled(false);
   auto* Camera = Player->GetViewTarget();
   auto* Mesh = CastChecked<UStaticMeshComponent>(Obj(Bed, TEXT("BedBase")));
   Camera->SetActorRotation((Mesh->Bounds.Origin + FVector(0,0,Mesh->Bounds.BoxExtent.Z*.35) - Camera->GetActorLocation()).Rotation());
   InteractionAccess::Gaze(World);
   Expect(InteractionAccess::Property(Player,TEXT("HoveredInstrument"))==Bed, TEXT("The bed is selectable through the gameplay gaze"));
   BeforeRestView = Player->GetViewTarget();
   BeforeRestHeight = Player->PlayerCameraManager->GetCameraLocation().Z;
   InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, true);
  }
  break;
 case 8:
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, false);
  Expect(Story(TEXT("StoryResting")) && Shift() == 0 && !Player->bEnableClickEvents, TEXT("Sleep locks input before changing shift"));
  if (ShapedStand)
  {
   Expect(FMath::Abs(Player->PlayerCameraManager->GetCameraLocation().Z - BeforeRestHeight) < 10.,
    TEXT("The stand starts with a small weight shift instead of an immediate rise"));
   Stage = 801;
   At = Now;
   return true;
  }
  if (RestMotion)
  {
   Expect(Player->PlayerCameraManager->GetCameraLocation().Z > BeforeRestHeight + 8.,
    TEXT("The camera is already rising before the first sleep fade"));
   Photo(TEXT("stand-before-sleep.png"));
  }
  else
   Photo(TEXT("eyes-closing.png"));
  break;
 case 801:
  if (Now < At + .42) return true;
  Expect(Player->PlayerCameraManager->GetCameraLocation().Z > BeforeRestHeight + 14.,
   TEXT("The camera rises before the first sleep fade"));
  Photo(TEXT("stand-before-sleep.png"));
  Stage = 9;
  At = Now;
  return true;
 case 9:
  if (Now < At + (ShapedStand ? 3.35 : RestMotion ? 2.9 : 2.45)) return true;
  Expect(Shift() == 1 && !Story(TEXT("StoryResting")) && Player->bEnableClickEvents && Story(TEXT("StoryBriefCaptured")), TEXT("Wake opens the eyes at 23:20 and keeps the timed brief"));
  if (RestMotion)
   Expect(Player->GetViewTarget() == BeforeRestView.Get() && !Obj(Bed, TEXT("RestPreviousView")),
    TEXT("The first wake restores the original view and clears the temporary reference"));
  if (ManualTape) Expect(SpectrumReceiving() == 0.f && !Receiver->IsPlaying(), TEXT("Wake without live audio selects the independent empty sweep"));
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("StoryT0Captured")) && Flag(Saved, TEXT("StoryBriefCaptured")) && !Flag(Saved, TEXT("StoryTimerArmed")), TEXT("Wake autosave contains the two recordings and a consumed timer"));
  }
  if (RestCameraOnly)
  {
   Bool(Manager, TEXT("StoryReservePassed"), true);
   Bool(Radio, TEXT("Powered"), false);
   Run(Radio, TEXT("RefreshReception"));
   BeforeRestView = Player->GetViewTarget();
   BeforeRestHeight = Player->PlayerCameraManager->GetCameraLocation().Z;
   Run(Bed, TEXT("BeginRest"));
   Run(Bed, TEXT("BeginRest"));
   Stage = 1371; At = Now; return true;
  }
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("Monitor can be used after the wake transition"));
  break;
 case 10:
  if (Now < At + .75) return true;
  Run(Monitor, TEXT("OpenRecords"));
  break;
 case 11:
  Expect(Tap(TEXT("StoryListenBrief")) && IsValid(Obj(Manager, TEXT("StoryArchiveAudio"))), TEXT("The scheduled file is playable from the archive"));
  if (LiveFlow)
  {
   auto* T1 = Cast<AActor>(Obj(Deck, TEXT("StoryPhysicalT1")));
   Expect(Tap(TEXT("StoryStopAudio")) && T1 && T1 != Cassette() &&
    T1->GetRootComponent()->GetAttachParent() == Obj(Deck, TEXT("SecondCassetteTray")) && !UI->GetWidgetFromName(TEXT("StoryPrepareT1")),
    TEXT("A second physical cassette appears after sleep without an archive selector"));
   if (!Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
    Expect(ThoughtText() == TEXT("[Я] Этой кассеты здесь не было."), TEXT("The operator notices the new T1"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator can approach T1"));
   Stage = 112; At = Now; return true;
  }
  Expect(Tap(TEXT("StoryStopAudio")) && Tap(TEXT("StoryPrepareT1")) && Story(TEXT("StoryT1Selected")), TEXT("T1 becomes selectable after the first rest"));
  if (RevisedSpeech)
  {
   Expect(!Story(TEXT("StorySOS")) && !Story(TEXT("StorySOSPending")), TEXT("The second shift stays on the normal program before the report"));
   Bool(Manager, TEXT("StoryT1Captured"), true);
   Run(Manager, TEXT("RefreshStoryArchive"));
   Stage = 110;
   At = Now;
   return true;
  }
  Run(Monitor, TEXT("OpenJournal"));
  break;
 case 112:
  if (Now < At + .75) return true;
  if (auto* T1 = Obj(Deck, TEXT("StoryPhysicalT1")))
  {
   auto* Shell = CastChecked<UPrimitiveComponent>(Obj(T1, TEXT("CassetteShell")));
   const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
   FHitResult Hit;
   const bool Clickable = World->LineTraceSingleByChannel(Hit, Eye, Shell->Bounds.Origin,
    ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(T1Shell), true));
   Expect(Clickable && Hit.GetComponent() == Shell, TEXT("The physical T1 shell is unobstructed from the deck camera"));
   Photo(TEXT("physical-t1.png"));
   Press(T1, TEXT("CassetteShell"));
  }
  Expect(Story(TEXT("StoryT1Selected")) && Flag(Deck, TEXT("CassetteMoving")), TEXT("Clicking the second cassette begins the physical insertion of T1"));
  Stage = 113; At = Now; return true;
 case 113:
  if (Now < At + 1.05) return true;
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
   Expect(ThoughtText() == TEXT("[Я] Этой кассеты здесь не было."), TEXT("The operator notices the new T1 after regaining control"));
  Expect(Flag(Deck, TEXT("HasCassette")) && Cassette() == Obj(Deck, TEXT("StoryPhysicalT1")), TEXT("T1 is in the drive and T0 remains separate"));
  if (T1GeometryOnly) { Finish(); return true; }
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("T1 recording can be prepared at the PC"));
  Stage = 114; At = Now; return true;
 case 114:
  if (Now < At + .75) return true;
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 115; At = Now; return true;
 case 115:
  Expect(Tap(TEXT("StorySourceTape")), TEXT("The PC switches to the tape input"));
  Stage = 1151; At = Now; return true;
 case 1151:
  Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording")), TEXT("The PC is armed for manual T1 digitization"));
  Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator returns to the physical deck"));
  Stage = 116; At = Now; return true;
 case 116:
  if (Now < At + .75) return true;
  Press(Deck, TEXT("button_1"));
  Expect(Flag(Deck, TEXT("Playing")) && Story(TEXT("StoryRecording")) &&
   CastChecked<USoundBase>(Obj(Deck, TEXT("Sound")))->GetFName() == TEXT("SW_TapeT1Reverse"), TEXT("Physical PLAY runs the backward T1 track"));
  IdleReel = CastChecked<USceneComponent>(Obj(Obj(Deck, TEXT("StoryOriginalTape")), TEXT("ReelA")))->GetRelativeRotation();
  ActiveReel = CastChecked<USceneComponent>(Obj(Cassette(), TEXT("ReelA")))->GetRelativeRotation();
  Stage = 1161; At = Now; return true;
 case 1161:
  if (Now < At + .7) return true;
  Expect(CastChecked<USceneComponent>(Obj(Obj(Deck, TEXT("StoryOriginalTape")), TEXT("ReelA")))->GetRelativeRotation().Equals(IdleReel, .01) &&
    !CastChecked<USceneComponent>(Obj(Cassette(), TEXT("ReelA")))->GetRelativeRotation().Equals(ActiveReel, .01),
   TEXT("Only the inserted T1 rotates while the tray cassette remains stationary"));
  Stage = 117; At = Now; return true;
 case 117:
  if (Now < At + 36 && !Story(TEXT("StoryT1Captured"))) return true;
  Expect(Story(TEXT("StoryT1Captured")), TEXT("A real T1 playback unlocks the PC reverse"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("A digitized T1 can be accessed at the PC"));
  Stage = 118; At = Now; return true;
 case 118:
  if (Now < At + .75) return true;
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 110; At = Now; return true;
 case 110:
  Expect(Tap(TEXT("StoryReverseT1")) && Story(TEXT("StoryArchiveT1Active")), TEXT("Reversing the digitized T1 starts caption tracking"));
  Stage = 111;
  At = Now;
  return true;
 case 111:
  if (Spoken)
  {
   for (const auto& Sample : {TPair<double, const TCHAR*>(23.99, TEXT("[Предшественник] Там")),
        {24.30, TEXT("[Предшественник] Там кто-то")}, {24.65, TEXT("[Предшественник] Там кто-то есть.")},
        {27.04, TEXT("[Голос из радио] Там кто-то есть.")}})
   {
    Number(Manager, TEXT("StoryPCStarted"), World->GetTimeSeconds() - Sample.Key);
    auto Caption = Subtitle();
    if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
     Expect(Caption.RemoveFromStart(TEXT("[Компьютер] ")), TEXT("Archive playback labels the computer as the source"));
    Expect(Caption == Sample.Value, Sample.Value);
   }
  }
  else for (const auto& Sample : {TPair<double, const TCHAR*>(24.1, TEXT("[Предшественник] Там кто-то есть.")),
                            {26.7, TEXT("[Голос из радио] Я здесь.")}, {29.1, TEXT("[Предшественник] Это не я.")}})
  {
   Number(Manager, TEXT("StoryArchiveT1Started"), World->GetTimeSeconds() - Sample.Key);
   Run(Manager, TEXT("RefreshStorySpeech"));
   Expect(Subtitle() == Sample.Value, Sample.Value);
  }
  Number(Manager, TEXT("StoryArchiveT1Started"), World->GetTimeSeconds() - 32.0);
  Expect(Tap(TEXT("StoryStopAudio")), TEXT("The physical CRT Stop button ends archive playback"));
  Run(Manager, TEXT("RefreshStorySpeech"));
  Expect(Story(TEXT("StoryT1ThoughtHeard")) && ThoughtText() == TEXT("[Я] Кому он ответил?"), TEXT("T1 completion sets the protagonist's thought"));
  Run(Monitor, TEXT("OpenJournal"));
  Stage = 12;
  At = Now;
  return true;
 case 12:
  Expect(Tap(TEXT("Zapischik_1")), TEXT("The second shift has a report form"));
  Stage = 120;
  At = Now;
  return true;
 case 120:
  {
   auto* Option = CastChecked<UButton>(UI->GetWidgetFromName(TEXT("Option_1")));
   Expect(CastChecked<UTextBlock>(Option->GetContent())->GetText().ToString() == TEXT("АБ37"), TEXT("The report offers the heard control group"));
  }
  if (ManualTape)
  {
   Expect(Tap(TEXT("Option_4")) && PickedCode() == TEXT("АБ30"), TEXT("A wrong report option still displays the exact clicked code"));
   Expect(Tap(TEXT("CreateSendReport")) && !Story(TEXT("StorySOSPending")), TEXT("The wrong control group does not schedule SOS"));
  }
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder"))) Bool(Manager, TEXT("StoryBriefCaptured"), false);
  Expect(Tap(TEXT("Option_1")) && (!ManualTape || PickedCode() == TEXT("АБ37")) && Tap(TEXT("CreateSendReport")) &&
   (RevisedSpeech ? Story(TEXT("StorySOSPending")) && !Story(TEXT("StorySOS")) : Story(TEXT("StorySOS"))),
   TEXT("Accepted АБ37 schedules SOS without playing it immediately"));
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder"))) Bool(Manager, TEXT("StoryBriefCaptured"), true);
  if (RevisedSpeech)
  {
   Run(Manager, TEXT("SaveAuto"));
   auto* Pending = UGameplayStatics::LoadGameFromSlot(Prefix + TEXT("_Auto"), 0);
   Expect(Pending && Flag(Pending, TEXT("StorySOSPending")) && !Flag(Pending, TEXT("StorySOS")),
    TEXT("A save made during the delay stores the pending SOS separately"));
   if (Pending)
   {
    FindFProperty<FObjectProperty>(Manager->GetClass(), TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Pending);
    Run(Manager, TEXT("RestoreWorkstation"));
   }
  }
  Tune(LiveFlow ? 153475 : 153450);
  if (LiveFlow) { Stage = 1201; At = Now; return true; }
  Stage = 13;
  At = Now;
  return true;
 case 1201:
  if (Now < At + .7) return true;
  Expect(!Story(TEXT("StorySOS")) && Num(Manager, TEXT("StorySOSTunedAt")) < 0, TEXT("An off-channel receiver never starts the SOS timer"));
  Tune(153450);
  Stage = 1202; At = Now; return true;
 case 1202:
  if (Now < At + 1.4) return true;
  Expect(!Story(TEXT("StorySOS")) && Num(Manager, TEXT("StorySOSTunedAt")) >= 0, TEXT("Reception begins the ten-second SOS wait"));
  Tune(153475);
  Stage = 1203; At = Now; return true;
 case 1203:
  Expect(Num(Manager, TEXT("StorySOSTunedAt")) < 0, TEXT("Retuning resets the SOS wait"));
  Tune(153450);
  Stage = 1204; At = Now; return true;
 case 1204:
  if (Now < At + 9.4) return true;
  Expect(!Story(TEXT("StorySOS")), TEXT("SOS is still pending before ten continuous seconds"));
  Stage = 13; return true;
 case 13:
  if (RevisedSpeech && Now < At + (LiveFlow ? 11.5 : 8.) && (!Story(TEXT("StorySOS")) || Receiver->VolumeMultiplier <= .02f)) return true;
  Expect(Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_ClimberSOS") && Receiver->IsPlaying() && Receiver->VolumeMultiplier > .02f,
    TEXT("SOS is playing through the physical receiver at 153.450"));
  if (ManualTape) Expect(SpectrumReceiving() == 1.f, TEXT("A live tuned call enables the spectrum plot"));
  if (AutoSOS)
  {
   Expect(Story(TEXT("StorySOSRecording")) && !Story(TEXT("StorySOSCaptured")),
    TEXT("Incoming SOS keeps a fallback buffer before the player presses Record"));
   Run(Manager, TEXT("ReplayStationSignal"));
   auto* Replay = Cast<UAudioComponent>(Obj(Manager, TEXT("StoryArchiveAudio")));
   Expect(Receiver->IsPlaying() && (!Replay || !Replay->IsPlaying()), TEXT("Unsaved SOS cannot play a repeat or stop the live capture"));
   const double Start = Num(Radio, TEXT("StorySignalStarted"));
   Run(Manager, TEXT("ToggleStoryRecording"));
   Expect(Story(TEXT("StorySOSRecording")), TEXT("Pressing Record does not cancel the active SOS capture"));
   if (Manager->GetClass()->FindPropertyByName(TEXT("StorySOSManualRecording")))
    Expect(Story(TEXT("StorySOSManualRecording")) && Receiver->IsPlaying() &&
     Num(Radio, TEXT("StorySignalStarted")) == Start, TEXT("Record takes ownership of the live SOS without restarting it"));
  }
  Tune(153475);
  Expect(Receiver->VolumeMultiplier < .001f, TEXT("An unrelated frequency cannot play SOS speech"));
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
   Expect(!Subtitle().StartsWith(TEXT("[Радио]")), TEXT("Tuning away from SOS immediately suppresses the receiver caption"));
  if (ManualTape) Expect(SpectrumReceiving() == 0.f, TEXT("Retuning to empty air restores the moving baseline"));
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 130;
  At = Now;
  return true;
 case 130:
  if (AutoSOS)
  {
   if (Now < At + .65) return true;
   Expect(!Story(TEXT("StorySOSRecording")) && !Story(TEXT("StorySOSCaptured")) && !Visible(TEXT("StoryListenSOS")),
    TEXT("Losing the signal discards the partial capture and leaves archive playback locked"));
   Tune(153450);
   Expect(!Receiver->IsPlaying(), TEXT("Retuning cannot resume the interrupted SOS before a fresh recording starts"));
   Stage = 1301; At = Now; return true;
  }
  if (LiveFlow) Expect(Tap(TEXT("StorySourceRadio")), TEXT("The operator can select radio after digitizing T1"));
  Expect(Tap(TEXT("StoryRecord")) && !Story(TEXT("StoryRecording")), TEXT("Recording refuses an unrelated channel"));
  Tune(153450);
  {
   const double Before = ManualTape ? Num(Radio, TEXT("StorySignalStarted")) : 0.;
   const bool StartedLive = Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording"));
   Expect(StartedLive && (!LiveFlow || (Num(Radio, TEXT("StorySignalStarted")) == Before && Num(Manager, TEXT("StoryLiveOffset")) > .2)),
     TEXT("Recording captures the running program without restarting it"));
  }
  Tune(153475);
  Stage = 131;
  At = Now;
  return true;
 case 1301:
  if (Now < At + 12 && !Story(TEXT("StorySOSRecording"))) return true;
  Expect(Story(TEXT("StorySOSRecording")) && Receiver->IsPlaying(), TEXT("Retuning restarts SOS capture from the beginning"));
  if (Manager->GetClass()->FindPropertyByName(TEXT("StorySOSManualRecording")))
  {
   Expect(!Story(TEXT("StorySOSManualRecording")), TEXT("The interrupted manual recording does not carry into a fresh call"));
   if (FParse::Param(FCommandLine::Get(), TEXT("StoryManualSOS")))
    Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StorySOSManualRecording")), TEXT("The live terminal Record button starts manual SOS recording"));
  }
  Stage = 132; At = Now; return true;
 case 131:
  Expect(!Story(TEXT("StoryRecording")) && !Story(TEXT("StorySOSCaptured")), TEXT("Losing radio reception interrupts the recording"));
  if (Spoken)
  {
   Expect(Tap(TEXT("StoryRepeatRadio")), TEXT("The terminal can request a repeat of the incoming SOS"));
   auto* Audio = Cast<UAudioComponent>(Obj(Manager, TEXT("StoryArchiveAudio")));
   Expect(Audio && Audio->GetOwner() == Monitor && Audio->IsPlaying() && Audio->Sound &&
    Audio->Sound->GetFName() == TEXT("SW_ClimberSOS") && !Receiver->IsPlaying(),
    TEXT("The repeat plays on the physical computer and the receiver stops the duplicate"));
   Stage = 1311; At = Now; return true;
  }
  Tune(153450);
  Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording")), TEXT("Recording can be retried after reception returns"));
  Stage = 132;
  At = Now;
  return true;
 case 1311:
  if (Now < At + .65) return true;
  Expect(Tap(TEXT("StoryRecord")) && Story(TEXT("StoryRecording")) && Num(Manager, TEXT("StoryLiveOffset")) > .3,
   TEXT("The PC repeat is recorded without retuning or restarting its playback"));
  Stage = 132; At = Now; return true;
 case 132:
  if (Now < At + 35 && (Story(TEXT("StoryRecording")) || (AutoSOS && Story(TEXT("StorySOSRecording"))))) return true;
  Expect(!Story(TEXT("StoryRecording")) && Story(TEXT("StorySOSCaptured")) && Visible(TEXT("StoryListenSOS")), TEXT("A full SOS capture unlocks its archive entry"));
  if (AutoSOS)
  {
   Expect(FMath::IsNearlyZero(Num(Manager, TEXT("StorySOSOffset"))), TEXT("The automatic SOS archive contains the start of the call"));
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("StorySOSCaptured")), TEXT("Completing automatic capture saves immediately"));
   if (Saved && Saved->GetClass()->FindPropertyByName(TEXT("StorySOSRecordedByPlayer")))
    Expect(Flag(Saved, TEXT("StorySOSRecordedByPlayer")) == FParse::Param(FCommandLine::Get(), TEXT("StoryManualSOS")),
     TEXT("The archived SOS stores whether the operator recorded it or fallback saved it"));
   Run(Manager, TEXT("ReplayStationSignal"));
   auto* Replay = Cast<UAudioComponent>(Obj(Manager, TEXT("StoryArchiveAudio")));
   Expect(Replay && Replay->IsPlaying() && Replay->Sound && Replay->Sound->GetFName() == TEXT("SW_ClimberSOS"),
    TEXT("Once archived, SOS can be replayed on the terminal"));
  }
  else if (LiveFlow) Expect(Num(Manager, TEXT("StorySOSOffset")) > .3, TEXT("The saved SOS begins at the actual recording position"));
  if (RevisedSpeech)
   Expect(Story(TEXT("StorySOSThoughtHeard")) && ThoughtText() == TEXT("[Я] Если это правда, они всё ещё там."), TEXT("The protagonist's response to SOS is captioned once"));
  Run(Manager, TEXT("SaveAuto"));
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("StorySOS")) && Flag(Saved, TEXT("StorySOSCaptured")), TEXT("SOS phase and recording survive saving"));
   if (Saved)
   {
    Bool(Manager, TEXT("StorySOS"), false);
    Bool(Manager, TEXT("StoryBriefCaptured"), false);
    FindFProperty<FObjectProperty>(Manager->GetClass(), TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Saved);
    Run(Manager, TEXT("RestoreWorkstation"));
    const bool OnAir = Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_ClimberSOS");
    Expect(Story(TEXT("StoryBriefCaptured")) && Story(TEXT("StorySOS")) && Story(TEXT("StorySOSCaptured")) &&
     (RevisedSpeech ? !OnAir && Story(TEXT("StorySOSThoughtHeard")) : OnAir),
     TEXT("Reload restores the archived SOS without restarting the story monologue"));
   }
  }
  if (SecondShift)
  {
   // Restoring the checkpoint can return the camera to room view.
   Run(Player, TEXT("ReturnToDesk"));
   Stage = 1321;
  }
  else
  {
   Run(Manager, TEXT("StartNewGame"));
   Stage = 14;
  }
  At = Now;
  return true;
 case 1321:
  if (Now < At + .75) return true;
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The operator returns to the monitor after restoring the SOS checkpoint"));
  Stage = 1322; At = Now; return true;
 case 1322:
  if (Now < At + .85) return true;
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 133; At = Now; return true;
 case 133:
  Expect(Visible(TEXT("StorySOSHelp")) && Visible(TEXT("StorySOSDelegate")) && Visible(TEXT("StorySOSLocal")), TEXT("Captured SOS exposes all three approved outcomes"));
  Photo(TEXT("sos-choices.png"));
  Stage = 1331; At = Now; return true;
 case 1331:
  Expect(Tap(TEXT("StorySOSDelegate")) && ReceiverVerify::Int(Manager, TEXT("StorySOSDecision")) == 2, TEXT("Delegating the SOS decision advances the shift"));
  Dispatch = Story(TEXT("StoryDispatch"));
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && ReceiverVerify::Int(Saved, TEXT("StorySOSDecision")) == 2 && Flag(Saved, TEXT("StoryDispatch")) == Dispatch,
     TEXT("The single delegation outcome is written to the checkpoint"));
  }
  Tune(153500);
  Expect(Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_BaseReserve"), TEXT("The reserve transmits the supplied voice on 153.500"));
  Number(Radio, TEXT("Filter"), .2);
  Run(Radio, TEXT("UpdateAudioLevel"));
  Expect(Receiver->VolumeMultiplier < .07f, TEXT("The low filter setting muffles the reserve transmission"));
  Run(Monitor, TEXT("OpenJournal"));
  Stage = 134;
  At = Now;
  return true;
 case 134:
  Expect(Tap(TEXT("Zapischik_1")), TEXT("Journal opens the reserve form after choosing an SOS response"));
  break;
 case 135:
  {
   const FString Label = CastChecked<UTextBlock>(CastChecked<UButton>(UI->GetWidgetFromName(TEXT("Option_1")))->GetContent())->GetText().ToString();
   auto* Pages = CastChecked<UWidgetSwitcher>(UI->GetWidgetFromName(TEXT("JournalManager")));
   UE_LOG(LogTemp, Display, TEXT("STORY VERIFY reserve form index=%d, option='%s'"), Pages->GetActiveWidgetIndex(), *Label);
   Expect(Pages->GetActiveWidgetIndex() == 1 && Label == TEXT("42"), TEXT("The active reserve report offers the code heard on air"));
  }
  Expect(Tap(TEXT("Option_1")) && Tap(TEXT("CreateSendReport")) && !Story(TEXT("StoryReservePassed")), TEXT("Reserve refuses an unfiltered guess"));
  Number(Radio, TEXT("Filter"), .68);
  Run(Radio, TEXT("UpdateAudioLevel"));
  Run(Monitor, TEXT("OpenJournal"));
  break;
 case 136:
  Expect(Tap(TEXT("Zapischik_1")), TEXT("Reserve report remains available after correcting the filter"));
  break;
 case 137:
  Expect(Tap(TEXT("Option_1")) && Tap(TEXT("CreateSendReport")) && Story(TEXT("StoryReservePassed")), TEXT("A valid 42 report unlocks the second rest"));
  Run(Deck, TEXT("InsertTape"));
  Run(Bed, TEXT("BeginRest"));
  Expect(!Story(TEXT("StoryResting")) && Shift() == 1, TEXT("Second rest is blocked while the deck is occupied"));
  Run(Deck, TEXT("EjectTape"));
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
  {
   Run(Bed, TEXT("BeginRest"));
   Expect(!Story(TEXT("StoryResting")) && Shift() == 1, TEXT("Second rest refuses to start while the receiver is on"));
   Bool(Radio, TEXT("Powered"), false);
   Run(Radio, TEXT("RefreshReception"));
  }
  BeforeRestView = Player->GetViewTarget();
  BeforeRestHeight = Player->PlayerCameraManager->GetCameraLocation().Z;
  Run(Bed, TEXT("BeginRest"));
  Expect(Story(TEXT("StoryResting")), TEXT("Second rest uses the same fade with an empty deck"));
  if (RestMotion) { Stage = 1371; At = Now; return true; }
  break;
 case 1371:
  if (ShapedStand && Now < At + .76) return true;
  Expect(Shift() == 1 && !Player->bEnableClickEvents && Player->PlayerCameraManager->GetCameraLocation().Z > BeforeRestHeight + 8.,
   TEXT("Second rest also raises the camera while input stays locked"));
  Stage = 138;
  return true;
 case 138:
  if (Now < At + (ShapedStand ? 4.2 : RestMotion ? 3.35 : 2.9)) return true;
  if (RestMotion)
   Expect(Player->GetViewTarget() == BeforeRestView.Get() && !Obj(Bed, TEXT("RestPreviousView")),
    TEXT("The second wake restores the original view and clears the temporary reference"));
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && ReceiverVerify::Int(Saved, TEXT("CurrentShift")) == 2 && Flag(Saved, TEXT("StoryTXActive")),
    TEXT("The second wake persists the new shift and active TX to autosave"));
  }
  if (ManualTape && !LiveFlow)
  {
   Expect(Shift() == 2 && Story(TEXT("StoryTXActive")) && Flag(Deck, TEXT("StoryTXBlank")) && !Flag(Deck, TEXT("HasCassette")) &&
    !Flag(Deck, TEXT("StoryTXWriting")) && Cassette()->GetRootComponent()->GetAttachParent() == Obj(Deck, TEXT("CassetteTray")),
    TEXT("The second wake leaves a blank TX in the tray and never starts the deck"));
   Expect(SpectrumReceiving() == 0.f && !Receiver->IsPlaying(), TEXT("The receiver keeps sweeping quietly until the manual REC command"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator can reach the tray on waking"));
   Stage = 1381; At = Now; return true;
  }
  Expect(Shift() == 2 && Story(TEXT("StoryTXActive")) && Flag(Deck, TEXT("HasCassette")) && Flag(Deck, TEXT("StoryTXWriting")) &&
   ReceiverVerify::Int(Deck, TEXT("LatchedButton")) == 5 && Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_NightTX"),
   TEXT("00:50 wake starts radio and physical cassette REC together"));
  if (RestCameraOnly)
  {
   Expect(!Story(TEXT("StoryResting")) && Player->bEnableClickEvents, TEXT("The second wake restores input despite a repeated sleep request"));
   Finish();
   return true;
  }
  if (LiveFlow)
  {
   auto* Scene = Obj(Manager, TEXT("FinaleScene"));
   Expect(Scene && CastChecked<UPrimitiveComponent>(Obj(Scene, TEXT("BoxHit")))->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
    !UI->GetWidgetFromName(TEXT("FinaleFindHint")), TEXT("During the dictation the box is locked and the archive has no search hint"));
  }
  if (Deck->FindFunction(TEXT("SpawnPhysicalTX")))
  {
   auto* TX = Obj(Deck, TEXT("StoryPhysicalTX"));
   auto* T0 = Obj(Deck, TEXT("StoryOriginalTape"));
   auto* T1 = Obj(Deck, TEXT("StoryPhysicalT1"));
   auto IsLabel = [](UObject* Tape, const TCHAR* ID)
   {
    return Tape && CastChecked<UTextRenderComponent>(Obj(Tape, TEXT("CassetteLabel")))->Text.ToString() == ID;
   };
   Expect(TX == Cassette() && TX != T0 && TX != T1 && IsLabel(TX, TEXT("TX")) && IsLabel(T0, TEXT("T0")) && IsLabel(T1, TEXT("T1")),
    TEXT("TX occupies the deck as a separate labelled cassette while T0 and T1 remain distinct"));
  }
  if (RevisedSpeech)
  {
   auto* CaptionTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverCaptions"));
   Expect(CaptionTable && !CaptionTable->GetRowNames().ContainsByPredicate([](FName Row) {
     return Row.ToString().StartsWith(TEXT("NightTX_"));
   }), TEXT("Night dictation has no spoilers in the radio caption table"));
  }
  Run(Deck, TEXT("EjectTape"));
  Expect(Flag(Deck, TEXT("HasCassette")) && Flag(Deck, TEXT("StoryTXWriting")), TEXT("Active automatic tape write stays consistent during an attempted eject"));
  {
   auto* Pending = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Pending && Flag(Pending, TEXT("StoryTXActive")) && !Flag(Pending, TEXT("StoryTXReady")) &&
     Flag(Pending, TEXT("DeckInserted")) && !Flag(Pending, TEXT("DeckPlaying")), TEXT("Autosave distinguishes pending REC from ordinary tape playback"));
   if (Pending)
   {
    FindFProperty<FObjectProperty>(Manager->GetClass(),TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Pending);
    Run(Manager, TEXT("RestoreWorkstation"));
    Expect(Flag(Deck, TEXT("StoryTXWriting")) && Num(Deck, TEXT("PositionSeconds")) < .08 && !Story(TEXT("StoryTXReady")),
     TEXT("Loading during REC safely restarts the pending physical recording"));
   }
  }
  if (LiveFlow) Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator can approach TX after the automatic sequence"));
  break;
 case 1381:
  if (Now < At + .75) return true;
  Press(Deck, TEXT("button_5"));
  Expect(!Flag(Deck, TEXT("StoryTXWriting")), TEXT("REC cannot load a cassette by itself"));
  Press(Cassette(), TEXT("CassetteShell"));
  Stage = 1382; At = Now; return true;
 case 1382:
  if (Now < At + 1.) return true;
  Expect(Flag(Deck, TEXT("HasCassette")) && !Flag(Deck, TEXT("StoryTXWriting")), TEXT("TX stays blank after manual insertion"));
  Press(Deck, TEXT("button_1"));
  Expect(!Flag(Deck, TEXT("Playing")), TEXT("PLAY on the blank cassette cannot reveal the dictation"));
  Press(Deck, TEXT("button_5"));
  Expect(Flag(Deck, TEXT("StoryTXWriting")) && ReceiverVerify::Int(Deck, TEXT("LatchedButton")) == 5 &&
   Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_NightTX"), TEXT("The physical REC button starts both radio and TX recording"));
  {
   auto* CaptionTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverCaptions"));
   Expect(CaptionTable && !CaptionTable->GetRowNames().ContainsByPredicate([](FName Row) {
     return Row.ToString().StartsWith(TEXT("NightTX_"));
   }), TEXT("Night dictation has no spoilers in the radio caption table"));
  }
  Press(Cassette(), TEXT("CassetteShell"));
  Expect(Flag(Deck, TEXT("HasCassette")) && !Flag(Deck, TEXT("CassetteMoving")), TEXT("Attempted eject cannot interrupt active recording"));
  Run(Manager, TEXT("SaveAuto"));
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix + TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("DeckInserted")) && !Flag(Saved, TEXT("DeckPlaying")) && !Flag(Saved, TEXT("StoryTXReady")),
    TEXT("An unfinished TX save keeps the cassette seated and the transport stopped"));
   if (Saved)
   {
    FindFProperty<FObjectProperty>(Manager->GetClass(), TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Saved);
    Run(Manager, TEXT("RestoreWorkstation"));
   }
  }
  Expect(Flag(Deck, TEXT("HasCassette")) && Flag(Deck, TEXT("StoryTXBlank")) && !Flag(Deck, TEXT("StoryTXWriting")),
   TEXT("Reload waits for the operator to press REC again"));
  Press(Deck, TEXT("button_5"));
  Expect(Flag(Deck, TEXT("StoryTXWriting")), TEXT("Manual recording can be restarted after reload"));
  Stage = 139; At = Now; return true;
 case 139:
  if (Now < At + 17 && !Story(TEXT("StoryTXReady"))) return true;
  Expect(Story(TEXT("StoryTXReady")) && !Flag(Deck, TEXT("StoryTXWriting")) && !Story(TEXT("StoryTXCaptured")) &&
   Flag(Deck, TEXT("HasCassette")), TEXT("TX completes as a physical recording before a digital copy exists"));
  if (RevisedSpeech)
  {
   const auto* Expected = Manager->FindFunction(TEXT("RefreshMailBadge")) ? TEXT("[Я] Я даже не трогал питание. Чей это голос?") :
    LiveFlow ? TEXT("[Я] Радио и дека включились сами.") : TEXT("[Я] Этой кассеты здесь не было.");
   Expect(Subtitle() == Expected, TEXT("The protagonist's thought is captioned after the night dictation"));
  }
  Run(Deck, TEXT("DeckPlay"));
  break;
 case 140:
  if (Now < At + 2.0) return true;
  if (RevisedSpeech)
   Expect(CastFieldChecked<FTextProperty>(Deck->GetClass()->FindPropertyByName(TEXT("CurrentCaption")))->GetPropertyValue_InContainer(Deck).IsEmpty(),
    TEXT("The physical deck omits the night dictation captions"));
  {
   auto* Speaker = CastChecked<UAudioComponent>(Obj(Deck, TEXT("player_mp3")));
   Expect(Speaker->IsPlaying() && Speaker->Sound && Speaker->Sound->GetFName() == TEXT("SW_NightTX"), TEXT("PLAY reproduces the recorded TX from the physical deck speaker"));
   Expect(Receiver->bAllowSpatialization && Speaker->bAllowSpatialization && !Receiver->GetComponentLocation().Equals(Speaker->GetComponentLocation(), 20),
     TEXT("Radio and cassette are independent spatial sources in the stereo output"));
  }
  Run(Deck, TEXT("DeckStop"));
  if (ManualTape)
  {
   Press(Deck, TEXT("button_4"));
   Stage = 1401; At = Now; return true;
  }
  Expect(InteractionAccess::FocusActor(World, Monitor) || InteractionAccess::Property(Player, TEXT("ActiveInstrument")) == Monitor,
    TEXT("The player can return to the terminal with TX loaded"));
  break;
 case 1401:
  if (Now < At + 2.0 && (Num(Deck, TEXT("PositionSeconds")) > .06 || ReceiverVerify::Int(Deck, TEXT("TransportMode")) != 0)) return true;
  Expect(Num(Deck, TEXT("PositionSeconds")) <= .06 && ReceiverVerify::Int(Deck, TEXT("TransportMode")) == 0,
   TEXT("Manual rewind brings TX to the start for digital recording"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The operator returns to the terminal with TX loaded"));
  Stage = 141; At = Now; return true;
 case 141:
  if (Now < At + 1.0) return true;
  Run(Monitor, TEXT("OpenRecords"));
  break;
 case 142:
  if (ManualTape)
  {
   Expect(!Visible(TEXT("StoryListenTX")) && Tap(TEXT("StorySourceTape")) && Tap(TEXT("StoryRecord")) &&
    Story(TEXT("StoryRecording")) && !Flag(Deck, TEXT("Playing")), TEXT("Digital capture only arms the PC and waits for manual PLAY"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The operator moves to the deck to press PLAY"));
   Stage = 1422; At = Now; return true;
  }
  {
   auto* Button = CastChecked<UButton>(UI->GetWidgetFromName(TEXT("StoryTrainingButton")));
   const FString Caption = CastChecked<UTextBlock>(Button->GetContent())->GetText().ToString();
   Expect(!Visible(TEXT("StoryListenTX")) && Caption == TEXT("Оцифровать TX") && Tap(TEXT("StoryTrainingButton")) && Story(TEXT("StoryTrainingQueued")),
     TEXT("The terminal offers assisted TX digitization before its archive entry exists"));
  }
  Stage = 1421;
  At = Now;
  return true;
 case 1421:
  if (Now < At + 8.0 && !Story(TEXT("StoryRecording"))) return true;
  Expect(Story(TEXT("StoryRecording")) && Flag(Deck, TEXT("Playing")) && Num(Deck, TEXT("PositionSeconds")) < .6,
    TEXT("Assisted TX digitization rewinds after a partial playback and starts the capture"));
  Stage = 143;
  At = Now;
  return true;
 case 1422:
  if (Now < At + .75) return true;
  Press(Deck, TEXT("button_1"));
  Expect(Flag(Deck, TEXT("Playing")) && Story(TEXT("StoryRecording")), TEXT("Manual PLAY starts digitizing TX"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The operator can return to the archive during recording"));
  Stage = 1423; At = Now; return true;
 case 1423:
  if (Now < At + .75) return true;
  Run(Monitor, TEXT("OpenRecords"));
  Stage = 143; At = Now; return true;
 case 143:
  if (Now < At + 16 && !Story(TEXT("StoryTXCaptured"))) return true;
  Expect(Story(TEXT("StoryTXCaptured")) && Visible(TEXT("StoryListenTX")) && Tap(TEXT("StoryListenTX")), TEXT("Full TX playback creates a separate playable digital archive entry"));
  break;
 case 144:
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("StoryTXCaptured")) && Flag(Saved, TEXT("StoryTXReady")) && Flag(Saved, TEXT("StoryDispatch")) == Dispatch,
     TEXT("Saving preserves both copies and the original delegation outcome"));
   if (Saved)
   {
    FindFProperty<FObjectProperty>(Manager->GetClass(),TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Saved);
    Run(Manager, TEXT("RestoreWorkstation"));
    Expect(Story(TEXT("StoryTXCaptured")) && !Flag(Deck, TEXT("StoryTXWriting")) && Flag(Deck, TEXT("HasCassette")) &&
      CastChecked<USoundBase>(Obj(Deck, TEXT("Sound")))->GetFName() == TEXT("SW_NightTX"), TEXT("Reload restores the physical TX and archive without recording over them"));
   }
  }
  Run(Manager, TEXT("StartNewGame"));
  Stage = 14;
  At = Now;
  return true;
 case 14:
  if (Now < At + 3.0) return true;
  {
   auto* Menu = CastChecked<UUserWidget>(Obj(Manager, TEXT("View")));
   auto* Layer = Menu->GetWidgetFromName(TEXT("StoryIntro"));
   Expect(Story(TEXT("StoryIntroActive")) && Layer && Layer->GetVisibility() == ESlateVisibility::Visible && Player->bShowMouseCursor && !Player->bEnableClickEvents,
     TEXT("New Game shows the black prologue and locks interaction in the room"));
   Photo(TEXT("opening.png"), true);
  }
  break;
 case 15:
  {
   auto* Menu = CastChecked<UUserWidget>(Obj(Manager, TEXT("View")));
   auto* Enter = CastChecked<UButton>(Menu->GetWidgetFromName(TEXT("StoryIntroContinue")));
   if (Story(TEXT("StoryIntroActive"))) ClickInGameWindow(Enter);
   const bool Arrived = !Story(TEXT("StoryIntroActive")) && Story(TEXT("StoryOrdersIssued")) && Player->bEnableClickEvents;
   if (!Arrived && Now < At + 2.0) return true;
   Expect(Arrived, TEXT("The prologue button restores room controls and issues the first email"));
  }
  Finish();
  return true;
 case 160:
  if (Now < At + 2.) return true;
  Run(Manager, TEXT("StopComputerArchive"));
  Stage=161; At=Now; return true;
 case 161:
  if (Now < At + .5) return true;
  Expect(!Story(TEXT("StoryT1ThoughtHeard")) && !Story(TEXT("T1OrdersDelivered")), TEXT("Stopping T1 early leaves the next base task locked"));
  {
   struct {int32 Action;} Play{9};
   Manager->ProcessEvent(Manager->FindFunctionChecked(TEXT("StoryArchiveAction")), &Play);
  }
  Stage=162; At=Now; return true;
 case 162:
  if (!Story(TEXT("T1OrdersDelivered")) && Now < At + 37.) return true;
  Expect(Story(TEXT("StoryT1ThoughtHeard")) && Story(TEXT("T1OrdersDelivered")), TEXT("Full T1 playback releases the next base task"));
  {
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix + TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("StoryT1ThoughtHeard")), TEXT("The listened-T1 prerequisite is stored in the checkpoint"));
  }
  Finish();
  return true;
 case 150:
 {
  if (Now < At + .85) return true;
  auto* T1 = Obj(Deck, TEXT("StoryPhysicalT1"));
  Press(T1, TEXT("CassetteShell"));
  Expect(Flag(Deck, TEXT("StoryTXWriting")) && Obj(Deck, TEXT("QueuedNightTape")) == T1,
   TEXT("Clicking T1 during TX queues it without interrupting the dictation"));
  Stage=151; At=Now; return true;
 }
 case 151:
 {
  auto* T1 = Obj(Deck, TEXT("StoryPhysicalT1"));
  const bool Inserted = Cassette() == T1 && Flag(Deck, TEXT("HasCassette")) && !Flag(Deck, TEXT("CassetteMoving"));
  if (!Inserted && Now < At + 22.) return true;
  Expect(Inserted && Story(TEXT("StoryTXReady")) && !Obj(Deck, TEXT("QueuedNightTape")),
   TEXT("TX completes and the queued T1 is inserted automatically"));
  if (Inserted) Press(T1, TEXT("CassetteShell"));
  Stage=152; At=Now; return true;
 }
 case 152:
 {
  if (Now < At + 1.) return true;
  Press(Obj(Deck, TEXT("StoryOriginalTape")), TEXT("CassetteShell"));
  Stage=153; At=Now; return true;
 }
 case 153:
  if (Now < At + 1.) return true;
  Expect(Cassette() == Obj(Deck, TEXT("StoryOriginalTape")) && Flag(Deck, TEXT("HasCassette")),
   TEXT("T0 can be inserted after the dictation during the same night shift"));
  Finish();
  return true;
 }
 Next();
 return true;
}
}
