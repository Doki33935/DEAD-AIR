#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialExpressionSceneTexture.h"

namespace InstrumentPresentation {
using namespace ReceiverUpgrade;

constexpr int32 OutlineStencil = 42;

UMaterial* BuildOutlineMaterial()
{
 const TCHAR* Path = TEXT("/Game/Interaction/M_InstrumentOutline");
 auto* Material = LoadObject<UMaterial>(nullptr, Path);
 if (!Material)
 {
  Material = NewObject<UMaterial>(CreatePackage(Path), TEXT("M_InstrumentOutline"), RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Material);
 }

 Material->MaterialDomain = MD_PostProcess;
 Material->BlendableLocation = BL_AfterTonemapping;
 Material->Expressions.Reset();

 auto* Outline = NewObject<UMaterialExpressionCustom>(Material);
 Outline->Description = TEXT("Visible outer silhouette, two pixels wide");
 Outline->OutputType = CMOT_Float3;
 // UE 5.0.3 does not export the scene-texture expression's StaticClass symbol.
 auto* SceneTextureClass = FindObject<UClass>(nullptr, TEXT("/Script/Engine.MaterialExpressionSceneTexture"));
 check(SceneTextureClass);
 const auto AddSceneInput = [&](const TCHAR* Name, ESceneTextureId Id, int32 Y)
 {
  auto* Sample = static_cast<UMaterialExpressionSceneTexture*>(NewObject<UMaterialExpression>(Material, SceneTextureClass));
  Sample->SceneTextureId = Id;
  Sample->MaterialExpressionEditorX = -520;
  Sample->MaterialExpressionEditorY = Y;
  Material->Expressions.Add(Sample);
  auto& Input = Outline->Inputs.AddDefaulted_GetRef();
  Input.InputName = Name;
  Input.Input.Expression = Sample;
 };
 AddSceneInput(TEXT("SceneColor"), PPI_PostProcessInput0, 0);
 AddSceneInput(TEXT("Stencil"), PPI_CustomStencil, 180);
 AddSceneInput(TEXT("SceneDepth"), PPI_SceneDepth, 360);
 AddSceneInput(TEXT("CustomDepth"), PPI_CustomDepth, 540);

 Outline->Code = FString::Printf(TEXT(R"hlsl(
if (abs(Stencil.r - %d.0) < 0.5) return SceneColor.rgb;

float2 uv = GetViewportUV(Parameters);
float2 pixel = GetSceneTextureViewSize(PPI_PostProcessInput0).zw;
const float2 offsets[8] = {
    float2(2,0), float2(-2,0), float2(0,2), float2(0,-2),
    float2(1.4,1.4), float2(-1.4,1.4), float2(1.4,-1.4), float2(-1.4,-1.4)
};
[unroll] for (int i = 0; i < 8; ++i)
{
    float2 sampleUV = clamp(uv + offsets[i] * pixel, 0.5 * pixel, 1.0 - 0.5 * pixel);
    float2 stencilUV = ViewportUVToSceneTextureUV(sampleUV, PPI_CustomStencil);
    if (abs(SceneTextureLookup(stencilUV, PPI_CustomStencil, false).r - %d.0) < 0.5)
    {
        float depth = SceneTextureLookup(ViewportUVToSceneTextureUV(sampleUV, PPI_CustomDepth), PPI_CustomDepth, false).r;
        float visibleDepth = SceneTextureLookup(ViewportUVToSceneTextureUV(sampleUV, PPI_SceneDepth), PPI_SceneDepth, false).r;
        if (depth <= min(visibleDepth, SceneDepth.r) + 0.5)
            return float3(0.92, 0.80, 0.62);
    }
}
return SceneColor.rgb;
)hlsl"), OutlineStencil, OutlineStencil);
 Outline->MaterialExpressionEditorX = -160;
 Material->Expressions.Add(Outline);
 Material->EmissiveColor.Connect(0, Outline);
 Material->PostEditChange();
 Save(Material);
 return Material;
}

void FreeCameraAspect(ACameraActor* Camera)
{
 check(Camera);
 auto* Component = Camera->GetCameraComponent();
 Component->Modify();
 Component->SetConstraintAspectRatio(false);
}

void FreeCameraTemplate(UBlueprint* Blueprint, const TCHAR* Name)
{
 auto* Node = StationBuild::SCS(Blueprint, Name);
 check(Node);
 auto* Child = CastChecked<UChildActorComponent>(Node->ComponentTemplate);
 FreeCameraAspect(CastChecked<ACameraActor>(Child->GetChildActorTemplate()));
}

void BuildHover(UBlueprint* Blueprint, std::initializer_list<const TCHAR*> Meshes)
{
 UEdGraphPin* Exec;
 auto* Graph = InteractionRefactor::Body(Blueprint, TEXT("SetInstrumentHover"), Exec);
 auto* Hovered = Pin(Entry(Graph), TEXT("Hovered"));
 const FString Stencil = FString::FromInt(OutlineStencil);
 for (auto Mesh : Meshes)
 {
  auto* Target = V(Graph, Mesh);
  auto* SetStencil = Flow(Graph, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"), Target);
  Def(SetStencil, TEXT("Value"), Stencil);
  auto* SetDepth = Flow(Graph, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), Target);
  Link(Hovered, Pin(SetDepth, TEXT("bValue")));
 }
 InteractionRefactor::Return(Graph, Exec, TEXT("SetInstrumentHover"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("true"));
}

UCanvasPanelSlot* FillCanvas(UCanvasPanel* Canvas, UWidget* Widget, int32 ZOrder)
{
 auto* Slot = Canvas->AddChildToCanvas(Widget);
 Slot->SetAnchors(FAnchors(0, 0, 1, 1));
 Slot->SetOffsets(FMargin(0));
 Slot->SetZOrder(ZOrder);
 return Slot;
}

UCanvasPanel* MenuFrame(UWidgetTree* Tree, UCanvasPanel* Parent, FName Name, EStretch::Type Stretch, int32 ZOrder)
{
 auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
 Scale->SetStretch(Stretch);
 Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
 auto* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
 Size->SetWidthOverride(1920);
 Size->SetHeightOverride(1080);
 Size->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
 auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
 Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
 Size->SetContent(Canvas);
 Scale->SetContent(Size);
 FillCanvas(Parent, Scale, ZOrder);
 return Canvas;
}

void MoveCanvasChild(UCanvasPanel* Target, UWidget* Child)
{
 const auto* OldSlot = CastChecked<UCanvasPanelSlot>(Child->Slot);
 const auto Layout = OldSlot->GetLayout();
 const auto ZOrder = OldSlot->GetZOrder();
 const auto AutoSize = OldSlot->GetAutoSize();
 Child->RemoveFromParent();
 auto* Slot = Target->AddChildToCanvas(Child);
 Slot->SetLayout(Layout);
 Slot->SetZOrder(ZOrder);
 Slot->SetAutoSize(AutoSize);
}

void BuildMenuViewport()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 check(Menu);
 UWidgetTree* Tree = Menu->WidgetTree;
 bool Changed = false;
 if (auto* Edge = Tree->FindWidget(TEXT("MenuRightEdge")))
 {
  Menu->Bindings.RemoveAll([](const FDelegateEditorBinding& Binding)
  {
   return Binding.ObjectName == TEXT("MenuRightEdge");
  });
  Tree->RemoveWidget(Edge);
  Changed = true;
 }
 if (!Tree->FindWidget(TEXT("MenuViewport")))
 {
  auto* HUDScale = CastChecked<UScaleBox>(Tree->RootWidget);
  auto* Layer = CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("MenuLayer")));
  auto* Fade = Tree->FindWidget(TEXT("ScreenFade"));
  check(Fade);
  auto* Viewport = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MenuViewport"));
  Viewport->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
  Viewport->SetClipping(EWidgetClipping::ClipToBoundsAlways);
  Tree->RootWidget = Viewport;
  Layer->RemoveFromParent();
  FillCanvas(Viewport, Layer, 0);
  FillCanvas(Viewport, HUDScale, 1);
  Fade->RemoveFromParent();
  FillCanvas(Viewport, Fade, 2);

  const auto Children = Layer->GetAllChildren();
  auto* Backdrop = MenuFrame(Tree, Layer, TEXT("MenuCoverArt"), EStretch::ScaleToFill, 0);
  auto* Foreground = MenuFrame(Tree, Layer, TEXT("MenuForeground"), EStretch::ScaleToFit, 1);
  for (auto* Child : Children)
  {
   const auto Name = Child->GetFName();
   const bool bBackground = Name == TEXT("MovieBackdrop") || Name == TEXT("MenuDarken") || Name == TEXT("MenuVignette");
   MoveCanvasChild(bBackground ? Backdrop : Foreground, Child);
  }
  Changed = true;
 }
 if (Changed)
 {
  FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Menu);
  Compile(Menu);
  Save(Menu);
 }
 UE_LOG(LogTemp, Display, TEXT("MENU VIEWPORT COMPLETE"));
}

