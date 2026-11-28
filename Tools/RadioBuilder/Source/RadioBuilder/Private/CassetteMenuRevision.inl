#include "Styling/SlateBrush.h"

namespace CassetteMenuRevision {
using namespace StoryPilot;

void CRT()
{
 auto* Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/Computer/Art/M_CRTDisplay"));
 auto* Exposure = static_cast<UMaterialExpressionEyeAdaptationInverse*>(Material->EmissiveColor.Expression);
 auto* Phosphor = CastChecked<UMaterialExpressionCustom>(Exposure->LightValueInput.Expression);
 check(Phosphor->Inputs.ContainsByPredicate([](const FCustomInput& Input) { return Input.InputName == TEXT("Powered"); }));
 Phosphor->Description = TEXT("CRT phosphor raster and fine indexed luma");
 Phosphor->Code = TEXT(R"shader(
float3 source = max(0.0, Color.rgb);
float luma = dot(source, float3(.2126, .7152, .0722));
float2 pixel = floor(UV * float2(560.0, 420.0));
float2 pattern = fmod(pixel, 2.0);
float dither = (2.0 * pattern.x + 3.0 * pattern.y - 4.0 * pattern.x * pattern.y) / 4.0;
float detail = exp(-max(fwidth(UV.x) * 700.0, fwidth(UV.y) * 560.0));
float indexed = floor(luma * 23.0 + lerp(.5, dither, .65 * detail)) / 23.0;
float3 color = (luma + .40 * (indexed - luma)) * float3(.80, 1.035, .89);
color += (source - luma.xxx) * clamp(Chroma * .50, .0, .73);
float raster = .5 + .5 * cos(UV.y * 6.283185 * 360.0);
float grille = .5 + .5 * cos(UV.x * 6.283185 * 560.0);
float scanline = (1.0 - .22 * raster * exp(-fwidth(UV.y) * 510.0))
                * (1.0 - .065 * grille * exp(-fwidth(UV.x) * 650.0));
float tracking = .986 + .014 * cos((UV.y * 3.0 - Clock * .31) * 6.283185);
float2 p = (UV - .5) * 2.0;
float3 normal = normalize(float3(p * float2(.46, .34), 1.0));
float edge = pow(1.0 - saturate(normal.z), 1.2);
float specular = pow(saturate(dot(normal, normalize(float3(-.19, -.26, 1.0)))), 38.0);
float3 glass = float3(.003, .004, .005) + float3(.012, .015, .019) * specular + edge * .018;
float3 picture = max(0.0, color) * Brightness * scanline * tracking * (1.0 - .60 * edge);
return lerp(glass, picture + glass * .57, saturate(Powered));
)shader");
 WinterPass::Finish(Material);
}

void ReportNavigation(const FStoryAssets& S)
{
 auto* Tree = S.Screen->WidgetTree.Get();
 auto* G = Events(S.Screen);
 const auto Nodes = G->Nodes;
 bool Changed = false;
 for (auto* Name : {TEXT("BJRepBack"), TEXT("FinaleReportBack")})
 {
  auto* Button = Tree->FindWidget(Name);
  if (!Button) continue;
  for (UEdGraphNode* Node : Nodes)
   if (G->Nodes.Contains(Node))
    if (auto* Click = Cast<UK2Node_ComponentBoundEvent>(Node); Click && Click->ComponentPropertyName == Name)
     FBlueprintEditorUtils::RemoveNode(S.Screen, Click, true);
  Tree->RemoveWidget(Button);
  Changed = true;
 }
 if (!Changed) return;
 InteractionRefactor::PruneGraph(S.Screen, G);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Screen);
 Compile(S.Screen);
 Save(S.Screen);

