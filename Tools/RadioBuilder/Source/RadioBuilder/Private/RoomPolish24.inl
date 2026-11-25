#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"

namespace RoomPolish24
{
using namespace ReceiverUpgrade;
using DeskControlsFinish::SaveAsset;
using WinterPass::Color;
using WinterPass::Expression;
using WinterPass::Input;
using WinterPass::Number;

void MenuPoster()
{
 auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 auto* Tree = BP->WidgetTree.Get();
 auto* Canvas = CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("MenuCoverArt")));
 auto* Movie = CastChecked<UImage>(Tree->FindWidget(TEXT("MovieBackdrop")));
 auto* Poster = Cast<UImage>(Tree->FindWidget(TEXT("MenuPoster")));
 if (!Poster)
 {
  Poster = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MenuPoster"));
  auto* Slot = Canvas->AddChildToCanvas(Poster);
  const auto* MovieSlot = CastChecked<UCanvasPanelSlot>(Movie->Slot);
  Slot->SetLayout(MovieSlot->GetLayout());
  Slot->SetAutoSize(MovieSlot->GetAutoSize());
  Slot->SetZOrder(MovieSlot->GetZOrder() - 1);
 }
 auto* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Media/T_MenuPoster"));
 check(Texture && Texture->Source.GetSizeX() == 1920 && Texture->Source.GetSizeY() == 1080);
 auto Brush = Poster->Brush;
 Brush.SetResourceObject(Texture);
 Brush.ImageSize = FVector2D(1920, 1080);
 Poster->SetBrush(Brush);
 Poster->SetVisibility(ESlateVisibility::HitTestInvisible);
 Movie->SetVisibility(ESlateVisibility::Collapsed);

 // Electra can be open before the first frame reaches the texture, or close on
 // decoder failure. The same menu always has a cooked image below the video.
 const auto Function = TEXT("ResolveMenuMovieVisibility");
 UK2Node_FunctionEntry* EntryNode = nullptr;
 auto* G = InteractionRefactor::AnyGraph(BP, Function);
 if (!G)
 {
  G = Fun(BP, Function, EntryNode);
  EntryNode->AddExtraFlags(FUNC_BlueprintPure | FUNC_Const);
 }
 UEdGraphPin* Exec;
 G = InteractionRefactor::Body(BP, Function, Exec);
 auto* Player = LoadObject<UMediaPlayer>(nullptr, TEXT("/Game/UI/Media/MP_MenuBackground"));
 auto* Media = LoadObject<UMediaTexture>(nullptr, TEXT("/Game/UI/Media/MT_MenuBackground"));
 check(Player && Media);
 auto* Playing = Flow(G, Exec, UMediaPlayer::StaticClass(), TEXT("IsPlaying"));
 Pin(Playing, TEXT("self"))->DefaultObject = Player;
 auto* Width = Flow(G, Exec, UMediaTexture::StaticClass(), TEXT("GetWidth"));
 Pin(Width, TEXT("self"))->DefaultObject = Media;
 auto* Ready = Op(G, TEXT("Greater_IntInt"), Pin(Width, TEXT("ReturnValue")), nullptr, TEXT("16"));
 auto* Show = Branch(G, Exec, Op(G, TEXT("BooleanAND"), Pin(Playing, TEXT("ReturnValue")), Ready));
 const auto Visibility = Type(UEdGraphSchema_K2::PC_Byte, StaticEnum<ESlateVisibility>());
 InteractionRefactor::Return(G, Pin(Show, TEXT("then")), Function, Visibility, nullptr, TEXT("HitTestInvisible"));
 InteractionRefactor::Return(G, Pin(Show, TEXT("else")), Function, Visibility, nullptr, TEXT("Collapsed"));
 BP->Bindings.RemoveAll([](const FDelegateEditorBinding& Binding)
 {
  return Binding.ObjectName == TEXT("MovieBackdrop") && Binding.PropertyName == TEXT("Visibility");
 });
 FDelegateEditorBinding Binding;
 Binding.ObjectName = TEXT("MovieBackdrop");
 Binding.PropertyName = TEXT("Visibility");
 Binding.FunctionName = Function;
 Binding.Kind = EBindingKind::Function;
 BP->Bindings.Add(Binding);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
 Compile(BP);
 SaveAsset(BP);
}