using FDeckMaterials = TMap<FName, UMaterialInterface*>;

FDeckMaterials ApplyDeckMaterials(UBlueprint* Deck)
{
 auto LoadFinish = [](const TCHAR* Name)
 {
  auto* Material = LoadObject<UMaterialInterface>(nullptr, *(FString(TEXT("/Game/StationIntegration/Art/TapeDeck/Finish/")) + Name));
  check(Material);
  return Material;
 };
 auto* Keys = LoadFinish(TEXT("M_DeckKeysTextured"));
 auto* Grille = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/RoomArt/Winter/M_DeckSpeakerGrille"));
 FDeckMaterials Materials = {
  {TEXT("Base_dec"), LoadFinish(TEXT("M_DeckBodyTextured"))},
  {TEXT("Detail_Решетка"), Grille ? Grille : LoadFinish(TEXT("M_DeckGrilleTextured"))},
  {TEXT("button_1"), Keys}, {TEXT("button_2"), Keys}, {TEXT("button_3"), Keys},
  {TEXT("button_4"), Keys}, {TEXT("button_5"), Keys},
 };
 for (const auto& Part : Materials)
 {
  auto* Node = StationBuild::SCS(Deck, *Part.Key.ToString());
  check(Node);
  auto* Mesh = CastChecked<UStaticMeshComponent>(Node->ComponentTemplate);
  Mesh->Modify();
  Mesh->SetMaterial(0, Part.Value);
 }
 return Materials;
}

