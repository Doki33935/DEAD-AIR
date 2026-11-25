#include "Engine/CollisionProfile.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Sound/SoundAttenuation.h"
#include "ArtistFinish.inl"

namespace WinterPass {
using namespace ReceiverUpgrade;
using DeskControlsFinish::SaveAsset;

constexpr auto FinishFolder = TEXT("/Game/RoomArt/Winter/");

UMaterial* Material(const TCHAR* Name, bool Unlit = false, bool Translucent = false, const TCHAR* Folder = FinishFolder)
{
 const FString Path = FString(Folder) + Name;
 auto* Result = LoadObject<UMaterial>(nullptr, *Path);
 if (!Result)
 {
  Result = NewObject<UMaterial>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Result);
 }
 Result->Expressions.Reset();
 Result->BlendMode = Translucent ? BLEND_Translucent : BLEND_Opaque;
 Result->SetShadingModel(Unlit ? MSM_Unlit : MSM_DefaultLit);
 Result->TwoSided = Unlit;
 return Result;
}

template<class T> T* Expression(UMaterial* Owner)
{
 auto* Result = NewObject<T>(Owner);
 Owner->Expressions.Add(Result);
 return Result;
}

UMaterialExpressionConstant3Vector* Color(UMaterial* Owner, FLinearColor Value)
{
 auto* Result = Expression<UMaterialExpressionConstant3Vector>(Owner);
 Result->Constant = Value;
 return Result;
}

UMaterialExpressionConstant* Number(UMaterial* Owner, float Value)
{
 auto* Result = Expression<UMaterialExpressionConstant>(Owner);
 Result->R = Value;
 return Result;
}

UMaterialExpressionTextureObject* Texture(UMaterial* Owner, const TCHAR* Path)
{
 auto* Object = Expression<UMaterialExpressionTextureObject>(Owner);
 Object->Texture = LoadObject<UTexture2D>(nullptr, Path);
 check(Object->Texture);
 Object->SamplerType = SAMPLERTYPE_Color;
 return Object;
}

void Input(UMaterialExpressionCustom* Custom, const TCHAR* Name, UMaterialExpression* Source)
{
 auto& In = Custom->Inputs.AddDefaulted_GetRef();
 In.InputName = Name;
 In.Input.Expression = Source;
 Source->MaterialExpressionEditorX = -380;
 Source->MaterialExpressionEditorY = Custom->Inputs.Num() * 150;
}

void Finish(UMaterial* M)
{
 M->PostEditChange();
 SaveAsset(M);
}

UMaterialExpressionCustom* FinishColor(UMaterial* M, const TCHAR* Art, const FLinearColor& Tint, float Span, float Grain)
{
 auto* Sample = Expression<UMaterialExpressionCustom>(M);
 Sample->OutputType = CMOT_Float3;
 Sample->Description = TEXT("World-scale texture on all three axes");
 Sample->Code = TEXT(R"shader(
float3 weights = pow(abs(Normal), 6.0);
weights /= max(dot(weights, 1.0), 0.001);
float3 fromX = Texture2DSample(Paint, PaintSampler, Position.yz / Repeat.xy).rgb;
float3 fromY = Texture2DSample(Paint, PaintSampler, Position.xz / Repeat.xy).rgb;
float3 fromZ = Texture2DSample(Paint, PaintSampler, Position.xy / Repeat.xy).rgb;
return (fromX * weights.x + fromY * weights.y + fromZ * weights.z) * Tone;
)shader");
 Input(Sample, TEXT("Paint"), Texture(M, Art));
 Input(Sample, TEXT("Position"), Expression<UMaterialExpressionWorldPosition>(M));
 Input(Sample, TEXT("Normal"), Expression<UMaterialExpressionPixelNormalWS>(M));
 Input(Sample, TEXT("Repeat"), Color(M, FLinearColor(Span, Grain, 1)));
 Input(Sample, TEXT("Tone"), Color(M, Tint));
 return Sample;
}

constexpr auto ArtistFolder = TEXT("/Game/RoomArt/ArtistFinish/");

UMaterialExpressionTextureSample* AtlasSample(UMaterial* Owner, const TCHAR* Art, const TCHAR* Role, EMaterialSamplerType Type)
{
 auto* Sample = Expression<UMaterialExpressionTextureSample>(Owner);
 Sample->Texture = LoadObject<UTexture2D>(nullptr, *(FString(ArtistFolder) + TEXT("T_") + Art + Role));
 check(Sample->Texture);
 Sample->SamplerType = Type;
 return Sample;
}