void InputCapture()
{
 auto* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 auto* Poll = Graph(BP, TEXT("PollInstrumentInput"));
 const auto Nodes = Poll->Nodes;
 for (UEdGraphNode* Node : Nodes)
 {
  auto* Focus = Cast<UK2Node_CallFunction>(Node);
  if (!Focus || Focus->GetFunctionName() != TEXT("FocusInstrument")) continue;
  auto* Execute = Pin(Focus, TEXT("execute"));
  auto* Instrument = Pin(Focus, TEXT("Instrument"));
  check(Execute->LinkedTo.Num() == 1 && Instrument->LinkedTo.Num() == 1);
  auto* Source = Execute->LinkedTo[0];
  if (auto* Existing = Cast<UK2Node_IfThenElse>(Source->GetOwningNode()))
   if (Existing->NodeComment == TEXT("Ignore a click with no gaze target")) continue;
  Execute->BreakAllPinLinks();
  auto* Gate = Branch(Poll, Source, Valid(Poll, Instrument->LinkedTo[0]));
  Gate->NodeComment = TEXT("Ignore a click with no gaze target");
  Link(Pin(Gate, TEXT("then")), Execute);
 }

 auto* Cursor = Graph(BP, TEXT("UpdateCursor"));
 const auto CursorNodes = Cursor->Nodes;
 for (UEdGraphNode* Node : CursorNodes)
 {
  auto* CallNode = Cast<UK2Node_CallFunction>(Node);
  if (!CallNode || CallNode->GetFunctionName() != TEXT("SetViewportMouseCaptureMode")) continue;
  if (Pin(CallNode, TEXT("MouseCaptureMode"))->DefaultValue != TEXT("NoCapture")) continue;
  // GameAndUI already sets CaptureDuringMouseDown with a visible pointer.
  // NoCapture prevents FSceneViewport from delivering the initial button press.
  const auto Before = Pin(CallNode, TEXT("execute"))->LinkedTo;
  const auto After = Pin(CallNode, TEXT("then"))->LinkedTo;
  FBlueprintEditorUtils::RemoveNode(BP, CallNode, true);
  for (auto* Source : Before)
   for (auto* Target : After) Link(Source, Target);
 }
 BlueprintReadability::Layout(*Poll);
 BlueprintReadability::Layout(*Cursor);
 Compile(BP);
 SaveAsset(BP);
}

