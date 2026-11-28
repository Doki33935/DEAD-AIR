#include "Components/Slider.h"
#include "Engine/FontFace.h"
#include "Factories/FontFileImportFactory.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace StationSettingsPolish {
using namespace StoryPilot;

void SOS(const FStoryAssets& S)
{
 const bool AlreadyInstalled = Graph(S.Manager, TEXT("WatchSOSArchive")) != nullptr;
 Variable(S.Manager, TEXT("StorySOSRecording"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 if (!AlreadyInstalled) Declare(S.Manager, {TEXT("WatchSOSArchive")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("WatchSOSArchive"), Exec);
 auto* Unsaved = And(G, V(G, TEXT("StorySOS")), Not(G, V(G, TEXT("StorySOSCaptured"))));
 Exec = Pin(Branch(G, Exec, Unsaved), TEXT("then"));
 auto* Capture = Branch(G, Exec, V(G, TEXT("StorySOSRecording")));
 auto* Resume = Pin(Branch(G, Pin(Capture, TEXT("else")), Not(G, V(G, TEXT("StorySOSPending")))), TEXT("then"));
 // A checkpoint from before automatic recording may already have an unarchived SOS.
 Assign(G, Resume, TEXT("StorySOSPending"), nullptr, TEXT("true"));
 Assign(G, Resume, TEXT("StorySOSTunedAt"), nullptr, TEXT("-1"));

 auto* Signal = Branch(G, Pin(Capture, TEXT("then")), IsTuned(S, G, TEXT("153450")));
 auto* Lost = Pin(Signal, TEXT("else"));
 Assign(G, Lost, TEXT("StorySOSRecording"), nullptr, TEXT("false"));
 Assign(G, Lost, TEXT("StorySOSPending"), nullptr, TEXT("true"));
 Assign(G, Lost, TEXT("StorySOSTunedAt"), nullptr, TEXT("-1"));
 PlayProgram(S, G, Lost, nullptr, TEXT("153450"));
 Notice(G, Lost, TEXT("Связь прервалась. Вернитесь на 153,450 МГц, чтобы принять и записать SOS с начала."));
 Invoke(S.Manager, G, Lost, TEXT("RefreshStoryArchive"));

 auto* Finished = Op(G, TEXT("GreaterEqual_DoubleDouble"), StationLiveRevision::LivePosition(G, S), nullptr,
  *FString::SanitizeFloat(Sound(TEXT("ClimberSOS"))->Duration));
 Exec = Pin(Branch(G, Pin(Signal, TEXT("then")), Finished), TEXT("then"));
 Assign(G, Exec, TEXT("StorySOSRecording"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StorySOSOffset"), nullptr, TEXT("0"));
 Assign(G, Exec, TEXT("StorySOSCaptured"), nullptr, TEXT("true"));
 Notice(G, Exec, TEXT("Вызов SOS сохранён. Запись доступна в архиве."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));
 Invoke(S.Manager, G, Exec, TEXT("ThoughtAfterSOS"));
 Invoke(S.Manager, G, Exec, TEXT("SaveAuto"));
 BlueprintReadability::Layout(*G, true);
 if (AlreadyInstalled)
 {
  Compile(S.Manager);
  Save(S.Manager);
  return;
 }

 G = Graph(S.Manager, TEXT("StartStationSOS"));
 auto* Start = LatestShiftIntegration::FindCall(G, TEXT("SetStoryProgram"));
 auto* Before = Pin(Start, TEXT("execute"));
 Exec = UnlinkInput(Before);
 Assign(G, Exec, TEXT("StorySOSRecording"), Not(G, V(G, TEXT("StorySOSCaptured"))));
 Link(Exec, Before);
 StationLiveRevision::EditText(G, TEXT("Входящий вызов на 153,450 МГц. В «Записях» выберите «Радио» и нажмите «Запись»."),
  TEXT("Входящий SOS на 153,450 МГц. Идёт автоматическая запись."));

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 Invoke(S.Manager, G, Exec, TEXT("WatchSOSArchive"));
 Link(Exec, Original);

 // During SOS the receiver is already recording. Protect the take from a second press.
 G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Active = Branch(G, Exec, V(G, TEXT("StorySOSRecording")));
 Exec = Pin(Active, TEXT("then"));
 Notice(G, Exec, TEXT("SOS уже записывается. Оставайтесь на 153,450 МГц до конца вызова."));
 Link(Pin(Active, TEXT("else")), Original);

 G = Graph(S.Manager, TEXT("ReplayStationSignal"));
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Guard = Branch(G, Exec, And(G, V(G, TEXT("StorySOS")), Not(G, V(G, TEXT("StorySOSCaptured")))));
 Exec = Pin(Guard, TEXT("then"));
 Notice(G, Exec, TEXT("Дождитесь, пока SOS запишется в архив на частоте 153,450 МГц."));
 Link(Pin(Guard, TEXT("else")), Original);
 for (auto Node : G->Nodes)
  if (auto* Playback = Cast<UK2Node_CallFunction>(Node); Playback && Playback->GetFunctionName() == TEXT("PlayComputerArchive") &&
      Pin(Playback, TEXT("Clip"))->DefaultObject == Sound(TEXT("ClimberSOS")))
  {
   Link(V(G, TEXT("StorySOSOffset")), Pin(Playback, TEXT("Offset")));
   Def(Playback, TEXT("Repeat"), TEXT("false"));
   break;
  }
 // The archive action must not replace the explanation from the replay guard.
 G = Graph(S.Manager, TEXT("StoryArchiveAction"));
 StationLiveRevision::EditText(G, TEXT("Компьютер воспроизводит повтор SOS. Для записи выберите «Радио»."),
  TEXT("Повтор SOS доступен после завершения записи."));
 for (const auto* Name : {TEXT("WakeStory"), TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  G = Graph(S.Manager, Name);
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  Assign(G, Exec, TEXT("StorySOSRecording"), nullptr, TEXT("false"));
  Link(Exec, Original);
 }

 for (const auto* Name : {TEXT("StartStationSOS"), TEXT("WatchStoryRadio"),
   TEXT("ToggleStoryRecording"), TEXT("ReplayStationSignal"), TEXT("StoryArchiveAction"),
   TEXT("WakeStory"), TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
  BlueprintReadability::Layout(*Graph(S.Manager, Name), true);
 Compile(S.Manager);
 Save(S.Manager);
}

UCanvasPanelSlot* Box(UWidgetBlueprint* BP, UCanvasPanel* Canvas, const TCHAR* Name, FVector2D At,
 FVector2D Size, FLinearColor Color, float Radius, int32 Z)
{
 auto* Image = Cast<UImage>(BP->WidgetTree->FindWidget(Name));
 if (!Image)
 {
  Image = BP->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
  Canvas->AddChildToCanvas(Image);
 }
 Image->SetVisibility(ESlateVisibility::HitTestInvisible);
 Image->SetBrush(FSlateRoundedBoxBrush(Color, Radius, Size));
 auto* Slot = CastChecked<UCanvasPanelSlot>(Image->Slot);
 MenuCursorFinish::SetRect(Slot, At, Size);
 Slot->SetZOrder(Z);
 return Slot;
}

void CassetteRack(const FStoryAssets& S, const FString& Input)
{
 if (!Input.IsEmpty()) CassetteMenuRevision::MenuButtons(S, Input, true);
 auto* Tree = S.Menu->WidgetTree.Get();
 auto* Canvas = CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("MainNew"))->GetParent());
 const FVector2D Origin(36, 286);
 const FVector2D Size(610, 628);
 Box(S.Menu, Canvas, TEXT("CassetteRackShadow"), Origin + FVector2D(7, 13), Size, FLinearColor(0, 0, 0, .85), 19, 2);
 Box(S.Menu, Canvas, TEXT("CassetteRackEdge"), Origin, Size, FLinearColor(.071, .083, .104), 18, 3);
 Box(S.Menu, Canvas, TEXT("CassetteRackBack"), Origin + FVector2D(12, 10),
  Size - FVector2D(24, 20), FLinearColor(.018, .023, .033), 9, 4);
 constexpr const TCHAR* Names[] = {TEXT("MainNew"), TEXT("MainContinue"), TEXT("MainLoad"), TEXT("MainSettings"), TEXT("MainExit")};
 constexpr float Shift[] = {5, 4, 0, 10, -3};
 for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
 {
  auto* Button = CastChecked<UButton>(Tree->FindWidget(Names[I]));
  auto* Picture = CastChecked<UImage>(Button->GetContent());
  auto* Art = CastChecked<UTexture2D>(Picture->Brush.GetResourceObject());
  const double Aspect = double(Art->Source.GetSizeX()) / Art->Source.GetSizeY();
  const double Width = I == 3 ? 554. : 570.;
  const double Height = Width / Aspect;
  const double Shelf = Origin.Y + 127 + 118 * I;
  auto* Slot = CastChecked<UCanvasPanelSlot>(Button->Slot);
  MenuCursorFinish::SetRect(Slot, {Origin.X + 20 + Shift[I], Shelf - Height + 2}, {Width, Height});
  Slot->SetZOrder(7);
  const FString Name = FString::Printf(TEXT("CassetteRackShelf%d"), I);
  Box(S.Menu, Canvas, *Name, {Origin.X + 10, Shelf - 2}, {590, 14}, FLinearColor(.043, .055, .074), 3, 6);
  Box(S.Menu, Canvas, *(Name + TEXT("Edge")), {Origin.X + 12, Shelf - 2}, {586, 2}, FLinearColor(.112, .132, .163), 1, 6);
 }
}

void SettingsLayout(const FStoryAssets& S)
{
 auto* Tree = S.Menu->WidgetTree.Get();
 auto* Master = CastChecked<USlider>(Tree->FindWidget(TEXT("MasterSlider")));
 auto* Canvas = CastChecked<UCanvasPanel>(Master->GetParent());
 auto* Music = Cast<USlider>(Tree->FindWidget(TEXT("MusicSlider")));
 const auto* Caption = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("VolumeTitle")));
 const auto* Percent = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("MasterPercent")));
 if (!Music)
 {
  Music = Tree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("MusicSlider"));
  Music->bIsVariable = true;
  Music->WidgetStyle = Master->WidgetStyle;
  Music->SetValue(1.f);
  Canvas->AddChildToCanvas(Music);
  auto AddLabel = [&](const TCHAR* Name, const TCHAR* Value, const UTextBlock* Style)
  {
   auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
   Label->bIsVariable = true;
   Label->SetText(FText::FromString(Value));
   Label->SetFont(Style->Font);
   Label->SetColorAndOpacity(Style->ColorAndOpacity);
   Canvas->AddChildToCanvas(Label);
   return Label;
  };
  AddLabel(TEXT("MusicTitle"), TEXT("Музыка"), Caption);
   AddLabel(TEXT("MusicPercent"), TEXT("100%"), Percent)->SetJustification(ETextJustify::Right);
  AddLabel(TEXT("AudioSettingsTitle"), TEXT("ЗВУК"), Caption);
  AddLabel(TEXT("DisplaySettingsTitle"), TEXT("ЭКРАН"), Caption);
 }
 Music->SetSliderBarColor(Master->SliderBarColor);
 Music->SetSliderHandleColor(Master->SliderHandleColor);
 const FLinearColor Heading(.70, .83, .92);
 for (const auto* Name : {TEXT("AudioSettingsTitle"), TEXT("DisplaySettingsTitle"), TEXT("VolumeTitle"),
   TEXT("MusicTitle"), TEXT("MasterPercent"), TEXT("MusicPercent"), TEXT("SubtitleOption")})
 {
  auto* Label = CastChecked<UTextBlock>(Tree->FindWidget(Name));
  auto Font = Label->Font;
  const bool IsHeading = FCString::Strstr(Name, TEXT("SettingsTitle")) != nullptr;
  Font.Size = IsHeading ? 36 : 35;
  Label->SetFont(Font);
  Label->SetAutoWrapText(false);
  if (IsHeading) Label->SetColorAndOpacity(FSlateColor(Heading));
 }
 CastChecked<UTextBlock>(Tree->FindWidget(TEXT("VolumeTitle")))->SetText(FText::FromString(TEXT("Общая громкость")));
 CastChecked<UTextBlock>(Tree->FindWidget(TEXT("MasterPercent")))->SetJustification(ETextJustify::Right);
 auto* Subtitles = CastChecked<UCheckBox>(Tree->FindWidget(TEXT("SubtitlesCheck")));
 auto CheckStyle = Subtitles->WidgetStyle;
 CheckStyle.CheckedImage.TintColor = FSlateColor(FLinearColor(.59, .45, .24));
 CheckStyle.CheckedHoveredImage.TintColor = FSlateColor(FLinearColor(.74, .60, .36));
 CheckStyle.CheckedPressedImage.TintColor = CheckStyle.CheckedHoveredImage.TintColor;
 Subtitles->WidgetStyle = CheckStyle;
 const FLinearColor Panel(.013, .026, .041, .965);
 const FLinearColor Outline(.073, .116, .15, .95);
 Box(S.Menu, Canvas, TEXT("AudioSettingsEdge"), {160, 242}, {720, 540}, Outline, 16, 1);
 Box(S.Menu, Canvas, TEXT("DisplaySettingsEdge"), {930, 242}, {830, 540}, Outline, 16, 1);
 Box(S.Menu, Canvas, TEXT("AudioSettingsPanel"), {162, 244}, {716, 536}, Panel, 15, 2);
 Box(S.Menu, Canvas, TEXT("DisplaySettingsPanel"), {932, 244}, {826, 536}, Panel, 15, 2);
 Box(S.Menu, Canvas, TEXT("AudioSettingsRule"), {198, 343}, {644, 2}, Outline, 1, 3);
 Box(S.Menu, Canvas, TEXT("DisplaySettingsRule"), {968, 343}, {754, 2}, Outline, 1, 3);
 const auto Place = [&](const TCHAR* Name, double X, double Y, double Width, double Height)
 {
  auto* Slot = MenuCursorFinish::Slot(Tree, Name);
  MenuCursorFinish::SetRect(Slot, {X, Y}, {Width, Height});
  Slot->SetZOrder(4);
 };
 Place(TEXT("AudioSettingsTitle"), 200, 276, 550, 50);
 Place(TEXT("DisplaySettingsTitle"), 970, 276, 550, 50);
 Place(TEXT("VolumeTitle"), 200, 372, 470, 46);
 Place(TEXT("MasterPercent"), 715, 372, 123, 46);
 Place(TEXT("MasterSlider"), 200, 446, 639, 30);
 Place(TEXT("MusicTitle"), 200, 490, 470, 46);
 Place(TEXT("MusicPercent"), 715, 490, 123, 46);
 Place(TEXT("MusicSlider"), 200, 564, 639, 30);
 Place(TEXT("SubtitleOption"), 200, 644, 470, 52);
 Place(TEXT("SubtitlesCheck"), 785, 644, 52, 52);
 Place(TEXT("VideoModeLabel"), 970, 376, 300, 52);
 Place(TEXT("VideoMode"), 1280, 369, 435, 66);
 Place(TEXT("VideoResolutionLabel"), 970, 473, 300, 52);
 Place(TEXT("VideoResolution"), 1280, 466, 435, 66);
 Place(TEXT("VideoAntialiasingLabel"), 970, 570, 300, 52);
 Place(TEXT("VideoAntialiasing"), 1280, 563, 435, 66);
 Place(TEXT("VideoApply"), 1280, 668, 435, 62);
 Place(TEXT("VideoFullscreenHint"), 945, 804, 815, 90);
}

void MusicPreference(const FStoryAssets& S)
{
 if (Graph(S.Manager, TEXT("ChangeMusicVolume"))) return;
 auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
 Variable(Prefs, TEXT("MusicVolume"), StationBuild::Real(), TEXT("1"));
 Compile(Prefs);
 Save(Prefs);
 Compile(S.Menu);

 Declare(S.Manager, {TEXT("ChangeMusicVolume"), TEXT("UpdateMusicLabel")});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("ChangeMusicVolume"), Exec);
 auto* Volume = Entry(G)->CreateUserDefinedPin(TEXT("Volume"), StationBuild::Real(), EGPD_Output);
 auto* Clamp = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"));
 Link(Volume, Pin(Clamp, TEXT("Value")));
 Def(Clamp, TEXT("Min"), TEXT("0"));
 Def(Clamp, TEXT("Max"), TEXT("1"));
 auto* Preferences = V(G, TEXT("Prefs"));
 Exec = Pin(Branch(G, Exec, Valid(G, Preferences)), TEXT("then"));
 Put(G, Exec, Prefs->GeneratedClass, TEXT("MusicVolume"), Preferences, Pin(Clamp, TEXT("ReturnValue")));
 Invoke(S.Manager, G, Exec, TEXT("ApplyPreferences"));
 Invoke(S.Manager, G, Exec, TEXT("UpdateMusicLabel"));

 G = Graph(S.Manager, TEXT("ApplyPreferences"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 auto* Sequence = Node<UK2Node_ExecutionSequence>(G);
 Sequence->AllocateDefaultPins();
 Link(Start, Pin(Sequence, TEXT("execute")));
 Preferences = V(G, TEXT("Prefs"));
 auto* Music = V(G, TEXT("MenuMusic"));
 Exec = Pin(Branch(G, Sequence->GetThenPinGivenIndex(0), And(G, Valid(G, Preferences), Valid(G, Music))), TEXT("then"));
 auto* VolumeMultiplier = Op(G, TEXT("Multiply_DoubleDouble"), Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), Preferences), nullptr, TEXT(".56"));
 Link(VolumeMultiplier, Pin(Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), Music), TEXT("NewVolumeMultiplier")));
 for (auto* Next : Tail) Link(Sequence->GetThenPinGivenIndex(1), Next);

 G = Reset(S.Manager, TEXT("UpdateMusicLabel"), Exec);
 Preferences = V(G, TEXT("Prefs"));
 auto* View = V(G, TEXT("View"));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, View), Valid(G, Preferences))), TEXT("then"));
 auto* Percent = Op(G, TEXT("Multiply_DoubleDouble"), Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), Preferences), nullptr, TEXT("100"));
 auto* Round = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Round"));
 Link(Percent, Pin(Round, TEXT("A")));
 auto* Format = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Pin(Round, TEXT("ReturnValue")), Pin(Format, TEXT("InInt")));
 auto* Suffix = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
 Link(Pin(Format, TEXT("ReturnValue")), Pin(Suffix, TEXT("A")));
 Def(Suffix, TEXT("B"), TEXT("%"));
 SetLabel(G, Exec, S.Menu->GeneratedClass, View, TEXT("MusicPercent"), Text(G, Pin(Suffix, TEXT("ReturnValue"))));

 G = Graph(S.Manager, TEXT("SyncSettings"));
 Start = Pin(Entry(G), TEXT("then"));
 const auto SyncTail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Sequence = Node<UK2Node_ExecutionSequence>(G);
 Sequence->AllocateDefaultPins();
 Link(Start, Pin(Sequence, TEXT("execute")));
 Preferences = V(G, TEXT("Prefs"));
 View = V(G, TEXT("View"));
 Exec = Pin(Branch(G, Sequence->GetThenPinGivenIndex(0), And(G, Valid(G, Preferences), Valid(G, View))), TEXT("then"));
 auto* Slider = Ext(G, S.Menu->GeneratedClass, TEXT("MusicSlider"), View);
 Link(Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), Preferences),
  Pin(Flow(G, Exec, USlider::StaticClass(), TEXT("SetValue"), Slider), TEXT("InValue")));
 Invoke(S.Manager, G, Exec, TEXT("UpdateMusicLabel"));
 for (auto* Next : SyncTail) Link(Sequence->GetThenPinGivenIndex(1), Next);
 for (const auto* Name : {TEXT("ChangeMusicVolume"), TEXT("ApplyPreferences"), TEXT("UpdateMusicLabel"), TEXT("SyncSettings")})
  BlueprintReadability::Layout(*Graph(S.Manager, Name), true);
 Compile(S.Manager);
 Save(S.Manager);

 G = Events(S.Menu);
 for (const auto* Delegate : {TEXT("OnValueChanged"), TEXT("OnMouseCaptureEnd")})
 {
  auto* Event = Node<UK2Node_ComponentBoundEvent>(G);
  Event->InitializeComponentBoundEventParams(FindFProperty<FObjectProperty>(S.Menu->SkeletonGeneratedClass, TEXT("MusicSlider")),
   FindFProperty<FMulticastDelegateProperty>(USlider::StaticClass(), Delegate));
  Event->AllocateDefaultPins();
  auto* Manager = V(G, TEXT("ManagerReference"));
  Exec = Pin(Branch(G, Pin(Event, TEXT("then")), Valid(G, Manager)), TEXT("then"));
  if (auto* Value = Event->FindPin(TEXT("Value")))
   Link(Value, Pin(CallTo(G, Exec, S.Manager, TEXT("ChangeMusicVolume"), Manager), TEXT("Volume")));
  else
   CallTo(G, Exec, S.Manager, TEXT("SavePreferences"), Manager);
 }
 BlueprintReadability::Layout(*G, true);
}