 auto CloseAfter = [&](UBlueprint* Owner, UEdGraph* Graph, const TCHAR* Function, UEdGraphPin* Monitor)
 {
  auto* Accepted = LatestShiftIntegration::FindCall(Graph, Function);
  auto* Out = Pin(Accepted, TEXT("then"));
  const auto Tail = Out->LinkedTo;
  Out->BreakAllPinLinks();
  auto* Sequence = Node<UK2Node_ExecutionSequence>(Graph);
  Sequence->AllocateDefaultPins();
  Link(Out, Pin(Sequence, TEXT("execute")));
  for (auto* Next : Tail) Link(Sequence->GetThenPinGivenIndex(0), Next);
  auto* Close = Sequence->GetThenPinGivenIndex(1);
  if (Monitor) CallTo(Graph, Close, S.Monitor, TEXT("CloseReport"), Monitor);
  else Invoke(Owner, Graph, Close, TEXT("CloseReport"));
 };
 G = Graph(S.Monitor, TEXT("InitializeReport"));
 CloseAfter(S.Monitor, G, TEXT("PlayStationReceipt"), nullptr);
 CloseAfter(S.Monitor, G, TEXT("QueueStationSOS"), nullptr);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Monitor);
 Save(S.Monitor);

 G = Graph(S.Manager, TEXT("SubmitStoryReserve"));
 UEdGraphPin* Monitor = nullptr;
 for (UEdGraphNode* Item : G->Nodes)
  if (auto* Mail = Cast<UK2Node_CallFunction>(Item); Mail && Mail->GetFunctionName() == TEXT("AddEmail") &&
      !Pin(Mail, TEXT("self"))->LinkedTo.IsEmpty())
  {
   Monitor = Pin(Mail, TEXT("self"))->LinkedTo[0];
   break;
  }
 check(Monitor);
 auto* Saved = LatestShiftIntegration::FindCall(G, TEXT("SaveAuto"), false);
 if (Saved) CloseAfter(S.Manager, G, TEXT("SaveAuto"), Monitor);
 else
 {
  auto* Accepted = LatestShiftIntegration::FindStore(G, TEXT("StoryReservePassed"));
  auto* Out = Pin(Accepted, TEXT("then"));
  const auto Tail = Out->LinkedTo;
  Out->BreakAllPinLinks();
  CallTo(G, Out, S.Monitor, TEXT("CloseReport"), Monitor);
  for (auto* Next : Tail) Link(Out, Next);
 }
 BlueprintReadability::Layout(*G, true);
 Compile(S.Manager);
 Save(S.Manager);
}

UTexture2D* ImportArt(const FString& Input, const FString& Name)
{
 const FString Folder = TEXT("/Game/UI/Art/CassetteButtons");
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Input / (Name + TEXT(".png"));
 Task->DestinationPath = Folder;
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 auto* Art = LoadObject<UTexture2D>(nullptr, *(Folder / Name));
 checkf(Art, TEXT("Missing cassette artwork %s"), *Name);
 Art->LODGroup = TEXTUREGROUP_UI;
 Art->CompressionSettings = TC_EditorIcon;
 Art->MipGenSettings = TMGS_NoMipmaps;
 Art->PostEditChange();
 Save(Art);
 return Art;
}