void FitRadioHitboxes()
{
 TSet<UBlueprint*> ChangedBlueprints;
 for (const TCHAR* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  auto* Radio = InteractionAccess::Find(World, TEXT("BP_RadioIntegrated_C"));
  check(Radio);
  auto* RadioClass = CastChecked<UBlueprintGeneratedClass>(Radio->GetClass());
  bool ChangedMap = false;
  for (const TCHAR* Suffix : {TEXT("Frequency"), TEXT("Gain"), TEXT("Volume"), TEXT("Power")})
  {
   const auto HitName = FString(TEXT("Click_")) + Suffix;
   auto* Box = CastChecked<UBoxComponent>(MenuVerify::Obj(Radio, *HitName));
   auto* Visible = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(Radio, *(FString(TEXT("Radio_")) + Suffix)));
   check(Visible->GetStaticMesh());
   check(Box->GetComponentQuat().Equals(Visible->GetComponentQuat(), .001f));
   const auto Bounds = Visible->GetStaticMesh()->GetBoundingBox();
   const auto Scale = Visible->GetComponentScale().GetAbs() / Box->GetComponentScale().GetAbs();
   const auto Extent = Bounds.GetExtent() * Scale;
   // The click area follows the visual radius and stays in place during the power stroke.
   for (auto* Class = RadioClass; Class; Class = Cast<UBlueprintGeneratedClass>(Class->GetSuperClass()))
   {
    auto* Node = Class->SimpleConstructionScript ? Class->SimpleConstructionScript->FindSCSNode(*HitName) : nullptr;
    if (!Node) continue;
    auto* Template = CastChecked<UBoxComponent>(Node->GetActualComponentTemplate(RadioClass));
    if (!Template->GetUnscaledBoxExtent().Equals(Extent, .001))
    {
     auto* Owner = Cast<UBlueprintGeneratedClass>(Template->GetOuter());
     ChangedBlueprints.Add(CastChecked<UBlueprint>((Owner ? Owner : Class)->ClassGeneratedBy));
     Template->Modify();
     Template->SetBoxExtent(Extent, false);
    }
    break;
   }
   if (!Box->GetUnscaledBoxExtent().Equals(Extent, .001))
   {
    Box->Modify();
    Box->SetBoxExtent(Extent);
    ChangedMap = true;
   }
   UE_LOG(LogTemp, Display, TEXT("RADIO HITBOX %s %s extent=%s"), Path, *HitName, *Extent.ToString());
  }
  if (ChangedMap) check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 }
 for (auto* BP : ChangedBlueprints) SaveAsset(BP);
}

UMaterialExpressionCustom* ExistingFinish(UMaterial* Material, UMaterialExpression* Previous,
                                          const TCHAR* Description, const TCHAR* Code, ECustomMaterialOutputType Type)
{
 auto* Existing = Cast<UMaterialExpressionCustom>(Previous);
 auto* Node = Existing && Existing->Description == Description
   ? Existing : Expression<UMaterialExpressionCustom>(Material);
 Node->Inputs.RemoveAll([Node](const FCustomInput& InputPin)
 {
  return InputPin.InputName.IsNone() || !InputPin.Input.Expression || InputPin.Input.Expression == Node;
 });
 Node->Description = Description;
 Node->Code = Code;
 Node->OutputType = Type;
 Node->MaterialExpressionEditorX = -100;
 return Node;
}

void SoftNormal(UMaterial* Material, UMaterialExpression* Detail, float Strength)
{
 auto* Normal = ExistingFinish(Material, Material->Normal.Expression, TEXT("Restrained surface relief"),
  TEXT("return normalize(float3(Detail.xy * Strength, max(Detail.z, 0.14)));"), CMOT_Float3);
 if (Normal->Inputs.IsEmpty())
 {
  Input(Normal, TEXT("Detail"), Detail);
  Input(Normal, TEXT("Strength"), Number(Material, Strength));
 }
 else
 {
  CastChecked<UMaterialExpressionConstant>(Normal->Inputs[1].Input.Expression)->R = Strength;
 }
 Material->Normal.Connect(0, Normal);
}

