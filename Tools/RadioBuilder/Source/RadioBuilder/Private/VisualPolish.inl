#include "Components/ButtonSlot.h"
namespace VisualPolish {
using namespace TerminalIntegration;
void Build(){
 auto Menu=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/UI/WBP_StationMenu"));check(Menu);
 auto RefText=CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("MainLoad_Text")));
 auto Reference=CastChecked<UCanvasPanelSlot>(Menu->WidgetTree->FindWidget(TEXT("MainContinue"))->Slot);
 auto Font=RefText->Font;
 const double RowStep=CastChecked<UCanvasPanelSlot>(Menu->WidgetTree->FindWidget(TEXT("MainSettings"))->Slot)->GetPosition().Y-CastChecked<UCanvasPanelSlot>(Menu->WidgetTree->FindWidget(TEXT("MainLoad"))->Slot)->GetPosition().Y;
 int RowIndex=0;
 for(auto Name:{TEXT("MainContinue"),TEXT("MainNew"),TEXT("MainLoad"),TEXT("MainSettings"),TEXT("MainExit")}){
  auto B=CastChecked<UButton>(Menu->WidgetTree->FindWidget(Name));auto T=CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(*(FString(Name)+TEXT("_Text"))));T->RemoveFromParent();B->SetContent(T);
  T->SetFont(Font);T->SetAutoWrapText(false);FindFProperty<FFloatProperty>(T->GetClass(),TEXT("WrapTextAt"))->SetPropertyValue_InContainer(T,0);T->SetJustification(ETextJustify::Left);
  auto S=CastChecked<UButtonSlot>(T->Slot);S->SetHorizontalAlignment(HAlign_Left);S->SetVerticalAlignment(VAlign_Center);S->SetPadding(FMargin(0));
  auto C=CastChecked<UCanvasPanelSlot>(B->Slot);auto Pos=C->GetPosition();Pos.X=Reference->GetPosition().X;Pos.Y=Reference->GetPosition().Y+RowIndex++*RowStep;C->SetPosition(Pos);C->SetSize(FVector2D(Reference->GetSize().X,Reference->GetSize().Y));
 }
 Compile(Menu);Save(Menu);
 auto TerminalUI=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"));check(TerminalUI);
 const TCHAR* Names[]={TEXT("Mail"),TEXT("Journal"),TEXT("Records")};const TCHAR* Captions[]={TEXT("Почта"),TEXT("Журнал"),TEXT("Записи")};double Heights[]={70.,82.,74.};
 for(int I=0;I<3;I++){
  auto Canvas=CastChecked<UCanvasPanel>(TerminalUI->WidgetTree->FindWidget(*(FString(Names[I])+TEXT("IconCanvas"))));auto Image=CastChecked<UImage>(TerminalUI->WidgetTree->FindWidget(*(FString(Names[I])+TEXT("Image"))));auto Tex=CastChecked<UTexture2D>(Image->Brush.GetResourceObject());
  auto Brush=Image->Brush;Brush.SetUVRegion(FBox2D(FVector2D(0,0),FVector2D(1,Heights[I]/Tex->GetSizeY())));Image->SetBrush(Brush);
  double Scale=FMath::Min(140./Tex->GetSizeX(),98./Heights[I]);double W=Tex->GetSizeX()*Scale,H=Heights[I]*Scale;auto Slot=CastChecked<UCanvasPanelSlot>(Image->Slot);Slot->SetPosition(FVector2D((150-W)*.5,6+(98-H)*.5));Slot->SetSize(FVector2D(W,H));
  auto T=Label(TerminalUI,Canvas,*(FString(Names[I])+TEXT("Caption")),Captions[I],23,0,111,150,34);T->SetAutoWrapText(false);T->SetJustification(ETextJustify::Center);
 }
 Compile(TerminalUI);Save(TerminalUI);UE_LOG(LogTemp,Display,TEXT("VISUAL POLISH COMPLETE unified menu font/left edge; undistorted icons and native captions"));
}
}