UFont* ImportPixelFont(const FString& Source)
{
 const FString Folder = TEXT("/Game/Computer/Art");
 const FString FontPath = Folder / TEXT("F_TerminalPixel");
 const FString FacePath = Folder / TEXT("FF_MinecraftRus");
 auto* Font = LoadObject<UFont>(nullptr, *FontPath, nullptr, LOAD_NoWarn);
 auto* Face = LoadObject<UFontFace>(nullptr, *FacePath, nullptr, LOAD_NoWarn);
 if (!Face)
 {
  auto* Task = NewObject<UAssetImportTask>();
  Task->Filename = Source;
  Task->DestinationPath = Folder;
  Task->DestinationName = TEXT("FF_MinecraftRus");
  Task->bAutomated = true;
  Task->Factory = NewObject<UFontFileImportFactory>();
  FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
  Face = LoadObject<UFontFace>(nullptr, *FacePath);
  check(Face);
  Save(Face);
 }
 if (!Font)
 {
  Font = NewObject<UFont>(CreatePackage(*FontPath), TEXT("F_TerminalPixel"), RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Font);
 }
 Font->Modify();
 Font->FontCacheType = EFontCacheType::Runtime;
 Font->CompositeFont.DefaultTypeface.Fonts.Reset();
 auto& Regular = Font->CompositeFont.DefaultTypeface.Fonts.AddDefaulted_GetRef();
 Regular.Name = TEXT("Regular");
 Regular.Font = FFontData(Face);
 auto* Fallback = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/IBM_Plex_Mono"));
 check(Fallback);
 Font->CompositeFont.FallbackTypeface.Typeface = Fallback->CompositeFont.DefaultTypeface;
 Font->PostEditChange();
 Save(Font);
 return Font;
}

