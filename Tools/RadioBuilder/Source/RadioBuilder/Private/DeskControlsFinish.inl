#include "Components/ScaleBoxSlot.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "K2Node_InputKey.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/Linker.h"

namespace DeskControlsFinish {
using namespace ReceiverUpgrade;

constexpr auto LabelIntensity = TEXT("LabelIntensity");

void SaveAsset(UObject* Asset)
{
 auto* Package = Asset->GetOutermost();
 Package->FullyLoad();
 ResetLoaders(Package);
 Save(Asset);
}

UMaterialInstanceConstant* LitLabel(UMaterial* Base, const TCHAR* Name, float Intensity)
{
 const FString Path = FPaths::GetPath(Base->GetOutermost()->GetName()) / Name;
 auto* Material = LoadObject<UMaterialInstanceConstant>(nullptr, *Path);
 if (!Material)
 {
  Material = NewObject<UMaterialInstanceConstant>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Material);
 }
 Material->SetParentEditorOnly(Base);
 Material->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(LabelIntensity), Intensity);
 Material->PostEditChange();
 SaveAsset(Material);
 return Material;
}

void BuildDeckLabels()
{
 auto* Deck = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_TapeDeckIntegrated"));
 auto* Idle = LoadObject<UMaterial>(nullptr, TEXT("/Game/StationIntegration/Art/Materials/M_DeckLabelLowLight"));
 check(Deck && Idle);
 auto* Multiply = CastChecked<UMaterialExpressionMultiply>(Idle->EmissiveColor.Expression);
 auto* Intensity = Cast<UMaterialExpressionScalarParameter>(Multiply->B.Expression);
 if (!Intensity)
 {
  Intensity = NewObject<UMaterialExpressionScalarParameter>(Idle);
  Intensity->ParameterName = LabelIntensity;
  Intensity->MaterialExpressionEditorX = Multiply->MaterialExpressionEditorX - 230;
  Intensity->MaterialExpressionEditorY = Multiply->MaterialExpressionEditorY + 130;
  Idle->Expressions.Add(Intensity);
  Multiply->B.Connect(0, Intensity);
 }
 Intensity->DefaultValue = 0.046f;
 Idle->PostEditChange();
 SaveAsset(Idle);

 auto* TransportLit = LitLabel(Idle, TEXT("MI_DeckLabelLit"), 0.40f);
 auto* RecordLit = LitLabel(Idle, TEXT("MI_DeckRecordLit"), 0.42f);
 for (int32 Key = 1; Key <= 5; ++Key)
 {
  const FString Name = FString::Printf(TEXT("Label_%d"), Key);
  auto* Label = CastChecked<UTextRenderComponent>(StationBuild::SCS(Deck, *Name)->ComponentTemplate);
  Label->Modify();
  Label->SetTextRenderColor(Key == 5 ? FColor(255, 0, 0) : FColor(3, 235, 154));
  Label->SetTextMaterial(Idle);
 }

 Variable(Deck, TEXT("LitTransportKey"), Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 Declare(Deck, {TEXT("UpdateDeckKeyLighting")});
 UEdGraphPin* Exec;
 auto* Graph = Reset(Deck, TEXT("UpdateDeckKeyLighting"), Exec);
 auto* Selected = V(Graph, TEXT("LatchedButton"));
 auto* Changed = Op(Graph, TEXT("NotEqual_IntInt"), Selected, V(Graph, TEXT("LitTransportKey")));
 Exec = Pin(Branch(Graph, Exec, Changed), TEXT("then"));
 Assign(Graph, Exec, TEXT("LitTransportKey"), Selected);
 for (int32 Key = 1; Key <= 5; ++Key)
 {
  const FString Index = FString::FromInt(Key);
  auto* Choose = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectObject"));
  Pin(Choose, TEXT("A"))->DefaultObject = Key == 5 ? RecordLit : TransportLit;
  Pin(Choose, TEXT("B"))->DefaultObject = Idle;
  Link(Op(Graph, TEXT("EqualEqual_IntInt"), Selected, nullptr, *Index), Pin(Choose, TEXT("bSelectA")));
  auto* Material = MenuBuild::Cast(Graph, UMaterialInterface::StaticClass(), Pin(Choose, TEXT("ReturnValue")))->GetCastResultPin();
  auto* Set = Flow(Graph, Exec, UTextRenderComponent::StaticClass(), TEXT("SetTextMaterial"), V(Graph, *(TEXT("Label_") + Index)));
  Link(Material, Pin(Set, TEXT("Material")));
 }

 auto* Animation = ReceiverUpgrade::Graph(Deck, TEXT("AnimateDeckButtons"));
 check(Animation);
 const bool HasUpdate = Animation->Nodes.ContainsByPredicate([](const UEdGraphNode* Node)
 {
  const auto* Call = Cast<UK2Node_CallFunction>(Node);
  return Call && Call->GetFunctionName() == TEXT("UpdateDeckKeyLighting");
 });
 if (!HasUpdate) Append(Deck, Animation, TEXT("UpdateDeckKeyLighting"));
 FBlueprintEditorUtils::MarkBlueprintAsModified(Deck);
 Compile(Deck);
 SaveAsset(Deck);
}

void BuildPauseKeyHandler(UBlueprint* Manager)
{
 constexpr auto Name = TEXT("HandlePauseKey");
 Declare(Manager, {Name});
 UEdGraphPin* Exec;
 auto* G = Reset(Manager, Name, Exec);
 auto* Paused = Pin(Call(G, UGameplayStatics::StaticClass(), TEXT("IsGamePaused")), TEXT("ReturnValue"));
 auto* Mode = Branch(G, Exec, Paused);
 auto* Open = Pin(Mode, TEXT("else"));
 Invoke(Manager, G, Open, TEXT("OpenPause"));

 auto* View = V(G, TEXT("View"));
 auto* ViewClass = CastChecked<UClass>(View->PinType.PinSubCategoryObject.Get());
 auto* Modal = Ext(G, ViewClass, TEXT("Modal"), View);
 auto* PausedPath = Pin(Mode, TEXT("then"));
 auto* ModalVisible = Flow(G, PausedPath, UWidget::StaticClass(), TEXT("IsVisible"), Modal);
 auto* Dialog = Branch(G, PausedPath, Pin(ModalVisible, TEXT("ReturnValue")));
 auto* Cancel = Pin(Dialog, TEXT("then"));
 Invoke(Manager, G, Cancel, TEXT("CancelAction"));

 auto* Pages = Ext(G, ViewClass, TEXT("Pages"), View);
 auto* PagePath = Pin(Dialog, TEXT("else"));
 auto* Index = Flow(G, PagePath, UWidgetSwitcher::StaticClass(), TEXT("GetActiveWidgetIndex"), Pages);
 auto* Page = Pin(Index, TEXT("ReturnValue"));
 auto* PausePage = Branch(G, PagePath, Op(G, TEXT("EqualEqual_IntInt"), Page, nullptr, TEXT("1")));
 auto* Resume = Pin(PausePage, TEXT("then"));
 Invoke(Manager, G, Resume, TEXT("ResumeGame"));
 auto* Settings = Branch(G, Pin(PausePage, TEXT("else")), Op(G, TEXT("EqualEqual_IntInt"), Page, nullptr, TEXT("3")));
 auto* SaveSettings = Pin(Settings, TEXT("then"));
 Invoke(Manager, G, SaveSettings, TEXT("SettingsBack"));
 auto* OtherPage = Pin(Settings, TEXT("else"));
 Invoke(Manager, G, OtherPage, TEXT("Back"));
 Compile(Manager);
 SaveAsset(Manager);
}

void BuildEscapePause()
{
 auto* Controller = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 check(Controller && Manager);
 BuildPauseKeyHandler(Manager);
 auto* Graph = Events(Controller);
 const auto Existing = Graph->Nodes.FindByPredicate([](const UEdGraphNode* Node)
 {
  const auto* Key = Cast<UK2Node_InputKey>(Node);
  return Key && Key->InputKey == EKeys::Escape;
 });
 if (Existing)
 {
  auto* Key = CastChecked<UK2Node_InputKey>(*Existing);
  Key->bExecuteWhenPaused = true;
  for (auto Node : Graph->Nodes)
   if (auto* Old = Cast<UK2Node_CallFunction>(Node); Old && Old->GetFunctionName() == TEXT("OpenPause"))
   {
    Old->SetFromFunction(Manager->GeneratedClass->FindFunctionByName(TEXT("HandlePauseKey")));
    Old->ReconstructNode();
   }
  FBlueprintEditorUtils::MarkBlueprintAsModified(Controller);
  Compile(Controller);
  SaveAsset(Controller);
  return;
 }

 auto* Key = Node<UK2Node_InputKey>(Graph);
 Key->InputKey = EKeys::Escape;
 Key->bConsumeInput = true;
 Key->bExecuteWhenPaused = true;
 Key->AllocateDefaultPins();
 Key->NodePosX = -620;
 Key->NodePosY = 1170;
 auto* Exec = Key->GetPressedPin();
 auto* Find = Flow(Graph, Exec, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"));
 Pin(Find, TEXT("ActorClass"))->DefaultObject = Manager->GeneratedClass;
 auto* Menu = MenuBuild::Cast(Graph, Manager->GeneratedClass, Pin(Find, TEXT("ReturnValue")))->GetCastResultPin();
 Exec = Pin(Branch(Graph, Exec, Valid(Graph, Menu)), TEXT("then"));
 auto* InGame = Ext(Graph, Manager->GeneratedClass, TEXT("InGame"), Menu);
 auto* Busy = Ext(Graph, Manager->GeneratedClass, TEXT("Busy"), Menu);
 auto* Fade = Ext(Graph, Manager->GeneratedClass, TEXT("FadeState"), Menu);
 auto* Ready = Op(Graph, TEXT("BooleanAND"), InGame, Op(Graph, TEXT("Not_PreBool"), Busy));
 Ready = Op(Graph, TEXT("BooleanAND"), Ready, Op(Graph, TEXT("EqualEqual_IntInt"), Fade, nullptr, TEXT("0")));
 Exec = Pin(Branch(Graph, Exec, Ready), TEXT("then"));
 Flow(Graph, Exec, Manager->GeneratedClass, TEXT("HandlePauseKey"), Menu);
 Invoke(Controller, Graph, Exec, TEXT("UpdateInteraction"));
 FBlueprintEditorUtils::MarkBlueprintAsModified(Controller);
 Compile(Controller);
 SaveAsset(Controller);
}

void AlignMenuPages()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 check(Menu);
 UWidgetTree* Tree = Menu->WidgetTree;
 auto* Pages = CastChecked<UWidgetSwitcher>(Tree->FindWidget(TEXT("Pages")));
 auto* Layer = CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("MenuLayer")));
 if (Pages->GetParent() == Layer) return;

 auto* Foreground = CastChecked<UCanvasPanel>(Pages->GetParent());
 auto* Frame = CastChecked<UScaleBox>(Foreground->GetParent()->GetParent());
 check(Frame->GetParent() == Layer);
 const int32 Order = CastChecked<UCanvasPanelSlot>(Frame->Slot)->GetZOrder();
 const auto Children = Pages->GetAllChildren();
 const int32 Active = Pages->GetActiveWidgetIndex();
 check(Children.Num() >= 2);
 for (auto* Child : Children) Child->RemoveFromParent();
 for (int32 Index = 0; Index < Children.Num(); ++Index)
 {
  auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
  Scale->SetStretch(EStretch::ScaleToFit);
  Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
  auto* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
  Size->SetWidthOverride(1920);
  Size->SetHeightOverride(1080);
  Size->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
  Size->SetContent(Children[Index]);
  auto* Slot = CastChecked<UScaleBoxSlot>(Scale->AddChild(Size));
  Slot->SetHorizontalAlignment(Index < 2 ? HAlign_Left : HAlign_Center);
  Pages->AddChild(Scale);
 }
 Pages->SetActiveWidgetIndex(Active);
 Pages->RemoveFromParent();
 InstrumentPresentation::FillCanvas(Layer, Pages, Order);
 if (Foreground->GetChildrenCount() == 0) Frame->RemoveFromParent();
 else CastChecked<UCanvasPanelSlot>(Frame->Slot)->SetZOrder(Order + 1);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Menu);
 Compile(Menu);
 SaveAsset(Menu);
}

