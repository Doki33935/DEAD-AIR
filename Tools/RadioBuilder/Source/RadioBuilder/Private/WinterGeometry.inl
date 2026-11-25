// Included inside WinterPass. The exterior meshes are authored in centimetres.
UStaticMesh* SaveExteriorMesh(const TCHAR* Name, FMeshDescription&& Description, UMaterialInterface* Surface,
                             const TCHAR* Folder = FinishFolder, FName Slot = TEXT("Exterior"))
{
 const FString Path = FString(Folder) + Name;
 auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
 if (!Mesh)
 {
  Mesh = NewObject<UStaticMesh>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
  Mesh->AddSourceModel();
  FAssetRegistryModule::AssetCreated(Mesh);
 }
 Mesh->GetStaticMaterials() = {FStaticMaterial(Surface, Slot)};
 Mesh->CreateMeshDescription(0, MoveTemp(Description));
 Mesh->CommitMeshDescription(0);
 auto& Settings = Mesh->GetSourceModel(0).BuildSettings;
 Settings.bGenerateLightmapUVs = false;
 Settings.bRecomputeNormals = true;
 Settings.bRecomputeTangents = true;
 Mesh->Build(false);
 Mesh->PostEditChange();
 SaveAsset(Mesh);
 return Mesh;
}

UMaterial* RidgeMaterial()
{
 auto* M = Material(TEXT("M_NearSnowRidge"), true);
 auto* Rock = Expression<UMaterialExpressionCustom>(M);
 Rock->OutputType = CMOT_Float3;
 Rock->Description = TEXT("Snow retention by slope with exposed bands on the rock faces");
 Rock->Code = TEXT(R"shader(
float3 weights = abs(Normal);
weights /= max(weights.x + weights.y + weights.z, 0.001);
float3 p = Position / 190.0;
float grain = Texture2DSample(Paint, PaintSampler, p.yz).r * weights.x +
              Texture2DSample(Paint, PaintSampler, p.xz).r * weights.y +
              Texture2DSample(Paint, PaintSampler, p.xy).r * weights.z;
float bands = sin(Position.z * 0.022 + Position.x * 0.009 + sin(Position.y * 0.022));
float snow = smoothstep(0.43, 0.86, Normal.z + 0.15 * bands);
float light = 0.32 + 0.68 * saturate(dot(Normal, normalize(float3(-0.58, -0.35, 0.72))));
float3 slab = lerp(float3(0.018, 0.025, 0.038), float3(0.08, 0.128, 0.166), snow);
return slab * (0.53 + 0.47 * grain) * light + float3(0.004, 0.014, 0.018);
)shader");
 Input(Rock, TEXT("Paint"), Texture(M, TEXT("/Game/Fab/Megascans/Surfaces/Fresh_Snow_ugkieimdy/Medium/T_ugkieimdy_2K_B")));
 Input(Rock, TEXT("Position"), Expression<UMaterialExpressionWorldPosition>(M));
 Input(Rock, TEXT("Normal"), Expression<UMaterialExpressionPixelNormalWS>(M));
 M->EmissiveColor.Connect(0, Rock);
 Finish(M);
 return M;
}

