namespace StationOperatorMesh {

constexpr auto Folder = TEXT("/Game/StationIntegration/Operator/");

struct FRing
{
 FVector Center;
 double Width;
 double Depth;
};

void Sew(FMeshDescription& Mesh, FPolygonGroupID Material, std::initializer_list<FRing> Profile)
{
 constexpr int Sides = 18;
 FStaticMeshAttributes Attributes(Mesh);
 auto Positions = Attributes.GetVertexPositions();
 auto UV = Attributes.GetVertexInstanceUVs();
 const TArray<FRing> Rings(Profile);
 TArray<FVertexInstanceID> Corners;
 for (int R = 0; R < Rings.Num(); ++R)
 {
  const auto& Ring = Rings[R];
  const FVector Axis = (Rings[FMath::Min(R + 1, Rings.Num() - 1)].Center - Rings[FMath::Max(R - 1, 0)].Center).GetSafeNormal();
  const FVector Right = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal();
  const FVector Up = FVector::CrossProduct(Axis, Right);
  for (int Side = 0; Side < Sides; ++Side)
  {
   const double Angle = 2. * DOUBLE_PI * Side / Sides;
   const double Fold = 1. + .035 * FMath::Sin(3 * Angle + R * 1.8) + .025 * FMath::Cos(5 * Angle - R * .8);
   const auto Vertex = Mesh.CreateVertex();
   Positions[Vertex] = FVector3f(Ring.Center +
     (Right * (FMath::Cos(Angle) * Ring.Width) + Up * (FMath::Sin(Angle) * Ring.Depth)) * Fold);
   const auto Instance = Mesh.CreateVertexInstance(Vertex);
   UV.Set(Instance, 0, FVector2f(float(Side) / Sides, float(R) / (Rings.Num() - 1)));
   Corners.Add(Instance);
  }
 }
 for (int R = 0; R < Rings.Num() - 1; ++R)
  for (int I = 0; I < Sides; ++I)
  {
   const int A = R * Sides + I, B = R * Sides + (I + 1) % Sides;
   const FVertexInstanceID Tri1[] = {Corners[A], Corners[A + Sides], Corners[B]};
   const FVertexInstanceID Tri2[] = {Corners[B], Corners[A + Sides], Corners[B + Sides]};
   Mesh.CreateTriangle(Material, Tri1);
   Mesh.CreateTriangle(Material, Tri2);
  }
 for (int I = 1; I < Sides - 1; ++I)
 {
  const int Last = (Rings.Num() - 1) * Sides;
  const FVertexInstanceID CapA[] = {Corners[0], Corners[I], Corners[I + 1]};
  const FVertexInstanceID CapB[] = {Corners[Last], Corners[Last + I + 1], Corners[Last + I]};
  Mesh.CreateTriangle(Material, CapA);
  Mesh.CreateTriangle(Material, CapB);
 }
}

UMaterial* Fabric(const TCHAR* Name, FLinearColor Dye, float Roughness)
{
 using namespace WinterPass;
 auto* MaterialAsset = Material(Name, false, false, Folder);
 auto* Surface = Expression<UMaterialExpressionCustom>(MaterialAsset);
 Surface->Description = TEXT("Muted dye with woven surface detail");
 Surface->OutputType = CMOT_Float3;
 Surface->Code = TEXT(R"shader(
float2 q = UV * float2(220.0, 160.0);
float warp = sin(q.x * 6.283) * sin(q.y * 6.283);
float lint = frac(sin(dot(floor(q), float2(127.1, 311.7))) * 43758.545);
float filterWidth = max(length(ddx(q)), length(ddy(q)));
return Dye * (0.91 + (0.13 * warp + 0.12 * lint) * (1.0 - saturate(filterWidth)));
)shader");
 Input(Surface, TEXT("Dye"), Color(MaterialAsset, Dye));
 Input(Surface, TEXT("UV"), Expression<UMaterialExpressionTextureCoordinate>(MaterialAsset));
 MaterialAsset->BaseColor.Connect(0, Surface);
 MaterialAsset->Roughness.Connect(0, Number(MaterialAsset, Roughness));
 Finish(MaterialAsset);
 return MaterialAsset;
}

void Install()
{
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 auto* Existing = StationBuild::SCS(Rig, TEXT("SeatedOperator"));
 UStaticMesh* Mesh = Existing ? CastChecked<UStaticMeshComponent>(Existing->ComponentTemplate)->GetStaticMesh() : nullptr;
 if (Mesh && Mesh->GetStaticMaterials().Num() == 2) return;
 auto* Trousers = Mesh ? Mesh->GetMaterial(0) : Fabric(TEXT("M_WorkTrousers"), FLinearColor(.060, .073, .076), .86f);
 auto* Boot = Mesh ? Mesh->GetMaterial(1) : Fabric(TEXT("M_WorkBoot"), FLinearColor(.041, .031, .022), .77f);
 FMeshDescription Description;
 FStaticMeshAttributes Attributes(Description);
 Attributes.Register();
 Attributes.GetVertexInstanceUVs().SetNumChannels(1);
 auto Group = [&](const TCHAR* Name)
 {
  const auto ID = Description.CreatePolygonGroup();
  Attributes.GetPolygonGroupMaterialSlotNames()[ID] = FName(Name);
  return ID;
 };
 const auto TrousersID = Group(TEXT("Trousers"));
 const auto BootID = Group(TEXT("Boots"));
 for (const int Side : {-1, 1})
 {
  const double Knee = 14. * Side, Foot = 16. * Side;
  Sew(Description, TrousersID, {{{-16, 9. * Side, -61}, 6, 6}, {{-6, 10. * Side, -60}, 10, 11},
   {{9, 11. * Side, -61}, 9.3, 9}, {{24, Knee, -63}, 7.7, 7.5}, {{34, Knee, -69}, 7, 7},
   {{36, Knee, -77}, 6.2, 6.1}, {{33, Knee, -89}, 6.5, 6.2}, {{31, Foot, -107}, 5, 5.3},
   {{32, Foot, -119}, 4.7, 4.6}, {{33, Foot, -122}, 3.7, 3.7}});
  Sew(Description, BootID, {{{28, Foot, -129}, 3.1, 4}, {{32, Foot, -128}, 5.5, 7},
   {{41, Foot, -130}, 5.7, 4.6}, {{50, Foot, -131}, 5.3, 3.5}, {{57, Foot, -131}, 4.5, 2.8},
   {{60, Foot, -131}, 2.6, 2}});
 }
 if (!Mesh)
 {
  Mesh = NewObject<UStaticMesh>(CreatePackage(TEXT("/Game/StationIntegration/Operator/SM_SeatedOperator")),
    TEXT("SM_SeatedOperator"), RF_Public | RF_Standalone);
  Mesh->AddSourceModel();
  FAssetRegistryModule::AssetCreated(Mesh);
 }
 Mesh->GetStaticMaterials() = {FStaticMaterial(Trousers, TEXT("Trousers")), FStaticMaterial(Boot, TEXT("Boots"))};
 auto& Build = Mesh->GetSourceModel(0).BuildSettings;
 Build.bGenerateLightmapUVs = false;
 Build.bRecomputeNormals = true;
 Build.bRecomputeTangents = true;
 Mesh->CreateMeshDescription(0, MoveTemp(Description));
 Mesh->CommitMeshDescription(0);
 Mesh->Build(false);
 Mesh->PostEditChange();
 WinterPass::SaveAsset(Mesh);
 if (Existing) return;
 auto* Root = Rig->SimpleConstructionScript->GetRootNodes()[0];
 auto* Node = StationBuild::Part(Rig, Root, TEXT("SeatedOperator"), UStaticMeshComponent::StaticClass());
 auto* Body = CastChecked<UStaticMeshComponent>(Node->ComponentTemplate);
 auto* View = CastChecked<USceneComponent>(StationBuild::SCS(Rig, TEXT("ViewCenter"))->ComponentTemplate);
 Body->SetStaticMesh(Mesh);
 Body->SetRelativeLocation(View->GetRelativeLocation());
 Body->SetRelativeRotation(FRotator(0, View->GetRelativeRotation().Yaw, 0));
 Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
 Body->SetMobility(EComponentMobility::Movable);
 Body->SetCastShadow(false);
 StoryPilot::Compile(Rig);
 StoryPilot::Save(Rig);
}
}