void ApplyAtlas(UMaterial* Owner, const TCHAR* Art, float Roughness, float MinimumRoughness = 0)
{
 Owner->BaseColor.Connect(0, AtlasSample(Owner, Art, TEXT("Albedo"), SAMPLERTYPE_Color));
 Owner->Normal.Connect(0, AtlasSample(Owner, Art, TEXT("Normal"), SAMPLERTYPE_Normal));
 if (MinimumRoughness > 0)
 {
  auto* Clamp = Expression<UMaterialExpressionCustom>(Owner);
  Clamp->OutputType = CMOT_Float1;
  Clamp->Code = TEXT("return lerp(Minimum, 1.0, Mask.r);");
  Input(Clamp, TEXT("Mask"), AtlasSample(Owner, Art, TEXT("Roughness"), SAMPLERTYPE_Masks));
  Input(Clamp, TEXT("Minimum"), Number(Owner, MinimumRoughness));
  Owner->Roughness.Connect(0, Clamp);
 }
 else Owner->Roughness.Connect(0, Number(Owner, Roughness));
 Finish(Owner);
}

UMaterial* WinterSky()
{
 auto* M = Material(TEXT("M_WinterExterior"), true);
 auto* Sample = Expression<UMaterialExpressionCustom>(M);
 Sample->OutputType = CMOT_Float3;
 Sample->Code = TEXT(R"shader(
float3 ray = Position - float3(280, 230, 0);
float elevation = atan2(ray.z, max(length(ray.xy), 1));
float azimuth = atan2(ray.y, ray.x);
float2 uv = float2(frac(azimuth / 6.283185 + 0.58), clamp(0.64 - elevation / 1.570796, 0.002, 0.998));
float3 clouds = Texture2DSample(Sky, SkySampler, uv).rgb;
float4 mountains = Texture2DSample(Mountains, MountainsSampler, uv);
float ridge = smoothstep(0.08, 0.96, mountains.a);
float2 moonXY = float2(atan2(sin(azimuth - 0.733), cos(azimuth - 0.733)) * 0.94, elevation - 0.37);
float moonDist = length(moonXY) / 0.033;
float2 moonUV = saturate(0.5 + moonXY * float2(1,-1) / 0.066);
float4 moon = Texture2DSample(Moon, MoonSampler, moonUV);
float glow = exp(-2.6 * moonDist) * 0.025;
float3 sky = lerp(clouds * 0.22 + glow * float3(0.69, 0.66, 1.0), moon.rgb * 0.42,
                  moon.a * (1.0 - smoothstep(0.92, 1.0, moonDist)));
float3 vista = lerp(sky, mountains.rgb * 0.13, ridge);
float drift = sin(azimuth * 19.0 + Clock * 0.13 + sin(azimuth * 7.0) * 1.6) * 0.25 + 0.75;
float mist = exp(-pow((elevation + 0.025 + 0.022 * sin(azimuth * 13.0)) / 0.065, 2.0));
return lerp(vista, float3(0.006, 0.010, 0.023), Amount * drift * mist);
)shader");
 auto* Amount = Expression<UMaterialExpressionScalarParameter>(M);
 Amount->ParameterName = TEXT("FogAmount");
 Amount->DefaultValue = .48f;
 Input(Sample, TEXT("Sky"), Texture(M, TEXT("/Game/RoomArt/Winter/T_WindowSky")));
 Input(Sample, TEXT("Mountains"), Texture(M, TEXT("/Game/RoomArt/Winter/T_WindowMountains")));
 Input(Sample, TEXT("Moon"), Texture(M, TEXT("/Game/RoomArt/Winter/T_WindowMoon")));
 Input(Sample, TEXT("Position"), Expression<UMaterialExpressionWorldPosition>(M));
 Input(Sample, TEXT("Clock"), Expression<UMaterialExpressionTime>(M));
 Input(Sample, TEXT("Amount"), Amount);
 M->EmissiveColor.Connect(0, Sample);
 Finish(M);
 return M;
}

constexpr float SnowFloor = -490.f;
constexpr float SnowHeight = 1480.f;