void Terminal(const FStoryAssets& S, const FString& Source)
{
 auto* Tree = S.Screen->WidgetTree.Get();
 TerminalLook::Frame(Tree->FindWidget(TEXT("RecordStatusPanel")), 30, 465, 910, 223);
 auto* Status = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("StoryArchiveDetail")));
 TerminalLook::Frame(Status, 48, 478, 872, 195);
 Status->SetAutoWrapText(true);
 auto* Font = ImportPixelFont(Source);
 auto* EntryWidget = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 for (auto* UI : {S.Screen, EntryWidget})
 {
  TArray<UWidget*> Widgets;
  UI->WidgetTree->GetAllWidgets(Widgets);
  for (auto* Widget : Widgets)
   if (auto* TextWidget = Cast<UTextBlock>(Widget))
   {
    const auto Old = TextWidget->Font;
    if (Old.FontObject == Font) continue;
    FSlateFontInfo Face(Font, FMath::Max(16, FMath::RoundToInt(Old.Size * .84)), TEXT("Regular"));
    Face.OutlineSettings = Old.OutlineSettings;
    TextWidget->SetFont(Face);
   }
  Compile(UI);
  Save(UI);
 }
}

void Apply()
{
 FString Art, Font;
 check(FParse::Value(FCommandLine::Get(), TEXT("SettingsPolishArt="), Art));
 check(FParse::Value(FCommandLine::Get(), TEXT("SettingsPolishFont="), Font));
 const FStoryAssets S;
 CassetteRack(S, Art);
 SettingsLayout(S);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 MusicPreference(S);
 Compile(S.Menu);
 Save(S.Menu);
 Terminal(S, Font);
 SOS(S);
 UE_LOG(LogTemp, Display, TEXT("STATION SETTINGS POLISH COMPLETE"));
}

void DimRoom()
{
 const auto File = FPackageName::LongPackageNameToFilename(TEXT("/Game/StationIntegration/StationIntegrationMap"), FPackageName::GetMapPackageExtension());
 check(FEditorFileUtils::LoadMap(File, false, true));
 auto* World = GEditor->GetEditorWorldContext().World();
 const TMap<FString, float> Levels = {{TEXT("ROOM — central dim bulb"), 2.50f},
  {TEXT("ROOM — warm reflected fill"), .36f}, {TEXT("ROOM — tiny desk lamp"), .35f}};
 int32 Changed = 0;
 for (TActorIterator<ALight> It(World); It; ++It)
  if (const float* Intensity = Levels.Find(It->GetActorLabel()))
  {
   auto* Light = It->GetLightComponent();
   UE_LOG(LogTemp, Display, TEXT("%s: %.3f to %.3f"), *It->GetActorLabel(), Light->Intensity, *Intensity);
   Light->Modify();
   Light->SetIntensity(*Intensity);
   ++Changed;
  }
 check(Changed == Levels.Num());
 check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 UE_LOG(LogTemp, Display, TEXT("STATION DIM ROOM COMPLETE"));
}
}
