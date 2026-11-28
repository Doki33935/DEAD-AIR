#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"

namespace NightRoom {
using namespace WinterPass;

UMaterial* Paper(const TCHAR* Name, const TCHAR* TexturePath, bool Silhouette = false)
{
 auto* Surface = Material(Name, Silhouette, false,
   Silhouette ? TEXT("/Game/RoomArt/Ending/") : ArtistFolder);
 auto* Print = Expression<UMaterialExpressionTextureSample>(Surface);
 Print->Texture = LoadObject<UTexture2D>(nullptr, TexturePath);
 check(Print->Texture);
 if (Silhouette)
 {
  Surface->BlendMode = BLEND_Masked;
  Surface->OpacityMask.Connect(4, Print);
  Surface->EmissiveColor.Connect(0, Print);
 }
 else
 {
  Surface->TwoSided = true;
  Surface->BlendMode = BLEND_Translucent;
  Surface->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
  Print->SamplerSource = SSM_Clamp_WorldGroupSettings;
  Surface->BaseColor.Connect(0, Print);
  Surface->Roughness.Connect(0, Number(Surface, .85f));
  auto* Coverage = Expression<UMaterialExpressionCustom>(Surface);
  Coverage->Description = TEXT("Antialiased paper edge");
  Coverage->OutputType = CMOT_Float1;
  Coverage->Code = TEXT(R"shader(
float2 edge = min(UV, 1.0 - UV);
float2 pixel = max(fwidth(UV), 0.0001);
float2 coverage = saturate(edge / pixel + 0.5);
return coverage.x * coverage.y;
)shader");
  Input(Coverage, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(Surface));
  Surface->Opacity.Connect(0, Coverage);
  auto* ReflectedLight = Expression<UMaterialExpressionMultiply>(Surface);
  ReflectedLight->A.Connect(0, Print);
  ReflectedLight->ConstB = .019f;
  Surface->EmissiveColor.Connect(0, ReflectedLight);
 }
 Finish(Surface);
 return Surface;
}

UStaticMesh* PosterPaper()
{
 auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/ArtistFinish/SM_PosterPaper"));
 check(Mesh);
 return Mesh;
}

void SetPosters(UWorld* World, UStaticMesh* Plane, UMaterial* Calendar, UMaterial* Station)
{
 int32 PosterCount = 0;
 for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
 {
  const auto Label = It->GetActorLabel();
  if (Label != TEXT("ROOM — Picture") && Label != TEXT("ROOM — Picture2")) continue;
  auto* Picture = It->GetStaticMeshComponent();
  Picture->Modify();
  Picture->EmptyOverrideMaterials();
  Picture->SetStaticMesh(Plane);
  Picture->SetMaterial(0, Label.EndsWith(TEXT("2")) ? Calendar : Station);
  Picture->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Picture->SetCastShadow(false);
  ++PosterCount;
 }
 check(PosterCount == 2);
}

void PolishPostersAndDish()
{
 auto* Calendar = Paper(TEXT("M_PosterCalendar"), TEXT("/Game/RoomArt/ArtistFinish/T_PosterCalendar"));
 auto* Station = Paper(TEXT("M_PosterStation"), TEXT("/Game/RoomArt/ArtistFinish/T_PosterStation"));
 auto* Plane = PosterPaper();
 RoomPolish24::SatellitePaint();
 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  SetPosters(World, Plane, Calendar, Station);
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
  UE_LOG(LogTemp, Display, TEXT("POSTERS AND DISH SAVED %s"), Path);
 }
}

void DimExterior(const TCHAR* Path, float Brightness)
{
 auto* Surface = LoadObject<UMaterial>(nullptr, Path);
 check(Surface && Surface->EmissiveColor.Expression);
 auto* Dim = Cast<UMaterialExpressionMultiply>(Surface->EmissiveColor.Expression);
 if (!Dim || Dim->Desc != TEXT("Night exterior exposure"))
 {
  Dim = Expression<UMaterialExpressionMultiply>(Surface);
  Dim->Desc = TEXT("Night exterior exposure");
  Dim->A = Surface->EmissiveColor;
  Surface->EmissiveColor.Connect(0, Dim);
 }
 Dim->ConstB = Brightness;
 Finish(Surface);
}