UStaticMesh* SnowRidge(UMaterial* Snow)
{
 constexpr int32 Side = 39;
 FMeshDescription Description;
 FStaticMeshAttributes Attributes(Description);
 Attributes.Register();
 auto Points = Attributes.GetVertexPositions();
 auto UV = Attributes.GetVertexInstanceUVs();
 UV.SetNumChannels(1);
 const auto Group = Description.CreatePolygonGroup();
 Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Exterior");
 TArray<FVertexInstanceID> Corners;
 Corners.Reserve(Side * Side);
 for (int32 Y = 0; Y < Side; ++Y)
 for (int32 X = 0; X < Side; ++X)
 {
  const double U = 2. * X / (Side - 1) - 1.;
  const double V = 2. * Y / (Side - 1) - 1.;
  const double Fold = .17 * FMath::Sin(4.7 * U) - .24 * U;
  const double Crest = FMath::Exp(-FMath::Square((U - .26) / .44)) * 680 +
                       FMath::Exp(-FMath::Square((U + .44) / .34)) * 400 + 130;
  const double Face = FMath::Exp(-FMath::Square((V - Fold) / .42));
  const double Noise = 43 * FMath::PerlinNoise2D(FVector2D(U * 6.2 + 11., V * 6.8)) +
                       23 * FMath::PerlinNoise2D(FVector2D(U * 13.1, V * 14.3 - 5.));
  const double Falloff = FMath::Clamp(4.5 * (1. - FMath::Max(FMath::Abs(U), FMath::Abs(V))), 0., 1.);
  const auto Vertex = Description.CreateVertex();
  Points[Vertex] = FVector3f(U * 970., V * 850., (Face * Crest + Noise) * Falloff);
  const auto Corner = Description.CreateVertexInstance(Vertex);
  UV.Set(Corner, 0, FVector2f(.5 * U + .5, .5 * V + .5));
  Corners.Add(Corner);
 }
 for (int32 Y = 0; Y < Side - 1; ++Y)
 for (int32 X = 0; X < Side - 1; ++X)
 {
  const int32 A = Y * Side + X, B = A + Side;
  const FVertexInstanceID Lower[] = {Corners[A], Corners[B], Corners[A + 1]};
  const FVertexInstanceID Upper[] = {Corners[A + 1], Corners[B], Corners[B + 1]};
  Description.CreateTriangle(Group, Lower);
  Description.CreateTriangle(Group, Upper);
 }
 return SaveExteriorMesh(TEXT("SM_NearSnowRidge"), MoveTemp(Description), Snow);
}

UStaticMesh* LargerDish(UMaterial* Metal)
{
 auto* Original = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/DishLatest/SM_DishLatestClean"));
 check(Original && Original->GetMeshDescription(0));
 auto Description = *Original->GetMeshDescription(0);
 FStaticMeshAttributes Attributes(Description);
 auto Points = Attributes.GetVertexPositions();
 for (auto Group : Description.PolygonGroups().GetElementIDs())
  Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Exterior");

 // The original source has separate welded islands for reflector rings, feed and support struts.
 // A single transform about the hinge keeps the feed aligned with the larger reflector.
 TMap<FVertexID, FVertexID> Parents;
 TMap<FIntVector, FVertexID> Welded;
 for (auto Vertex : Description.Vertices().GetElementIDs())
 {
  const FVector Point(Points[Vertex] * 10000.0f);
  const FIntVector Key(FMath::RoundToInt(Point.X), FMath::RoundToInt(Point.Y), FMath::RoundToInt(Point.Z));
  auto& First = Welded.FindOrAdd(Key, Vertex);
  Parents.Add(Vertex, First);
 }
 auto Root = [&](FVertexID Vertex)
 {
  while (Parents[Vertex] != Vertex)
  {
   Parents[Vertex] = Parents[Parents[Vertex]];
   Vertex = Parents[Vertex];
  }
  return Vertex;
 };
 for (auto Triangle : Description.Triangles().GetElementIDs())
 {
  const auto V = Description.GetTriangleVertices(Triangle);
  for (int32 I = 1; I < 3; ++I) Parents[Root(V[I])] = Root(V[0]);
 }
 TMap<FVertexID, FBox> Components;
 for (auto Vertex : Description.Vertices().GetElementIDs())
  Components.FindOrAdd(Root(Vertex), FBox(ForceInit)) += FVector(Points[Vertex]);

 const FVector Hinge(0, .25, 113.7);
 const FVector Axis = FVector(-.54, 0, .84).GetSafeNormal();
 int32 Enlarged = 0;
 for (auto Vertex : Description.Vertices().GetElementIDs())
 {
  const auto& Bounds = Components[Root(Vertex)];
  if (Bounds.Min.Z < 110 || Bounds.Max.Z < 133) continue;
  const FVector Offset = FVector(Points[Vertex]) - Hinge;
  const FVector Axial = (Offset | Axis) * Axis;
  Points[Vertex] = FVector3f(Hinge + 1.55 * (Offset - Axial) + 1.78 * Axial);
  ++Enlarged;
 }
 check(Enlarged > 1200 && Enlarged < Description.Vertices().Num());
 UE_LOG(LogTemp, Display, TEXT("WINTER DISH enlarged reflector/feed vertices=%d, reflector diameter about 8.5 m"), Enlarged);
 return SaveExteriorMesh(TEXT("SM_WinterDish"), MoveTemp(Description), Metal);
}