void FormatPauseMenu()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 check(Menu);
 UWidgetTree* Tree = Menu->WidgetTree;
 auto* Panel = CastChecked<UCanvasPanelSlot>(Tree->FindWidget(TEXT("Panel_1"))->Slot);
 const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
 TArray<UCanvasPanelSlot*> Rows;
 double Width = 0;
 double Left = 0;
 for (const TCHAR* Name : {TEXT("PauseResume"), TEXT("PauseSave"), TEXT("PauseLoad"),
                           TEXT("PauseSettings"), TEXT("PauseMain"), TEXT("PauseExit")})
 {
  auto* Button = CastChecked<UButton>(Tree->FindWidget(Name));
  auto* Text = CastChecked<UTextBlock>(Button->GetContent());
  auto* TextSlot = CastChecked<UButtonSlot>(Text->Slot);
  Text->SetAutoWrapText(false);
  FindFProperty<FFloatProperty>(Text->GetClass(), TEXT("WrapTextAt"))->SetPropertyValue_InContainer(Text, 0);
  TextSlot->SetPadding(FMargin(0));
  TextSlot->SetHorizontalAlignment(HAlign_Left);
  TextSlot->SetVerticalAlignment(VAlign_Center);

  auto* Row = CastChecked<UCanvasPanelSlot>(Button->Slot);
  if (Rows.IsEmpty()) Left = Row->GetPosition().X;
  Rows.Add(Row);
  const auto& Style = Button->WidgetStyle;
  const double Padding = FMath::Max(Style.NormalPadding.GetTotalSpaceAlong<Orient_Horizontal>(),
                                    Style.PressedPadding.GetTotalSpaceAlong<Orient_Horizontal>());
  const double Required = FMath::CeilToDouble(Measure->Measure(Text->GetText(), Text->Font).X + Padding) + 4;
  Width = FMath::Max3(Width, Required, Row->GetSize().X);
 }
 for (auto* Row : Rows)
 {
  Row->SetPosition(FVector2D(Left, Row->GetPosition().Y));
  Row->SetSize(FVector2D(Width, Row->GetSize().Y));
 }
 const auto PanelSize = Panel->GetSize();
 Panel->SetSize(FVector2D(FMath::Max(PanelSize.X, Left + Width + 16), PanelSize.Y));
 FBlueprintEditorUtils::MarkBlueprintAsModified(Menu);
 Compile(Menu);
 SaveAsset(Menu);
 UE_LOG(LogTemp, Display, TEXT("PAUSE MENU FORMAT COMPLETE: row width %.0f, panel width %.0f"), Width, Panel->GetSize().X);
}

void Build()
{
 BuildDeckLabels();
 BuildEscapePause();
 AlignMenuPages();
 FormatPauseMenu();
 UE_LOG(LogTemp, Display, TEXT("DESK CONTROLS FINISH COMPLETE"));
}
}
