namespace LatestShiftVerify {
using namespace MenuVerify;

bool Tick()
{
 static int32 Stage = 0, Checks = 0, Failures = 0, InitialInbox = 0;
 static const FString Prefix = FString::Printf(TEXT("DA_SHIFT_QA_%lld"), FDateTime::Now().GetTicks());
 static double At = 0, Started = FPlatformTime::Seconds();
 static TWeakObjectPtr<UWidgetInteractionComponent> Pointer;
 const double Now = FPlatformTime::Seconds();
 auto Expect = [&](bool Passed, const TCHAR* Description)
 {
  ++Checks;
  if (!Passed) ++Failures;
  UE_LOG(LogTemp, Display, TEXT("LATEST SHIFT %s %s"), Passed ? TEXT("PASS") : TEXT("FAIL"), Description);
 };
 auto Next = [&]() { ++Stage; At = Now; };
 auto Finish = [&]()
 {
  UE_LOG(LogTemp, Display, TEXT("LATEST SHIFT VERIFY COMPLETE: %d checks, %d failures"), Checks, Failures);
  GEditor->RequestEndPlayMap();
  At = Now;
  Stage = 99;
 };
 if (Stage == 99)
 {
  if (!GEditor->PlayWorld && Now > At + 2) { FPlatformMisc::RequestExitWithStatus(false, Failures ? 1 : 0); return false; }
  return true;
 }
 if (Now - Started > 130) { Expect(false, TEXT("PIE finished before timeout")); Finish(); return true; }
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
 if (!World || World->GetTimeSeconds() < 3.0 || GShaderCompilingManager->IsCompiling() || Now < At + .3) return true;
 auto* Monitor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
 auto* Manager = InteractionAccess::Find(World, TEXT("BP_MenuManager_C"));
 auto* Bed = InteractionAccess::Find(World, TEXT("BedBP_C"));
 auto* Rig = InteractionAccess::Find(World, TEXT("BP_DeskWorkstationRig_C"));
 auto* Player = InteractionAccess::Control(World);
 if (!Monitor || !Manager || !Bed || !Rig || !Player) return true;
 auto* Surface = CastChecked<UWidgetComponent>(Obj(Monitor, TEXT("Actor_widget")));
 auto* UI = Surface->GetUserWidgetObject();
 if (!UI) return true;
 auto* BedMesh = CastChecked<UStaticMeshComponent>(Obj(Bed, TEXT("BedBase")));
 auto Inbox = [&]() { return TerminalVerify::Count(Monitor, TEXT("ST_term_ref")); };
 auto Ready = [&]() { return Flag(Manager, TEXT("isShiftComplete")); };
 auto Shift = [&]() { return ReceiverVerify::Int(Manager, TEXT("CurrentShift")); };
 auto Tap = [&](const TCHAR* Name) { return TerminalVerify::Button(Pointer.Get(), Surface, UI->GetWidgetFromName(Name)); };
 auto AimAtBed = [&]()
 {
  auto* Turn = FindFProperty<FNumericProperty>(Rig->GetClass(), TEXT("RoomTurn"));
  check(Turn && Turn->IsFloatingPoint());
  Turn->SetFloatingPointPropertyValue(Turn->ContainerPtrToValuePtr<void>(Rig), 1.0);
  Run(Rig, TEXT("ApplyRoomTurnPose"));
  Rig->SetActorTickEnabled(false);
  auto* View = Player->GetViewTarget();
  const auto Bounds = BedMesh->Bounds;
  const auto Dir = FPaths::ProjectSavedDir()/TEXT("ShiftChecks");
  IFileManager::Get().MakeDirectory(*Dir, true);
  for (double Height : {.65, .35, .05})
  {
   const auto Target = Bounds.Origin + FVector(0, 0, Bounds.BoxExtent.Z * Height);
   View->SetActorRotation((Target - View->GetActorLocation()).Rotation());
   InteractionAccess::Gaze(World);
   if (InteractionAccess::Property(Player, TEXT("HoveredInstrument")) == Bed)
   {
    FScreenshotRequest::RequestScreenshot(Dir/TEXT("bed-hover.png"), false, false);
    return true;
   }
   FHitResult Hit;
   World->LineTraceSingleByChannel(Hit, View->GetActorLocation(), Target + View->GetActorForwardVector()*20.0, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(ShiftBed), true));
   UE_LOG(LogTemp, Display, TEXT("LATEST SHIFT BED TRACE eye=%s target=%s hit=%s distance=%.1f"),
     *View->GetActorLocation().ToString(), *Target.ToString(), *GetNameSafe(Hit.GetActor()), FVector::Dist(View->GetActorLocation(), Target));
  }
  return false;
 };
 switch (Stage)
 {
 case 1:
  String(Manager, TEXT("StoragePrefix"), Prefix);
  String(World->GetGameInstance(), TEXT("StoragePrefix"), Prefix);
  InitialInbox = Inbox();
  Expect(InitialInbox >= 2 && Shift() == 0 && !Ready(), TEXT("A new game starts with starter mail and the initial shift"));
  Expect(AimAtBed() && BedMesh->bRenderCustomDepth && BedMesh->CustomDepthStencilValue == InstrumentPresentation::OutlineStencil,
    TEXT("A real gaze trace from the bed camera draws the bed outline"));
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, true);
  break;
 case 2:
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, false);
  Expect(Shift() == 0 && !Ready(), TEXT("Left click rejects rest before the control report"));
  Expect(InteractionAccess::FocusActor(World, Monitor), TEXT("The existing monitor receives instrument focus"));
  break;
 case 3:
  if (Now < At + .7) return true;
  Expect(!BedMesh->bRenderCustomDepth, TEXT("Focusing the monitor clears the bed outline"));
  {
   auto* Power = CastChecked<UPrimitiveComponent>(Obj(Monitor, TEXT("Toggle")));
   Power->OnClicked.Broadcast(Power, EKeys::LeftMouseButton);
   Pointer = NewObject<UWidgetInteractionComponent>(Monitor);
   Pointer->InteractionSource = EWidgetInteractionSource::Custom;
   Pointer->VirtualUserIndex = 7;
   Pointer->RegisterComponentWithWorld(World);
   Expect(Tap(TEXT("JournalCaption")), TEXT("The journal opens from the physical CRT"));
  }
  break;
 case 4:
  Expect(Tap(TEXT("UpdatePage_1")), TEXT("The journal update button can be clicked on the CRT"));
  Expect(Tap(TEXT("Zapischik_1")) && CastChecked<UWidgetSwitcher>(UI->GetWidgetFromName(TEXT("JournalManager")))->GetActiveWidgetIndex() == 1,
    TEXT("The report button opens the report panel"));
  break;
 case 5:
  Expect(Tap(TEXT("CreateSendReport")), TEXT("The submit button can be clicked on the CRT"));
  Expect(!FindFProperty<FTextProperty>(UI->GetClass(), TEXT("WarningsRep"))->GetPropertyValue_InContainer(UI).IsEmpty() && Inbox() == InitialInbox && !Ready(),
    TEXT("Sending without a code warns without creating mail or completing the shift"));
  Expect(Tap(TEXT("Option")) && Tap(TEXT("CreateSendReport")) && Inbox() == InitialInbox + 1 && !Ready(),
    TEXT("An incorrect code creates a refusal and allows retry"));
  Expect(Tap(TEXT("Option")) && Tap(TEXT("CreateSendReport")) && Inbox() == InitialInbox + 1, TEXT("Duplicate reports do not duplicate identical mail"));
  Expect(Tap(TEXT("Option_1")) && Tap(TEXT("CreateSendReport")) && Inbox() == InitialInbox + 2 && Ready(),
    TEXT("Code 27 creates a receipt and completes the first shift"));
  break;
 case 6:
  Expect(Tap(TEXT("BJRepBack")) && Tap(TEXT("JournalClose")), TEXT("Report and journal can be closed with the pointer"));
  break;
 case 7:
  Expect(Tap(TEXT("MailCaption")), TEXT("Mail remains reachable from the desktop"));
  break;
 case 8:
  {
   auto* List = CastChecked<UVerticalBox>(UI->GetWidgetFromName(TEXT("InboxEntries")));
   Expect(List->GetChildrenCount() == Inbox(), TEXT("Inbox displays each unique delivered mail"));
   auto* Last = CastChecked<UUserWidget>(List->GetChildAt(List->GetChildrenCount() - 1));
   Expect(TerminalVerify::Button(Pointer.Get(), Surface, Last->GetWidgetFromName(TEXT("SelectEntry"))), TEXT("Receipt row is reachable on the CRT"));
   auto* Title = CastChecked<UTextBlock>(UI->GetWidgetFromName(TEXT("DocumentTitle")));
   const auto Before = Title->GetText();
   int32 Invalid = -1;
   Monitor->ProcessEvent(Monitor->FindFunction(TEXT("OpenDocument")), &Invalid);
   Expect(Before.ToString().Contains(TEXT("Квитанция")) && Before.EqualTo(Title->GetText()), TEXT("The chosen receipt opens, an invalid index leaves it intact"));
   InteractionAccess::Back(World);
  }
  break;
 case 9:
  if (Now < At + .7) return true;
  Expect(AimAtBed(), TEXT("Bed remains reachable after leaving the terminal"));
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, true);
  break;
 case 10:
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, false);
  Expect(Shift() == 1 && !Ready() && Flag(Manager, TEXT("LastSaveSucceeded")), TEXT("Rest advances once, resets completion, and autosaves"));
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, true);
  break;
 case 11:
  InteractionVerify::ViewportButton(World, EKeys::LeftMouseButton, false);
  Expect(Shift() == 1, TEXT("A repeat click cannot skip the following shift"));
  {
   const auto Key = FindFProperty<FStrProperty>(Manager->GetClass(), TEXT("SelectedKey"))->GetPropertyValue_InContainer(Manager);
   auto* Saved = UGameplayStatics::LoadGameFromSlot(Key, 0);
   Expect(Key.StartsWith(Prefix) && Saved && ReceiverVerify::Int(Saved, TEXT("CurrentShift")) == 1 && !Flag(Saved, TEXT("isShiftComplete")) &&
     TerminalVerify::Count(Saved, TEXT("ShiftInbox")) == InitialInbox + 2, TEXT("Autosave contains the completed rest and both received letters"));
   if (Saved)
   {
    Run(Manager, TEXT("ResetDeskExtras"));
    Expect(Shift() == 0 && !Ready() && Inbox() == InitialInbox, TEXT("New game clears dynamic mail and restores the starter inbox"));
    FindFProperty<FObjectProperty>(Manager->GetClass(), TEXT("Data"))->SetObjectPropertyValue_InContainer(Manager, Saved);
    Run(Manager, TEXT("RestoreDeskExtras"));
    Expect(Shift() == 1 && !Ready() && Inbox() == InitialInbox + 2, TEXT("Loading restores the saved shift and mail without duplicates"));
   }
  }
  Finish();
  return true;
 }
 Next();
 return true;
}
}
