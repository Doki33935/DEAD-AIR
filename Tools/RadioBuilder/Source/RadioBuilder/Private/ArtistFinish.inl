// Editor-only transfer of supplied UV0 onto the live meshes. The mesh positions,
// slots, pivots, collision and component transforms remain the source of gameplay.
namespace ArtistFinish {
struct FAtlasTriangle
{
 FVector Position[3];
 FVector2f UV[3];
};

FVector OriginalDeskPosition(FVector Local, const FTransform* TableTransform)
{
 if (!TableTransform) return Local;
 FVector P = TableTransform->TransformPosition(Local);
 if (P.Y < 373.82 && (FMath::Abs(P.Z - 83.238) < .025 || FMath::Abs(P.Z - 89.658) < .025))
 {
  P.X = 478.111797 + (P.X - 455.) * (555.14982 - 478.111797) / (555.14982 - 455.);
  P.Y = 277.447754 + (P.Y - 255.) * (373.753 - 277.447754) / (373.753 - 255.);
  return TableTransform->InverseTransformPosition(P);
 }
 return Local;
}

FIntVector Cell(const FVector& A, const FVector& B, const FVector& C)
{
 const FVector Centre = (A + B + C) * (1000. / 3.);
 return FIntVector(FMath::FloorToInt(Centre.X), FMath::FloorToInt(Centre.Y), FMath::FloorToInt(Centre.Z));
}

void ApplyUV(UStaticMesh* Mesh, const TCHAR* Name, const FTransform* TableTransform = nullptr,
             const FString& SourcePath = FString())
{
 auto* MD = Mesh->GetMeshDescription(0);
 check(MD);
 FStaticMeshAttributes Attributes(*MD);
 auto Positions = Attributes.GetVertexPositions();
 auto UV = Attributes.GetVertexInstanceUVs();
 const FString Path = SourcePath.IsEmpty()
  ? FPaths::ProjectSavedDir() / TEXT("WinterPass/Sources") / (FString(Name) + TEXT("Atlas.tsv"))
  : SourcePath;
 TArray<FString> Rows;
 check(FFileHelper::LoadFileToStringArray(Rows, *Path) && !Rows.IsEmpty());
 TArray<FAtlasTriangle> Source;
 FBox SourceBounds(ForceInit), DestinationBounds(ForceInit);
 for (const FString& Row : Rows)
 {
  TArray<FString> Values;
  Row.ParseIntoArray(Values, TEXT("\t"));
  check(Values.Num() == 15);
  auto& T = Source.AddDefaulted_GetRef();
  for (int32 Corner = 0; Corner < 3; ++Corner)
  {
   const int32 I = Corner * 5;
   T.Position[Corner] = FVector(FCString::Atod(*Values[I]), FCString::Atod(*Values[I+1]), FCString::Atod(*Values[I+2]));
   T.UV[Corner] = FVector2f(FCString::Atof(*Values[I+3]), FCString::Atof(*Values[I+4]));
   SourceBounds += T.Position[Corner];
  }
 }
 TMultiMap<FIntVector, int32> Cells;
 for (int32 I = 0; I < Source.Num(); ++I)
 {
  auto& P = Source[I].Position;
  for (FVector& Point : P) Point = (Point - SourceBounds.Min) / SourceBounds.GetSize();
  Cells.Add(Cell(P[0], P[1], P[2]), I);
 }
 TMap<FVertexID, FVector> Destination;
 for (auto Id : MD->Vertices().GetElementIDs())
 {
  const FVector P = OriginalDeskPosition(FVector(Positions[Id]), TableTransform);
  Destination.Add(Id, P);
  DestinationBounds += P;
 }
 for (auto& Entry : Destination) Entry.Value = (Entry.Value - DestinationBounds.Min) / DestinationBounds.GetSize();

 const int32 Axes[6][3] = {{0,1,2}, {1,0,2}, {0,2,1}, {1,2,0}, {2,0,1}, {2,1,0}};
 const int32 Permutations = FCString::Strcmp(Name, TEXT("Power")) == 0 ? 6 : 1;
 const int32 Flips = Permutations == 1 ? 1 : 8;
 TMap<FVertexInstanceID, FVector2f> Best;
 int32 BestTriangles = 0;
 double BestError = TNumericLimits<double>::Max();
 for (int32 Axis = 0; Axis < Permutations; ++Axis)
 for (int32 Flip = 0; Flip < Flips; ++Flip)
 {
  TMap<FVertexInstanceID, FVector2f> Result;
  int32 Matched = 0;
  double TotalError = 0;
  for (auto Tri : MD->Triangles().GetElementIDs())
  {
   const auto Corners = MD->GetTriangleVertexInstances(Tri);
   FVector Points[3];
   for (int32 C = 0; C < 3; ++C)
   {
    const FVector D = Destination.FindChecked(MD->GetVertexInstanceVertex(Corners[C]));
    for (int32 I = 0; I < 3; ++I)
     Points[C][I] = (Flip & (1 << I)) ? 1 - D[Axes[Axis][I]] : D[Axes[Axis][I]];
   }
   const auto Key = Cell(Points[0], Points[1], Points[2]);
   double Error = 3 * FMath::Square(.00035);
   const FAtlasTriangle* Match = nullptr;
   int32 Mapping[3] = {};
   for (int32 X = -1; X <= 1; ++X)
   for (int32 Y = -1; Y <= 1; ++Y)
   for (int32 Z = -1; Z <= 1; ++Z)
   {
    const FIntVector Neighbour = Key + FIntVector(X,Y,Z);
    for (auto It = Cells.CreateConstKeyIterator(Neighbour); It; ++It)
    {
     const auto& Candidate = Source[It.Value()];
     for (const auto& Order : Axes)
     {
      const double E = FVector::DistSquared(Points[0], Candidate.Position[Order[0]]) +
                       FVector::DistSquared(Points[1], Candidate.Position[Order[1]]) +
                       FVector::DistSquared(Points[2], Candidate.Position[Order[2]]);
      if (E >= Error) continue;
      Error = E;
      Match = &Candidate;
      FMemory::Memcpy(Mapping, Order, sizeof(Mapping));
     }
    }
   }
   if (!Match) continue;
   ++Matched;
   TotalError += Error;
   for (int32 C = 0; C < 3; ++C) Result.Add(Corners[C], Match->UV[Mapping[C]]);
  }
  if (Matched < BestTriangles || (Matched == BestTriangles && TotalError >= BestError)) continue;
  BestTriangles = Matched;
  BestError = TotalError;
  Best = MoveTemp(Result);
 }
 UE_LOG(LogTemp, Display, TEXT("ARTIST UV %s: %d / %d triangles"), Name, BestTriangles, MD->Triangles().Num());
 checkf(BestTriangles == MD->Triangles().Num(), TEXT("Incomplete UV0 transfer for %s"), Name);
 bool Changed = false;
 for (const auto& Entry : Best)
  if (!UV.Get(Entry.Key, 0).Equals(Entry.Value, .000001f))
  {
   UV.Set(Entry.Key, 0, Entry.Value);
   Changed = true;
  }
 if (!Changed) return;
 Mesh->CommitMeshDescription(0);
 auto& Settings = Mesh->GetSourceModel(0).BuildSettings;
 Settings.bRecomputeTangents = true;
 Settings.bUseFullPrecisionUVs = true;
 Mesh->Build(false);
 Mesh->PostEditChange();
 DeskControlsFinish::SaveAsset(Mesh);
}
}