double TableHeightAt(const UStaticMeshComponent* Table, const FVector& Location)
{
 const auto* Mesh = Table->GetStaticMesh()->GetMeshDescription(0);
 check(Mesh);
 const auto Positions = FStaticMeshConstAttributes(*Mesh).GetVertexPositions();
 const auto& Transform = Table->GetComponentTransform();
 const FVector Top(Location.X, Location.Y, 110);
 const FVector Bottom(Location.X, Location.Y, 80);
 double Height = Bottom.Z;
 for (const auto Triangle : Mesh->Triangles().GetElementIDs())
 {
  const auto Vertices = Mesh->GetTriangleVertices(Triangle);
  const auto A = Transform.TransformPosition(FVector(Positions[Vertices[0]]));
  const auto B = Transform.TransformPosition(FVector(Positions[Vertices[1]]));
  const auto C = Transform.TransformPosition(FVector(Positions[Vertices[2]]));
  FVector Hit, Normal;
  if (FMath::SegmentTriangleIntersection(Top, Bottom, A, B, C, Hit, Normal) && FMath::Abs(Normal.Z) > 0.9)
   Height = FMath::Max(Height, Hit.Z);
 }
 return Height;
}

void UpdateRoom(const TCHAR* Path, UMaterial* Outline, const FDeckMaterials& Materials)
{
 check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
 auto* World = GEditor->GetEditorWorldContext().World();
 UStaticMeshComponent* Holder = nullptr;
 UStaticMeshComponent* Table = nullptr;
 UStaticMeshComponent* RadioBody = nullptr;
 APostProcessVolume* Exposure = nullptr;
 for (TActorIterator<AActor> It(World); It; ++It)
 {
  if (auto* Volume = Cast<APostProcessVolume>(*It))
  {
   if (Volume->bUnbound) Exposure = Volume;
  }
  if (auto* Camera = Cast<ACameraActor>(*It))
   FreeCameraAspect(Camera);
  const auto Class = It->GetClass()->GetFName();
  if (Class == TEXT("BP_RadioIntegrated_C"))
   RadioBody = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(*It, TEXT("Radio_Body")));
  if (Class == TEXT("BP_TapeDeckIntegrated_C"))
  {
   for (const auto& Part : Materials)
   {
    auto* Mesh = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(*It, *Part.Key.ToString()));
    if (Mesh->GetMaterial(0) != Part.Value)
    {
     Mesh->Modify();
     Mesh->SetMaterial(0, Part.Value);
    }
   }
  }
  if (auto* StaticActor = Cast<AStaticMeshActor>(*It))
  {
   auto* Component = StaticActor->GetStaticMeshComponent();
   if (!Component->GetStaticMesh()) continue;
   const FName Name = Component->GetStaticMesh()->GetFName();
   if (Name == TEXT("SM_pencil_holder")) Holder = Component;
   if (Name == TEXT("SM_Стол2_54910a")) Table = Component;
  }
 }
 check(Exposure && Holder && Table && RadioBody);
 Exposure->Modify();
 Exposure->Settings.AddBlendable(Outline, 1.f);

 auto* HolderActor = Holder->GetOwner();
 const FVector OldLocation = HolderActor->GetActorLocation();
 FVector Target(530.0, 353.0, OldLocation.Z);
 const FVector Footprint = Holder->Bounds.Origin + (Target - OldLocation);
 const double Height = TableHeightAt(Table, Footprint);
 checkf(FMath::IsNearlyEqual(Height, 89.66, 0.1), TEXT("Expected the tabletop beneath the pencil holder, got %.3f"), Height);
 for (double X : {-0.9, 0.9})
  for (double Y : {-0.9, 0.9})
   check(FMath::IsNearlyEqual(Height, TableHeightAt(Table, Footprint + Holder->Bounds.BoxExtent * FVector(X, Y, 0)), 0.02));
 Target.Z += Height + 0.02 - Holder->Bounds.GetBox().Min.Z;
 HolderActor->Modify();
 HolderActor->SetActorLocation(Target);
 const auto Bounds = Holder->Bounds.GetBox();
 check(Bounds.Max.Y < RadioBody->Bounds.GetBox().Min.Y);
 check(FMath::IsNearlyEqual(Bounds.Min.Z, Height + 0.02, 0.01));
 check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 UE_LOG(LogTemp, Display, TEXT("INSTRUMENT PRESENTATION %s pencil %s, support %.3f, radio Y clearance %.3f"),
        Path, *Target.ToString(), Height, RadioBody->Bounds.GetBox().Min.Y - Bounds.Max.Y);
}