void DarkenLandscape()
{
 WinterSky();
 DimExterior(TEXT("/Game/RoomArt/Winter/M_WinterSnowfield"), .12f);
 DimExterior(TEXT("/Game/RoomArt/Winter/Terrain005/M_Terrain005Twilight"), .083f);
 DimExterior(TEXT("/Game/RoomArt/Winter/M_FallingSnow"), .145f);
}

UMaterial* FogBanks()
{
 auto* Surface = Material(TEXT("M_NightFogBanks"), true, true);
 auto* Density = Expression<UMaterialExpressionCustom>(Surface);
 Density->Description = TEXT("Drifting fog patches with soft edges");
 Density->OutputType = CMOT_Float1;
 Density->Code = TEXT(R"shader(
float2 p = UV - float2(0.5, 0.59);
float edge = smoothstep(0.0, 0.13, min(UV.x, 1.0 - UV.x));
edge *= smoothstep(0.01, 0.20, min(UV.y, 1.0 - UV.y));
float total = 0.0;
[unroll] for (int i = 0; i < 5; ++i)
{
    float seed = i * 3.27 + Position.x * .0007 + Position.y * .0002;
    float x = frac(i * .21 + Clock * (.004 + .0007 * i) + .05 * sin(seed)) - .5;
    float y = .095 * sin(seed * 1.54 + Clock * .19);
    float2 d = (p - float2(x, y)) / float2(.135 + .026 * sin(seed), .21);
    float wisps = .77 + .14 * sin(d.x * 5.3 + sin(d.y * 3.9 + seed))
                     + .09 * cos(d.x * 9.2 - d.y * 3.7 - Clock * .42);
    total += exp(-3.1 * dot(d, d)) * wisps;
}
return saturate(total) * edge * .38;
)shader");
 Input(Density, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(Surface));
 Input(Density, TEXT("Clock"), Expression<UMaterialExpressionTime>(Surface));
 auto AddEngineExpression = [Surface](const TCHAR* Path)
 {
  auto* Class = LoadClass<UMaterialExpression>(nullptr, Path);
  check(Class);
  auto* Result = NewObject<UMaterialExpression>(Surface, Class);
  Surface->Expressions.Add(Result);
  return Result;
 };
 Input(Density, TEXT("Position"), AddEngineExpression(TEXT("/Script/Engine.MaterialExpressionObjectPositionWS")));
 auto* Fade = AddEngineExpression(TEXT("/Script/Engine.MaterialExpressionDepthFade"));
 auto* FadeOpacity = FindFProperty<FStructProperty>(Fade->GetClass(), TEXT("InOpacity"));
 check(FadeOpacity);
 FadeOpacity->ContainerPtrToValuePtr<FExpressionInput>(Fade)->Connect(0, Density);
 auto* FadeDistance = FindFProperty<FFloatProperty>(Fade->GetClass(), TEXT("FadeDistanceDefault"));
 check(FadeDistance);
 FadeDistance->SetPropertyValue_InContainer(Fade, 150.f);
 Surface->Opacity.Connect(0, Fade);
 Surface->EmissiveColor.Connect(0, Color(Surface, FLinearColor(.027f, .034f, .058f)));
 Finish(Surface);
 return Surface;
}

