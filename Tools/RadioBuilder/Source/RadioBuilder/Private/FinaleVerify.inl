namespace FinaleVerify {
using namespace MenuVerify;

bool Tick()
{
 static int32 Stage = 0, Checks = 0, Failed = 0;
 static double At = 0, Began = FPlatformTime::Seconds();
 static FRotator InitialDish;
 static TWeakObjectPtr<UWidgetInteractionComponent> Mouse;
 static const FString Prefix = FString::Printf(TEXT("DA_FINALE_QA_%lld"), FDateTime::Now().GetTicks());
 const bool Good = FParse::Param(FCommandLine::Get(), TEXT("FinaleGood"));
 const bool ApprovedDelegation = Good && FParse::Param(FCommandLine::Get(), TEXT("FinaleAlreadyHeard"));
 const double Now = FPlatformTime::Seconds();
 auto Expect = [&](bool Result, const TCHAR* Description)
 {
  ++Checks;
  if (!Result) ++Failed;
  UE_LOG(LogTemp, Display, TEXT("FINALE VERIFY %s: %s"), Result ? TEXT("PASS") : TEXT("FAIL"), Description);
 };
 auto Finish = [&]()
 {
  UE_LOG(LogTemp, Display, TEXT("FINALE VERIFY COMPLETE %s: %d checks, %d failures"), Good ? TEXT("GOOD") : TEXT("BAD"), Checks, Failed);
  Stage = 99; At = Now;
  GEditor->RequestEndPlayMap();
 };
 auto Next = [&](int32 Number) { Stage = Number; At = Now; };
 if (Stage == 99)
 {
  if (!GEditor->PlayWorld && Now > At + 1.) { FPlatformMisc::RequestExitWithStatus(false, Failed ? 1 : 0); return false; }
  return true;
 }
 if (Now > Began + 150.) { Expect(false, TEXT("Run finished before timeout")); Finish(); return true; }
 if (Stage == 0)
 {
  GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;
  FRequestPlaySessionParams Params;
  Params.GlobalMapOverride = TEXT("/Game/StationIntegration/StationIntegrationMap");
  GEditor->RequestPlaySession(Params);
  Next(1);
  return true;
 }
 UWorld* World = GEditor->PlayWorld;
 if (!World || GShaderCompilingManager->IsCompiling()) return true;
 auto* Manager = InteractionAccess::Find(World, TEXT("BP_MenuManager_C"));
 auto* Control = InteractionAccess::Control(World);
 if (!Manager || !Control || !Obj(Manager, TEXT("View"))) return true;
 auto* HUD = CastChecked<UUserWidget>(Obj(Manager, TEXT("View")));
 if (Stage == 16)
 {
  if (Flag(Manager, TEXT("InGame")) && Now > At + 5.)
  {
   Expect(false, TEXT("One click on the ending button returns to the main menu"));
   Finish();
   return true;
  }
  if (Flag(Manager, TEXT("InGame")) || Now < At + 1.2) return true;
  Expect(!HUD->GetWidgetFromName(TEXT("MainContinue"))->GetIsEnabled(), TEXT("Completed run returns to main with Continue disabled"));
  Finish();
  return true;
 }
 if (World->GetTimeSeconds() < 2.) return true;
 auto* Scene = Cast<AActor>(Obj(Manager, TEXT("FinaleScene")));
 auto* Deck = InteractionAccess::Find(World, TEXT("BP_TapeDeckIntegrated_C"));
 auto* Radio = InteractionAccess::Find(World, TEXT("BP_RadioIntegrated_C"));
 auto* Monitor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
 if (!Scene || !Deck || !Radio || !Monitor)
 {
  if (Now > At + 4.) { Expect(false, TEXT("The gameplay map contains the final-act scene and station")); Finish(); }
  return true;
 }
 auto* Screen = CastChecked<UWidgetComponent>(Obj(Monitor, TEXT("Actor_widget")));
 auto* Terminal = Screen->GetUserWidgetObject();
 auto* Dish = Cast<AActor>(Obj(Scene, TEXT("Dish")));
 auto* Reflector = Scene->GetClass()->FindPropertyByName(TEXT("DishReflector")) ?
   Cast<UStaticMeshComponent>(Obj(Scene, TEXT("DishReflector"))) : nullptr;
 auto* Pedestal = Reflector ? CastChecked<UStaticMeshComponent>(Obj(Scene, TEXT("DishPedestal"))) : nullptr;
 auto* Inspector = CastChecked<UStaticMeshComponent>(Obj(Scene, TEXT("Inspector")));
 if (!Terminal || !Dish) { Expect(false, TEXT("The final-act scene found the authored dish and terminal")); Finish(); return true; }
 auto Press = [](UObject* Actor, const TCHAR* Part)
 {
  auto* B = CastChecked<UPrimitiveComponent>(Obj(Actor, Part));
  B->OnClicked.Broadcast(B, EKeys::LeftMouseButton);
 };
 auto Tap = [&](const TCHAR* Name) { auto* W = Terminal->GetWidgetFromName(Name); return W && TerminalVerify::Button(Mouse.Get(), Screen, W); };
 auto Click = [&](const TCHAR* Name) { return StoryPilotVerify::ClickInGameWindow(CastChecked<UButton>(HUD->GetWidgetFromName(Name))); };
 auto Shot = [&](const TCHAR* Name, bool UI = false)
 {
  const auto Dir = FPaths::ProjectSavedDir() / TEXT("FinaleChecks");
  IFileManager::Get().MakeDirectory(*Dir, true);
  // The Slate screenshot includes its window border. Do not reuse that size for the viewport.
  GScreenshotResolutionX = GScreenshotResolutionY = 0;
  FScreenshotRequest::RequestScreenshot(Dir / Name, UI, false);
 };
 auto Story = [&](const TCHAR* Name) { return Flag(Manager, Name); };
 switch (Stage)
 {
 case 1:
 {
  Expect(Flag(Scene, TEXT("BoxAvailable")) && Obj(Scene, TEXT("Box")), TEXT("Finale is bound to the actual marked box and dish"));
  InitialDish = Dish->GetActorRotation();
  String(Manager, TEXT("StoragePrefix"), Prefix);
  String(World->GetGameInstance(), TEXT("StoragePrefix"), Prefix);
  FindFProperty<FIntProperty>(Manager->GetClass(), TEXT("CurrentShift"))->SetPropertyValue_InContainer(Manager, 2);
  FindFProperty<FIntProperty>(Manager->GetClass(), TEXT("StorySOSDecision"))->SetPropertyValue_InContainer(Manager, Good ? 2 : 3);
  Bool(Manager, TEXT("StoryDispatch"), ApprovedDelegation);
  Bool(Manager, TEXT("StoryTXActive"), true);
  if (Manager->FindFunction(TEXT("WatchSOSTuning")))
   Expect(CastChecked<UPrimitiveComponent>(Obj(Scene, TEXT("BoxHit")))->GetCollisionEnabled() == ECollisionEnabled::NoCollision,
    TEXT("Box 07 cannot be selected before the night dictation ends"));
  Bool(Manager, TEXT("StoryTXReady"), true);
  Bool(Manager, TEXT("StoryTXCaptured"), true);
  Run(Control, TEXT("ApplyInstrumentStates"));
  Run(Manager, TEXT("CloseFinalReport"));
  Expect(!Story(TEXT("FinaleReportClosed")), TEXT("The report cannot close before T2 is heard"));
  if (!Good || ApprovedDelegation)
  {
   Bool(Manager, TEXT("FinaleT2Heard"), true); // Check the alternate outcome from an already solved T2.
   Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The final report can be approached in the alternate route"));
   Next(7);
   return true;
  }
  auto* Target = CastChecked<UPrimitiveComponent>(Obj(Scene, TEXT("BoxHit")));
  auto* WorldCamera = Control->GetViewTarget();
  const auto Saved = WorldCamera->GetActorTransform();
  const auto Probe = Target->GetComponentLocation() + FVector(82,87,35);
  WorldCamera->SetActorLocationAndRotation(Probe, (Target->GetComponentLocation() - Probe).Rotation());
  Control->PlayerCameraManager->UpdateCamera(.016f);
  InteractionAccess::Gaze(World);
  const bool VisibleBox = Obj(Control,TEXT("HoveredInstrument")) == Scene;
  Expect(VisibleBox, TEXT("The production gaze trace can select the physical box hitbox"));
  WorldCamera->SetActorTransform(Saved);
  Expect(InteractionAccess::FocusActor(World, Scene), TEXT("The marked box opens its close-up via the instrument interface"));
  Next(2);
  return true;
 }
 case 2:
  if (Now < At + .85) return true;
  Expect(Click(TEXT("FinaleBoxAction")) && Story(TEXT("FinaleBoxOpen")) && !Story(TEXT("FinaleTapeFound")), TEXT("The first box action opens the lid without collecting T2"));
  Shot(TEXT("box-07.png"), true);
  Next(3);
  return true;
 case 3:
  if (Now < At + .3) return true;
  Expect(Click(TEXT("FinaleBoxAction")) && Story(TEXT("FinaleTapeFound")), TEXT("The second box action collects T2 from the lining"));
  Expect(Click(TEXT("FinaleBoxBack")), TEXT("The box close-up can return the mouse to the room"));
  Next(4);
  return true;
 case 4:
  if (Now < At + .75) return true;
  if (Deck->FindFunction(TEXT("SpawnPhysicalT2")))
  {
   auto* T2 = Cast<AActor>(Obj(Deck, TEXT("StoryPhysicalT2")));
   Expect(T2 && T2->GetRootComponent()->GetAttachParent() == Obj(Deck, TEXT("ThirdCassetteTray")) &&
    CastChecked<UTextRenderComponent>(Obj(T2, TEXT("CassetteLabel")))->Text.ToString() == TEXT("T2") &&
    !Terminal->GetWidgetFromName(TEXT("FinaleSelectTape")),
    TEXT("Collecting the box pickup places a labelled T2 actor at its own physical tray"));
   Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The physical deck is accessible after picking up T2"));
   Next(52);
   return true;
  }
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The operator can open the terminal with T2 found"));
  Next(5);
  return true;
 case 5:
  if (Now < At + .75) return true;
  if (!Flag(Monitor, TEXT("Powered"))) Press(Monitor, TEXT("Toggle"));
  Mouse = NewObject<UWidgetInteractionComponent>(Monitor);
  Mouse->InteractionSource = EWidgetInteractionSource::Custom;
  Mouse->VirtualUserIndex = 7;
  Mouse->RegisterComponentWithWorld(World);
  Run(Monitor, TEXT("OpenRecords"));
  Next(51);
  return true;
 case 51:
  if (Now < At + .3) return true;
  Expect(Tap(TEXT("FinaleSelectTape")) && Story(TEXT("FinaleT2Selected")) && !Flag(Deck, TEXT("HasCassette")), TEXT("The PC selects T2 in the tray and waits for manual insertion"));
  Expect(InteractionAccess::FocusActor(World, Deck), TEXT("The real deck becomes available for T2"));
  Next(52);
  return true;
 case 52:
  if (Now < At + .75) return true;
  {
   const bool Physical = Deck->FindFunction(TEXT("SpawnPhysicalT2")) != nullptr;
   auto* Tape = Obj(Deck, Physical ? TEXT("StoryPhysicalT2") : TEXT("CassetteReference"));
   Press(Tape, TEXT("CassetteShell"));
   if (Physical) Expect(Obj(Deck, TEXT("CassetteReference")) == Tape && Story(TEXT("FinaleT2Selected")),
    TEXT("Clicking the T2 shell selects the actual actor and its program"));
   Shot(TEXT("cassette-t2.png"), true);
  }
  Next(53);
  return true;
 case 53:
  if (Now < At + 1.05) return true;
  Press(Deck, TEXT("button_1"));
  Expect(Flag(Deck, TEXT("HasCassette")) && Flag(Deck, TEXT("Playing")) &&
   CastChecked<UAudioComponent>(Obj(Deck, TEXT("player_mp3")))->Sound->GetFName() == TEXT("SW_TapeT2"),
   TEXT("Manual PLAY starts the real T2 audio"));
  Next(6);
  return true;
 case 6:
  if (Now < At + 69. && !Story(TEXT("FinaleT2Heard"))) return true;
  Expect(Story(TEXT("FinaleT2Heard")), TEXT("A complete continuous T2 playback unlocks the report"));
  if (Manager->FindFunction(TEXT("ReadCurrentSpeech")))
  {
   const auto* Voice = FindFProperty<FStrProperty>(Manager->GetClass(), TEXT("StoryThoughtProgram"));
   Expect(Voice && Voice->GetPropertyValue_InContainer(Manager) == TEXT("ThoughtT2_"),
    TEXT("Completion selects the supplied protagonist voice with its word timing"));
  }
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The player can reopen the monitor after T2"));
  Next(7);
  return true;
 case 7:
  if (Now < At + .78) return true;
  if (!Flag(Monitor, TEXT("Powered"))) Press(Monitor, TEXT("Toggle"));
  if (!Mouse.IsValid())
  {
   Mouse = NewObject<UWidgetInteractionComponent>(Monitor);
   Mouse->InteractionSource = EWidgetInteractionSource::Custom;
   Mouse->VirtualUserIndex = 7;
   Mouse->RegisterComponentWithWorld(World);
  }
  Run(Monitor, TEXT("OpenJournal"));
  Next(8);
  return true;
 case 8:
  if (Now < At + .25) return true;
  if (Manager->FindFunction(TEXT("PlayFinalePlea")))
   Expect(CastChecked<UTextBlock>(Terminal->GetWidgetFromName(TEXT("CreateReportLabel")))->GetText().ToString() == TEXT("Итог смены"),
    TEXT("The journal labels the last step as the shift summary"));
  Expect(Tap(TEXT("Zapischik_1")) && CastChecked<UWidgetSwitcher>(Terminal->GetWidgetFromName(TEXT("JournalManager")))->GetActiveWidgetIndex() == 2,
   TEXT("The 01:00 report opens in the terminal journal"));
  Next(9);
  return true;
 case 9:
  if (Now < At + .30) return true;
  Shot(TEXT("shift-summary.png"), true);
  Next(92);
  return true;
 case 92:
  if (Now < At + .20) return true;
  if (Good && !ApprovedDelegation) Expect(Tap(TEXT("FinaleRequestHelp")) && Story(TEXT("StoryDispatch")), TEXT("A late direct request overrides deferred dispatch before confirmation"));
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder"))) Bool(Radio, TEXT("Powered"), false);
  Expect(Tap(TEXT("FinaleCloseReport")) && Story(TEXT("FinaleReportClosed")) &&
   ReceiverVerify::Int(Manager, TEXT("FinaleEnding")) == (Good ? 1 : 2), TEXT("Closing the report fixes the expected ending and issues OFF"));
  Run(Manager, TEXT("RequestFinalHelp"));
  Expect(Story(TEXT("StoryDispatch")) == Good, TEXT("Dispatch cannot change after report closure"));
  Expect(!Story(TEXT("FinaleRunning")) && !Story(TEXT("FinaleRadioOff")), TEXT("Report closure waits for the power switch"));
  if (Manager->FindFunction(TEXT("PlayFinalePlea")))
  {
   auto* Receiver = CastChecked<UAudioComponent>(Obj(Radio, TEXT("ReceiverAudio")));
   Expect(Flag(Radio, TEXT("Powered")), TEXT("The final report powers the receiver while the terminal is still focused"));
   Expect(!Story(TEXT("FinalePleaPlayed")) && (!Receiver->Sound || Receiver->Sound->GetFName() != TEXT("SW_OffPlea")),
    TEXT("Radio plea is silent while the player remains at the computer"));
   InteractionAccess::Back(World);
   Next(91);
   return true;
  }
  Expect(InteractionAccess::FocusActor(World, Radio), TEXT("The player can approach the receiver for the shutdown order"));
  Next(10);
  return true;
 case 91:
  if (Now < At + .8) return true;
  if (Monitor->FindFunction(TEXT("HasReadShutdownOrder")))
  {
   Expect(!Story(TEXT("FinalePleaPlayed")), TEXT("Leaving the terminal before reading the order does not start the plea"));
   if (Manager->FindFunction(TEXT("RequiresShutdownMail")))
   {
    Expect(HUD->GetWidgetFromName(TEXT("ShutdownMailPrompt"))->IsVisible(), TEXT("Unread shutdown order keeps an explicit mail prompt"));
    Expect(InteractionAccess::FocusActor(World, Radio), TEXT("The radio is reachable before reading the shutdown order"));
    Next(911);
    return true;
   }
   Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The player can return to read the shutdown order"));
   Next(93);
   return true;
  }
  [[fallthrough]];
 case 94:
  if (Now < At + .8) return true;
  {
   auto* Receiver = CastChecked<UAudioComponent>(Obj(Radio, TEXT("ReceiverAudio")));
   Expect(Story(TEXT("FinalePleaPlayed")) && Receiver->IsPlaying() && Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_OffPlea"),
    TEXT("Leaving the computer starts the plea on the radio"));
  }
  Expect(InteractionAccess::FocusActor(World, Radio), TEXT("The player can approach the receiver while the plea plays"));
  Next(10);
  return true;
 case 911:
  if (Now < At + .85) return true;
  Press(Radio, TEXT("Click_Power"));
  Expect(Flag(Radio, TEXT("Powered")) && !Story(TEXT("FinaleRadioOff")) && !Story(TEXT("FinaleRunning")),
   TEXT("Physical OFF cannot advance the ending until the shutdown order is read"));
  InteractionAccess::Back(World);
  Next(912);
  return true;
 case 912:
  if (Now < At + .85) return true;
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The player can return to read the shutdown order"));
  Next(93);
  return true;
 case 93:
  if (Now < At + .85) return true;
  Run(Monitor, TEXT("OpenMail"));
  Next(95);
  return true;
 case 95:
  if (Now < At + .25) return true;
  {
   auto* Inbox = CastChecked<UPanelWidget>(Terminal->GetWidgetFromName(TEXT("InboxEntries")));
   UUserWidget* Order = nullptr;
   for (auto* Row : Inbox->GetAllChildren())
   {
    auto* Letter = CastChecked<UUserWidget>(Row);
    auto* Title = CastChecked<UTextBlock>(Letter->GetWidgetFromName(TEXT("EntryTitle")));
    if (Title->GetText().ToString().EndsWith(TEXT("02:10. Приказ на отключение"))) Order = Letter;
   }
   Expect(Order && TerminalVerify::Button(Mouse.Get(), Screen, Order->GetWidgetFromName(TEXT("SelectEntry"))),
    TEXT("The shutdown order can be read by clicking its mail row"));
   Expect(CastChecked<UTextBlock>(Terminal->GetWidgetFromName(TEXT("DocumentTitle")))->GetText().ToString() == TEXT("02:10. Приказ на отключение"),
    TEXT("Clicking the order opens the document and marks it read"));
   Expect(!Story(TEXT("FinalePleaPlayed")), TEXT("Reading the order inside the terminal does not start the plea"));
  }
  InteractionAccess::Back(World);
  Next(94);
  return true;
 case 10:
  if (Now < At + .85) return true;
  if (Manager->FindFunction(TEXT("PlayFinalePlea")) && !Story(TEXT("FinaleThreatPlayed")) && Now < At + 5.1) return true;
  {
   auto* Receiver = CastChecked<UAudioComponent>(Obj(Radio, TEXT("ReceiverAudio")));
   Expect(Story(TEXT("FinaleThreatPlayed")) && Receiver->Sound && Receiver->Sound->GetFName() == TEXT("SW_OffWarning"),
    TEXT("Approaching the radio plays the one-shot warning"));
   if (Manager->FindFunction(TEXT("WatchSOSTuning")))
    Expect(Cast<USoundWave>(Receiver->Sound) && Cast<USoundWave>(Receiver->Sound)->Volume >= 2.5f && Receiver->VolumeMultiplier >= .33f,
     TEXT("The final warning has its own stronger gain"));
   Press(Radio, TEXT("Click_Power"));
   Expect(Story(TEXT("FinaleRadioOff")) && !Receiver->IsPlaying() && !Flag(Radio, TEXT("Powered")),
    TEXT("Clicking physical OFF cuts the radio speech immediately"));
   Expect(!Story(TEXT("FinaleRunning")), TEXT("The ending waits for the player to back away"));
  }
  InteractionAccess::Back(World);
  Next(11);
  return true;
 case 11:
  if (Now < At + 2.2) return true;
  Expect(Story(TEXT("FinaleRunning")) && !Control->bEnableClickEvents, TEXT("Returning from the radio starts the cinematic once and locks interaction"));
  Expect(Inspector->IsVisible() == Good, TEXT("Only the good ending shows the supplied inspector silhouette"));
  {
   auto* Beam = Cast<ULightComponent>(Obj(Scene, TEXT("TorchBeam")));
   auto* Lens = Cast<USceneComponent>(Obj(Scene, TEXT("TorchLens")));
   Expect(Beam && Lens && Beam->IsVisible() == Good && Beam->Intensity > 0 &&
    Beam->GetComponentLocation().Equals(Lens->GetComponentLocation(), .01),
    TEXT("The inspector's light originates at the lens and is visible only on the good route"));
  }
  if (Manager->GetClass()->FindPropertyByName(TEXT("EndingMusic")))
  {
   auto* Score = CastChecked<UAudioComponent>(Obj(Manager, TEXT("EndingMusic")));
   Expect(Score->Sound && Score->Sound->GetFName() == TEXT("SW_BadFinaleMusic") && Score->IsPlaying() == !Good,
    TEXT("The louder background score plays only in the dish ending"));
   auto* SceneMusic = Good ? CastChecked<UAudioComponent>(Obj(Manager, TEXT("FinaleReadingMusic"))) : Score;
   Expect(SceneMusic->IsPlaying() && SceneMusic->Sound &&
    SceneMusic->Sound->GetFName() == (Good ? TEXT("SW_FinaleMusic") : TEXT("SW_BadFinaleMusic")),
    TEXT("The matching ending track starts during the cinematic"));
  }
  if (!Good)
  {
   const auto Angle = Reflector ? Reflector->GetComponentRotation() : Dish->GetActorRotation();
   const auto Delta = FMath::Abs(FMath::FindDeltaAngleDegrees(InitialDish.Yaw, Angle.Yaw));
   Expect(Delta > 1. && Delta < 48. && (!Reflector || FMath::Abs(Angle.Pitch - InitialDish.Pitch) > 1.),
    TEXT("The moving reflector visibly turns and tilts partway through the animation"));
  }
  Shot(Good ? TEXT("inspector-window.png") : TEXT("dish-turning.png"));
  Next(12);
  return true;
 case 12:
  if (Now < At + 3.5) return true;
  if (Good)
   Expect(Inspector->IsVisible(), TEXT("The inspector silhouette stays visible through the departure and fade"));
  Stage = 121;
  return true;
 case 121:
  if (Now < At + 14. && !Story(TEXT("FinaleCompleted"))) return true;
  {
   const auto Expected = Good ? TEXT("Вас услышали") : TEXT("Голос остался");
   Expect(Story(TEXT("FinaleCompleted")) && HUD->GetWidgetFromName(TEXT("FinaleEndLayer"))->IsVisible() &&
    CastChecked<UTextBlock>(HUD->GetWidgetFromName(TEXT("FinaleTitle")))->GetText().ToString() == Expected,
    TEXT("The matching ending explanation appears on a black screen"));
   const auto Angle = Reflector && !Good ? Reflector->GetComponentRotation() : Dish->GetActorRotation();
   const auto Delta = FMath::Abs(FMath::FindDeltaAngleDegrees(InitialDish.Yaw, Angle.Yaw));
   Expect(Good ? Delta < .1 : Delta > 30., TEXT("Only the bad ending rotates the dish toward the station"));
   if (Reflector && !Good)
   {
    auto* Original = CastChecked<AStaticMeshActor>(Dish)->GetStaticMeshComponent();
    const auto Direction = Reflector->GetComponentTransform().TransformVector(FVector(-.54, 0, .84)).GetSafeNormal();
    const auto ToHouse = (FVector(450, 330, 150) - Reflector->GetComponentLocation()).GetSafeNormal();
    Expect((Direction | ToHouse) > .999 && Angle.Pitch > 40., TEXT("Reflector normal points at the station in both axes"));
    Expect(Pedestal->IsVisible() && Pedestal->GetComponentTransform().Equals(Original->GetComponentTransform(), .01) &&
     !Original->IsVisible(), TEXT("The support remains in its authored position while only the reflector moves"));
   }
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Prefix + TEXT("_Auto"), 0);
   Expect(Saved && Flag(Saved, TEXT("FinaleCompleted")), TEXT("The end of the run is stored in the autosave"));
   Shot(Good ? TEXT("good-ending.png") : TEXT("bad-ending.png"), true);
  }
  Next(13);
  return true;
 case 13:
  if (Now < At + 20.) return true;
  if (Manager->GetClass()->FindPropertyByName(TEXT("FinaleReadingMusic")))
  {
   auto* Music = CastChecked<UAudioComponent>(Obj(Manager, Good ? TEXT("FinaleReadingMusic") : TEXT("EndingMusic")));
   Expect(Music->IsPlaying() && CastChecked<USoundWave>(Music->Sound)->bLooping,
    TEXT("The track from the start of the scene is still playing after the ending text"));
   Bool(Manager, TEXT("LastSaveSucceeded"), false);
  }
  Expect(Click(TEXT("FinaleToMenu")), TEXT("The ending screen offers a mouse path back to the main menu"));
  Next(16);
  return true;
 }
 return true;
}
}