UMaterial* FallingSnow()
{
 auto* M = Material(TEXT("M_FallingSnow"), true, true);
 auto* Corners = Expression<UMaterialExpressionTextureCoordinate>(M);
 auto* Seed = Expression<UMaterialExpressionTextureCoordinate>(M);
 Seed->CoordinateIndex = 1;
 auto* Flake = Expression<UMaterialExpressionTextureCoordinate>(M);
 Flake->CoordinateIndex = 2;
 auto* Travel = Expression<UMaterialExpressionCustom>(M);
 Travel->Description = TEXT("Falling flakes with diagonal wind and real depth");
 Travel->OutputType = CMOT_Float3;
 Travel->Code = TEXT(R"shader(
float2 corner = Corners * 2.0 - 1.0;
float3 flatQuad = float3(0.0, corner.x, corner.y);
float3 center = Position - flatQuad;
float phase = Seed.x * 6.283185;
float gust = sin(Clock * 0.59 + Seed.y * 2.1);
float drift = 43.0 * sin(Clock * 0.40 + phase) + 11.0 * gust;
float eddy = 20.0 * sin(Clock * 0.95 + phase);
float speed = lerp(48.0, 112.0, Seed.y);
float z = FloorZ + frac((center.z - FloorZ - Clock * speed) / FallSpan) * FallSpan;
float3 velocityOffset = float3(drift, -drift * 0.62 + eddy, z - center.z);
float3 view = normalize(Camera - (center + velocityOffset));
float3 right = normalize(cross(float3(0.001, 0, 1), view));
float3 up = cross(view, right);
float angle = sin(Clock * 0.8 + phase) * 0.30 + 0.25;
float2 shape = float2(corner.x * cos(angle) - corner.y * sin(angle),
                      corner.x * sin(angle) + corner.y * cos(angle));
float size = lerp(0.48, 1.65, Seed.x * Seed.x) * Flake.x;
float stretch = lerp(1.0, 1.85, Seed.y);
return velocityOffset + (right * shape.x + up * shape.y * stretch) * size - flatQuad;
)shader");
 Input(Travel, TEXT("Corners"), Corners);
 Input(Travel, TEXT("Seed"), Seed);
 Input(Travel, TEXT("Flake"), Flake);
 Input(Travel, TEXT("Clock"), Expression<UMaterialExpressionTime>(M));
 Input(Travel, TEXT("Position"), Expression<UMaterialExpressionWorldPosition>(M));
 Input(Travel, TEXT("Camera"), Expression<UMaterialExpressionCameraPositionWS>(M));
 Input(Travel, TEXT("FloorZ"), Number(M, SnowFloor));
 Input(Travel, TEXT("FallSpan"), Number(M, SnowHeight));
 M->WorldPositionOffset.Connect(0, Travel);

 auto* Alpha = Expression<UMaterialExpressionCustom>(M);
 Alpha->OutputType = CMOT_Float1;
 Alpha->Code = TEXT(R"shader(
float2 p = Corners * 2.0 - 1.0;
float d = length(p);
float body = 1.0 - smoothstep(0.12, 0.96, d);
float core = 1.0 - smoothstep(0.0, 0.47, d);
return (0.72 * body + 0.28 * core) * lerp(0.34, 0.83, Seed.x) * Flake.y;
)shader");
 Input(Alpha, TEXT("Corners"), Corners);
 Input(Alpha, TEXT("Seed"), Seed);
 Input(Alpha, TEXT("Flake"), Flake);
 M->Opacity.Connect(0, Alpha);
 M->EmissiveColor.Connect(0, Color(M, FLinearColor(.42, .57, .68)));
 Finish(M);
 return M;
}

