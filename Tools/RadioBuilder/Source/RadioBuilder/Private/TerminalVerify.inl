#include "Components/WidgetInteractionComponent.h"
#include "UObject/StructOnScope.h"
namespace TerminalVerify {
using namespace MenuVerify;
int Count(UObject* O,const TCHAR* Name){auto P=FindFProperty<FArrayProperty>(O->GetClass(),Name);check(P);return FScriptArrayHelper(P,P->ContainerPtrToValuePtr<void>(O)).Num();}
FVector WorldPixel(UWidgetComponent* W,FVector2D P){auto D=W->GetDrawSize();return W->GetComponentTransform().TransformPosition(FVector(0,D.X*.5-P.X,D.Y*.5-P.Y));}
bool Move(UWidgetInteractionComponent* Pointer,UWidgetComponent* W,FVector2D Pixel){auto World=W->GetWorld();auto PC=UGameplayStatics::GetPlayerController(World,0);auto Start=PC->PlayerCameraManager->GetCameraLocation();auto End=WorldPixel(W,Pixel);FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(TerminalPointer),true);bool Good=World->LineTraceSingleByChannel(Hit,Start,End+(End-Start).GetSafeNormal()*2,ECC_Visibility,Q)&&Hit.GetComponent()==W;Pointer->SetCustomHitResult(Hit);Pointer->TickComponent(.016f,LEVELTICK_All,nullptr);if(!Good)UE_LOG(LogTemp,Display,TEXT("TERMINAL POINTER hit=%s expected=%s pixel=%s world=%s"),*GetNameSafe(Hit.GetComponent()),*W->GetName(),*Pixel.ToString(),*End.ToString());return Good;}
bool Button(UWidgetInteractionComponent* Pointer,UWidgetComponent* W,UWidget* Target){auto UI=W->GetUserWidgetObject();auto Geometry=Target->GetCachedGeometry();auto Center=UI->GetCachedGeometry().AbsoluteToLocal(Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f));bool Hit=Move(Pointer,W,Center);Pointer->PressPointerKey(EKeys::LeftMouseButton);Pointer->ReleasePointerKey(EKeys::LeftMouseButton);return Hit;}
struct FMark {FVector2D A,B;};
TArray<FMark> NotebookMarks(UObject* Notes,const TArray<FMark>* Replacement=nullptr){
 auto* P=FindFProperty<FArrayProperty>(Notes->GetClass(),TEXT("Segments"));check(P);
 auto* Segment=CastFieldChecked<FStructProperty>(P->Inner)->Struct;
 FStructProperty *A=nullptr,*B=nullptr;
 for(TFieldIterator<FStructProperty> F(Segment);F;++F){if(F->GetName().StartsWith(TEXT("A_")))A=*F;if(F->GetName().StartsWith(TEXT("B_")))B=*F;}
 check(A&&B);FScriptArrayHelper Values(P,P->ContainerPtrToValuePtr<void>(Notes));
 if(Replacement)Values.Resize(Replacement->Num());
 TArray<FMark> Out;
 for(int32 I=0;I<Values.Num();++I){auto* First=A->ContainerPtrToValuePtr<FVector2D>(Values.GetRawPtr(I));auto* Last=B->ContainerPtrToValuePtr<FVector2D>(Values.GetRawPtr(I));if(Replacement){*First=(*Replacement)[I].A;*Last=(*Replacement)[I].B;}Out.Add({*First,*Last});}
 return Out;
}
bool Tick(){
 static bool Requested=false;static int Stage=0,Checks=0,Failures=0;static double Started=FPlatformTime::Seconds(),At=0;static int SavedSegments=0;static FString Prefix=FString::Printf(TEXT("DA_TERM_QA_%lld"),FDateTime::Now().GetTicks());static UWidgetInteractionComponent* Pointer=nullptr;
 double Now=FPlatformTime::Seconds();auto Expect=[&](bool Good,const TCHAR* Label){Checks++;if(!Good)Failures++;UE_LOG(LogTemp,Display,TEXT("TERMINAL VERIFY %s: %s"),Good?TEXT("PASS"):TEXT("FAIL"),Label);};
 auto Finish=[&](){UE_LOG(LogTemp,Display,TEXT("TERMINAL VERIFY COMPLETE: %d checks, %d failures, namespace=%s"),Checks,Failures,*Prefix);GEditor->RequestEndPlayMap();At=Now;Stage=99;};
 if(Stage==99){if(!GEditor->PlayWorld&&Now>At+2){FPlatformMisc::RequestExitWithStatus(false,Failures?1:0);return false;}return true;}
 if(Now-Started>100){Expect(false,TEXT("Runtime timeout"));Finish();return true;}
 if(!Requested){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=false;FRequestPlaySessionParams P;P.GlobalMapOverride=TEXT("/Game/StationIntegration/StationIntegrationMap");GEditor->RequestPlaySession(P);Requested=true;return true;}
 auto W=GEditor->PlayWorld;if(!W||W->GetTimeSeconds()<3||GShaderCompilingManager->IsCompiling())return true;
 auto Monitor=InteractionAccess::Find(W,TEXT("BP_Monitor_C"));auto Pad=InteractionAccess::Find(W,TEXT("BP_NotebookInstrument_C"));auto Manager=InteractionAccess::Find(W,TEXT("BP_MenuManager_C"));auto Rig=InteractionAccess::Find(W,TEXT("BP_DeskWorkstationRig_C"));if(!Monitor||!Pad||!Manager||!Rig)return true;
 auto Screen=CastChecked<UWidgetComponent>(Obj(Monitor,TEXT("Actor_widget")));auto Paper=CastChecked<UWidgetComponent>(Obj(Pad,TEXT("PaperWidget")));auto UI=Screen->GetUserWidgetObject();auto Notes=Paper->GetUserWidgetObject();if(!UI||!Notes)return true;auto Power=CastChecked<UPrimitiveComponent>(Obj(Monitor,TEXT("Toggle")));
 auto Hum=CastChecked<UAudioComponent>(Obj(Monitor,TEXT("ComputerHum")));
 auto MouseClick=CastChecked<UAudioComponent>(Obj(Monitor,TEXT("ComputerMouseClick")));
 auto Relay=CastChecked<UAudioComponent>(Obj(Monitor,TEXT("ComputerRelay")));
 auto OnGlass=[&](bool On){auto* MID=Screen->GetMaterialInstance();float Value=-1;return MID&&MID->GetBlendMode()==BLEND_Masked&&MID->GetScalarParameterValue(FMaterialParameterInfo(TEXT("CRTOn")),Value)&&FMath::IsNearlyEqual(Value,On?1.f:0.f);};
 auto Photo=[&](const TCHAR* Name){auto Dir=FPaths::ProjectSavedDir()/TEXT("TerminalChecks");IFileManager::Get().MakeDirectory(*Dir,true);FScreenshotRequest::RequestScreenshot(Dir/Name,false,false);};
 auto Tap=[&](const TCHAR* Name){return Button(Pointer,Screen,UI->GetWidgetFromName(Name));};
 if(Stage==0){String(Manager,TEXT("StoragePrefix"),Prefix);String(W->GetGameInstance(),TEXT("StoragePrefix"),Prefix);Run(Manager,TEXT("InitializePreferences"));Run(Manager,TEXT("RefreshSlots"));Expect(Count(InteractionAccess::Control(W),TEXT("Instruments"))==(Manager->FindFunction(TEXT("BindFinale"))?6:5),TEXT("Controller discovers the station instruments through the common interface"));
  Run(Rig,TEXT("ResetRoomTurn"));auto View=CastChecked<USceneComponent>(Obj(Rig,TEXT("ViewCenter")));auto RigBP=CastChecked<UBlueprint>(Rig->GetClass()->ClassGeneratedBy);View->SetRelativeTransform(CastChecked<USceneComponent>(StationBuild::SCS(RigBP,TEXT("ViewCenter"))->ComponentTemplate)->GetRelativeTransform());auto Eye=View->GetComponentLocation();auto Deck=InteractionAccess::Find(W,TEXT("BP_TapeDeckIntegrated_C"));auto Body=CastChecked<USceneComponent>(Obj(Deck,TEXT("Base_dec")));UE_LOG(LogTemp,Display,TEXT("TERMINAL NEUTRAL CAMERA %s"),*Eye.ToString());Expect(FMath::Abs(Eye.X-429.954)<.1&&FMath::Abs(Eye.Y-324.969)<.1&&(Eye-Body->GetComponentLocation()).Size()<105,TEXT("Operator sits closer to the inner corner and deck"));
  Expect(!Flag(Monitor,TEXT("Powered"))&&Screen->IsVisible()&&OnGlass(false)&&Screen->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("The single screen starts dark and rejects input while powered off"));
  auto* Operator = CastChecked<UStaticMeshComponent>(Obj(Rig, TEXT("SeatedOperator")));
  const auto& Slots = Operator->GetStaticMesh()->GetStaticMaterials();
  Expect(Slots.Num()==2 && Slots[0].MaterialSlotName==TEXT("Trousers") && Slots[1].MaterialSlotName==TEXT("Boots"),
   TEXT("The visible operator mesh contains trousers and boots only"));
  Expect(MouseClick->Sound && MouseClick->Sound->GetFName()==TEXT("SW_ScreenClick") &&
   Relay->Sound && Relay->Sound->GetFName()==TEXT("SW_ComputerButton"), TEXT("Screen and power use separate sounds"));
  auto* OldBacking=CastChecked<UStaticMeshComponent>(Obj(Monitor,TEXT("ScreenBlack")));
  Expect(!OldBacking->GetStaticMesh()&&!OldBacking->IsVisible()&&Screen->GetReceiveHardwareInput()&&Paper->GetReceiveHardwareInput(),TEXT("No backing plane crosses the screen and both interfaces keep hardware mouse input"));
  Pointer=NewObject<UWidgetInteractionComponent>(Monitor);Pointer->InteractionSource=EWidgetInteractionSource::Custom;Pointer->VirtualUserIndex=7;Pointer->PointerIndex=1;Pointer->RegisterComponentWithWorld(W);
  Expect(InteractionAccess::FocusActor(W,Monitor),TEXT("Monitor uses the controller's normal focus route"));At=Now;Stage=1;return true;
 }
 if(Stage==1&&Now>At+.65){if(!Flag(Monitor,TEXT("ControlsEnabled"))&&Now<At+1.6)return true;Expect(Flag(Monitor,TEXT("ControlsEnabled"))&&InteractionAccess::Control(W)->bShowMouseCursor,TEXT("Monitor controls unlock after camera blend"));FHitResult H;auto From=UGameplayStatics::GetPlayerCameraManager(W,0)->GetCameraLocation();W->LineTraceSingleByChannel(H,From,Power->GetComponentLocation()+(Power->GetComponentLocation()-From).GetSafeNormal()*2,ECC_Visibility);Expect(H.GetComponent()==Power,TEXT("Visible power button has a matching physical hitbox"));Power->OnClicked.Broadcast(Power,EKeys::LeftMouseButton);Expect(Flag(Monitor,TEXT("Powered"))&&Screen->IsVisible()&&OnGlass(true)&&Screen->GetCollisionEnabled()!=ECollisionEnabled::NoCollision,TEXT("Power press lights up the same screen and enables its interactive surface"));At=Now;Stage=2;return true;}
 if(Stage==2&&Now>At+.35){Expect(Hum->IsPlaying()&&Hum->bAllowSpatialization,TEXT("Powered terminal starts its spatial loop"));const auto Scale=Screen->GetComponentScale();const auto Draw=Screen->GetDrawSize();Expect(FMath::IsNearlyEqual(Draw.X*Scale.Y,30.74,.15)&&FMath::IsNearlyEqual(Draw.Y*Scale.Z,22.97,.15),TEXT("Widget fills the measured width and height of the CRT opening"));
  Expect(W->GetGameViewport()->ShouldAlwaysLockMouse(), TEXT("The focused monitor locks the visible cursor to the game window"));
  auto* Room = CastChecked<UAudioComponent>(Obj(Rig, TEXT("StationRoomTone")));
  auto* Wind = CastChecked<UAudioComponent>(Obj(Rig, TEXT("StationWindowWind")));
  Expect(Room->IsPlaying() && Wind->IsPlaying() && !Room->bAllowSpatialization && Wind->bAllowSpatialization,
   TEXT("Room tone and spatial window wind are active in the station"));
  Expect(Draw==FVector2D(1440,1080),TEXT("The physical CRT uses the higher-resolution render target"));
  for (const auto* Name : {TEXT("MailCaption"), TEXT("DocumentBody"), TEXT("JournalBody"), TEXT("StoryArchiveDetail")})
  {
   const auto* Caption = CastChecked<UTextBlock>(UI->GetWidgetFromName(Name));
   const auto* Typeface = Caption->Font.GetCompositeFont();
   const auto* Face = Typeface && !Typeface->DefaultTypeface.Fonts.IsEmpty()
    ? Typeface->DefaultTypeface.Fonts[0].Font.GetFontFaceAsset() : nullptr;
   Expect(Face && Face->GetFName() == TEXT("FF_MinecraftRus"), *FString::Printf(TEXT("%s uses the imported Russian pixel font"), Name));
  }
  for(const auto& Glyph:{TPair<const TCHAR*,int32>(TEXT("Mail"),70),{TEXT("Journal"),82},{TEXT("Records"),74}}){
   const FString Name(Glyph.Key);
   auto* Canvas=CastChecked<UCanvasPanel>(UI->GetWidgetFromName(*(Name+TEXT("IconCanvas"))));
   auto* Picture=CastChecked<UImage>(UI->GetWidgetFromName(*(Name+TEXT("Image"))));
   auto* Icon=CastChecked<UTexture2D>(Picture->Brush.GetResourceObject());
   UE_LOG(LogTemp,Display,TEXT("CRT ICON %s children %d source height %d"),*Name,Canvas->GetChildrenCount(),Icon->Source.GetSizeY());
   Expect(Canvas->GetChildrenCount()==2&&Icon->Source.GetSizeY()==Glyph.Value&&Cast<UTextBlock>(UI->GetWidgetFromName(*(Name+TEXT("Caption")))),*FString::Printf(TEXT("%s uses one native caption and picture-only pixels"),*Name));
  }
  Photo(TEXT("computer-desktop.png"));At=Now;Stage=201;return true;}
 static FTransform Front;
 if(Stage==201&&Now>At+.25){
  auto* View=InteractionAccess::Control(W)->GetViewTarget();
  Front=View->GetActorTransform();
  const auto Angled=Front.GetLocation()+Screen->GetRightVector()*28.0;
  View->SetActorLocationAndRotation(Angled,(Screen->GetComponentLocation()-Angled).Rotation());
  At=Now;Stage=202;return true;}
 if(Stage==202&&Now>At+.35){Photo(TEXT("computer-glass-angle.png"));At=Now;Stage=203;return true;}
 if(Stage==203&&Now>At+.25){InteractionAccess::Control(W)->GetViewTarget()->SetActorTransform(Front);At=Now;Stage=21;return true;}
 if(Stage==21&&Now>At+.2){Expect(Tap(TEXT("MailCaption")),TEXT("Mouse ray reaches the mail icon caption on the physical screen"));Expect(ReceiverVerify::Int(Monitor,TEXT("CurrentPage"))==1,TEXT("Clicking the mail label opens mail"));Expect(MouseClick->IsPlaying(),TEXT("An accepted physical screen click plays the mouse switch sound"));At=Now;Stage=3;return true;}
 if(Stage==3&&Now>At+.35)
 {
  auto* List=CastChecked<UVerticalBox>(UI->GetWidgetFromName(TEXT("InboxEntries")));
  const bool StoryMail=Manager->FindFunction(TEXT("CheckStoryOrders"))&&Flag(Manager,TEXT("StoryOrdersIssued"));
  Expect(List->GetChildrenCount()==(StoryMail?3:2),TEXT("Inbox displays both data-table documents and the issued shift order"));
  if(List->GetChildrenCount())
  {
   auto* Row=CastChecked<UUserWidget>(List->GetChildAt(0));
   auto* OriginalRow = Row;
   const auto TitleBefore = CastChecked<UTextBlock>(Row->GetWidgetFromName(TEXT("EntryTitle")))->GetText();
   auto* Dot = Row->GetWidgetFromName(TEXT("UnreadDot"));
   Expect(Dot && Dot->GetVisibility() == ESlateVisibility::HitTestInvisible &&
    !TitleBefore.ToString().StartsWith(TEXT("* ")), TEXT("Unread mail has a separate noninteractive marker"));
   Expect(Button(Pointer,Screen,Row->GetWidgetFromName(TEXT("SelectEntry"))),TEXT("Mouse ray reaches a generated inbox entry"));
   Row = CastChecked<UUserWidget>(List->GetChildAt(0));
   Expect(Row == OriginalRow, TEXT("Opening a message keeps the existing inbox row mounted"));
   Dot = Row->GetWidgetFromName(TEXT("UnreadDot"));
   Expect(Dot && !Dot->IsVisible() && CastChecked<UTextBlock>(Row->GetWidgetFromName(TEXT("EntryTitle")))->GetText().EqualTo(TitleBefore),
    TEXT("Reading a message only hides the marker and preserves the title"));
   Run(Monitor, TEXT("CloseWindow"));
   Run(Monitor, TEXT("OpenMail"));
   Expect(List->GetChildAt(0) == OriginalRow, TEXT("Reopening mail keeps the same inbox rows"));
  }
  auto* Body=CastChecked<UTextBlock>(UI->GetWidgetFromName(TEXT("DocumentBody")));
  Expect(!Body->GetText().IsEmpty()&&Count(Monitor,TEXT("ReadMessages"))==1,TEXT("Selecting mail shows its real text and marks it read"));
  const auto Before=Body->GetText();
  int32 Bad=-1;
  Monitor->ProcessEvent(Monitor->FindFunction(TEXT("OpenDocument")),&Bad);
  Expect(Body->GetText().EqualTo(Before),TEXT("Missing document data does not corrupt the current page"));
  At=Now;Stage=31;return true;
 }
 if(Stage==31&&Now>At+.2){Photo(TEXT("computer-mail.png"));At=Now;Stage=32;return true;}
 if(Stage==32&&Now>At+.2){Tap(TEXT("MailClose"));At=Now;Stage=4;return true;}
 if(Stage==4&&Now>At+.2){Tap(TEXT("JournalImage"));Expect(ReceiverVerify::Int(Monitor,TEXT("CurrentPage"))==2&&CastChecked<UTextBlock>(UI->GetWidgetFromName(TEXT("JournalBody")))->GetText().ToString().Contains(TEXT("кГц")),TEXT("Clicking journal artwork opens the current instrument readings"));At=Now;Stage=5;return true;}
 if(Stage==5&&Now>At+.2){Photo(TEXT("computer-journal.png"));At=Now;Stage=51;return true;}
 if(Stage==51&&Now>At+.2){Tap(TEXT("JournalClose"));At=Now;Stage=6;return true;}
 if(Stage==6&&Now>At+.2){Tap(TEXT("RecordsCaption"));Expect(ReceiverVerify::Int(Monitor,TEXT("CurrentPage"))==3,TEXT("Clicking the records label opens its archive state"));At=Now;Stage=7;return true;}
 if (Stage == 7 && Now > At + .2)
 {
  auto* Speaker = CastChecked<UAudioComponent>(Obj(Monitor, TEXT("ArchiveSpeaker")));
  auto* Wave = LoadObject<USoundWave>(nullptr, TEXT("/Game/Story/Audio/SW_StationBrief"));
  check(Wave);
  auto* Play = Manager->FindFunction(TEXT("PlayComputerArchive"));
  check(Play);
  FStructOnScope Args(Play);
  auto* Data = Args.GetStructMemory();
  FindFProperty<FObjectPropertyBase>(Play, TEXT("Clip"))->SetObjectPropertyValue_InContainer(Data, Wave);
  FindFProperty<FBoolProperty>(Play, TEXT("Repeat"))->SetPropertyValue_InContainer(Data, true);
  FindFProperty<FDoubleProperty>(Play, TEXT("Duration"))->SetPropertyValue_InContainer(Data, Wave->Duration);
  Manager->ProcessEvent(Play, Data);
  Expect(Speaker->IsPlaying() && Flag(Manager, TEXT("StoryPCReplay")), TEXT("The powered monitor plays an archive repeat through its own speaker"));
  const int Source = ReceiverVerify::Int(Manager, TEXT("StorySource"));
  ReceiverVerify::Integer(Manager, TEXT("StorySource"), 1);
  Bool(Manager, TEXT("StoryRecording"), true);
  Power->OnClicked.Broadcast(Power, EKeys::LeftMouseButton);
  Expect(!Flag(Monitor,TEXT("Powered"))&&Screen->IsVisible()&&OnGlass(false)&&Screen->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("Power off darkens the same glass and disables the screen hitbox"));
  Expect(Relay->IsPlaying(), TEXT("Power off plays the physical button sound"));
  Expect(!Speaker->IsPlaying() && !Flag(Manager, TEXT("StoryPCReplay")) && !Flag(Manager, TEXT("StoryRecording")),
   TEXT("Power off stops the speaker and cancels an incomplete capture of that repeat"));
  ReceiverVerify::Integer(Manager, TEXT("StorySource"), Source);
  Manager->ProcessEvent(Play, Data);
  Expect(!Speaker->IsPlaying() && !Flag(Manager, TEXT("StoryPCReplay")), TEXT("Archive playback cannot restart without monitor power"));
  At = Now;
  Stage = 71;
  return true;
 }
 if(Stage==71&&Now>At+.2){Expect(!Hum->IsPlaying(),TEXT("Turning the terminal off stops its ambient loop"));Photo(TEXT("computer-off.png"));At=Now;Stage=72;return true;}
 if(Stage==72&&Now>At+.2){Power->OnClicked.Broadcast(Power,EKeys::LeftMouseButton);Expect(InteractionAccess::FocusActor(W,Pad),TEXT("Notebook uses the same normal focus route"));At=Now;Stage=8;return true;}
 if(Stage==8&&Now>At+.65){Expect(Flag(Pad,TEXT("ControlsEnabled"))&&!Flag(Monitor,TEXT("ControlsEnabled")),TEXT("Only the focused instrument accepts interaction"));int Page=ReceiverVerify::Int(Monitor,TEXT("CurrentPage"));Run(Monitor,TEXT("OpenMail"));Expect(ReceiverVerify::Int(Monitor,TEXT("CurrentPage"))==Page,TEXT("Unfocused monitor rejects UI commands"));
  Expect(Move(Pointer,Paper,FVector2D(250,180)),TEXT("Drawing surface is physically reachable"));
  Pointer->PressPointerKey(EKeys::LeftMouseButton);
  for(int I=1;I<=12;I++) Move(Pointer,Paper,FVector2D(250+I*25,180+I*11));
  if(Notes->GetClass()->FindPropertyByName(TEXT("PencilAudio")))
  {
   auto* Pencil=Cast<UAudioComponent>(Obj(Notes,TEXT("PencilAudio")));
   Expect(Pencil && Pencil->IsPlaying() && Pencil->Sound->GetFName()==TEXT("SW_PencilStroke"),
    TEXT("Writing sustains one pencil audio component"));
  }
  Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
  if(Notes->GetClass()->FindPropertyByName(TEXT("PencilAudio")))
   Expect(!Obj(Notes,TEXT("PencilAudio")), TEXT("Releasing the pencil stops the writing sound"));
  Expect(Count(Notes,TEXT("Segments"))>=8&&!Flag(Notes,TEXT("bIsDrawing")),TEXT("Held LMB creates freehand segments and release ends the stroke"));At=Now;Stage=9;return true;}
 if(Stage==9&&Now>At+.3){Photo(TEXT("notebook-drawing.png"));SavedSegments=Count(Notes,TEXT("Segments"));Run(Manager,TEXT("OpenPause"));String(Manager,TEXT("SelectedKey"),Prefix+TEXT("_Manual_1"));Run(Manager,TEXT("CaptureAndSave"));Expect(Flag(Manager,TEXT("LastSaveSucceeded")),TEXT("Checkpoint including notebook and monitor saves successfully"));Run(Notes,TEXT("ClearDrawing"));Bool(Monitor,TEXT("Powered"),false);Run(Monitor,TEXT("ApplyPowerState"));Run(Manager,TEXT("RequestLoad"));At=Now;Stage=10;return true;}
 if(Stage==10&&Now>At+.65){Expect(Count(Notes,TEXT("Segments"))==SavedSegments&&Flag(Monitor,TEXT("Powered"))&&Count(Monitor,TEXT("ReadMessages"))==1&&!Flag(Notes,TEXT("bIsDrawing")),TEXT("Load restores drawing, power and read mail without a stuck stroke"));Expect((InteractionAccess::Property(InteractionAccess::Control(W),TEXT("ActiveInstrument"))==Pad&&Flag(Pad,TEXT("ControlsEnabled")))||InteractionAccess::FocusActor(W,Pad),TEXT("Loaded session retains usable notebook focus or permits normal refocus"));At=Now;Stage=11;return true;}
 static FTransform EraserRest;
 if(Stage==11&&Now>At+.65){auto Eraser=CastChecked<UPrimitiveComponent>(Obj(Pad,TEXT("Eraser")));auto PC=UGameplayStatics::GetPlayerController(W,0);FVector2D Pixel;FHitResult Hit;bool Reach=UGameplayStatics::ProjectWorldToScreen(PC,Eraser->Bounds.Origin,Pixel)&&PC->GetHitResultAtScreenPosition(Pixel,ECC_Visibility,true,Hit)&&Hit.GetComponent()==Eraser;EraserRest=Eraser->GetComponentTransform();if(Reach)PC->SetMouseLocation(FMath::RoundToInt(Pixel.X),FMath::RoundToInt(Pixel.Y));
  if(Monitor->FindFunction(TEXT("HasReadShutdownOrder"))) FindFProperty<FObjectPropertyBase>(Pad->GetClass(),TEXT("NotesWidget"))->SetObjectPropertyValue_InContainer(Pad,nullptr);
  Eraser->OnClicked.Broadcast(Eraser,EKeys::LeftMouseButton);
  Expect(Reach&&Flag(Notes,TEXT("bEraserHeld"))&&Count(Notes,TEXT("Segments"))==SavedSegments&&Eraser->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("The physical eraser is picked up without clearing the drawing"));
  auto* Hint=CastChecked<UTextBlock>(Notes->GetWidgetFromName(TEXT("EraserHint")));
  Expect(Hint->IsVisible()&&Hint->GetText().ToString()==NotebookEraser::HintText,TEXT("The active eraser hint uses short hyphens and no dot"));
  float CursorX=0,CursorY=0;PC->GetMousePosition(CursorX,CursorY);FVector2D TipPixel;auto TipWorld=Eraser->GetComponentLocation()-Eraser->GetForwardVector()*2.05;auto PaperLocal=Paper->GetComponentTransform().InverseTransformPosition(TipWorld);PaperLocal.X=0;
  Expect(UGameplayStatics::ProjectWorldToScreen(PC,Paper->GetComponentTransform().TransformPosition(PaperLocal),TipPixel)&&FVector2D::Distance(TipPixel,FVector2D(CursorX,CursorY))<1.5,TEXT("Pickup places the eraser tip immediately at the actual cursor"));
  const TArray<FMark> Lines={{{240,265},{765,265}},{{240,385},{765,385}}};NotebookMarks(Notes,&Lines);
  const auto Before=Eraser->GetComponentLocation();
  Expect(Move(Pointer,Paper,FVector2D(500,265))&&!Eraser->GetComponentLocation().Equals(Before,.1)&&Count(Notes,TEXT("Segments"))==2,TEXT("Held eraser follows the physical mouse without erasing on hover"));
  Pointer->PressPointerKey(EKeys::LeftMouseButton);Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
  const auto Cuts=NotebookMarks(Notes);
  Expect(Cuts.Num()==3&&Cuts[0].A.Equals({240,265},.1)&&Cuts[0].B.Equals({478,265},1.2)&&Cuts[1].A.Equals({522,265},1.2)&&Cuts[1].B.Equals({765,265},.1)&&Cuts[2].A.Equals({240,385},.1)&&Cuts[2].B.Equals({765,385},.1),TEXT("Tip splits a legacy long segment at the 22-pixel circle and keeps the other line"));
  Move(Pointer,Paper,FVector2D(440,385));Pointer->PressPointerKey(EKeys::LeftMouseButton);Move(Pointer,Paper,FVector2D(660,385));
  auto* Rub=Cast<UAudioComponent>(Obj(Notes,TEXT("PencilAudio")));
  Expect(Rub&&Rub->IsPlaying()&&Rub->Sound&&Rub->Sound->GetFName()==TEXT("SW_EraserRub"),TEXT("Dragging the eraser plays its own rubbing loop"));
  Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
  Expect(!Obj(Notes,TEXT("PencilAudio")),TEXT("Releasing the eraser cuts its rubbing loop"));
  const auto Sweep=NotebookMarks(Notes);
  Expect(Sweep.Num()==4&&Sweep[2].B.Equals({418,385},1.2)&&Sweep[3].A.Equals({682,385},1.2),TEXT("One fast mouse move erases a continuous stripe"));
  Move(Pointer,Paper,FVector2D(533,341));At=Now;Stage=111;return true;}
 if(Stage==111&&Now>At+.3){Photo(TEXT("notebook-eraser.png"));At=Now;Stage=112;return true;}
 if(Stage==112&&Now>At+.2){auto Eraser=CastChecked<UPrimitiveComponent>(Obj(Pad,TEXT("Eraser")));Pointer->PressPointerKey(EKeys::RightMouseButton);Pointer->ReleasePointerKey(EKeys::RightMouseButton);
  Expect(!Flag(Notes,TEXT("bEraserHeld"))&&Eraser->GetComponentTransform().Equals(EraserRest,.01)&&Flag(Pad,TEXT("ControlsEnabled"))&&Count(Notes,TEXT("Segments"))==4,TEXT("First RMB returns the eraser to its desk position and keeps the notebook active"));
  Eraser->OnClicked.Broadcast(Eraser,EKeys::LeftMouseButton);Run(Manager,TEXT("OpenPause"));
  Expect(!Flag(Notes,TEXT("bEraserHeld"))&&Eraser->GetComponentTransform().Equals(EraserRest,.01),TEXT("Pause puts a held eraser safely back on the desk"));
  String(Manager,TEXT("SelectedKey"),Prefix+TEXT("_Manual_1"));Run(Manager,TEXT("CaptureAndSave"));Run(Notes,TEXT("ClearDrawing"));Run(Manager,TEXT("RequestLoad"));At=Now;Stage=113;return true;}
 if(Stage==113&&Now>At+.65){Expect(Count(Notes,TEXT("Segments"))==4&&!Flag(Notes,TEXT("bEraserHeld")),TEXT("Erased gaps survive save and load without retaining the held tool"));if(!Flag(Pad,TEXT("ControlsEnabled")))InteractionAccess::FocusActor(W,Pad);At=Now;Stage=114;return true;}
 if(Stage==114&&Now>At+.65){
  auto Restore=Pad->FindFunction(TEXT("RestoreNotes"));FStructOnScope Params(Restore);auto Array=FindFProperty<FArrayProperty>(Restore,TEXT("SegmentsToRestore"));FScriptArrayHelper Input(Array,Array->ContainerPtrToValuePtr<void>(Params.GetStructMemory()));Input.Resize(5000);Pad->ProcessEvent(Restore,Params.GetStructMemory());Expect(Count(Notes,TEXT("Segments"))==4096,TEXT("Oversized loaded drawing is bounded to 4096 segments"));Run(Notes,TEXT("ClearDrawing"));
  Move(Pointer,Paper,FVector2D(250,180));Pointer->PressPointerKey(EKeys::RightMouseButton);Pointer->ReleasePointerKey(EKeys::RightMouseButton);At=Now;Stage=12;return true;}
 if(Stage==12&&Now>At+.65){Expect(ReceiverVerify::Int(Rig,TEXT("CameraMode"))==0&&!InteractionAccess::Control(W)->bShowMouseCursor&&!Flag(Pad,TEXT("ControlsEnabled")),TEXT("RMB in notebook returns to overview and releases input"));
  Run(Manager,TEXT("OpenPause"));auto BP=LoadObject<UBlueprint>(nullptr,TEXT("/Game/UI/SG_StationCheckpoint"));auto Old=UGameplayStatics::CreateSaveGameObject(TSubclassOf<USaveGame>(BP->GeneratedClass.Get()));ReceiverVerify::Integer(Old,TEXT("Version"),1);Number(Old,TEXT("Frequency"),153450);Number(Old,TEXT("Filter"),.63);Number(Old,TEXT("Volume"),.7);auto Prop=FindFProperty<FObjectProperty>(Manager->GetClass(),TEXT("Data"));Prop->SetObjectPropertyValue_InContainer(Manager,Old);Run(Manager,TEXT("ApplyCheckpoint"));Expect(!Flag(Monitor,TEXT("Powered"))&&Count(Notes,TEXT("Segments"))==0,TEXT("Legacy slot without new fields loads with safe default desk state"));
  Run(Manager, TEXT("ResumeGame"));
  auto* Deck = InteractionAccess::Find(W, TEXT("BP_TapeDeckIntegrated_C"));
  auto* Audio = CastChecked<UAudioComponent>(Obj(Deck, TEXT("TransportKeyAudio")));
  Expect(!Audio->IsPlaying() && Audio->bAllowSpatialization, TEXT("Restoring the deck is silent and the key sound is spatial"));
  Expect(InteractionAccess::FocusActor(W, Deck), TEXT("The deck can be focused after the old slot restores"));
  At = Now;
  Stage = 13;
  return true;
 }
 if (Stage == 13 && Now > At + .65)
 {
  auto* Deck = InteractionAccess::Find(W, TEXT("BP_TapeDeckIntegrated_C"));
  auto* Audio = CastChecked<UAudioComponent>(Obj(Deck, TEXT("TransportKeyAudio")));
  for (int Key = 1; Key <= 5; ++Key)
  {
   Audio->Stop();
   const auto Name = FString::Printf(TEXT("button_%d"), Key);
   auto* Button = CastChecked<UPrimitiveComponent>(Obj(Deck, *Name));
   Button->OnClicked.Broadcast(Button, EKeys::LeftMouseButton);
   Expect(Audio->IsPlaying() && Audio->Sound && Audio->Sound->GetFName() == TEXT("SW_DeckKey"),
    *FString::Printf(TEXT("Physical deck key %d plays its mechanical click"), Key));
  }
  Finish();
  return true;
 }
 return true;
}
}
