#include "Components/ButtonSlot.h"

namespace TerminalLook {
using namespace TerminalIntegration;

void Frame(UWidget* Widget, double X, double Y, double Width, double Height)
{
 auto* Slot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
 Slot->SetPosition({X, Y});
 Slot->SetSize({Width, Height});
}

void Typography(UTextBlock* Text, int32 Size, FLinearColor Color)
{
 auto Font = Text->Font;
 Font.Size = Size;
 Text->SetFont(Font);
 Text->SetColorAndOpacity(FSlateColor(Color));
}

// The untouched source PNGs include a label below the pictogram. Crop the imported
// textures themselves so filtering and every Slate renderer sample only the artwork.
void CropIcon(UTexture2D* Texture, int32 GlyphHeight)
{
 auto& Source = Texture->Source;
 if (Source.GetSizeY() == GlyphHeight) return;
 check(Source.GetSizeY() > GlyphHeight && Source.GetFormat() == TSF_BGRA8);
 const int32 Width = Source.GetSizeX();
 TArray64<uint8> Pixels;
 check(Source.GetMipData(Pixels, 0));
 Texture->Modify();
 Source.Init(Width, GlyphHeight, 1, 1, TSF_BGRA8, Pixels.GetData());
 Texture->CompressionSettings = TC_EditorIcon;
 Texture->LODGroup = TEXTUREGROUP_UI;
 Texture->MipGenSettings = TMGS_NoMipmaps;
 Texture->Filter = TF_Bilinear;
 Texture->PostEditChange();
 Save(Texture);
}

void Build()
{
 auto* UI = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"));
 UWidgetTree* Tree = UI->WidgetTree;
 auto Find = [Tree](const TCHAR* Name) { return Tree->FindWidget(Name); };
 auto* Desktop = CastChecked<UCanvasPanel>(Find(TEXT("Desktop")));
 const FLinearColor Dark(.026, .061, .063, 1), Cream(.89, .84, .71, 1);
 const FLinearColor ScreenPaper(.58, .45, .30, 1), Rule(.28, .24, .17, 1);
 CastChecked<UBorder>(Find(TEXT("OuterFrame")))->SetBrushColor(Dark);
 CastChecked<UBorder>(Find(TEXT("DesktopPaper")))->SetBrushColor(ScreenPaper);
 auto* Header = Cast<UBorder>(Find(TEXT("TerminalHeader")));
 if (!Header)
 {
  Header = Fill(UI, Desktop, TEXT("TerminalHeader"), Dark, 0, 0, 960, 96);
  CastChecked<UCanvasPanelSlot>(Header->Slot)->SetZOrder(1);
 }
 Frame(Find(TEXT("Programs")), 0, 0, 960, 720);
 Frame(Find(TEXT("DesktopPaper")), 0, 0, 960, 720);
 Frame(Header, 0, 0, 960, 96);
 auto* Title = CastChecked<UTextBlock>(Find(TEXT("DesktopFooter")));
 Title->SetText(FText::FromString(TEXT("Служебный терминал")));
 Typography(Title, 31, Cream);
 Title->SetAutoWrapText(false);
 Frame(Title, 32, 24, 884, 48);
 CastChecked<UCanvasPanelSlot>(Title->Slot)->SetZOrder(2);

 const TCHAR* Names[] = {TEXT("Mail"), TEXT("Journal"), TEXT("Records")};
 const TCHAR* Captions[] = {TEXT("Почта"), TEXT("Журнал"), TEXT("Записи")};
 const int32 CropHeights[] = {70, 82, 74};
 for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
 {
  const FString Name(Names[Index]);
  auto* IconButton = CastChecked<UButton>(Find(*(Name + TEXT("Icon"))));
  Frame(IconButton, 52 + Index * 290, 224, 264, 204);
  auto Style = IconButton->WidgetStyle;
  Style.Normal = FSlateColorBrush(FLinearColor(.70, .56, .38, 1));
  Style.Hovered = FSlateColorBrush(FLinearColor(.84, .71, .49, 1));
  Style.Pressed = FSlateColorBrush(FLinearColor(.54, .42, .27, 1));
  Style.NormalPadding = FMargin(0);
  Style.PressedPadding = FMargin(0);
  IconButton->SetStyle(Style);
  auto* Canvas = CastChecked<UCanvasPanel>(IconButton->GetContent());
  Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
  CastChecked<UButtonSlot>(Canvas->Slot)->SetPadding(FMargin(0));
  auto* Image = CastChecked<UImage>(Find(*(Name + TEXT("Image"))));
  const auto CaptionName = Name + TEXT("Caption");
  auto* Caption = Cast<UTextBlock>(Find(*CaptionName));
  // Rebuild the slots from the two canonical widgets. Some legacy slots
  // have a stale child-to-parent reference, so removing a child by parent fails.
  Canvas->ClearChildren();
  auto* Texture = CastChecked<UTexture2D>(Image->Brush.GetResourceObject());
  CropIcon(Texture, CropHeights[Index]);
  FSlateBrush Brush;
  Brush.SetResourceObject(Texture);
  Brush.ImageSize = FVector2D(Texture->Source.GetSizeX(), Texture->Source.GetSizeY());
  Image->SetBrush(Brush);
  Image->SetVisibility(ESlateVisibility::HitTestInvisible);
  const double Height = 90.0;
  const double Width = Height * Brush.ImageSize.X / Brush.ImageSize.Y;
  Place(Canvas, Image, (264 - Width) * .5, 26, Width, Height);
  if (!Caption) Caption = Label(UI, Canvas, *CaptionName, Captions[Index], 30, 0, 137, 264, 52, true);
  else Place(Canvas, Caption, 0, 137, 264, 52);
  Caption->SetText(FText::FromString(Captions[Index]));
  Typography(Caption, 30, Ink);
  Caption->SetAutoWrapText(false);
  Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
  Caption->SetJustification(ETextJustify::Center);
  check(Canvas->GetChildrenCount() == 2);

  CastChecked<UBorder>(Find(*(Name + TEXT("Paper"))))->SetBrushColor(ScreenPaper);
  Frame(Find(*(Name + TEXT("Paper"))), 0, 0, 960, 720);
  auto* SectionBar = CastChecked<UBorder>(Find(*(Name + TEXT("TitleBar"))));
  SectionBar->SetBrush(FSlateColorBrush(Dark));
  SectionBar->SetBrushColor(FLinearColor::White);
  Frame(SectionBar, 0, 0, 960, 80);
  Typography(CastChecked<UTextBlock>(Find(*(Name + TEXT("Title")))), 30, Cream);
  auto* Close = CastChecked<UButton>(Find(*(Name + TEXT("Close"))));
  Frame(Close, 862, 13, 68, 52);
  auto CloseStyle = Close->WidgetStyle;
  CloseStyle.Normal = FSlateColorBrush(FLinearColor(.15, .25, .25, 1));
  CloseStyle.Hovered = FSlateColorBrush(FLinearColor(.34, .40, .33, 1));
  CloseStyle.Pressed = FSlateColorBrush(FLinearColor(.09, .15, .16, 1));
  Close->SetStyle(CloseStyle);
  auto* Cross = CastChecked<UTextBlock>(Close->GetContent());
  Cross->SetText(FText::FromString(TEXT("×")));
  Typography(Cross, 30, Cream);
  CastChecked<UButtonSlot>(Cross->Slot)->SetVerticalAlignment(VAlign_Center);
 }
 for (const auto* Name : {TEXT("MailListHeader"), TEXT("MailDetailHeader")})
  CastChecked<UBorder>(Find(Name))->SetBrushColor(Rule);
 for (const auto* Name : {TEXT("InboxLabel"), TEXT("DocumentTitle")})
  Typography(CastChecked<UTextBlock>(Find(Name)), 20, Cream);
 for (const auto* Name : {TEXT("DocumentBody"), TEXT("JournalBody"), TEXT("RecordsBody")})
  Typography(CastChecked<UTextBlock>(Find(Name)), 24, Ink);

 // Keep the authored coordinates while rendering the physical screen at 1.5×.
 if (!Find(TEXT("CRTResolution")))
 {
  auto* LogicalRoot = Tree->RootWidget.Get();
  auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("CRTResolution"));
  Scale->SetStretch(EStretch::ScaleToFit);
  auto* Design = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CRTDesignSize"));
  Design->SetWidthOverride(960);
  Design->SetHeightOverride(720);
  Design->SetContent(LogicalRoot);
  Scale->SetContent(Design);
  Tree->RootWidget = Scale;
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(UI);
 Compile(UI);
 Save(UI);
}

void Supersample(UWidgetComponent* Surface)
{
 const auto Original = Surface->GetDrawSize();
 const FVector2D RenderSize(1440, 1080);
 if (Original == RenderSize) return;
 check(Original.X > 0 && Original.Y > 0);
 const auto Scale = Surface->GetRelativeScale3D();
 Surface->Modify();
 Surface->SetRelativeScale3D(FVector(Scale.X, Scale.Y * Original.X / RenderSize.X, Scale.Z * Original.Y / RenderSize.Y));
 Surface->SetDrawSize(RenderSize);
 Surface->SetRedrawTime(1. / 30.);
}

void UpdateTemplate()
{
 auto* MonitorClass = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 auto* Node = StationBuild::SCS(MonitorClass, TEXT("Actor_widget"));
 check(Node);
 Supersample(CastChecked<UWidgetComponent>(Node->ComponentTemplate));
 Compile(MonitorClass);
 Save(MonitorClass);
}
}
