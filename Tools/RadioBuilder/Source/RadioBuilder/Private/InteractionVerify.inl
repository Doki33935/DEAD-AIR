// Structural and input checks for the new ownership boundary, in a real PIE world.
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UICommandInfo.h"
#include "SceneView.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SViewport.h"

namespace InteractionVerify {
using namespace MenuVerify;
bool FillsViewport(APlayerController* PC){
 auto* LocalPlayer=PC->GetLocalPlayer();
 FSceneViewProjectionData Projection;
 return LocalPlayer&&LocalPlayer->ViewportClient&&LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport,Projection)
  &&Projection.GetViewRect()==Projection.GetConstrainedViewRect();
}
void PresentationPhoto(const TCHAR* Name,bool ShowUI=false){
 auto Dir=FPaths::ProjectSavedDir()/TEXT("InstrumentFinish")/(FParse::Param(FCommandLine::Get(),TEXT("WideMenuCheck"))?TEXT("Wide"):TEXT("Standard"));
 IFileManager::Get().MakeDirectory(*Dir,true);
 FScreenshotRequest::RequestScreenshot(Dir/Name,ShowUI,false);
}
void PressEscape(UWorld* World){
 auto* Viewport=World->GetGameViewport();check(Viewport&&Viewport->Viewport);
 Viewport->InputKey(FInputKeyEventArgs(Viewport->Viewport,0,EKeys::Escape,IE_Pressed));
 Viewport->InputKey(FInputKeyEventArgs(Viewport->Viewport,0,EKeys::Escape,IE_Released));
}
void ViewportButton(UWorld* World, FKey Button, bool Pressed, FVector2D Pixel = FVector2D(-1, -1))
{
 auto* Client = World->GetGameViewport();
 auto* Viewport = Client ? Client->GetGameViewport() : nullptr;
 check(Viewport && Client->GetGameViewportWidget());
 const auto& Geometry = Client->GetGameViewportWidget()->GetCachedGeometry();
 if (Pixel.X < 0) Pixel = Geometry.GetLocalSize() * .5;
 else
 {
  const auto Size = Viewport->GetSizeXY();
  Pixel = Pixel * Geometry.GetLocalSize() / FVector2D(Size.X, Size.Y);
 }
 const auto Screen = Geometry.LocalToAbsolute(Pixel);
 FSlateApplication::Get().SetCursorPos(Screen);
 TSet<FKey> Down;
 if (Pressed) Down.Add(Button);
 const FPointerEvent Mouse(0, Screen, Screen, Down, Button, 0, FModifierKeysState());
 if (Pressed) Viewport->OnMouseButtonDown(Geometry, Mouse);
 else Viewport->OnMouseButtonUp(Geometry, Mouse);
}
bool PauseRowsFit(UUserWidget* Menu){
 auto* Panel=Menu->GetWidgetFromName(TEXT("Panel_1"));
 const auto& PanelGeometry=Panel->GetPaintSpaceGeometry();
 const double PanelCenter=PanelGeometry.LocalToAbsolute(PanelGeometry.GetLocalSize()*.5).X;
 const double PanelRight=PanelGeometry.LocalToAbsolute(PanelGeometry.GetLocalSize()).X;
 double PreviousBottom=0;
 for(const TCHAR* Name:{TEXT("PauseResume"),TEXT("PauseSave"),TEXT("PauseLoad"),TEXT("PauseSettings"),TEXT("PauseMain"),TEXT("PauseExit")}){
  auto* Button=CastChecked<UButton>(Menu->GetWidgetFromName(Name));
  auto* Label=CastChecked<UTextBlock>(Button->GetContent());
  const auto& LabelGeometry=Label->GetPaintSpaceGeometry();
  const auto Position=LabelGeometry.LocalToAbsolute(FVector2D::ZeroVector);
  const auto End=LabelGeometry.LocalToAbsolute(Label->GetDesiredSize());
  const auto& RowGeometry=Button->GetPaintSpaceGeometry();
  const auto RowEnd=RowGeometry.LocalToAbsolute(RowGeometry.GetLocalSize());
  if(Label->GetAutoWrapText()||Label->GetWrapTextAt()>0||End.X<=Position.X||End.X>FMath::Min(PanelRight,RowEnd.X)+2||
     Position.Y<PreviousBottom-2||!FMath::IsNearlyEqual((Position.X+End.X)*.5,PanelCenter,3.0)){
   UE_LOG(LogTemp,Display,TEXT("PAUSE ROW %s: label %s to %s, row end %s, panel right %.1f, previous bottom %.1f"),
          Name,*Position.ToString(),*End.ToString(),*RowEnd.ToString(),PanelRight,PreviousBottom);
   return false;
  }
  PreviousBottom=End.Y;
 }
 return true;
}
bool Tick(){
 static int Stage=0,Checks=0,Failed=0;static bool Requested=false,Prefixed=false;static double At=0,Started=FPlatformTime::Seconds();static FString Prefix=FString::Printf(TEXT("DA_INTERACT_QA_%lld"),FDateTime::Now().GetTicks());
 static FVector2D PauseCursor, CursorTarget;
 auto Now=FPlatformTime::Seconds();auto Expect=[&](bool Good,const TCHAR* Label){Checks++;if(!Good)Failed++;UE_LOG(LogTemp,Display,TEXT("INTERACTION VERIFY %s: %s"),Good?TEXT("PASS"):TEXT("FAIL"),Label);};auto Finish=[&](){FSlateApplication::Get().UsePlatformCursorForCursorUser(true);UE_LOG(LogTemp,Display,TEXT("INTERACTION VERIFY COMPLETE: %d checks, %d failures"),Checks,Failed);Stage=99;At=Now;GEditor->RequestEndPlayMap();};
 if(Stage==99){if(!GEditor->PlayWorld&&Now>At+2){FPlatformMisc::RequestExit(false);return false;}return true;}if(Now-Started>100){Expect(false,TEXT("Runtime timeout"));Finish();return true;}
 if(!Requested){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=false;FRequestPlaySessionParams P;P.GlobalMapOverride=TEXT("/Game/UI/MainMenuMap");auto Settings=DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());Settings->AddToRoot();const bool Wide=FParse::Param(FCommandLine::Get(),TEXT("WideMenuCheck"));Settings->NewWindowWidth=Wide?1440:1280;Settings->NewWindowHeight=Wide?608:720;P.EditorPlaySettings=Settings;GEditor->RequestPlaySession(P);Requested=true;return true;}
 auto W=GEditor->PlayWorld;if(!W)return true;if(!Prefixed&&W->GetGameInstance()){String(W->GetGameInstance(),TEXT("StoragePrefix"),Prefix);Prefixed=true;}
 auto PC=UGameplayStatics::GetPlayerController(W,0);auto Manager=InteractionAccess::Find(PC,TEXT("BP_MenuManager_C"));if(!Manager||!Obj(Manager,TEXT("View")))return true;
 if(Stage==0){String(Manager,TEXT("StoragePrefix"),Prefix);Run(Manager,TEXT("StartNewGame"));Stage=1;At=Now;return true;}
 auto Rig=InteractionAccess::Find(PC,TEXT("BP_DeskWorkstationRig_C"));auto RadioActor=InteractionAccess::Find(PC,TEXT("BP_RadioIntegrated_C"));auto DeckActor=InteractionAccess::Find(PC,TEXT("BP_TapeDeckIntegrated_C"));if(!Rig||!RadioActor||!DeckActor||!Obj(PC,TEXT("View")))return true;
 auto Contract=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Interaction/BPI_Instrument"));auto Mode=[&](){return FindFProperty<FIntProperty>(Rig->GetClass(),TEXT("CameraMode"))->GetPropertyValue_InContainer(Rig);};
 if(Stage==1&&Now>At+3){
  if (MenuVerify::DismissStoryIntro(Manager)) { At = Now; return true; }
  const auto Stop=FInputBindingManager::Get().FindCommandInContext(TEXT("PlayWorld"),TEXT("StopPlaySession"));
  Expect(Stop&&Stop->GetActiveChord(EMultipleKeyBindingIndex::Primary)->Key==EKeys::Escape&&Stop->GetActiveChord(EMultipleKeyBindingIndex::Primary)->NeedsShift(),TEXT("The editor reserves Shift+Escape for stopping preview"));
  Expect(PC->GetClass()->GetName()==TEXT("BP_OperatorController_C"),TEXT("The game spawns the dedicated mouse interaction controller"));Expect(RadioActor->GetClass()->ImplementsInterface(Contract->GeneratedClass)&&DeckActor->GetClass()->ImplementsInterface(Contract->GeneratedClass),TEXT("Both instruments implement the same contract"));
  auto BP=CastChecked<UBlueprint>(Rig->GetClass()->ClassGeneratedBy);bool DeviceFree=true;for(auto Vv:BP->NewVariables)if(Vv.VarName==TEXT("RadioReference")||Vv.VarName==TEXT("DeckReference")||Vv.VarName==TEXT("View"))DeviceFree=false;Expect(DeviceFree,TEXT("Camera rig has no device or HUD member references"));
  bool CameraOnly=true;TArray<UEdGraph*> GS;BP->GetAllGraphs(GS);for(auto G:GS)for(auto N:G->Nodes)if(auto C=Cast<UK2Node_CallFunction>(N))if(C->GetFunctionName()==TEXT("LineTraceSingle")||C->GetFunctionName()==TEXT("SetCollisionEnabled")||C->GetFunctionName()==TEXT("WasInputKeyJustPressed"))CameraOnly=false;Expect(CameraOnly,TEXT("Camera graph contains no selection trace, click dispatch or button gates"));
  BP=CastChecked<UBlueprint>(PC->GetClass()->ClassGeneratedBy);bool Generic=true;for(auto Vv:BP->NewVariables){auto T=Vv.VarType.PinSubCategoryObject.Get();if(T==RadioActor->GetClass()||T==DeckActor->GetClass())Generic=false;}Expect(Generic,TEXT("Controller stores interface targets without concrete radio/deck types"));
  BP=LoadObject<UBlueprint>(nullptr,TEXT("/Game/RadioExample/BP_RadioExample"));bool RadioOnly=true;GS.Empty();BP->GetAllGraphs(GS);for(auto G:GS)for(auto N:G->Nodes){if(auto C=Cast<UK2Node_CallFunction>(N))if(C->GetFunctionName()==TEXT("SetViewTargetWithBlend")||C->GetFunctionName()==TEXT("SetInputMode_GameAndUIEx"))RadioOnly=false;if(auto S=Cast<UK2Node_VariableSet>(N))if(S->GetVarName()==TEXT("bShowMouseCursor")||S->GetVarName()==TEXT("bEnableClickEvents"))RadioOnly=false;}Expect(RadioOnly,TEXT("Radio no longer sets player viewport, input mode or cursor"));
  Expect(Mode()==0&&!PC->bShowMouseCursor&&!Flag(DeckActor,TEXT("ControlsEnabled")),TEXT("Initial overview has a hidden cursor and no live transport keys"));Expect(!InteractionAccess::FocusActor(PC,nullptr)&&Mode()==0,TEXT("Null instrument is rejected without changing camera"));auto Invalid=W->SpawnActor<AActor>();Expect(!InteractionAccess::FocusActor(PC,Invalid)&&Mode()==0,TEXT("Actor without interface is rejected"));Invalid->Destroy();Expect(!InteractionAccess::FocusActor(PC,Invalid),TEXT("Destroyed actor is rejected"));
  // Aim at empty space for the held-button regression before selecting a radio target.
  Rig->SetActorTickEnabled(false);
  auto* EmptyView=CastChecked<UChildActorComponent>(Obj(Rig,TEXT("ViewCenter")));
  EmptyView->SetWorldRotation(FRotator(82, 0, 0));
  PC->PlayerCameraManager->UpdateCamera(.016f);
  InteractionAccess::Gaze(PC);
  Expect(!Obj(PC,TEXT("HoveredInstrument")),TEXT("Held-button test starts with empty space under the gaze"));
  ViewportButton(W, EKeys::LeftMouseButton, true);
  At=Now;Stage=101;return true;
 }
 if(Stage==101&&Now>At+.7){
  Expect(PC->IsInputKeyDown(EKeys::LeftMouseButton)&&Mode()==0&&!Obj(PC,TEXT("ActiveInstrument"))&&!UGameplayStatics::IsGamePaused(W),
         TEXT("Holding LMB on empty space leaves gameplay running and keeps the overview"));
  ViewportButton(W, EKeys::LeftMouseButton, false);
  Expect(!PC->IsLookInputIgnored() && W->GetGameViewport()->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown,
   TEXT("Overview keeps permanent mouse capture after an empty LMB press"));
  // Freeze only the overview motion for deterministic trace/input assertions; camera timers still run.
  Rig->SetActorTickEnabled(false);auto View=CastChecked<UChildActorComponent>(Obj(Rig,TEXT("ViewCenter")));auto Body=CastChecked<UStaticMeshComponent>(Obj(RadioActor,TEXT("Radio_Body")));View->SetWorldRotation((Body->Bounds.Origin-View->GetComponentLocation()).Rotation());PC->PlayerCameraManager->UpdateCamera(.016f);InteractionAccess::Gaze(PC);Expect(Obj(PC,TEXT("HoveredInstrument"))==RadioActor,TEXT("Real controller gaze trace selects the radio interface"));
  Expect(FindFProperty<FTextProperty>(PC->GetClass(),TEXT("InstrumentHint"))->GetPropertyValue_InContainer(PC).ToString()==TEXT("ЛКМ - Приблизить"),TEXT("The proximity prompt uses an ASCII hyphen and the requested wording"));
  int Width=0,Height=0;PC->GetViewportSize(Width,Height);UE_LOG(LogTemp,Display,TEXT("INTERACTION viewport %dx%d"),Width,Height);
  Expect(FillsViewport(PC),TEXT("Overview uses the entire viewport"));
  Expect(Body->bRenderCustomDepth&&Body->CustomDepthStencilValue==42&&!CastChecked<UPrimitiveComponent>(Obj(DeckActor,TEXT("Base_dec")))->bRenderCustomDepth,TEXT("Only the hovered instrument writes the outline stencil"));
  PresentationPhoto(TEXT("radio-hover.png"));At=Now;Stage=11;return true;
 }
 if(Stage==11&&Now>At+.3){ViewportButton(W,EKeys::LeftMouseButton,true);At=Now;Stage=2;return true;}
 if(Stage==2&&Now>At+.2){ViewportButton(W,EKeys::LeftMouseButton,false);Expect(Obj(PC,TEXT("ActiveInstrument"))==RadioActor&&Mode()==1,TEXT("LMB input dispatches gaze selection through the production viewport"));Expect(!Flag(RadioActor,TEXT("Powered")),TEXT("The focus click does not also press the power button"));Expect(!InteractionAccess::FocusActor(PC,DeckActor),TEXT("A second focus request is blocked during the blend"));Expect(!CastChecked<UPrimitiveComponent>(Obj(RadioActor,TEXT("Radio_Body")))->bRenderCustomDepth&&FillsViewport(PC),TEXT("Focus transition clears hover and fills the viewport"));At=Now;Stage=3;return true;}
 if(Stage==3&&Now>At+.6){
  Expect(PC->bShowMouseCursor&&!Flag(DeckActor,TEXT("ControlsEnabled")),TEXT("Radio focus shows cursor and keeps other instrument disabled"));
  Expect(!InteractionAccess::FocusActor(PC,RadioActor),TEXT("Repeated focus on the active instrument is rejected"));
  Expect(PC->GetViewTarget()==CastChecked<UChildActorComponent>(Obj(RadioActor,TEXT("InteractionView")))->GetChildActor(),TEXT("Camera uses the instrument-owned focus anchor"));
  int32 Control = 0;
  for (const TCHAR* Suffix : {TEXT("Power"), TEXT("Frequency"), TEXT("Gain"), TEXT("Volume")})
  {
   auto* Hitbox = CastChecked<UBoxComponent>(Obj(RadioActor, *(FString(TEXT("Click_")) + Suffix)));
   auto* Mesh = CastChecked<UStaticMeshComponent>(Obj(RadioActor, *(FString(TEXT("Radio_")) + Suffix)));
   const auto Bounds = Mesh->GetStaticMesh()->GetBoundingBox();
   const auto Transform = Mesh->GetComponentTransform();
   const auto Center = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z);
   const auto Radius = Bounds.GetExtent();
   const auto WorldRadius = Radius * Mesh->GetComponentScale().GetAbs();
   Expect(Hitbox->GetCollisionEnabled() == ECollisionEnabled::QueryOnly
       && Hitbox->GetScaledBoxExtent().Equals(WorldRadius, .02),
       *FString::Printf(TEXT("%s hitbox follows its visible dimensions"), Suffix));
   auto HitAt = [&](FVector2D Pixel)
   {
    FHitResult Hit;
    return PC->GetHitResultAtScreenPosition(Pixel, ECC_Visibility, true, Hit) && Hit.GetComponent() == Hitbox;
   };
   auto Project = [&](const FVector& Point)
   {
    FVector2D Pixel;
    check(PC->ProjectWorldLocationToScreen(Transform.TransformPosition(Point), Pixel));
    return Pixel;
   };
   const FVector2D Pixel = Project(Center);
   bool FaceHits = true;
   for (const auto Offset : {FVector2D(0,0), FVector2D(.82,0), FVector2D(-.82,0), FVector2D(0,.82), FVector2D(0,-.82)})
   {
    const bool Hit = HitAt(Project(Center + FVector(Offset.X * Radius.X, Offset.Y * Radius.Y, 0)));
    if (!Hit) UE_LOG(LogTemp, Display, TEXT("RADIO CLICK MISS %s at %s"), Suffix, *Offset.ToString());
    FaceHits &= Hit;
   }
   // From the oblique close-up, the side can be visible past the edge of the front face.
   double Left = Pixel.X, Right = Pixel.X;
   const auto BoxCenter = Transform.InverseTransformPosition(Hitbox->GetComponentLocation());
   for (double X : {-1., 1.}) for (double Y : {-1., 1.}) for (double Z : {-1., 1.})
   {
    const auto Edge = Project(BoxCenter + Radius * FVector(X, Y, Z));
    Left = FMath::Min(Left, Edge.X);
    Right = FMath::Max(Right, Edge.X);
   }
   Expect(FaceHits && !HitAt(FVector2D(Left - 2, Pixel.Y)) && !HitAt(FVector2D(Right + 2, Pixel.Y)),
       *FString::Printf(TEXT("%s face and edges respond while nearby empty space misses"), Suffix));
   ViewportButton(W,EKeys::LeftMouseButton,true,Pixel);
   Expect(Control == 0 ? Flag(RadioActor,TEXT("Powered")) : ReceiverVerify::Int(RadioActor,TEXT("DragMode")) == Control,
       *FString::Printf(TEXT("%s responds to LMB through the viewport"), Suffix));
   ViewportButton(W,EKeys::LeftMouseButton,false,Pixel);
   ++Control;
  }
  ViewportButton(W,EKeys::RightMouseButton,true);At=Now;Stage=4;return true;
 }
 if(Stage==4&&Now>At+.7){ViewportButton(W,EKeys::RightMouseButton,false);const bool Returned=Mode()==0&&!PC->bShowMouseCursor&&!Obj(PC,TEXT("ActiveInstrument"));Expect(Returned,TEXT("RMB through the viewport returns to desk, clears active target and hides cursor"));if(!Returned){Finish();return true;}Expect(InteractionAccess::FocusActor(PC,DeckActor),TEXT("The same API focuses the cassette deck"));At=Now;Stage=5;return true;}
 if(Stage==5&&Now>At+.6){Expect(Flag(DeckActor,TEXT("ControlsEnabled"))&&PC->bShowMouseCursor,TEXT("Deck focus enables physical transport after the blend"));Expect(FillsViewport(PC),TEXT("Deck close-up uses the entire viewport"));
  for(const auto& Part:{TPair<const TCHAR*,const TCHAR*>(TEXT("Base_dec"),TEXT("M_DeckBodyTextured")),{TEXT("Detail_Решетка"),TEXT("M_DeckSpeakerGrille")},{TEXT("button_1"),TEXT("M_DeckKeysTextured")}}){auto* Mesh=CastChecked<UStaticMeshComponent>(Obj(DeckActor,Part.Key));Expect(Mesh->GetMaterial(0)&&Mesh->GetMaterial(0)->GetFName()==Part.Value,Part.Value);}
  const auto BodyTop=CastChecked<UStaticMeshComponent>(Obj(DeckActor,TEXT("Base_dec")))->Bounds.GetBox().Max.Z;
  const auto ShadowTop=CastChecked<UStaticMeshComponent>(Obj(DeckActor,TEXT("Detail_Тень")))->Bounds.GetBox().Max.Z;
  const auto* Grille=CastChecked<UStaticMeshComponent>(Obj(DeckActor,TEXT("Detail_Решетка")));
  const auto GrilleBottom=Grille->Bounds.GetBox().Min.Z;
  Expect(Grille->GetStaticMesh()&&Grille->GetStaticMesh()->GetFName()==TEXT("SM_DeckSpeakerGrillePlate")&&!Grille->CastShadow,TEXT("Speaker uses the continuous antialiased grille surface"));
  Expect(ShadowTop+.09<BodyTop&&BodyTop+.09<GrilleBottom,TEXT("Deck grille, shell and dark backing have separate depth ranges"));
  PresentationPhoto(TEXT("deck-close-up.png"));At=Now;Stage=51;return true;}
 if(Stage==51&&Now>At+.3){
  Expect(CastChecked<UPrimitiveComponent>(Obj(RadioActor,TEXT("Click_Power")))->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("Radio buttons are disabled while the deck is focused"));
  auto& Slate=FSlateApplication::Get();
  const auto& Viewport=W->GetGameViewport()->GetGameViewportWidget()->GetCachedGeometry();
  const auto Origin=Viewport.LocalToAbsolute(FVector2D::ZeroVector), End=Viewport.LocalToAbsolute(Viewport.GetLocalSize());
  const auto Desktop=Slate.GetWorkArea(FSlateRect(Origin.X,Origin.Y,End.X,End.Y));
  const auto Left=FMath::Max(double(Desktop.Left),Origin.X), Right=FMath::Min(double(Desktop.Right),End.X);
  const auto Top=FMath::Max(double(Desktop.Top),Origin.Y), Bottom=FMath::Min(double(Desktop.Bottom),End.Y);
  CursorTarget=FVector2D(FMath::Lerp(Left,Right,.24),FMath::Lerp(Top,Bottom,.33));
  // Test in-game cursor changes independently of the desktop pointer.
  Slate.UsePlatformCursorForCursorUser(false);
  Slate.SetCursorPos(CursorTarget);
  At=Now;Stage=511;return true;}
 if(Stage==511&&Now>At+.15){PauseCursor=FSlateApplication::Get().GetCursorPos();PressEscape(W);At=Now;Stage=52;return true;}
 if(Stage==52&&Now>At+.25){
  auto* Menu=CastChecked<UUserWidget>(Obj(Manager,TEXT("View")));
  auto* Pages=CastChecked<UWidgetSwitcher>(Menu->GetWidgetFromName(TEXT("Pages")));
  Expect(W->IsPaused()&&Pages->GetActiveWidgetIndex()==1&&PC->bShowMouseCursor,TEXT("Escape reaches the game viewport and opens pause while the deck is focused"));
  Expect(!Flag(DeckActor,TEXT("ControlsEnabled"))&&!InteractionAccess::FocusActor(PC,RadioActor),TEXT("Menu pause disables transport and prevents instrument focus"));
  const auto& Panel=Menu->GetWidgetFromName(TEXT("Panel_1"))->GetCachedGeometry();
  const auto& Viewport=Menu->GetWidgetFromName(TEXT("MenuViewport"))->GetCachedGeometry();
  Expect(Panel.LocalToAbsolute(Panel.GetLocalSize()*.5).Equals(Viewport.LocalToAbsolute(Viewport.GetLocalSize()*.5),1.),TEXT("Pause is a centered window"));
  Expect(Menu->GetWidgetFromName(TEXT("MenuCoverArt"))->GetVisibility()==ESlateVisibility::Collapsed,TEXT("The centered pause window sits over the real game view"));
  const auto Cursor=FSlateApplication::Get().GetCursorPos();
  UE_LOG(LogTemp,Display,TEXT("INTERACTION CURSOR target=%s before=%s pause=%s"),*CursorTarget.ToString(),*PauseCursor.ToString(),*Cursor.ToString());
  Expect(PauseCursor.Equals(CursorTarget,12.)&&Cursor.Equals(PauseCursor,12.),TEXT("Opening pause keeps the cursor at its pre-pause location"));
  Expect(PauseRowsFit(Menu),TEXT("All six pause labels are centered, single-line and non-overlapping"));
  PresentationPhoto(TEXT("pause-centered.png"),true);At=Now;Stage=53;return true;}
 if(Stage==53&&Now>At+.2){auto* Menu=CastChecked<UUserWidget>(Obj(Manager,TEXT("View")));CastChecked<UButton>(Menu->GetWidgetFromName(TEXT("PauseMain")))->OnClicked.Broadcast();PressEscape(W);At=Now;Stage=54;return true;}
 if(Stage==54&&Now>At+.2){
  auto* Menu=CastChecked<UUserWidget>(Obj(Manager,TEXT("View")));
  Expect(W->IsPaused()&&!Menu->GetWidgetFromName(TEXT("Modal"))->IsVisible(),TEXT("Escape cancels the confirmation and keeps the game paused"));
  CastChecked<UButton>(Menu->GetWidgetFromName(TEXT("PauseSettings")))->OnClicked.Broadcast();
  PressEscape(W);At=Now;Stage=55;return true;}
 if(Stage==55&&Now>At+.2){
  auto* Menu=CastChecked<UUserWidget>(Obj(Manager,TEXT("View")));
  Expect(W->IsPaused()&&CastChecked<UWidgetSwitcher>(Menu->GetWidgetFromName(TEXT("Pages")))->GetActiveWidgetIndex()==1,TEXT("Escape returns from settings to the pause window"));
  PressEscape(W);At=Now;Stage=6;return true;}
 if(Stage==6&&Now>At+.3){Expect(!W->IsPaused()&&Flag(DeckActor,TEXT("ControlsEnabled")),TEXT("Second Escape resumes the same focused instrument"));auto& Slate=FSlateApplication::Get();Expect(Slate.GetCursorPos().Equals(PauseCursor,12.),TEXT("Resuming the focused instrument preserves the cursor"));Slate.UsePlatformCursorForCursorUser(true);ViewportButton(W,EKeys::RightMouseButton,true);At=Now;Stage=7;return true;}
 if(Stage==7&&Now>At+.6){ViewportButton(W,EKeys::RightMouseButton,false);Expect(Mode()==0&&!Flag(DeckActor,TEXT("ControlsEnabled")),TEXT("RMB through the viewport still returns from the deck after pause"));PressEscape(W);At=Now;Stage=8;return true;}
 if(Stage==8&&Now>At+.2){Expect(W->IsPaused()&&PC->bShowMouseCursor&&!Obj(PC,TEXT("HoveredInstrument")),TEXT("Escape also pauses from the desk and clears the hover"));PressEscape(W);At=Now;Stage=9;return true;}
 if(Stage==9&&Now>At+.25){
  Expect(!W->IsPaused()&&!PC->bShowMouseCursor&&Mode()==0,TEXT("Second Escape restores captured mouse look at the desk"));
  Expect(InteractionAccess::FocusActor(PC,InteractionAccess::Find(W,TEXT("BP_Monitor_C"))),TEXT("The monitor accepts focus"));
  At=Now;Stage=10;return true;
 }
 if(Stage==10&&Now>At+.7){ViewportButton(W,EKeys::RightMouseButton,true);At=Now;Stage=12;return true;}
 if(Stage==12&&Now>At+.7){
  ViewportButton(W,EKeys::RightMouseButton,false);
  Expect(Mode()==0&&!Obj(PC,TEXT("ActiveInstrument")),TEXT("RMB through the viewport returns from the monitor"));
  Expect(!PC->IsLookInputIgnored() && W->GetGameViewport()->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown,
   TEXT("Returning from the monitor restores the overview mouse input mode"));
  Expect(InteractionAccess::FocusActor(PC,InteractionAccess::Find(W,TEXT("BP_NotebookInstrument_C"))),TEXT("The notebook accepts focus"));
  At=Now;Stage=13;return true;
 }
 if(Stage==13&&Now>At+.7){ViewportButton(W,EKeys::RightMouseButton,true);At=Now;Stage=14;return true;}
 if(Stage==14&&Now>At+.7){
  ViewportButton(W,EKeys::RightMouseButton,false);
  Expect(Mode()==0&&!Obj(PC,TEXT("ActiveInstrument")),TEXT("RMB through the viewport returns from the notebook with the eraser put away"));
  Finish();return true;
 }
 return true;
}
}