UStaticMesh* SnowVolume(UMaterial* Snow)
{
 constexpr auto Name = TEXT("SM_WinterFlurries");
 const FString Path = FString(FinishFolder) + Name;
 if (auto* Existing = LoadObject<UStaticMesh>(nullptr, *Path)) return Existing;
 FMeshDescription Description;
 FStaticMeshAttributes Attributes(Description);
 Attributes.Register();
 auto Positions = Attributes.GetVertexPositions();
 auto Normals = Attributes.GetVertexInstanceNormals();
 auto UV = Attributes.GetVertexInstanceUVs();
 UV.SetNumChannels(3);
 const auto Group = Description.CreatePolygonGroup();
 Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Snow");
 const FVector2f Corners[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
 FRandomStream Random(126485);
 auto AddRegion = [&](FVector2f Min, FVector2f Max, int32 Count, float Size, float Opacity)
 {
  for (int32 Index = 0; Index < Count; ++Index)
  {
   const FVector3f Center(Random.FRandRange(Min.X, Max.X), Random.FRandRange(Min.Y, Max.Y),
                          Random.FRandRange(SnowFloor, SnowFloor + SnowHeight));
   const FVector2f Variation(Random.FRand(), Random.FRand());
   FVertexInstanceID Vertices[4];
   for (int32 Corner = 0; Corner < UE_ARRAY_COUNT(Corners); ++Corner)
   {
    const auto Vertex = Description.CreateVertex();
    const auto UVPoint = Corners[Corner];
    Positions[Vertex] = Center + FVector3f(0, UVPoint.X * 2.f - 1.f, UVPoint.Y * 2.f - 1.f);
    Vertices[Corner] = Description.CreateVertexInstance(Vertex);
    Normals[Vertices[Corner]] = FVector3f(-1, 0, 0);
    UV.Set(Vertices[Corner], 0, UVPoint);
    UV.Set(Vertices[Corner], 1, Variation);
    UV.Set(Vertices[Corner], 2, FVector2f(Size, Opacity));
   }
   const FVertexInstanceID First[] = {Vertices[0], Vertices[1], Vertices[2]};
   const FVertexInstanceID Second[] = {Vertices[0], Vertices[2], Vertices[3]};
   Description.CreateTriangle(Group, First);
   Description.CreateTriangle(Group, Second);
  }
 };
 // The window faces lie at X=561 and Y=462. Even at the maximum wind
 // displacement the particles stay outside at both sides of the room.
 AddRegion({635, -520}, {1130, 1640}, 3200, 1.12f, .82f);
 AddRegion({-560, 555}, {635, 1130}, 2700, 1.12f, .82f);
 AddRegion({1130, -1050}, {2390, 2390}, 5700, 1.75f, .63f);
 AddRegion({-1050, 1130}, {1130, 2390}, 4500, 1.75f, .63f);
 auto* Mesh = NewObject<UStaticMesh>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
 Mesh->AddSourceModel();
 Mesh->GetStaticMaterials().Add(FStaticMaterial(Snow, TEXT("Snow")));
 Mesh->CreateMeshDescription(0, MoveTemp(Description));
 Mesh->CommitMeshDescription(0);
 auto& Build = Mesh->GetSourceModel(0).BuildSettings;
 Build.bRecomputeNormals = false;
 Build.bGenerateLightmapUVs = false;
 Mesh->Build(false);
 Mesh->PostEditChange();
 FAssetRegistryModule::AssetCreated(Mesh);
 SaveAsset(Mesh);
 return Mesh;
}

UMaterial* ExteriorGround()
{
 auto* M = Material(TEXT("M_WinterSnowfield"), true);
 auto* Sample = FinishColor(M,
  TEXT("/Game/Fab/Megascans/Surfaces/Fresh_Snow_ugkieimdy/Medium/T_ugkieimdy_2K_B"),
  FLinearColor(.045, .087, .113), 315, 315);
 M->EmissiveColor.Connect(0, Sample);
 Finish(M);
 return M;
}

#include "WinterGeometry.inl"

void FitCRT(UWidgetComponent* Display)
{
 Display->Modify();
 Display->SetRelativeLocation(FVector(-.445, 12.34, 26.02));
 const auto Size = Display->GetDrawSize();
 check(Size.X > 0 && Size.Y > 0);
 Display->SetRelativeScale3D(FVector(.030268, .03202 * 960 / Size.X, .0319 * 720 / Size.Y));
}

void RoundCRTCorners()
{
 auto* Display = LoadObject<UMaterial>(nullptr, TEXT("/Game/Computer/Art/M_CRTDisplay"));
 check(Display);
 if (Display->BlendMode == BLEND_Masked && Display->OpacityMask.Expression) return;
 check(Display->Opacity.Expression);
 if (auto* Existing = Cast<UMaterialExpressionCustom>(Display->Opacity.Expression))
  if (Existing->Description == TEXT("Rounded CRT aperture")) return;
 auto* Rounded = Expression<UMaterialExpressionCustom>(Display);
 Rounded->Description = TEXT("Rounded CRT aperture");
 Rounded->OutputType = CMOT_Float1;
 Rounded->Code = TEXT(R"shader(
float2 p = abs(UV - .5) * float2(960, 720) - float2(442, 322);
float signedDistance = length(max(p, 0.0)) + min(max(p.x, p.y), 0.0) - 38.0;
float edge = max(fwidth(signedDistance), 0.6);
return SlateAlpha * (1.0 - smoothstep(-edge, edge, signedDistance));
)shader");
 Input(Rounded, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(Display));
 Input(Rounded, TEXT("SlateAlpha"), Display->Opacity.Expression);
 Rounded->Inputs.Last().Input.OutputIndex = Display->Opacity.OutputIndex;
 Display->Opacity.Connect(0, Rounded);
 Finish(Display);
}

UMaterial* SpeakerGrille(const TCHAR* Plastic)
{
 auto* M = Material(TEXT("M_DeckSpeakerGrille"));
 auto* Band = Expression<UMaterialExpressionCustom>(M);
 Band->OutputType = CMOT_Float3;
 Band->Code = TEXT(R"shader(
float phase = UV.x * 28.0;
float width = max(fwidth(phase), 0.002);
float2 ends = phase + float2(-0.5, 0.5) * width;
float2 integral = floor(ends) * 0.48 + clamp(frac(ends) - 0.26, 0.0, 0.48);
float slots = saturate((integral.y - integral.x) / width);
float margin = smoothstep(0.008, 0.027, min(UV.y, 1.0 - UV.y));
float material = Texture2DSample(Paint, PaintSampler, UV * 3.5).r;
return lerp(float3(0.085, 0.071, 0.061), float3(0.007, 0.006, 0.006), margin * slots) * (0.78 + 0.44 * material);
)shader");
 Input(Band, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(M));
 Input(Band, TEXT("Paint"), Texture(M, Plastic));
 M->BaseColor.Connect(0, Band);
 M->Roughness.Connect(0, Number(M, .88f));
 M->Specular.Connect(0, Number(M, .12f));
 Finish(M);
 return M;
}

UStaticMesh* SpeakerPlate(UStaticMesh* Original, UMaterial* FinishMaterial)
{
 const TCHAR* Name = TEXT("SM_DeckSpeakerGrillePlate");
 const FString Path = FString(FinishFolder) + Name;
 if (auto* Existing = LoadObject<UStaticMesh>(nullptr, *Path)) return Existing;
 const auto Box = Original->GetBoundingBox();
 const float Z = Box.GetCenter().Z;
 const FVector3f Corners[4] = {{float(Box.Min.X), float(Box.Min.Y), Z}, {float(Box.Min.X), float(Box.Max.Y), Z},
                              {float(Box.Max.X), float(Box.Max.Y), Z}, {float(Box.Max.X), float(Box.Min.Y), Z}};
 const FVector2f Coordinates[4] = {{0,0}, {0,1}, {1,1}, {1,0}};
 FMeshDescription Description;
 FStaticMeshAttributes Attributes(Description);
 Attributes.Register();
 auto Positions = Attributes.GetVertexPositions();
 auto Normals = Attributes.GetVertexInstanceNormals();
 auto UV = Attributes.GetVertexInstanceUVs();
 UV.SetNumChannels(1);
 const auto Group = Description.CreatePolygonGroup();
 Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Grille");
 FVertexInstanceID Vertices[4];
 for (int32 I = 0; I < 4; ++I)
 {
  const auto Vertex = Description.CreateVertex();
  Positions[Vertex] = Corners[I];
  Vertices[I] = Description.CreateVertexInstance(Vertex);
  Normals[Vertices[I]] = FVector3f(0,0,1);
  UV.Set(Vertices[I], 0, Coordinates[I]);
 }
 const FVertexInstanceID First[] = {Vertices[0], Vertices[1], Vertices[2]};
 const FVertexInstanceID Second[] = {Vertices[0], Vertices[2], Vertices[3]};
 Description.CreateTriangle(Group, First);
 Description.CreateTriangle(Group, Second);
 auto* Mesh = NewObject<UStaticMesh>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
 Mesh->AddSourceModel();
 Mesh->GetStaticMaterials().Add(FStaticMaterial(FinishMaterial, TEXT("Grille")));
 Mesh->CreateMeshDescription(0, MoveTemp(Description));
 Mesh->CommitMeshDescription(0);
 auto& Build = Mesh->GetSourceModel(0).BuildSettings;
 Build.bRecomputeNormals = false;
 Build.bGenerateLightmapUVs = false;
 Mesh->Build(false);
 Mesh->PostEditChange();
 FAssetRegistryModule::AssetCreated(Mesh);
 SaveAsset(Mesh);
 return Mesh;
}

void MoveGrille(UStaticMeshComponent* Body, UStaticMeshComponent* Grille, UStaticMeshComponent* Shadow, bool Template)
{
 auto Bounds = [Template](const UStaticMeshComponent* Part)
 {
  return Part->CalcBounds(Template ? Part->GetRelativeTransform() : Part->GetComponentTransform()).GetBox();
 };
 const double Top = Bounds(Body).Max.Z;
 auto Adjust = [&](UStaticMeshComponent* Part, double Delta)
 {
  if (FMath::IsNearlyZero(Delta, 0.001)) return;
  Part->Modify();
  if (Template) Part->SetRelativeLocation(Part->GetRelativeLocation() + FVector(0, 0, Delta));
  else Part->AddWorldOffset(FVector(0, 0, Delta));
 };
 Adjust(Grille, Top + .14 - Bounds(Grille).Min.Z);
 Adjust(Shadow, Top - .24 - Bounds(Shadow).Max.Z);
 Grille->SetCastShadow(false);
 check(Bounds(Grille).Min.Z > Bounds(Body).Max.Z && Bounds(Shadow).Max.Z < Bounds(Grille).Min.Z);
}

void TemplateMaterials(UMaterial* Computer, UMaterial* Grille)
{
 auto* Deck = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_TapeDeckIntegrated"));
 auto* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 check(Deck && Monitor);
 auto DeckPart = [&](const TCHAR* Name)
 {
  return CastChecked<UStaticMeshComponent>(StationBuild::SCS(Deck, Name)->ComponentTemplate);
 };
 auto* Panel = DeckPart(TEXT("Detail_Решетка"));
 Panel->SetStaticMesh(SpeakerPlate(Panel->GetStaticMesh(), Grille));
 Panel->SetMaterial(0, Grille);
 MoveGrille(DeckPart(TEXT("Base_dec")), Panel, DeckPart(TEXT("Detail_Тень")), true);
 auto* Case = CastChecked<UStaticMeshComponent>(StationBuild::SCS(Monitor, TEXT("Base"))->ComponentTemplate);
 ArtistFinish::ApplyUV(Case->GetStaticMesh(), TEXT("Monitor"));
 Case->SetMaterial(0, Computer);
 FitCRT(CastChecked<UWidgetComponent>(StationBuild::SCS(Monitor, TEXT("Actor_widget"))->ComponentTemplate));
 Compile(Deck);
 SaveAsset(Deck);
}

AStaticMeshActor* ExteriorMesh(UWorld* World, const TCHAR* Label, UStaticMesh* Mesh, UMaterial* Surface,
                              FVector Location, FRotator Rotation, FVector Scale)
{
 AStaticMeshActor* Actor = nullptr;
 for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
  if (It->GetActorLabel() == Label) { Actor = *It; break; }
 if (!Actor)
 {
  Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
  Actor->SetActorLabel(Label);
 }
 Actor->Modify();
 auto* Part = Actor->GetStaticMeshComponent();
 Part->SetMobility(EComponentMobility::Movable);
 Part->SetStaticMesh(Mesh);
 Part->SetMaterial(0, Surface);
 Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Part->SetCastShadow(false);
 Part->SetReceivesDecals(false);
 Actor->SetActorLocationAndRotation(Location, Rotation);
 Actor->SetActorScale3D(Scale);
 return Actor;
}

void PlaceSnow(UWorld* World, UStaticMesh* Mesh, UMaterial* Snow)
{
 TArray<AStaticMeshActor*> Curtains;
 for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
  if (It->GetActorLabel().StartsWith(TEXT("WINTER — snow layer "))) Curtains.Add(*It);
 for (auto* Curtain : Curtains) World->EditorDestroyActor(Curtain, true);
 auto* Flurries = ExteriorMesh(World, TEXT("WINTER — flurries outside both windows"), Mesh, Snow,
                               FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector);
 auto* Part = Flurries->GetStaticMeshComponent();
 Flurries->SetActorEnableCollision(false);
 Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
 Part->SetCastShadow(false);
 Part->SetBoundsScale(1.15f);
 Part->SetTranslucentSortPriority(1);
}

void Room(const TCHAR* Path, UMaterial* Wood, UMaterial* Computer, UMaterial* Knobs,
          UMaterial* Grille, UMaterial* Sky, UMaterial* Snow, UMaterial* Ground,
          UStaticMesh* Ridge, UStaticMesh* Dish, bool AuthorUV)
{
 check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
 auto* World = GEditor->GetEditorWorldContext().World();
 bool HasTerrainAsset = false;
 for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
  if (It->GetActorLabel() == TEXT("WINTER — Terrain 005")) { HasTerrainAsset = true; break; }
 bool FoundDesk = false, FoundSky = false, FoundDish = false;
 for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
 {
  auto* Part = It->GetStaticMeshComponent();
  auto Mesh = Part->GetStaticMesh();
  if (!Mesh) continue;
  const FString Name = Mesh->GetName();
  if (Name == TEXT("SM_Стол2_54910a"))
  {
   if (AuthorUV)
   {
    const FTransform Transform = Part->GetComponentTransform();
    ArtistFinish::ApplyUV(Mesh, TEXT("Desk"), &Transform);
   }
   Part->Modify();
   for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot) Part->SetMaterial(Slot, Wood);
   FoundDesk = true;
  }
  if (It->GetActorLabel() == TEXT("ROOM — night backdrop"))
  {
   Part->Modify();
   Part->SetMaterial(0, Sky);
   FoundSky = true;
  }
  if (Name == TEXT("SM_DishLatestClean") || Name == TEXT("SM_WinterDish"))
  {
   if (!HasTerrainAsset)
   {
    It->Modify();
    Part->Modify();
    Part->SetStaticMesh(Dish);
    It->SetActorLocation(FVector(2580, 1860, -178));
    It->SetActorRotation(FRotator(0, -12, 0));
    It->SetActorScale3D(FVector(3.6));
   }
   FoundDish = true;
  }
  if (Name == TEXT("SM_vdbmabvva_tier_2_fbf245"))
  {
   It->Modify();
   Part->Modify();
   It->SetActorLocation(FVector(1153.37, 2723.15, -235));
   It->SetActorScale3D(FVector(3.07, 3.07, 1.25));
   Part->SetMaterial(0, Ground);
  }
 }
 auto Find = [&](const TCHAR* Class) { return InteractionAccess::Find(World, Class); };
 auto* Monitor = Find(TEXT("BP_Monitor_C"));
 auto* Radio = Find(TEXT("BP_RadioIntegrated_C"));
 auto* Deck = Find(TEXT("BP_TapeDeckIntegrated_C"));
 check(FoundDesk && FoundSky && FoundDish && Monitor && Radio && Deck);
 auto Part = [](AActor* Actor, const TCHAR* Name) { return CastChecked<UStaticMeshComponent>(MenuVerify::Obj(Actor, Name)); };
 Part(Monitor, TEXT("Base"))->Modify();
 Part(Monitor, TEXT("Base"))->SetMaterial(0, Computer);
 FitCRT(CastChecked<UWidgetComponent>(MenuVerify::Obj(Monitor, TEXT("Actor_widget"))));
 for (auto Name : {TEXT("Frequency"), TEXT("Gain"), TEXT("Volume"), TEXT("Power")})
 {
  auto* Knob = Part(Radio, *(FString(TEXT("Radio_")) + Name));
  if (AuthorUV) ArtistFinish::ApplyUV(Knob->GetStaticMesh(), Name);
  if (FCString::Strcmp(Name, TEXT("Power")) == 0) continue;
  Knob->Modify();
  Knob->SetMaterial(0, Knobs);
 }
 auto* Panel = Part(Deck, TEXT("Detail_Решетка"));
 Panel->Modify();
 Panel->SetStaticMesh(SpeakerPlate(Panel->GetStaticMesh(), Grille));
 Panel->SetMaterial(0, Grille);
 MoveGrille(Part(Deck, TEXT("Base_dec")), Panel, Part(Deck, TEXT("Detail_Тень")), false);

 auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
 check(Cube);
 if (!HasTerrainAsset)
 {
  ExteriorMesh(World, TEXT("WINTER — lower snowfield"), Cube, Ground,
               FVector(1700, 2000, -350), FRotator::ZeroRotator, FVector(120, 120, .2));
  ExteriorMesh(World, TEXT("WINTER — near snowy ridge"), Ridge, CastChecked<UMaterial>(Ridge->GetMaterial(0)),
               FVector(1040, 2250, -355), FRotator(0, 147, 0), FVector(1, 1, 1));
 }
 PlaceSnow(World, SnowVolume(Snow), Snow);
 check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 UE_LOG(LogTemp, Display, TEXT("WINTER ROOM SAVED %s"), Path);
}