void RadioMaterials()
{
 auto* Body = LoadObject<UMaterial>(nullptr, TEXT("/Game/Art/Radio/Finish/M_RadioTextured"));
 auto Sample = [Body](const TCHAR* Role, EMaterialSamplerType Sampler)
 {
  const auto Path = FString(WinterPass::ArtistFolder) + TEXT("T_Radio") + Role;
  auto* Texture = LoadObject<UTexture2D>(nullptr, *Path);
  check(Texture);
  for (UMaterialExpression* Node : Body->Expressions)
   if (auto* Existing = Cast<UMaterialExpressionTextureSample>(Node); Existing && Existing->Texture == Texture)
    return Existing;
  return WinterPass::AtlasSample(Body, TEXT("Radio"), Role, Sampler);
 };
 auto* Paint = ExistingFinish(Body, Body->BaseColor.Expression, TEXT("Charcoal enamel with readable markings"),
  TEXT(R"shader(
float luminance = dot(Atlas, float3(0.2126, 0.7152, 0.0722));
float3 enamel = float3(0.047, 0.054, 0.061) + 0.033 * (luminance - 0.055);
return lerp(enamel, Atlas * 1.10, smoothstep(0.18, 0.50, luminance));
)shader"), CMOT_Float3);
 if (Paint->Inputs.IsEmpty()) Input(Paint, TEXT("Atlas"), Sample(TEXT("Albedo"), SAMPLERTYPE_Color));
 Body->BaseColor.Connect(0, Paint);
 SoftNormal(Body, Sample(TEXT("Normal"), SAMPLERTYPE_Normal), .14f);
 auto* Roughness = ExistingFinish(Body, Body->Roughness.Expression, TEXT("Even satin enamel"),
  TEXT("return lerp(0.55, 0.77, saturate(Original));"), CMOT_Float1);
 if (Roughness->Inputs.IsEmpty()) Input(Roughness, TEXT("Original"), Sample(TEXT("Roughness"), SAMPLERTYPE_Masks));
 Body->Roughness.Connect(0, Roughness);
 Body->Specular.Connect(0, Number(Body, .30f));
 WinterPass::Finish(Body);

 auto* Knobs = WinterPass::Material(TEXT("M_RadioKnobsArtist"), false, false, WinterPass::ArtistFolder);
 auto* Plastic = Expression<UMaterialExpressionCustom>(Knobs);
 Plastic->Description = TEXT("Molded dark plastic and ivory position index");
 Plastic->OutputType = CMOT_Float3;
 Plastic->Code = TEXT(R"shader(
float marker = (1.0 - smoothstep(0.009, 0.017, abs(UV.x - 0.5)))
    * smoothstep(0.829, 0.846, UV.y) * (1.0 - smoothstep(0.901, 0.92, UV.y));
return lerp(float3(0.062, 0.067, 0.072), float3(0.55, 0.50, 0.40), marker);
)shader");
 Input(Plastic, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(Knobs));
 Knobs->BaseColor.Connect(0, Plastic);
 Knobs->Normal.Expression = nullptr;
 Knobs->Metallic.Expression = nullptr;
 Knobs->Metallic.Constant = 0;
 Knobs->Roughness.Connect(0, Number(Knobs, .64f));
 Knobs->Specular.Connect(0, Number(Knobs, .28f));
 WinterPass::Finish(Knobs);

 auto* Power = LoadObject<UMaterial>(nullptr, TEXT("/Game/StationIntegration/Art/Materials/M_RadioPowerLit"));
 Power->BaseColor.Connect(0, Color(Power, FLinearColor(.061f, .066f, .071f)));
 Power->Normal.Expression = nullptr;
 Power->Roughness.Connect(0, Number(Power, .64f));
 WinterPass::Finish(Power);
}

void RebuildControl(UStaticMesh* Mesh, bool PushButton)
{
 const auto Box = Mesh->GetBoundingBox();
 const FName SlotName = Mesh->GetStaticMaterials()[0].MaterialSlotName;
 FMeshDescription Description;
 FStaticMeshAttributes Attributes(Description);
 Attributes.Register();
 auto Positions = Attributes.GetVertexPositions();
 auto Normals = Attributes.GetVertexInstanceNormals();
 auto UV = Attributes.GetVertexInstanceUVs();
 UV.SetNumChannels(1);
 const auto Group = Description.CreatePolygonGroup();
 Attributes.GetPolygonGroupMaterialSlotNames()[Group] = SlotName;
 const float Profile[] = {.88f, 1, 1, .91f};
 const float Elevation[] = {0, .11f, .85f, 1};
 const float Slopes[] = {-.55f, -.19f, .19f, .55f};
 constexpr int32 Steps = 128;
 TArray<FVertexID> Rings[4];
 auto Vertex = [&](FVector3f Point)
 {
  const auto Id = Description.CreateVertex();
  Positions[Id] = Point;
  return Id;
 };
 for (int32 Ring = 0; Ring < 4; ++Ring)
  for (int32 I = 0; I < Steps; ++I)
  {
   const double Angle = 2 * PI * I / Steps;
   const double Grooves = PushButton ? 1.0 : 1.0 - .018 * (1.0 - FMath::Cos(32 * Angle));
   const double Radius = Profile[Ring] * (Ring == 0 || Ring == 3 ? 1.0 : Grooves);
   Rings[Ring].Add(Vertex(FVector3f(Box.GetCenter().X + Box.GetExtent().X * FMath::Cos(Angle) * Radius,
      Box.GetCenter().Y + Box.GetExtent().Y * FMath::Sin(Angle) * Radius,
      FMath::Lerp(Box.Min.Z, Box.Max.Z, Elevation[Ring]))));
  }
 auto Corner = [&](FVertexID VertexId, FVector3f Normal, FVector2f Coordinates)
 {
  const auto Id = Description.CreateVertexInstance(VertexId);
  Normals[Id] = Normal.GetSafeNormal();
  UV.Set(Id, 0, Coordinates);
  return Id;
 };
 auto Side = [&](int32 Ring, int32 Step)
 {
  const double Angle = 2 * PI * Step / Steps;
  return Corner(Rings[Ring][Step % Steps], FVector3f(FMath::Cos(Angle), FMath::Sin(Angle), Slopes[Ring]),
                FVector2f(float(Step) / Steps, Elevation[Ring] * .45f));
 };
 for (int32 Ring = 0; Ring < 3; ++Ring)
  for (int32 I = 0; I < Steps; ++I)
  {
   const FVertexInstanceID A[] = {Side(Ring, I), Side(Ring+1, I), Side(Ring+1, I+1)};
   const FVertexInstanceID B[] = {Side(Ring, I), Side(Ring+1, I+1), Side(Ring, I+1)};
   Description.CreateTriangle(Group, A);
   Description.CreateTriangle(Group, B);
  }
 for (int32 Ring : {0, 3})
 {
  const float Sign = Ring == 0 ? -1 : 1;
  const auto Center = Vertex(FVector3f(Box.GetCenter().X, Box.GetCenter().Y, Ring == 0 ? Box.Min.Z : Box.Max.Z));
  auto Edge = [&](int32 Index)
  {
   const auto Id = Rings[Ring][Index % Steps];
   const auto P = Positions[Id] - Positions[Center];
   return Corner(Id, FVector3f(0,0,Sign),
     FVector2f(.5f + .23f * P.X / Box.GetExtent().X, .72f + .23f * P.Y / Box.GetExtent().Y));
  };
  for (int32 I = 0; I < Steps; ++I)
  {
   const FVertexInstanceID Points[] = {Corner(Center, FVector3f(0,0,Sign), FVector2f(.5f,.72f)),
     Edge(Ring == 0 ? I : I + 1), Edge(Ring == 0 ? I + 1 : I)};
   Description.CreateTriangle(Group, Points);
  }
 }
 check(Description.Vertices().Num() == Steps * 4 + 2 && Description.Triangles().Num() == Steps * 8);
 for (auto Edge : Description.Edges().GetElementIDs()) check(Description.GetEdgeConnectedTriangleIDs(Edge).Num() == 2);
 Mesh->CreateMeshDescription(0, MoveTemp(Description));
 Mesh->CommitMeshDescription(0);
 auto& Settings = Mesh->GetSourceModel(0).BuildSettings;
 Settings.bRecomputeNormals = false;
 Settings.bRecomputeTangents = true;
 Settings.bUseFullPrecisionUVs = true;
 Mesh->Build(false);
 Mesh->PostEditChange();
 SaveAsset(Mesh);
 UE_LOG(LogTemp, Display, TEXT("RADIO CONTROL %s %d closed triangles"), *Mesh->GetName(), Steps * 8);
}

UMaterial* AtlasMaterial(const TCHAR* Asset, const TCHAR* Atlas, float Relief, float ReflectedLight, bool Label)
{
 auto* Material = WinterPass::Material(Asset, false, false, WinterPass::ArtistFolder);
 auto Sample = [&](const TCHAR* Role, EMaterialSamplerType Type)
 {
  return WinterPass::AtlasSample(Material, Atlas, Role, Type);
 };
 auto* Base = Sample(TEXT("Albedo"), SAMPLERTYPE_Color);
 auto* ORM = Sample(TEXT("ORM"), SAMPLERTYPE_Masks);
 Material->BaseColor.Connect(0, Base);
 Material->AmbientOcclusion.Connect(1, ORM);
 Material->Roughness.Connect(2, ORM);
 if (Label)
 {
  Material->Metallic.Expression = nullptr;
  Material->Metallic.Constant = 0;
 }
 else Material->Metallic.Connect(3, ORM);
 SoftNormal(Material, Sample(TEXT("Normal"), SAMPLERTYPE_Normal), Relief);
 if (ReflectedLight > 0.f)
 {
  auto* Bounce = Expression<UMaterialExpressionCustom>(Material);
  Bounce->OutputType = CMOT_Float3;
  Bounce->Description = TEXT("Minimum reflected light");
  Bounce->Code = Label ? TEXT("return Albedo * Lift * Mask;") : TEXT(R"shader(
float sky = saturate(dot(Normal, normalize(float3(-.76, -.34, .53))));
float snow = saturate(dot(Normal, normalize(float3(.35, .45, -.83))));
float3 paint = Albedo + .075 * (1.0 - saturate(Albedo * 5.0));
return paint * (Lift + .16 * sky + .19 * snow) * float3(.88, .96, 1.08);
)shader");
  Input(Bounce, TEXT("Albedo"), Base);
  Input(Bounce, TEXT("Lift"), Number(Material, ReflectedLight));
  if (Label)
  {
   Input(Bounce, TEXT("Mask"), ORM);
   Bounce->Inputs.Last().Input.Connect(3, ORM);
  }
  else Input(Bounce, TEXT("Normal"), Expression<UMaterialExpressionPixelNormalWS>(Material));
  Material->EmissiveColor.Connect(0, Bounce);
 }
 WinterPass::Finish(Material);
 return Material;
}

UMaterial* SatellitePaint()
{
 return AtlasMaterial(TEXT("M_SatellitePaint"), TEXT("Satellite"), .46f, .145f, false);
}

void CRTFinish()
{
 auto* CRT = LoadObject<UMaterial>(nullptr, TEXT("/Game/Computer/Art/M_CRTDisplay"));
 auto* ExposureNode = CRT->EmissiveColor.Expression;
 check(ExposureNode && ExposureNode->GetClass()->GetFName() == TEXT("MaterialExpressionEyeAdaptationInverse"));
 auto* Exposure = static_cast<UMaterialExpressionEyeAdaptationInverse*>(ExposureNode);
 auto* Glass = CastChecked<UMaterialExpressionCustom>(Exposure->LightValueInput.Expression);
 if (Glass->Description == TEXT("CRT with subtle analog scanlines")) return;
 Glass->Description = TEXT("CRT with subtle analog scanlines");
 Glass->Code = TEXT(R"shader(
float luma = dot(Color.rgb, float3(0.2126, 0.7152, 0.0722));
float3 picture = max(0.0, lerp(luma.xxx, Color.rgb, Chroma)) * Brightness;
float band = cos(UV.y * 6.283185 * 240.0);
float scanline = 1.0 - 0.053 * (0.5 + 0.5 * band) * exp(-fwidth(UV.y) * 310.0);
float vignette = 1.0 - 0.10 * dot(UV - 0.5, UV - 0.5);
float tracking = 0.990 + 0.010 * cos((UV.y * 8.0 - Clock * 0.52) * 6.283185);
picture *= scanline * vignette * tracking * float3(0.986, 1.0, 0.993);
float2 reflection = (UV - float2(0.31, 0.19)) * float2(1.8, 3.1);
float3 glass = float3(0.003, 0.004, 0.005) + float3(0.009, 0.012, 0.015) * exp(-dot(reflection, reflection));
return lerp(glass, picture + glass * 0.50, saturate(Powered));
)shader");
 Input(Glass, TEXT("Clock"), Expression<UMaterialExpressionTime>(CRT));
 WinterPass::Finish(CRT);
}

void Room(const TCHAR* Path, UMaterial* BoxMaterial, UMaterial* SatelliteMaterial, bool RebuildRadio)
{
 check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
 auto* World = GEditor->GetEditorWorldContext().World();
 auto* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/ArtistFinish/SM_Box07"));
 check(Box);
 AExponentialHeightFog* Fog = nullptr;
 int32 Boxes = 0, Dishes = 0, Screens = 0, Lights = 0;
 for (TActorIterator<AActor> It(World); It; ++It)
 {
  AActor* Actor = *It;
  const auto Label = Actor->GetActorLabel();
  if (auto* Static = Cast<AStaticMeshActor>(Actor))
  {
   auto* Component = Static->GetStaticMeshComponent();
   UStaticMesh* Mesh = Component->GetStaticMesh();
   if (Label == TEXT("ROOM — uewlfg2va_LOD0_TIER2_4") || Label == TEXT("ROOM — Box 07"))
   {
    check(Mesh && Mesh->GetBoundingBox().GetSize().Equals(Box->GetBoundingBox().GetSize(), .10f));
    Component->SetStaticMesh(Box);
    Component->SetMaterial(0, BoxMaterial);
    Actor->SetActorLabel(TEXT("ROOM — Box 07"));
    ++Boxes;
   }
   if (Mesh && Mesh->GetFName() == TEXT("SM_WinterDish"))
   {
    Component->SetMaterial(0, SatelliteMaterial);
    ++Dishes;
   }
  }
  if (auto* Light = Cast<ALight>(Actor))
  {
   const TMap<FString, float> Levels = {{TEXT("ROOM — central dim bulb"), 3.65f},
    {TEXT("ROOM — warm reflected fill"), .62f}, {TEXT("ROOM — tiny desk lamp"), .49f},
    {TEXT("ROOM — cold exterior fill"), .031f}};
   if (const float* Amount = Levels.Find(Label))
   {
    Light->GetLightComponent()->SetIntensity(*Amount);
    ++Lights;
   }
  }
  if (Label == TEXT("WINTER — distant ground fog")) Fog = CastChecked<AExponentialHeightFog>(Actor);
  if (Actor->GetClass()->GetFName() == TEXT("BP_Monitor_C"))
  {
   auto* Screen = CastChecked<UWidgetComponent>(MenuVerify::Obj(Actor, TEXT("Actor_widget")));
   auto Location = Screen->GetComponentLocation();
   // Align inside the bezel without changing the widget layout or its input UVs.
   if (Location.Z > 115.3 && Location.Z < 116.1)
   {
    Location.Z = 115.12;
    Screen->SetWorldLocation(Location);
   }
   check(Screen->GetDrawSize() == FVector2D(1440,1080));
   ++Screens;
  }
  if (RebuildRadio && Actor->GetClass()->GetFName() == TEXT("BP_RadioIntegrated_C"))
  {
   for (const auto* Name : {TEXT("Radio_Frequency"), TEXT("Radio_Gain"), TEXT("Radio_Volume"), TEXT("Radio_Power")})
   {
    auto* Component = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(Actor, Name));
    RebuildControl(Component->GetStaticMesh(), FCString::Strcmp(Name, TEXT("Radio_Power")) == 0);
   }
  }
 }
 if (!Fog) Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, -260), FRotator::ZeroRotator);
 check(Fog);
 Fog->SetActorLabel(TEXT("WINTER — distant ground fog"));
 auto* Component = Fog->GetComponent();
 Component->SetFogDensity(.018f);
 Component->SetFogHeightFalloff(.11f);
 Component->SetFogInscatteringColor(FLinearColor(.028f, .044f, .057f));
 Component->SetStartDistance(1100);
 Component->SetFogMaxOpacity(.34f);
 Component->SetVolumetricFog(false);
 check(Boxes == 1 && Dishes == 1 && Screens == 1 && Lights == 4);
 check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
}

