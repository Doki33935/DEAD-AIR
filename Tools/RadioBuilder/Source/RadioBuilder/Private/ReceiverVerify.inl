// Current receiver focus/power/hitbox checks. TransportVerify owns current audio/filter rules.
// Retired legacy stages assumed gated filters, narrow tuning and removed subtitle routes.
namespace ReceiverVerify {
using MenuVerify::Obj;using MenuVerify::Num;using MenuVerify::Number;using MenuVerify::Bool;using MenuVerify::Flag;using MenuVerify::Run;
TAtomic<float> ActualVoiceCutoff(0),ActualHissCutoff(0);
void SnapshotAudio(UAudioComponent* Voice,UAudioComponent* Hiss){if(auto D=Voice->GetAudioDevice()){D->SendCommandToActiveSounds(Voice->GetAudioComponentID(),[](FActiveSound& S){ActualVoiceCutoff=S.LowPassFilterFrequency;});D->SendCommandToActiveSounds(Hiss->GetAudioComponentID(),[](FActiveSound& S){ActualHissCutoff=S.LowPassFilterFrequency;});}}

int Int(UObject* O,const TCHAR* N){return FindFProperty<FIntProperty>(O->GetClass(),N)->GetPropertyValue_InContainer(O);}
void Integer(UObject* O,const TCHAR* N,int Value){FindFProperty<FIntProperty>(O->GetClass(),N)->SetPropertyValue_InContainer(O,Value);}
FText TextValue(UObject* O,const TCHAR* N){return FindFProperty<FTextProperty>(O->GetClass(),N)->GetPropertyValue_InContainer(O);}
FText Subtitle(UObject* O){struct {FText ReturnValue;} P;O->ProcessEvent(O->FindFunction(TEXT("ReadSubtitle")),&P);return P.ReturnValue;}
bool Tick(){
 static bool Requested=false,PrefixSet=false,OriginalThrottle=GetDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground;
 static int Stage=0,Checks=0,Failed=0;static double Started=FPlatformTime::Seconds(),At=0,PriorQuality=0,PriorPhase=0,PriorCutoff=0;static FRotator Rotation;static FVector PowerBase,ButtonBase;static FString Prefix=FString::Printf(TEXT("DA_RX_QA_%lld"),FDateTime::Now().GetTicks());
 auto Expect=[&](bool Good,const TCHAR* Message){Checks++;if(!Good)Failed++;UE_LOG(LogTemp,Display,TEXT("RECEIVER VERIFY %s: %s"),Good?TEXT("PASS"):TEXT("FAIL"),Message);};
 auto Finish=[&](){UE_LOG(LogTemp,Display,TEXT("RECEIVER VERIFY COMPLETE: %d checks, %d failures, namespace=%s"),Checks,Failed,*Prefix);Stage=99;At=FPlatformTime::Seconds();if(FParse::Param(FCommandLine::Get(),TEXT("ReceiverManual"))){Stage=100;return;}GEditor->RequestEndPlayMap();};
 if(Stage==100)return true;
 if(Stage==99){if(!GEditor->PlayWorld&&FPlatformTime::Seconds()>At+2){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=OriginalThrottle;FPlatformMisc::RequestExit(false);return false;}return true;}
 if(FPlatformTime::Seconds()-Started>150){Expect(false,TEXT("Runtime test timeout"));Finish();return true;}
 if(!Requested){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=false;FRequestPlaySessionParams P;P.GlobalMapOverride=TEXT("/Game/StationIntegration/StationIntegrationMap");GEditor->RequestPlaySession(P);Requested=true;return true;}
 auto W=GEditor->PlayWorld;if(!W)return true;if(!PrefixSet&&W->GetGameInstance()){MenuVerify::String(W->GetGameInstance(),TEXT("StoragePrefix"),Prefix);PrefixSet=true;}
 AActor *Rig=nullptr,*Manager=nullptr;for(TActorIterator<AActor> I(W);I;++I){if(I->GetClass()->GetName()==TEXT("BP_DeskWorkstationRig_C"))Rig=*I;if(I->GetClass()->GetName()==TEXT("BP_MenuManager_C"))Manager=*I;}if(!Rig||!Manager||!Obj(InteractionAccess::Control(Rig),TEXT("View"))||!Obj(Manager,TEXT("View")))return true;
 auto Radio=InteractionAccess::Find(Rig,TEXT("BP_RadioIntegrated_C")),Deck=InteractionAccess::Find(Rig,TEXT("BP_TapeDeckIntegrated_C"));auto PC=UGameplayStatics::GetPlayerController(W,0);auto UI=CastChecked<UUserWidget>(Obj(InteractionAccess::Control(Rig),TEXT("View")));auto Menu=CastChecked<UUserWidget>(Obj(Manager,TEXT("View")));auto Voice=CastChecked<UAudioComponent>(Obj(Radio,TEXT("ReceiverAudio")));auto Hiss=CastChecked<UAudioComponent>(Obj(Radio,TEXT("HissAudio")));auto Crackle=CastChecked<UAudioComponent>(Obj(Radio,TEXT("CrackleAudio")));auto Power=CastChecked<UStaticMeshComponent>(Obj(Radio,TEXT("Radio_Power")));auto Eye=CastChecked<UChildActorComponent>(Obj(Rig,TEXT("ViewCenter")));
 auto Physical=[&](UObject* Owner,const TCHAR* N){auto C=CastChecked<UPrimitiveComponent>(Obj(Owner,N));C->OnClicked.Broadcast(C,EKeys::LeftMouseButton);};
 auto Photo=[&](const TCHAR* N){auto D=FPaths::ProjectSavedDir()/TEXT("ReceiverChecks");IFileManager::Get().MakeDirectory(*D,true);FScreenshotRequest::RequestScreenshot(D/N,true,false);};
 auto Aim=[&](UObject* Device,const TCHAR* Part){auto C=CastChecked<UPrimitiveComponent>(Obj(Device,Part));auto Direction=(C->Bounds.Origin-Eye->GetComponentLocation()).Rotation();Eye->SetWorldRotation(Direction);InteractionAccess::Gaze(Rig);};
 auto Hit=[&](UObject* O,const TCHAR* N){auto C=CastChecked<UPrimitiveComponent>(Obj(O,N));FVector2D P;FHitResult H;return UGameplayStatics::ProjectWorldToScreen(PC,C->Bounds.Origin,P)&&PC->GetHitResultAtScreenPosition(P,ECC_Visibility,true,H)&&H.GetComponent()==C;};
 auto PowerHitGrid=[&](){auto Box=Power->Bounds.GetBox();FVector2D Center,Lo(1.e9,1.e9),Hi(-1.e9,-1.e9);UGameplayStatics::ProjectWorldToScreen(PC,Power->Bounds.Origin,Center);for(int I=0;I<8;I++){FVector2D P;UGameplayStatics::ProjectWorldToScreen(PC,FVector((I&1)?Box.Max.X:Box.Min.X,(I&2)?Box.Max.Y:Box.Min.Y,(I&4)?Box.Max.Z:Box.Min.Z),P);Lo.X=FMath::Min(Lo.X,P.X);Lo.Y=FMath::Min(Lo.Y,P.Y);Hi.X=FMath::Max(Hi.X,P.X);Hi.Y=FMath::Max(Hi.Y,P.Y);}auto Radius=.18*FMath::Min(Hi.X-Lo.X,Hi.Y-Lo.Y);for(auto Offset:{FVector2D(0,0),FVector2D(Radius,0),FVector2D(-Radius,0),FVector2D(0,Radius),FVector2D(0,-Radius)}){FHitResult H;bool Good=PC->GetHitResultAtScreenPosition(Center+Offset,ECC_Visibility,true,H)&&H.GetComponent()==Obj(Radio,TEXT("Click_Power"));Expect(Good,TEXT("Visible power button sample hits its own click collider"));UE_LOG(LogTemp,Display,TEXT("POWER HITBOX sample=(%.1f,%.1f) radius=%.2f actual=%s"),(Center+Offset).X,(Center+Offset).Y,Radius,*GetNameSafe(H.GetComponent()));}};
 double Now=FPlatformTime::Seconds();
 SnapshotAudio(Voice,Hiss);
 if(Stage==0&&W->GetTimeSeconds()>3&&(!GShaderCompilingManager||!GShaderCompilingManager->IsCompiling())){
  Expect(Flag(Manager,TEXT("InGame"))&&Obj(Manager,TEXT("Radio"))==Radio&&Obj(Manager,TEXT("DeckReference"))==Deck,TEXT("Menu manager finds both instruments"));Expect(Int(Rig,TEXT("CameraMode"))==0&&!Flag(Deck,TEXT("ControlsEnabled")),TEXT("Game opens at shared desk with locked device controls"));Expect(Hiss->IsPlaying()&&Crackle->IsPlaying()&&Voice->IsPlaying(),TEXT("All broadcast layers run continuously"));Expect(!Flag(Deck,TEXT("HasCassette"))&&!CastChecked<UAudioComponent>(Obj(Deck,TEXT("player_mp3")))->IsPlaying(),TEXT("New deck starts empty and silent"));
  auto Screen=CastChecked<UWidgetComponent>(Obj(Radio,TEXT("RadioScreen")));auto Display=Screen->GetUserWidgetObject();auto Readout=CastChecked<UTextBlock>(Display->GetWidgetFromName(TEXT("FrequencyReadout")));auto Slot=CastChecked<UCanvasPanelSlot>(Readout->Slot);Expect(Slot->GetPosition().Equals(FVector2D(50,684),.01),TEXT("User frequency readout placement preserved"));Expect(Screen->GetRelativeLocation().Equals(FVector(-15.923324,48.411009,56),.001),TEXT("User embedded screen transform preserved"));Expect(Readout->Font.FontObject&&Readout->Font.TypefaceFontName==TEXT("SemiBold"),TEXT("Retro readouts use bundled IBM Plex Mono"));auto Material=CastChecked<UImage>(Display->GetWidgetFromName(TEXT("Waveform")))->Brush.GetResourceObject();Expect(Material&&Cast<UMaterialInterface>(Material)&&CastChecked<UMaterialInterface>(Material)->GetMaterial()->GetName()==TEXT("M_ReceiverDisplay"),TEXT("One display material contains separate RF and STFT bands"));int Width,Height;PC->GetViewportSize(Width,Height);PC->SetMouseLocation(Width/2,Height/2);At=Now;Stage=101;return true;
 }
 if(Stage==101&&Now>At+1){
  Photo(TEXT("receiver-overview.png"));
  Rotation=Eye->GetRelativeRotation();
  auto* Client=W->GetGameViewport();
  Client->InputAxis(Client->Viewport, 0, EKeys::MouseX, 112, .016f, 1);
  At=Now;Stage=1;return true;}
 if(Stage==1&&Now>At+.8){Expect(FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw,Eye->GetRelativeRotation().Yaw))>5&&FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw,Eye->GetRelativeRotation().Yaw))<49,TEXT("Cursor drives smooth room look within the bounded desk sector"));Aim(Radio,TEXT("Radio_Body"));Expect(Obj(InteractionAccess::Control(Rig),TEXT("HoveredInstrument"))==Radio,TEXT("Centre gaze selects radio through real trace"));InteractionAccess::FocusHovered(Rig);Expect(Flag(Rig,TEXT("Transitioning"))&&!Flag(Deck,TEXT("ControlsEnabled")),TEXT("Interaction starts gated camera blend"));At=Now;Stage=2;return true;}
 if(Stage==2&&Now>At+.8){Expect(Int(Rig,TEXT("CameraMode"))==1&&!Flag(Rig,TEXT("Transitioning")),TEXT("Gaze interaction arrives at radio"));for(auto N:{TEXT("Click_Frequency"),TEXT("Click_Gain"),TEXT("Click_Volume"),TEXT("Click_Power")})Expect(Hit(Radio,N),*FString::Printf(TEXT("Radio click target remains accessible: %s"),N));Rotation=CastChecked<UChildActorComponent>(Obj(Radio,TEXT("InteractionView")))->GetRelativeRotation();PowerBase=Power->GetRelativeLocation();PowerHitGrid();Physical(Radio,TEXT("Click_Power"));At=Now;Stage=3;return true;}
 if(Stage==3&&Now>At+.35){Expect(Flag(Radio,TEXT("Powered"))&&Num(Radio,TEXT("PowerTravel"))>.9&&Power->GetRelativeLocation().Y<PowerBase.Y-.75,TEXT("Power button smoothly depresses and latches"));Expect(CastChecked<UPointLightComponent>(Obj(Radio,TEXT("ScreenPhosphorLight")))->Intensity>20,TEXT("Powered display casts local phosphor light"));auto MID=Cast<UMaterialInstanceDynamic>(Power->GetMaterial(0));Expect(MID&&MID->K2_GetScalarParameterValue(TEXT("PowerGlow"))>.9,TEXT("Power button glows through material parameter"));Expect(CastChecked<UChildActorComponent>(Obj(Radio,TEXT("InteractionView")))->GetRelativeRotation().Equals(Rotation,.001),TEXT("Focused radio camera stays fixed under cursor movement"));PowerHitGrid();
  auto Center=CastChecked<USceneComponent>(Obj(Radio,TEXT("InputCenter_Frequency")));FVector2D Pixel;UGameplayStatics::ProjectWorldToScreen(PC,Center->GetComponentLocation(),Pixel,false);Physical(Radio,TEXT("Click_Frequency"));Expect(FMath::Abs(Num(Radio,TEXT("DragCenterX"))-Pixel.X)<1&&FMath::Abs(Num(Radio,TEXT("DragCenterY"))-Pixel.Y)<1,TEXT("Knob centre uses the same viewport coordinates as mouse, including black bars"));
  auto* Knob = Radio->GetClass()->FindPropertyByName(TEXT("KnobDetentAudio")) ? CastChecked<UAudioComponent>(Obj(Radio,TEXT("KnobDetentAudio"))) : nullptr;
  if (Knob) Expect(!Knob->IsPlaying(), TEXT("Pressing a stationary tuning knob makes no detent sound"));
  PC->InputKey(FInputKeyParams(EKeys::LeftMouseButton,IE_Pressed,1,false));Bool(Radio,TEXT("LastAngleValid"),false);for(int I=0;I<=6;I++){float A=FMath::DegreesToRadians(float(I*5));PC->SetMouseLocation(FMath::RoundToInt(Pixel.X+40*FMath::Cos(A)),FMath::RoundToInt(Pixel.Y+40*FMath::Sin(A)));Run(Radio,TEXT("HandleDrag"));}Expect(Num(Radio,TEXT("DragDelta"))>2&&Num(Radio,TEXT("DragDelta"))<8,TEXT("Held circular mouse movement yields matching small angular increments"));PC->InputKey(FInputKeyParams(EKeys::LeftMouseButton,IE_Released,0,false));Integer(Radio,TEXT("DragMode"),0);
  if (Knob)
  {
   Expect(Knob->IsPlaying(), TEXT("Actual tuning motion plays a detent through the receiver"));
   auto* TuningDetent = Knob->Sound.Get();
   Knob->Stop();
   Physical(Radio,TEXT("Click_Gain"));
   Number(Radio,TEXT("DragDelta"),12.);
   Run(Radio,TEXT("ApplyFilterDrag"));
   Expect(Knob->IsPlaying(), TEXT("Filter movement plays a detent"));
   auto* FilterDetent = Knob->Sound.Get();
   Knob->Stop();
   Physical(Radio,TEXT("Click_Volume"));
   Number(Radio,TEXT("Volume"), .5);
   Number(Radio,TEXT("DragDelta"),12.);
   Run(Radio,TEXT("ApplyVolumeDrag"));
   Expect(Knob->IsPlaying(), TEXT("Volume movement plays a detent"));
   if (Radio->GetClass()->FindPropertyByName(TEXT("LastKnobDetent")))
    Expect(TuningDetent && FilterDetent && Knob->Sound && TuningDetent != FilterDetent && FilterDetent != Knob->Sound,
     TEXT("Consecutive detents use different samples cut from the original knob recording"));
   Integer(Radio,TEXT("DragMode"),0);
  }
  Physical(Radio,TEXT("Click_Power"));At=Now;Stage=301;return true;}
 if(Stage==301&&Now>At+.35){Expect(!Flag(Radio,TEXT("Powered"))&&Power->GetRelativeLocation().Equals(PowerBase,.03),TEXT("Power OFF returns the physical button to its initial pose"));Expect(CastChecked<UPointLightComponent>(Obj(Radio,TEXT("ScreenPhosphorLight")))->Intensity==0,TEXT("Power OFF extinguishes screen lighting"));Finish();return true;}
 return true;
}
}