void Build()
{
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 auto* Radio = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_RadioIntegrated"));
 auto* Deck = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_TapeDeckIntegrated"));
 auto* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 auto* Notebook = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Computer/BP_NotebookInstrument"));
 check(Rig && Radio && Deck && Monitor && Notebook);

 auto* Outline = BuildOutlineMaterial();
 auto Materials = ApplyDeckMaterials(Deck);
 FreeCameraTemplate(Rig, TEXT("ViewCenter"));
 for (auto* Instrument : {Radio, Deck, Monitor, Notebook})
  FreeCameraTemplate(Instrument, TEXT("InteractionView"));
 BuildHover(Radio, {TEXT("Radio_Body"), TEXT("Radio_Frequency"), TEXT("Radio_Gain"), TEXT("Radio_Volume"), TEXT("Radio_Power")});
 BuildHover(Deck, {TEXT("Base_dec"), TEXT("button_1"), TEXT("button_2"), TEXT("button_3"), TEXT("button_4"), TEXT("button_5")});
 BuildHover(Monitor, {TEXT("Base"), TEXT("Toggle")});
 BuildHover(Notebook, {TEXT("Base")});
 for (auto* Blueprint : {Rig, Radio, Deck, Monitor, Notebook})
 {
  FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
  Compile(Blueprint);
  Save(Blueprint);
 }

 BuildMenuViewport();
 UpdateRoom(TEXT("/Game/StationIntegration/StationIntegrationMap"), Outline, Materials);
 UpdateRoom(TEXT("/Game/RoomIntegration/RoomIntegrationMap"), Outline, Materials);
 UE_LOG(LogTemp, Display, TEXT("INSTRUMENT PRESENTATION COMPLETE"));
}
}
