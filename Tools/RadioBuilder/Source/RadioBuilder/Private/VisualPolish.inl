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
 TerminalLook::Build();
 UE_LOG(LogTemp,Display,TEXT("VISUAL POLISH COMPLETE unified menu font and terminal layout"));
}
}