void MenuButtons(const FStoryAssets& S, const FString& Input, bool OnlyRestoreContinue = false)
{
 constexpr const TCHAR* Names[] = {TEXT("MainNew"), TEXT("MainContinue"), TEXT("MainLoad"), TEXT("MainSettings"), TEXT("MainExit")};
 constexpr int SideShift[] = {30, 38, 17, 64, 0};
 auto* Tree = S.Menu->WidgetTree.Get();
 auto* First = CastChecked<UButton>(Tree->FindWidget(TEXT("MainContinue")));
 auto* FirstSlot = CastChecked<UCanvasPanelSlot>(First->Slot);
 auto Base = FirstSlot->GetPosition();
 if (Tree->FindWidget(TEXT("MainNew_CassetteArt")))
 {
  auto* New = CastChecked<UCanvasPanelSlot>(Tree->FindWidget(TEXT("MainNew"))->Slot);
  Base = New->GetPosition() - FVector2D(SideShift[0], 0);
 }
 auto* G = Events(S.Menu);
 for (int Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
 {
  auto* Button = CastChecked<UButton>(Tree->FindWidget(Names[Index]));
  const auto ArtName = FString(TEXT("T_Cassette_")) + Names[Index];
  const auto ImageName = FName(*(FString(Names[Index]) + TEXT("_CassetteArt")));
  auto* Picture = Cast<UImage>(Tree->FindWidget(ImageName));
  auto* Art = OnlyRestoreContinue && Index != 1 && Picture
    ? CastChecked<UTexture2D>(Picture->Brush.GetResourceObject())
    : ImportArt(Input, ArtName);
  if (!Picture)
  {
   Button->ClearChildren();
   Picture = Tree->ConstructWidget<UImage>(UImage::StaticClass(), ImageName);
   Picture->bIsVariable = true;
   Button->SetContent(Picture);
  }
  Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
  Picture->SetBrushFromTexture(Art, true);
  const double Proportion = double(Art->Source.GetSizeX()) / Art->Source.GetSizeY();
  const double Height = Index == 1 ? 106. : 90.;
  auto* Slot = CastChecked<UCanvasPanelSlot>(Button->Slot);
  Slot->SetPosition(Base + FVector2D(SideShift[Index], Index * 100.));
  Slot->SetSize(FVector2D(FMath::Min(Proportion * Height, 508.), Height));
  auto* Content = CastChecked<UButtonSlot>(Picture->Slot);
  Content->SetPadding(FMargin(0));
  Content->SetHorizontalAlignment(HAlign_Fill);
  Content->SetVerticalAlignment(VAlign_Fill);
  auto Style = Button->WidgetStyle;
  Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
  Style.Hovered.DrawAs = ESlateBrushDrawType::NoDrawType;
  Style.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
  Style.Disabled.DrawAs = ESlateBrushDrawType::NoDrawType;
  Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(2, 3, 0, 0));
  Button->SetStyle(Style);
 }
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);

 for (auto* Name : Names)
  for (const bool Hovered : {true, false})
  {
   const FName Signal(Hovered ? TEXT("OnHovered") : TEXT("OnUnhovered"));
   if (G->Nodes.ContainsByPredicate([&](const UEdGraphNode* Item)
    {
     auto* Bound = Cast<UK2Node_ComponentBoundEvent>(Item);
     return Bound && Bound->ComponentPropertyName == Name && Bound->DelegatePropertyName == Signal;
    })) continue;
   auto* Event = Node<UK2Node_ComponentBoundEvent>(G);
   Event->InitializeComponentBoundEventParams(FindFProperty<FObjectProperty>(S.Menu->SkeletonGeneratedClass, Name),
     FindFProperty<FMulticastDelegateProperty>(UButton::StaticClass(), Signal));
   Event->AllocateDefaultPins();
   auto* Exec = Pin(Event, TEXT("then"));
   auto* Picture = V(G, *(FString(Name) + TEXT("_CassetteArt")));
   auto* Translate = Flow(G, Exec, UWidget::StaticClass(), TEXT("SetRenderTranslation"), Picture);
   auto* Scale = Flow(G, Exec, UWidget::StaticClass(), TEXT("SetRenderScale"), Picture);
   Def(Translate, TEXT("Translation"), Hovered ? TEXT("(X=5,Y=5)") : TEXT("(X=0,Y=0)"));
   Def(Scale, TEXT("Scale"), Hovered ? TEXT("(X=.978,Y=.966)") : TEXT("(X=1,Y=1)"));
   Def(Flow(G, Exec, UWidget::StaticClass(), TEXT("SetRenderOpacity"), Picture), TEXT("InOpacity"), Hovered ? TEXT(".93") : TEXT("1"));
  }
 Compile(S.Menu);
 Save(S.Menu);
}

void Apply()
{
 FString Input;
 check(FParse::Value(FCommandLine::Get(), TEXT("CassetteMenuSource="), Input));
 const FStoryAssets S;
 CRT();
 StationFinish::RestCurve(TEXT("CV_StandOffset"), false);
 StationFinish::RestCurve(TEXT("CV_StandRotation"), true);
 ReportNavigation(S);
 MenuButtons(S, Input);
 // Reimport in place to keep the existing Blueprint playback and loop routes.
 StationSound::Import(Input, TEXT("DeckKey"), false);
 StationSound::Import(Input, TEXT("MenuMusic"), true);
 UE_LOG(LogTemp, Display, TEXT("CASSETTE MENU REVISION COMPLETE"));
}
}