void ComputerAudio()
{
 auto* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 check(Monitor);
 auto* Root = Monitor->SimpleConstructionScript->GetRootNodes()[0];
 auto Audio = [&](const TCHAR* Component, const TCHAR* Sound, FVector Location, float Volume)
 {
  auto* Node = StationBuild::SCS(Monitor, Component);
  if (!Node) Node = StationBuild::Part(Monitor, Root, Component, UAudioComponent::StaticClass());
  auto* Source = CastChecked<UAudioComponent>(Node->ComponentTemplate);
  Source->SetRelativeLocation(Location);
  Source->SetAutoActivate(false);
  Source->SetSound(LoadObject<USoundWave>(nullptr, *(FString(TEXT("/Game/Computer/Audio/SW_")) + Sound)));
  check(Source->Sound);
  Source->VolumeMultiplier = Volume;
  Source->bAllowSpatialization = true;
  Source->bOverrideAttenuation = true;
  Source->AttenuationOverrides.AttenuationShapeExtents = FVector(50, 0, 0);
  Source->AttenuationOverrides.FalloffDistance = 230;
 };
 Audio(TEXT("ComputerHum"), TEXT("ComputerLoop"), FVector(2, 0, 20), .26f);
 Audio(TEXT("ComputerRelay"), TEXT("PowerSwitch"), FVector(-9, 10, 12), .47f);
 Audio(TEXT("ComputerMouseClick"), TEXT("MouseClick"), FVector(-20, 24, 3), .52f);
 Declare(Monitor, {TEXT("UpdateComputerHum"), TEXT("PlayComputerClick"), TEXT("PlayComputerRelay")});
 UEdGraphPin* Exec;
 auto* Update = Reset(Monitor, TEXT("UpdateComputerHum"), Exec);
 auto* Hum = V(Update, TEXT("ComputerHum"));
 auto* Playing = Flow(Update, Exec, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Hum);
 auto* Powered = V(Update, TEXT("Powered"));
 auto* Changed = Op(Update, TEXT("NotEqual_BoolBool"), Powered, Pin(Playing, TEXT("ReturnValue")));
 Exec = Pin(Branch(Update, Exec, Changed), TEXT("then"));
 auto* Switch = Branch(Update, Exec, Powered);
 auto* Play = Pin(Switch, TEXT("then"));
 auto* Stop = Pin(Switch, TEXT("else"));
 Flow(Update, Play, UAudioComponent::StaticClass(), TEXT("Play"), Hum);
 Flow(Update, Stop, UAudioComponent::StaticClass(), TEXT("Stop"), Hum);

 for (const auto& Pair : {TPair<const TCHAR*, const TCHAR*>(TEXT("PlayComputerClick"), TEXT("ComputerMouseClick")),
                          {TEXT("PlayComputerRelay"), TEXT("ComputerRelay")}})
 {
  auto* Graph = Reset(Monitor, Pair.Key, Exec);
  Flow(Graph, Exec, UAudioComponent::StaticClass(), TEXT("Play"), V(Graph, Pair.Value));
 }
 auto Insert = [&](const TCHAR* GraphName, const TCHAR* ExistingCall, const TCHAR* Function)
 {
  auto* Graph = ReceiverUpgrade::Graph(Monitor, GraphName);
  check(Graph);
  UK2Node_CallFunction* Target = nullptr;
  for (auto Node : Graph->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node))
   {
    if (Call->GetFunctionName() == Function) return;
    if (Call->GetFunctionName() == ExistingCall && !Target) Target = Call;
   }
  check(Target);
  BeforeNode(Monitor, Graph, Target, Function);
 };
 Insert(TEXT("TogglePower"), TEXT("ApplyPowerState"), TEXT("PlayComputerRelay"));
 Insert(TEXT("ApplyPowerState"), TEXT("SetVisibility"), TEXT("UpdateComputerHum"));
 for (const TCHAR* Page : {TEXT("OpenMail"), TEXT("OpenJournal"), TEXT("OpenRecords"), TEXT("CloseWindow")})
  Insert(Page, TEXT("RefreshUI"), TEXT("PlayComputerClick"));
 Insert(TEXT("OpenDocument"), TEXT("SetText"), TEXT("PlayComputerClick"));
 FBlueprintEditorUtils::MarkBlueprintAsModified(Monitor);
 Compile(Monitor);
 SaveAsset(Monitor);
}