void MoonlightPass()
{
 DarkenLandscape();
 FogBanks();
 RoomPolish24::SatellitePaint();
 const FVector TowardMoon(FMath::Cos(.37) * FMath::Cos(.733), FMath::Cos(.37) * FMath::Sin(.733), FMath::Sin(.37));
 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  ADirectionalLight* Moonlight = nullptr;
  for (TActorIterator<AActor> It(World); It; ++It)
  {
   auto* Actor = *It;
   const auto Label = Actor->GetActorLabel();
   if (Label == TEXT("WINTER - moonlight")) Moonlight = CastChecked<ADirectionalLight>(Actor);
   if (Label == TEXT("ROOM — cold exterior fill") || Label == TEXT("ROOM — window cool light"))
    CastChecked<ALight>(Actor)->GetLightComponent()->SetIntensity(0.f);
   if (auto* Prop = Cast<AStaticMeshActor>(Actor))
   {
    auto* Surface = Prop->GetStaticMeshComponent();
    const auto* Model = Surface->GetStaticMesh().Get();
    if (Model && Model->GetFName() == TEXT("SM_WinterDish"))
    {
     Surface->SetLightingChannels(false, true, false);
     Surface->SetCastShadow(true);
    }
   }
  }
  if (!Moonlight)
  {
   Moonlight = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator::ZeroRotator);
   check(Moonlight);
   Moonlight->SetActorLabel(TEXT("WINTER - moonlight"));
  }
  auto* Light = CastChecked<UDirectionalLightComponent>(Moonlight->GetLightComponent());
  Light->SetMobility(EComponentMobility::Movable);
  Moonlight->SetActorRotation((-TowardMoon).Rotation());
  Light->SetIntensity(2.0f);
  Light->SetLightColor(FLinearColor(.61f, .72f, 1.f));
  Light->SetLightingChannels(false, true, false);
  Light->SetCastShadows(true);
  Light->SetDynamicShadowDistanceMovableLight(18000.f);
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
  UE_LOG(LogTemp, Display, TEXT("MOONLIGHT SAVED %s"), Path);
 }
}

void Build()
{
 auto* Calendar = Paper(TEXT("M_PosterCalendar"), TEXT("/Game/RoomArt/ArtistFinish/T_PosterCalendar"));
 auto* Station = Paper(TEXT("M_PosterStation"), TEXT("/Game/RoomArt/ArtistFinish/T_PosterStation"));
 auto* Poster = PosterPaper();
 Paper(TEXT("M_InspectorSilhouette"), TEXT("/Game/RoomArt/Ending/T_InspectorSilhouette"), true);
 DarkenLandscape();
 auto* Fog = FogBanks();
 auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane"));
 check(Plane);
 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  SetPosters(World, Poster, Calendar, Station);
  for (TActorIterator<AActor> It(World); It; ++It)
  {
   auto* Actor = *It;
   const auto Label = Actor->GetActorLabel();
   if (Label == TEXT("ROOM — cold exterior fill") || Label == TEXT("ROOM — window cool light"))
    CastChecked<ALight>(Actor)->GetLightComponent()->SetIntensity(Label.Contains(TEXT("exterior")) ? .012f : .003f);
   if (auto* Haze = Cast<AExponentialHeightFog>(Actor))
    Haze->GetComponent()->SetFogDensity(.009f);
  }
  const FVector Up = FVector::UpVector;
  const auto Front = FRotationMatrix::MakeFromXY(FVector(0, 1, 0), Up).Rotator();
  const auto Side = FRotationMatrix::MakeFromXY(FVector(1, 0, 0), Up).Rotator();
  ExteriorMesh(World, TEXT("WINTER — front fog bank"), Plane, Fog, {1270, 485, 5}, Front, {26, 4.3, 1});
  ExteriorMesh(World, TEXT("WINTER — far fog bank"), Plane, Fog, {2530, 1050, -15}, Front, {48, 5.3, 1});
  ExteriorMesh(World, TEXT("WINTER — side fog bank"), Plane, Fog, {625, 1590, -38}, Side, {31, 5.7, 1});
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
  UE_LOG(LogTemp, Display, TEXT("NIGHT ROOM SAVED %s with two posters and three exterior fog layers"), Path);
 }
}
}