void Build()
{
 MenuPoster();
 InputCapture();
 RadioMaterials();
 CRTFinish();
 auto* Box = AtlasMaterial(TEXT("M_Box07"), TEXT("Box07"), .40f, .13f, true);
 auto* Satellite = SatellitePaint();
 auto* Dish = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/Winter/SM_WinterDish"));
 ArtistFinish::ApplyUV(Dish, TEXT("Satellite"), nullptr, FPaths::ProjectSavedDir() / TEXT("Polish24/Sources/SatelliteAtlas.tsv"));
 Room(TEXT("/Game/StationIntegration/StationIntegrationMap"), Box, Satellite, true);
 Room(TEXT("/Game/RoomIntegration/RoomIntegrationMap"), Box, Satellite, false);
 UE_LOG(LogTemp, Display, TEXT("ROOM POLISH COMPLETE"));
}

bool CheckMenuPoster()
{
 static bool Started = false;
 static int32 Status = INDEX_NONE;
 static double Deadline = 0;
 if (Status != INDEX_NONE)
 {
  if (GEditor->PlayWorld) return true;
  FPlatformMisc::RequestExitWithStatus(false, Status);
  return false;
 }
 if (!Started)
 {
  FRequestPlaySessionParams Params;
  Params.GlobalMapOverride = TEXT("/Game/UI/MainMenuMap");
  GEditor->RequestPlaySession(Params);
  Deadline = FPlatformTime::Seconds() + 40;
  Started = true;
  return true;
 }
 auto* World = GEditor->PlayWorld.Get();
 auto* Manager = World ? InteractionAccess::Find(World, TEXT("BP_MenuManager_C")) : nullptr;
 auto* UI = Manager ? Cast<UUserWidget>(MenuVerify::Obj(Manager, TEXT("View"))) : nullptr;
 if (!UI)
 {
  if (FPlatformTime::Seconds() < Deadline) return true;
  Status = 1;
  if (World) GEditor->RequestEndPlayMap();
  UE_LOG(LogTemp, Error, TEXT("MENU POSTER VERIFY: menu did not initialize"));
  return true;
 }
 auto* Player = LoadObject<UMediaPlayer>(nullptr, TEXT("/Game/UI/Media/MP_MenuBackground"));
 Player->Close();
 auto* Poster = CastChecked<UImage>(UI->GetWidgetFromName(TEXT("MenuPoster")));
 auto* Movie = CastChecked<UImage>(UI->GetWidgetFromName(TEXT("MovieBackdrop")));
 auto* Resource = Cast<UTexture2D>(Poster->Brush.GetResourceObject());
 const auto* PosterSlot = CastChecked<UCanvasPanelSlot>(Poster->Slot);
 const auto* MovieSlot = CastChecked<UCanvasPanelSlot>(Movie->Slot);
 const bool Painted = Resource && Resource->Source.GetSizeX() == 1920 && Resource->Source.GetSizeY() == 1080
  && Poster->GetVisibility() == ESlateVisibility::HitTestInvisible
  && PosterSlot->GetZOrder() < MovieSlot->GetZOrder()
  && Poster->GetParent() == Movie->GetParent();
 const bool NoBlankMovie = Movie->VisibilityDelegate.IsBound()
  && Movie->VisibilityDelegate.Execute() == ESlateVisibility::Collapsed;
 UE_LOG(LogTemp, Display, TEXT("MENU POSTER VERIFY: poster=%d binding=%d unavailable_movie_hidden=%d"),
  Painted, Movie->VisibilityDelegate.IsBound(), NoBlankMovie);
 Status = Painted && NoBlankMovie ? 0 : 1;
 GEditor->RequestEndPlayMap();
 return true;
}
}