void Build()
{
 constexpr auto Plastic = TEXT("/Game/RoomArt/Winter/T_MouldedPlastic");
 auto* Wood = Material(TEXT("M_TableArtist"), false, false, ArtistFolder);
 ApplyAtlas(Wood, TEXT("Table"), .62f);
 auto* Computer = Material(TEXT("M_ComputerArtist"), false, false, ArtistFolder);
 ApplyAtlas(Computer, TEXT("Computer"), .66f);
 auto* Knobs = Material(TEXT("M_RadioKnobsArtist"), false, false, ArtistFolder);
 ApplyAtlas(Knobs, TEXT("Radio"), .58f, .34f);
 auto* Radio = LoadObject<UMaterial>(nullptr, TEXT("/Game/Art/Radio/Finish/M_RadioTextured"));
 check(Radio);
 ApplyAtlas(Radio, TEXT("Radio"), .58f, .34f);
 auto* Grille = SpeakerGrille(Plastic);
 auto* Power = LoadObject<UMaterial>(nullptr, TEXT("/Game/StationIntegration/Art/Materials/M_RadioPowerLit"));
 check(Power);
 ApplyAtlas(Power, TEXT("Radio"), .58f, .34f);
 auto* Metal = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/DishLatest/M_DishMetal"));
 check(Metal);
 auto* Reflection = Cast<UMaterialExpressionCustom>(Metal->EmissiveColor.Expression);
 if (!Reflection || Reflection->Description != TEXT("Cold reflector highlights"))
 {
  Reflection = Expression<UMaterialExpressionCustom>(Metal);
  Reflection->Description = TEXT("Cold reflector highlights");
  Reflection->OutputType = CMOT_Float3;
  Reflection->Code = TEXT("float light = saturate(dot(Normal, normalize(float3(-.76,-.34,.53)))); return float3(.008,.015,.021) + light * float3(.019,.031,.043);");
  Input(Reflection, TEXT("Normal"), Expression<UMaterialExpressionPixelNormalWS>(Metal));
  Metal->EmissiveColor.Connect(0, Reflection);
  Finish(Metal);
 }

 auto* Sky = WinterSky();
 auto* Snow = FallingSnow();
 auto* Ground = ExteriorGround();
 auto* Ridge = SnowRidge(RidgeMaterial());
 auto* Dish = LargerDish(Metal);
 RoundCRTCorners();
 TemplateMaterials(Computer, Grille);
 ComputerAudio();
 Room(TEXT("/Game/StationIntegration/StationIntegrationMap"), Wood, Computer, Knobs, Grille, Sky, Snow, Ground, Ridge, Dish, true);
 Room(TEXT("/Game/RoomIntegration/RoomIntegrationMap"), Wood, Computer, Knobs, Grille, Sky, Snow, Ground, Ridge, Dish, false);
 UE_LOG(LogTemp, Display, TEXT("WINTER PASS COMPLETE"));
}
}
