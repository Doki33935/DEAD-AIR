// Editor-only integration checks. Use a unique SaveGame namespace; never touch player slots.
#include "Settings/LevelEditorPlaySettings.h"
#include "Components/ComboBoxString.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "Widgets/SWindow.h"
#include "Widgets/SViewport.h"
namespace MenuVerify {
UObject* Obj(UObject* O,const TCHAR* N){if(!O)return nullptr;auto P=FindFProperty<FObjectProperty>(O->GetClass(),N);checkf(P,TEXT("Verification expected property %s on %s"),N,*O->GetClass()->GetName());return P->GetObjectPropertyValue_InContainer(O);}
double Num(UObject* O,const TCHAR* N){return FindFProperty<FDoubleProperty>(O->GetClass(),N)->GetPropertyValue_InContainer(O);}
void Number(UObject* O,const TCHAR* N,double V){FindFProperty<FDoubleProperty>(O->GetClass(),N)->SetPropertyValue_InContainer(O,V);}
bool Flag(UObject* O,const TCHAR* N){return FindFProperty<FBoolProperty>(O->GetClass(),N)->GetPropertyValue_InContainer(O);}
void Bool(UObject* O,const TCHAR* N,bool V){FindFProperty<FBoolProperty>(O->GetClass(),N)->SetPropertyValue_InContainer(O,V);}
void String(UObject* O,const TCHAR* N,const FString& V){FindFProperty<FStrProperty>(O->GetClass(),N)->SetPropertyValue_InContainer(O,V);}
void Run(UObject* O,const TCHAR* N){check(O&&O->FindFunction(N));O->ProcessEvent(O->FindFunction(N),nullptr);}
void ClickSlate(UWidget* Widget)
{
 auto& Slate = FSlateApplication::Get();
 const auto& Geometry = Widget->GetCachedGeometry();
 const auto Cursor = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
 const auto Window = Slate.FindWidgetWindow(Widget->GetCachedWidget().ToSharedRef());
 check(Window);
 const auto PreviousCursor = Slate.GetCursorPos();
 Slate.SetCursorPos(Cursor);
 const TSet<FKey> Pressed;
 Slate.ProcessMouseMoveEvent(FPointerEvent(FSlateApplication::CursorPointerIndex, Cursor, PreviousCursor,
   Pressed, EKeys::Invalid, 0, FModifierKeysState()));
 Slate.OnMouseDown(Window->GetNativeWindow(), EMouseButtons::Left, Cursor);
 Slate.OnMouseUp(EMouseButtons::Left, Cursor);
}
bool DismissStoryIntro(UObject* Manager)
{
 const auto* Active = FindFProperty<FBoolProperty>(Manager->GetClass(), TEXT("StoryIntroActive"));
 if (!Active || !Active->GetPropertyValue_InContainer(Manager)) return false;
 auto* Menu = CastChecked<UUserWidget>(Obj(Manager, TEXT("View")));
 CastChecked<UButton>(Menu->GetWidgetFromName(TEXT("StoryIntroContinue")))->OnClicked.Broadcast();
 return true;
}
bool Tick(){
 static bool Requested=false,PrefixSet=false;static int Stage=0,Checks=0,Failed=0;static double Started=FPlatformTime::Seconds(),At=0;static TWeakObjectPtr<AActor> Previous;
 static FString Prefix=FString::Printf(TEXT("DA_UI_QA_%lld"),FDateTime::Now().GetTicks());
 static FIntPoint OldResolution, ExpectedResolution;
 static EWindowMode::Type OldMode;
 static float OldScale = 100.f;
 auto Expect=[&](bool Good,const TCHAR* Label){++Checks;if(!Good)++Failed;UE_LOG(LogTemp,Display,TEXT("MENU VERIFY %s: %s"),Good?TEXT("PASS"):TEXT("FAIL"),Label);};
 auto Finish=[&](){UE_LOG(LogTemp,Display,TEXT("MENU VERIFY COMPLETE: %d checks, %d failures, namespace=%s"),Checks,Failed,*Prefix);Stage=99;At=FPlatformTime::Seconds();GEditor->RequestEndPlayMap();};
 if(Stage==99){if(!GEditor->PlayWorld&&FPlatformTime::Seconds()>At+2){FPlatformMisc::RequestExit(false);return false;}return true;}
 if(FPlatformTime::Seconds()-Started>100){Expect(false,TEXT("Integration timeout"));Finish();return true;}
 if(!Requested){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=false;FRequestPlaySessionParams Params;Params.GlobalMapOverride=TEXT("/Game/UI/MainMenuMap");const bool Tall=FParse::Param(FCommandLine::Get(),TEXT("TallMenuCheck"));if(Tall||FParse::Param(FCommandLine::Get(),TEXT("WideMenuCheck"))){auto Settings=DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());Settings->AddToRoot();Settings->NewWindowWidth=Tall?1100:1440;Settings->NewWindowHeight=Tall?780:608;Params.EditorPlaySettings=Settings;}GEditor->RequestPlaySession(Params);Requested=true;return true;}
 auto W=GEditor->PlayWorld;if(!W)return true;
 if(!PrefixSet&&W->GetGameInstance()){String(W->GetGameInstance(),TEXT("StoragePrefix"),Prefix);PrefixSet=true;}
 AActor* M=nullptr;for(TActorIterator<AActor> It(W);It;++It)if(It->GetClass()->GetName()==TEXT("BP_MenuManager_C"))M=*It;
 if(!M||!Obj(M,TEXT("View")))return true;
 auto View=CastChecked<UUserWidget>(Obj(M,TEXT("View")));auto Widget=[&](const TCHAR* N){return View->GetWidgetFromName(N);};
 auto Click=[&](const TCHAR* N){CastChecked<UButton>(Widget(N))->OnClicked.Broadcast();};
 auto Shot=[&](const TCHAR* N){IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/TEXT("MenuChecks")),true);FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("MenuChecks")/N,true,false);};
 auto Page=[&](){return CastChecked<UWidgetSwitcher>(Widget(TEXT("Pages")))->GetActiveWidgetIndex();};
 auto Modal=[&](){return Widget(TEXT("Modal"))->GetVisibility()==ESlateVisibility::Visible;};
 if(Stage==0){Expect(Widget(TEXT("Modal"))->GetParent()==View->WidgetTree->RootWidget,TEXT("Dialog layer covers the viewport independently of the HUD frame"));}
 auto Select=[&](const TCHAR* Suffix){String(M,TEXT("SelectedKey"),Prefix+Suffix);};
 auto Save=[&](const TCHAR* Suffix){Select(Suffix);Run(M,TEXT("CaptureAndSave"));};
 auto* Background = LoadObject<UMediaPlayer>(nullptr, TEXT("/Game/UI/Media/MP_MenuBackground"));
 auto CheckBack = [&](bool SlateClick)
 {
  const auto Before = Background->GetTime();
  if (SlateClick) ClickSlate(Widget(TEXT("SettingsBack")));
  else Click(TEXT("SettingsBack"));
  const auto After = Background->GetTime();
  Expect(Background->IsPlaying() && FMath::Abs((After - Before).GetTotalSeconds()) < .25,
   TEXT("Returning from video settings keeps the current frame and active playback"));
 };
 auto Start=[&](){CheckBack(false);Previous=M;Click(TEXT("MainNew"));Stage=2;};
 double Now=FPlatformTime::Seconds();
 if(Stage==0){
  String(M,TEXT("StoragePrefix"),Prefix);Run(M,TEXT("InitializePreferences"));Run(M,TEXT("RefreshSlots"));
  Expect(Page()==0&&!Flag(M,TEXT("InGame")),TEXT("Fresh session opens main menu"));
  Expect(!Widget(TEXT("MainContinue"))->GetIsEnabled(),TEXT("Continue disabled without valid autosave"));
  Click(TEXT("MainLoad"));Expect(Page()==2&&!Widget(TEXT("Slot1"))->GetIsEnabled()&&!Widget(TEXT("Slot2"))->GetIsEnabled()&&!Widget(TEXT("Slot3"))->GetIsEnabled(),TEXT("Three empty load slots disabled"));Click(TEXT("SlotsBack"));Expect(Page()==0,TEXT("Back returns to main"));
  if (Widget(TEXT("SlotAuto")))
  {
   Click(TEXT("MainLoad"));
   Expect(Widget(TEXT("SlotAuto"))->IsVisible() && !Widget(TEXT("SlotAuto"))->GetIsEnabled(),
    TEXT("The empty autosave row is visible and disabled in the load list"));
   Click(TEXT("SlotsBack"));
  }
  Click(TEXT("MainSettings"));Expect(Page()==3,TEXT("Settings opens"));auto P=Obj(M,TEXT("Prefs"));CastChecked<USlider>(Widget(TEXT("MasterSlider")))->OnValueChanged.Broadcast(.37f);CastChecked<USlider>(Widget(TEXT("MasterSlider")))->OnMouseCaptureEnd.Broadcast();CastChecked<UCheckBox>(Widget(TEXT("SubtitlesCheck")))->OnCheckStateChanged.Broadcast(false);Run(M,TEXT("SyncSettings"));Number(P,TEXT("MasterVolume"),1);Bool(P,TEXT("Subtitles"),true);Run(M,TEXT("InitializePreferences"));P=Obj(M,TEXT("Prefs"));Expect(FMath::IsNearlyEqual(Num(P,TEXT("MasterVolume")),.37,.001)&&!Flag(P,TEXT("Subtitles")),TEXT("Preferences round trip through disk"));Click(TEXT("SettingsBack"));
  if (auto* Music = Cast<USlider>(Widget(TEXT("MusicSlider"))))
  {
   Click(TEXT("MainSettings"));
   Expect(FMath::IsNearlyEqual(Music->GetValue(), 1.f), TEXT("Music uses full level in untouched preferences"));
   Music->OnValueChanged.Broadcast(.28f);
   Music->OnMouseCaptureEnd.Broadcast();
   auto* Player = CastChecked<UAudioComponent>(Obj(M, TEXT("MenuMusic")));
   Expect(FMath::IsNearlyEqual(Player->VolumeMultiplier, .56f * .28f, .001f) &&
    FMath::IsNearlyEqual(Num(P, TEXT("MasterVolume")), .37, .001), TEXT("Music slider changes only the menu track immediately"));
   Run(M, TEXT("InitializePreferences"));
   Run(M, TEXT("SyncSettings"));
   Expect(FMath::IsNearlyEqual(Music->GetValue(), .28f, .001f) &&
    CastChecked<UTextBlock>(Widget(TEXT("MusicPercent")))->GetText().ToString() == TEXT("28%"),
    TEXT("Music volume and percentage restore from preferences"));
   Click(TEXT("SettingsBack"));
  }
  Click(TEXT("MainExit"));Expect(Modal(),TEXT("Exit requires confirmation"));Click(TEXT("Cancel"));Expect(!Modal()&&Page()==0,TEXT("Cancel exit keeps main menu"));
  At=Now;Stage=1;return true;
 }
 auto VideoTexture=LoadObject<UMediaTexture>(nullptr,TEXT("/Game/UI/Media/MT_MenuBackground.MT_MenuBackground"));
 if(Stage==1&&Now>At+3&&(VideoTexture->GetWidth()==1920||Now>At+15)){
  Expect(!Widget(TEXT("MenuRightEdge")),TEXT("The right-side overlay does not darken the menu artwork"));
  const auto& Frame=Widget(TEXT("MenuViewport"))->GetCachedGeometry();
  const auto& Artwork=Widget(TEXT("MovieBackdrop"))->GetCachedGeometry();
  const auto FrameMin=Frame.LocalToAbsolute(FVector2D::ZeroVector),FrameMax=Frame.LocalToAbsolute(Frame.GetLocalSize());
  const auto ArtMin=Artwork.LocalToAbsolute(FVector2D::ZeroVector),ArtMax=Artwork.LocalToAbsolute(Artwork.GetLocalSize());
  Expect(ArtMin.X<=FrameMin.X+1&&ArtMin.Y<=FrameMin.Y+1&&ArtMax.X>=FrameMax.X-1&&ArtMax.Y>=FrameMax.Y-1,TEXT("Menu video covers the entire viewport"));
  Expect(FMath::IsNearlyEqual((ArtMax.X-ArtMin.X)/(ArtMax.Y-ArtMin.Y),16./9.,.01),TEXT("Menu video preserves source proportions"));
  Expect(FMath::IsNearlyEqual(Widget(TEXT("Panel_0"))->GetCachedGeometry().GetAbsolutePosition().X,FrameMin.X,1.0),TEXT("Main menu controls are aligned to the viewport's left edge"));
  if (Widget(TEXT("CassetteRackBack")))
   Expect(CastChecked<UCanvasPanelSlot>(Widget(TEXT("MainNew"))->Slot)->GetSize().X >= 550. &&
     CastChecked<UCanvasPanelSlot>(Widget(TEXT("CassetteRackBack"))->Slot)->GetPosition().X +
     CastChecked<UCanvasPanelSlot>(Widget(TEXT("CassetteRackBack"))->Slot)->GetSize().X < 660. &&
     Widget(TEXT("CassetteRackShelf4"))->GetVisibility() == ESlateVisibility::HitTestInvisible,
     TEXT("Large cassette controls share a rack whose artwork leaves the hit area free"));
  for (const auto* Name : {TEXT("MainNew"), TEXT("MainContinue"), TEXT("MainLoad"), TEXT("MainSettings"), TEXT("MainExit")})
  {
   auto* Button = CastChecked<UButton>(Widget(Name));
   auto* Art = Cast<UImage>(Button->GetContent());
   Expect(Art && Cast<UTexture2D>(Art->Brush.GetResourceObject()), TEXT("The menu action uses a cassette sprite"));
   if (!Art) continue;
   Button->OnHovered.Broadcast();
   Expect(Art->RenderTransform.Translation.Y > 0 && Art->RenderTransform.Scale.Y < 1,
    TEXT("Hover depresses the artwork while the button hit area stays fixed"));
   Button->OnUnhovered.Broadcast();
   Expect(Art->RenderTransform.Translation.IsNearlyZero() && Art->RenderTransform.Scale.Equals(FVector2D(1, 1)),
    TEXT("Leaving the cassette restores its original pose"));
  }
  auto Movie=LoadObject<UMediaPlayer>(nullptr,TEXT("/Game/UI/Media/MP_MenuBackground.MP_MenuBackground"));Expect(Movie&&Movie->IsPlaying()&&Movie->GetVideoTrackDimensions(INDEX_NONE,INDEX_NONE).X>0,TEXT("Video decodes and plays on current RHI"));
  Expect(Movie->GetPlayerName()==TEXT("ElectraPlayer")&&VideoTexture->GetMediaPlayer()==Movie&&VideoTexture->GetWidth()==1920&&VideoTexture->GetHeight()==1080,TEXT("Saved media texture receives decoded frames after reload"));Shot(TEXT("menu-main.png"));At=Now;Stage=11;return true;
 }
 if(Stage==11&&Now>At+1){Click(TEXT("MainSettings"));Shot(TEXT("menu-settings.png"));At=Now;Stage=FParse::Param(FCommandLine::Get(), TEXT("SettingsDropdownPreview")) ? 117 : 12;return true;}
 if(Stage==117&&Now>At+.45){ClickSlate(Widget(TEXT("VideoAntialiasing")));At=Now;Stage=118;return true;}
 if(Stage==118&&Now>At+.35){Shot(TEXT("menu-settings-dropdown.png"));At=Now;Stage=119;return true;}
 if(Stage==119&&Now>At+.35){FSlateApplication::Get().DismissAllMenus();At=Now;Stage=12;return true;}
 if(Stage==12&&Now>At+1){
  auto CenterY=[&](const TCHAR* Name){const auto& Geo=Widget(Name)->GetCachedGeometry();return Geo.LocalToAbsolute(Geo.GetLocalSize()*.5).Y;};
  Expect(FMath::IsNearlyEqual(CenterY(TEXT("SubtitlesCheck")),CenterY(TEXT("SubtitleOption")),1.),TEXT("The subtitle checkbox and label share the same vertical center"));
  auto* Mode = CastChecked<UComboBoxString>(Widget(TEXT("VideoMode")));
  auto* Resolution = CastChecked<UComboBoxString>(Widget(TEXT("VideoResolution")));
  auto* AA = CastChecked<UComboBoxString>(Widget(TEXT("VideoAntialiasing")));
  for (const auto* Combo : {Mode, Resolution, AA})
  {
   const auto& Row = Combo->ItemStyle;
   Expect(Row.TextColor.GetSpecifiedColor().GetLuminance() > .85f &&
    Row.SelectedTextColor.GetSpecifiedColor().GetLuminance() > .85f &&
    Row.EvenRowBackgroundBrush.TintColor.GetSpecifiedColor().GetLuminance() < .10f &&
    Row.ActiveBrush.TintColor.GetSpecifiedColor().GetLuminance() < .22f,
    TEXT("Dropdown text stays light on dark normal and selected rows"));
  }
  TArray<UWidget*> Widgets;
  View->WidgetTree->GetAllWidgets(Widgets);
  Expect(!Widgets.ContainsByPredicate([](const UWidget* Item)
  {
   auto* Caption = Cast<UTextBlock>(Item);
   return Caption && Caption->GetText().ToString().Contains(TEXT("субтитры"), ESearchCase::IgnoreCase) &&
    Caption->GetText().ToString().Contains(TEXT("сразу"), ESearchCase::IgnoreCase);
  }), TEXT("The redundant audio and subtitles caption is absent"));
  Expect(AA->GetOptionCount() == 3 && AA->GetSelectedOption() == TEXT("FXAA"), TEXT("Video menu offers three AA modes and defaults to FXAA"));
  auto* Music = CastChecked<UAudioComponent>(Obj(M, TEXT("MenuMusic")));
  Expect(Music->IsPlaying() && Music->Sound && Music->Sound->GetFName() == TEXT("SW_MenuMusic"),
   TEXT("The supplied ambient track keeps playing while browsing settings"));
  const auto* Score = Cast<USoundWave>(Music->Sound);
  Expect(Score && Score->bLooping && Score->NumChannels == 2 && FMath::IsNearlyEqual(Score->Duration, 86.52f, .03f),
   TEXT("The main menu loops both supplied tracks as a single stereo mix"));
  Expect(Mode->GetOptionCount() == 2 && Mode->GetSelectedIndex() >= 0 && Resolution->GetOptionCount() >= 1 && Resolution->GetSelectedIndex() >= 0,
    TEXT("Video menu shows the current mode and supported resolutions"));
  if (FParse::Param(FCommandLine::Get(), TEXT("TestVideoApply")))
  {
   auto* Settings = UGameUserSettings::GetGameUserSettings();
   OldResolution = Settings->GetScreenResolution();
   OldMode = Settings->GetFullscreenMode();
   float Normalized, Min, Max;
   Settings->GetResolutionScaleInformationEx(Normalized, OldScale, Min, Max);
   const auto Target = Resolution->FindOptionIndex(TEXT("1280×720")) >= 0 ? FString(TEXT("1280×720")) : Resolution->GetSelectedOption();
   Resolution->SetSelectedOption(Target);
   Mode->SetSelectedIndex(1);
   AA->SetSelectedIndex(2);
   ClickSlate(Widget(TEXT("VideoApply")));
   FString X, Y;
   check(Target.Split(TEXT("×"), &X, &Y));
   ExpectedResolution = {FCString::Atoi(*X), FCString::Atoi(*Y)};
   At=Now;Stage=120;return true;
  }
  Start();return true;}
 if(Stage==120&&Now>At+.7){
  auto* Settings = UGameUserSettings::GetGameUserSettings();
  auto* Client = W->GetGameViewport();
  auto* Viewport = Client->Viewport;
  const auto Desktop = Settings->GetDesktopResolution();
  const auto& Geometry = Client->GetGameViewportWidget()->GetCachedGeometry();
  const auto SlateSize = Geometry.LocalToAbsolute(Geometry.GetLocalSize()) - Geometry.LocalToAbsolute(FVector2D::ZeroVector);
  const auto ViewportSize = Viewport->GetSizeXY();
  UE_LOG(LogTemp, Display, TEXT("MENU VERIFY fullscreen viewport %s, desktop %s, mode %d, saved %s"),
    *Viewport->GetSizeXY().ToString(), *Desktop.ToString(), int32(Viewport->GetWindowMode()),
    *Settings->GetLastConfirmedScreenResolution().ToString());
  // PIE retains editor chrome. The scene viewport and Slate must agree inside that window.
  Expect(Viewport->GetWindowMode()==EWindowMode::WindowedFullscreen && SlateSize.Equals(FVector2D(ViewportSize.X,ViewportSize.Y),2.)
       && Settings->GetLastConfirmedScreenResolution()==ExpectedResolution,
    TEXT("Pointer click applies borderless fullscreen with matching Slate and viewport pixels"));
  float Normalized, Scale, Min, Max;
  Settings->GetResolutionScaleInformationEx(Normalized, Scale, Min, Max);
  const float Target = 100.f * FMath::Min(float(ExpectedResolution.X)/Desktop.X,float(ExpectedResolution.Y)/Desktop.Y);
  Expect(FMath::IsNearlyEqual(Scale,FMath::Clamp(Target,Min,Max),.2f),TEXT("Fullscreen applies the corresponding 3D resolution scale"));
  Expect(IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))->GetInt() == 2,
   TEXT("Apply switches the actual renderer to TAA"));
  CheckBack(true);
  Expect(Page()==0,TEXT("Slate click at the visible Back button lands after fullscreen resize"));
  At=Now;Stage=121;return true;
 }
 if(Stage==121&&Now>At+.4){
  ClickSlate(Widget(TEXT("MainSettings")));
  Expect(Page()==3,TEXT("Slate click at the visible Settings button lands in fullscreen"));
  Run(M,TEXT("InitializePreferences"));
  auto* Prefs = Obj(M,TEXT("Prefs"));
  Expect(FindFProperty<FIntProperty>(Prefs->GetClass(),TEXT("AntialiasingMethod"))->GetPropertyValue_InContainer(Prefs) == 2 &&
   CastChecked<UComboBoxString>(Widget(TEXT("VideoAntialiasing")))->GetSelectedIndex() == 2,
   TEXT("The selected antialiasing method survives a preference reload"));
  At=Now;Stage=122;return true;
 }
 if(Stage==122&&Now>At+.4){
  CastChecked<UComboBoxString>(Widget(TEXT("VideoMode")))->SetSelectedIndex(0);
  CastChecked<UComboBoxString>(Widget(TEXT("VideoAntialiasing")))->SetSelectedIndex(0);
  ClickSlate(Widget(TEXT("VideoApply")));
  At=Now;Stage=123;return true;
 }
 if(Stage==123&&Now>At+.6){
  auto* Settings = UGameUserSettings::GetGameUserSettings();
  Settings->LoadSettings(true);
  Expect(Settings->GetFullscreenMode()==EWindowMode::Windowed && Settings->GetScreenResolution()==ExpectedResolution,
    TEXT("Windowed mode and resolution persist in GameUserSettings"));
  Expect(IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))->GetInt() == 0,
   TEXT("The Off option disables AA in the renderer"));
  ClickSlate(Widget(TEXT("SettingsBack")));
  Expect(Page()==0,TEXT("Slate click lands again after returning to windowed mode"));
  Settings->SetScreenResolution(OldResolution);
  Settings->SetFullscreenMode(OldMode);
  Settings->SetResolutionScaleValueEx(OldScale);
  Settings->ApplySettings(false);
  Settings->ConfirmVideoMode();
  Settings->SaveSettings();
  Previous=M;Click(TEXT("MainNew"));Stage=2;return true;
 }
 if(Stage==2&&Previous.Get()!=M&&Flag(M,TEXT("InGame"))){
  if (DismissStoryIntro(M)) return true;
  Expect(!CastChecked<UAudioComponent>(Obj(M, TEXT("MenuMusic")))->IsPlaying(), TEXT("Menu music does not follow the player into the room"));
  AActor* DeckActor=nullptr;for(TActorIterator<AActor> It(W);It;++It)if(It->GetClass()->GetName()==TEXT("BP_TapeDeckIntegrated_C"))DeckActor=*It;Expect(W->GetMapName().Contains(TEXT("StationIntegrationMap"))&&DeckActor,TEXT("New game opens shared workstation with deck"));if(DeckActor){Run(DeckActor,TEXT("InsertTape"));Number(DeckActor,TEXT("PositionSeconds"),5.2);Run(DeckActor,TEXT("DeckFastForward"));}
  auto R=Obj(M,TEXT("Radio"));Expect(R&&!UGameplayStatics::IsGamePaused(W),TEXT("New game reaches playable radio"));Expect(Flag(M,TEXT("AutoAvailable")),TEXT("New game creates valid autosave"));Expect(FMath::IsNearlyEqual(Num(Obj(M,TEXT("Prefs")),TEXT("MasterVolume")),.37,.001),TEXT("Preferences survive level transition"));
  if (M->FindFunction(TEXT("UpdateGameplayMusic")))
  {
   Run(M,TEXT("UpdateGameplayMusic"));
   const auto* Bed = CastChecked<UAudioComponent>(Obj(M,TEXT("GameplayMusic")));
   Expect(Bed->IsPlaying() && Bed->Sound && Bed->Sound->GetFName() == TEXT("SW_GameplayMusic") &&
    Num(M,TEXT("GameplayMusicLevel")) > 0., TEXT("The supplied background track starts in the playable room"));
   Bool(M,TEXT("StorySOSRecording"),true);
   Run(M,TEXT("UpdateGameplayMusic"));
   Expect(FMath::IsNearlyZero(Num(M,TEXT("GameplayMusicLevel"))), TEXT("SOS brings the background score to silence"));
   Bool(M,TEXT("StorySOSRecording"),false);
   Run(M,TEXT("UpdateGameplayMusic"));
   Expect(Num(M,TEXT("GameplayMusicLevel")) > 0., TEXT("Background score resumes after the protected scene"));
  }
  Number(R,TEXT("FineFrequencyKHz"),153450);Number(R,TEXT("Volume"),.73);Number(R,TEXT("Filter"),.42);Bool(R,TEXT("Powered"),true);Run(R,TEXT("RefreshReception"));Run(R,TEXT("UpdatePresentation"));
  Run(M,TEXT("OpenPause"));Expect(Page()==1&&UGameplayStatics::IsGamePaused(W),TEXT("Menu manager pauses session with scene shortcut removed"));Click(TEXT("PauseSave"));Expect(Page()==2&&Flag(M,TEXT("Saving"))&&Widget(TEXT("Slot3"))->GetIsEnabled(),TEXT("Save page enables all three slots"));
  if (Widget(TEXT("SlotAuto"))) Expect(!Widget(TEXT("SlotAuto"))->IsVisible(), TEXT("The save page does not offer overwriting the automatic slot"));
  for(int I=1;I<=3;I++){auto Action=FString::Printf(TEXT("ClickSlot%d"),I);Click(*FString::Printf(TEXT("Slot%d"),I));Expect(Flag(M,TEXT("LastSaveSucceeded")),*FString::Printf(TEXT("Manual slot %d saved"),I));}
  Click(TEXT("Slot1"));Expect(Modal(),TEXT("Existing slot prompts overwrite"));Number(R,TEXT("Volume"),.12);Click(TEXT("Cancel"));auto Disk=UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Manual_1"),0);Expect(Disk&&FMath::IsNearlyEqual(Num(Disk,TEXT("Volume")),.73,.001),TEXT("Cancel overwrite preserves old file"));
  Click(TEXT("Slot1"));Click(TEXT("Confirm"));Disk=UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Manual_1"),0);Expect(Disk&&FMath::IsNearlyEqual(Num(Disk,TEXT("Volume")),.12,.001),TEXT("Confirm overwrite replaces file"));
  Number(R,TEXT("FineFrequencyKHz"),153520);Number(R,TEXT("Volume"),.99);Number(R,TEXT("Filter"),.1);Bool(R,TEXT("Powered"),false);Click(TEXT("SlotsBack"));Click(TEXT("PauseLoad"));Click(TEXT("Slot2"));Expect(FMath::IsNearlyEqual(Num(R,TEXT("FineFrequencyKHz")),153450,.001)&&FMath::IsNearlyEqual(Num(R,TEXT("Volume")),.73,.001)&&FMath::IsNearlyEqual(Num(R,TEXT("Filter")),.42,.001)&&Flag(R,TEXT("Powered")),TEXT("Load restores complete radio snapshot"));Expect(!UGameplayStatics::IsGamePaused(W)&&Widget(TEXT("MenuLayer"))->GetVisibility()==ESlateVisibility::Collapsed,TEXT("Load resumes gameplay"));
  Run(M,TEXT("OpenPause"));Number(R,TEXT("FineFrequencyKHz"),153460);Save(TEXT("_Manual_3"));Disk=UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Manual_3"),0);FindFProperty<FIntProperty>(Disk->GetClass(),TEXT("Version"))->SetPropertyValue_InContainer(Disk,99);UGameplayStatics::SaveGameToSlot(CastChecked<USaveGame>(Disk),Prefix+TEXT("_Manual_3"),0);Run(M,TEXT("OpenLoad"));Expect(!Flag(M,TEXT("Slot3Available"))&&!Widget(TEXT("Slot3"))->GetIsEnabled(),TEXT("Unknown save version blocked"));Select(TEXT("_Manual_3"));Run(M,TEXT("RequestLoad"));Expect(!Flag(M,TEXT("Busy"))&&FMath::IsNearlyEqual(Num(R,TEXT("FineFrequencyKHz")),153460,.001),TEXT("Invalid load leaves session intact and unlocks retry"));
  Number(Disk,TEXT("Frequency"),-1);FindFProperty<FIntProperty>(Disk->GetClass(),TEXT("Version"))->SetPropertyValue_InContainer(Disk,1);UGameplayStatics::SaveGameToSlot(CastChecked<USaveGame>(Disk),Prefix+TEXT("_Manual_3"),0);Run(M,TEXT("RefreshSlots"));Expect(!Flag(M,TEXT("Slot3Available")),TEXT("Out of range data blocked"));
  FFileHelper::SaveStringToFile(TEXT("invalid save bytes"),*(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Prefix+TEXT("_Manual_3.sav"))));Run(M,TEXT("RefreshSlots"));Expect(!Flag(M,TEXT("Slot3Available")),TEXT("Truncated file does not crash menu"));
  Bool(M,TEXT("Busy"),true);Select(TEXT("_Manual_2"));Run(M,TEXT("RequestLoad"));Expect(FMath::IsNearlyEqual(Num(R,TEXT("FineFrequencyKHz")),153460,.001),TEXT("Repeated load blocked while busy"));Bool(M,TEXT("Busy"),false);
  Click(TEXT("SlotsBack"));Click(TEXT("PauseMain"));Expect(Modal(),TEXT("Return to main requires confirmation"));Click(TEXT("Cancel"));Expect(Page()==1&&!Modal(),TEXT("Cancel return keeps paused session"));Save(TEXT("_Manual_3"));Run(M,TEXT("OpenSave"));Shot(TEXT("menu-save.png"));At=Now;Stage=21;return true;
 }
 if(Stage==21&&Now>At+1){
  for(int32 I=1;I<=3;++I){
   const FString Name=FString::Printf(TEXT("Slot%d"),I);
   auto* Caption=CastChecked<UTextBlock>(Widget(*(Name+TEXT("_Text"))));
   const auto& TextGeo=Caption->GetCachedGeometry();
   const auto& ButtonGeo=Widget(*Name)->GetCachedGeometry();
   const auto Begin=ButtonGeo.AbsoluteToLocal(TextGeo.LocalToAbsolute(FVector2D::ZeroVector));
   const auto End=ButtonGeo.AbsoluteToLocal(TextGeo.LocalToAbsolute(Caption->GetDesiredSize()));
   const auto Size=ButtonGeo.GetLocalSize();
   Expect(Begin.X>=-.5 && Begin.Y>=-.5 && End.X<=Size.X+.5 && End.Y<=Size.Y+.5, TEXT("Occupied slot caption fits within its own button"));
  }
  Click(TEXT("SlotsBack"));Click(TEXT("PauseMain"));Shot(TEXT("menu-confirm.png"));At=Now;Stage=22;return true;}
 if(Stage==22&&Now>At+1){
  const auto& Screen=Widget(TEXT("MenuViewport"))->GetCachedGeometry();
  const auto& Strip=Widget(TEXT("ModalStrip"))->GetCachedGeometry();
  const auto& Dialog=Widget(TEXT("DialogContent"))->GetCachedGeometry();
  const auto ScreenSize=Screen.GetLocalSize();
  const auto StripStart=Screen.AbsoluteToLocal(Strip.LocalToAbsolute(FVector2D::ZeroVector));
  const auto StripEnd=Screen.AbsoluteToLocal(Strip.LocalToAbsolute(Strip.GetLocalSize()));
  const auto DialogCenter=Screen.AbsoluteToLocal(Dialog.LocalToAbsolute(Dialog.GetLocalSize()*.5));
  Expect(FMath::Abs(StripStart.X)<1&&FMath::Abs(StripEnd.X-ScreenSize.X)<1,TEXT("Dialog strip reaches both actual viewport edges"));
  Expect(DialogCenter.Equals(ScreenSize*.5,1.),TEXT("Dialog title and action frame is centered at this aspect ratio"));
  const auto* Title=Widget(TEXT("DialogTitleText"));
  const auto& TitleGeo=Title->GetCachedGeometry();
  const auto& ConfirmGeo=Widget(TEXT("Confirm"))->GetCachedGeometry();
  const auto Bottom=TitleGeo.LocalToAbsolute(Title->GetDesiredSize()).Y;
  UE_LOG(LogTemp,Display,TEXT("DIALOG TITLE desired %s allotted %s"),*Title->GetDesiredSize().ToString(),*TitleGeo.GetLocalSize().ToString());
  Expect(Title->GetDesiredSize().Y<=TitleGeo.GetLocalSize().Y+1&&Bottom<ConfirmGeo.GetAbsolutePosition().Y,TEXT("Long confirmation text fits above the buttons"));
  Previous=M;Click(TEXT("Confirm"));Stage=3;return true;}
 if(Stage==3&&Previous.Get()!=M&&!Flag(M,TEXT("InGame"))){
  Expect(Page()==0&&Widget(TEXT("MainContinue"))->GetIsEnabled(),TEXT("Return saves and enables Continue"));Run(M,TEXT("RequestNewGame"));Expect(Modal(),TEXT("New game warns about replacing autosave"));Run(M,TEXT("CancelAction"));Expect(!Modal()&&Widget(TEXT("MainContinue"))->GetIsEnabled(),TEXT("Cancel new game preserves Continue"));Previous=M;
  if (Widget(TEXT("SlotAuto")))
  {
   Click(TEXT("MainLoad"));
   Expect(Widget(TEXT("SlotAuto"))->IsVisible() && Widget(TEXT("SlotAuto"))->GetIsEnabled(),
    TEXT("A valid automatic checkpoint can be selected from the load list"));
   Shot(TEXT("menu-load-auto.png"));
   At=Now;Stage=31;return true;
  }
  Click(TEXT("MainContinue"));Stage=4;return true;
 }
 if(Stage==31&&Now>At+.6){Click(TEXT("SlotAuto"));Stage=4;return true;}
 if(Stage==4&&Previous.Get()!=M&&Flag(M,TEXT("InGame"))){
  AActor* DeckActor=nullptr;for(TActorIterator<AActor> It(W);It;++It)if(It->GetClass()->GetName()==TEXT("BP_TapeDeckIntegrated_C"))DeckActor=*It;auto AutoData=UGameplayStatics::LoadGameFromSlot(Prefix+TEXT("_Auto"),0);auto Audio=CastChecked<UAudioComponent>(Obj(DeckActor,TEXT("player_mp3")));Bool(DeckActor,TEXT("HasPlaybackPercent"),true);Audio->OnAudioPlaybackPercent.Broadcast(Cast<USoundWave>(Audio->Sound),0.f);Expect(Num(DeckActor,TEXT("PositionSeconds"))>=Num(AutoData,TEXT("TapePosition"))-.05,TEXT("Delayed zero audio callback cannot reset a restored seek after valid playback"));auto ResumeElapsed=FMath::Max(0.,double(UGameplayStatics::GetRealTimeSeconds(W))-Num(M,TEXT("FadeStartedAt")));auto ExpectedPosition=Num(AutoData,TEXT("TapePosition"))+3*ResumeElapsed;UE_LOG(LogTemp,Display,TEXT("MENU VERIFY cassette saved=%.3f actual=%.3f expected=%.3f elapsed=%.3f mode=%d"),Num(AutoData,TEXT("TapePosition")),Num(DeckActor,TEXT("PositionSeconds")),ExpectedPosition,ResumeElapsed,FindFProperty<FIntProperty>(DeckActor->GetClass(),TEXT("TransportMode"))->GetPropertyValue_InContainer(DeckActor));Expect(W->GetMapName().Contains(TEXT("StationIntegrationMap"))&&DeckActor&&Flag(DeckActor,TEXT("HasCassette"))&&FindFProperty<FIntProperty>(DeckActor->GetClass(),TEXT("TransportMode"))->GetPropertyValue_InContainer(DeckActor)==2&&FMath::Abs(Num(DeckActor,TEXT("PositionSeconds"))-ExpectedPosition)<.25,TEXT("Continue restores FF cassette and advances from saved position"));
  auto R=Obj(M,TEXT("Radio"));Expect(FMath::IsNearlyEqual(Num(R,TEXT("FineFrequencyKHz")),153460,.001)&&!UGameplayStatics::IsGamePaused(W),TEXT("Continue restores last session across maps"));Expect(!Flag(Obj(M,TEXT("Prefs")),TEXT("Subtitles")),TEXT("Subtitle setting persists across maps"));
  Finish();return true;
 }
 return true;
}
}
