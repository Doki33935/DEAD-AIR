namespace StationDishAim {
using namespace StoryPilot;

const FVector Hinge(0, .25, 113.7);
const FVector ReflectorNormal(-.54, 0, .84);
const FVector StationWindow(450, 330, 150);

TPair<UStaticMesh*, UStaticMesh*> SplitDish(UStaticMesh& Source)
{
 const auto& Mesh = *Source.GetMeshDescription(0);
 auto VertexPositions = Mesh.GetVertexPositions();
 TMap<FIntVector, FVertexID> Welded;
 TMap<FVertexID, FVertexID> Parents;
 for (auto Vertex : Mesh.Vertices().GetElementIDs())
 {
  const auto P = VertexPositions[Vertex] * 10000.f;
  const FIntVector Key(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z));
  Parents.Add(Vertex, Welded.FindOrAdd(Key, Vertex));
 }
 auto Find = [&](FVertexID Vertex)
 {
  while (Parents[Vertex] != Vertex)
  {
   Parents[Vertex] = Parents[Parents[Vertex]];
   Vertex = Parents[Vertex];
  }
  return Vertex;
 };
 for (auto Triangle : Mesh.Triangles().GetElementIDs())
 {
  const auto Corners = Mesh.GetTriangleVertices(Triangle);
  for (int32 I = 1; I < Corners.Num(); ++I) Parents[Find(Corners[I])] = Find(Corners[0]);
 }

 // Undo the reflector enlargement for the island classification only. The geometry
 // and the artist's atlas UVs are retained at their actual in-game size.
 const auto Normal = ReflectorNormal.GetSafeNormal();
 TMap<FVertexID, FBox> SourceBounds;
 for (auto Vertex : Mesh.Vertices().GetElementIDs())
 {
  const auto Offset = FVector(VertexPositions[Vertex]) - Hinge;
  const auto Axial = (Offset | Normal) * Normal;
  SourceBounds.FindOrAdd(Find(Vertex), FBox(ForceInit)) += Hinge + (Offset - Axial) / 1.55 + Axial / 1.78;
 }
 TArray<FTriangleID> KeepFixed, KeepMoving;
 for (auto Triangle : Mesh.Triangles().GetElementIDs())
 {
  const auto& Bounds = SourceBounds[Find(Mesh.GetTriangleVertices(Triangle)[0])];
  if (Bounds.Min.Z >= 109.99 && Bounds.Max.Z >= 132.99) KeepMoving.Add(Triangle);
  else KeepFixed.Add(Triangle);
 }
 check(KeepFixed.Num() > 100 && KeepMoving.Num() > 100);

 auto Build = [&](const TCHAR* Name, const TArray<FTriangleID>& Remove, const FVector& Pivot)
 {
  auto Part = Mesh;
  Part.DeleteTriangles(Remove);
  auto Vertices = Part.GetVertexPositions();
  for (auto Vertex : Part.Vertices().GetElementIDs()) Vertices[Vertex] -= FVector3f(Pivot);
  FElementIDRemappings Remap;
  Part.Compact(Remap);
  return WinterPass::SaveExteriorMesh(Name, MoveTemp(Part), Source.GetMaterial(0), TEXT("/Game/RoomArt/Winter/"),
   Source.GetStaticMaterials()[0].MaterialSlotName);
 };
 return {Build(TEXT("SM_DishPedestal"), KeepMoving, FVector::ZeroVector), Build(TEXT("SM_DishReflector"), KeepFixed, Hinge)};
}

void Apply()
{
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 if (StationBuild::SCS(Scene, TEXT("DishReflector"))) return;
 auto* Source = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/Winter/SM_WinterDish"));
 check(Source && Source->GetMeshDescription(0));
 auto Meshes = SplitDish(*Source);
 auto* Root = StationBuild::SCS(Scene, TEXT("SceneRoot"));
 check(Root);
 for (const auto& Part : {TPair<const TCHAR*, UStaticMesh*>(TEXT("DishPedestal"), Meshes.Key), {TEXT("DishReflector"), Meshes.Value}})
 {
  auto* Node = TerminalIntegration::Part(Scene, Root, Part.Key, UStaticMeshComponent::StaticClass());
  auto* Component = CastChecked<UStaticMeshComponent>(Node->ComponentTemplate);
  Component->SetStaticMesh(Part.Value);
  Component->SetMobility(EComponentMobility::Movable);
  Component->SetVisibility(false);
  Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 }
 Compile(Scene);

 auto* G = Graph(Scene, TEXT("BindSet"));
 TArray<UEdGraphNode*> Candidates;
 auto Remove = [&](UEdGraphNode* Node)
 {
  for (auto* Pin : Node->Pins)
   if (Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
    for (auto* Link : Pin->LinkedTo) Candidates.Add(Link->GetOwningNode());
  FBlueprintEditorUtils::RemoveNode(Scene, Node, true);
 };
 Remove(LatestShiftIntegration::FindStore(G, TEXT("InitialDish")));
 Remove(LatestShiftIntegration::FindStore(G, TEXT("FinalDish")));
 for (int32 I = 0; I < Candidates.Num(); ++I)
 {
  auto* Node = Candidates[I];
  if (G->Nodes.Contains(Node) && !Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin)
   { return Pin->Direction == EGPD_Output && Pin->LinkedTo.Num() > 0; }))
   Remove(Node);
 }
 // The box binding and the authored actor search remain intact. Rotation targets
 // are computed only from the actual dish placement when its finale turn starts.
 UEdGraphPin* Exec = nullptr;
 G = Reset(Scene, TEXT("StartDishTurn"), Exec);
 auto* Dish = V(G, TEXT("Dish"));
 Exec = Pin(Branch(G, Exec, Valid(G, Dish)), TEXT("then"));
 auto* Original = Ext(G, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"), Dish);
 auto* World = StoryFinale::Arg(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"), Original);
 auto* HingeWorld = Call(G, UKismetMathLibrary::StaticClass(), TEXT("TransformLocation"));
 Link(World, Pin(HingeWorld, TEXT("T")));
 Link(Vec(G, Hinge.X, Hinge.Y, Hinge.Z), Pin(HingeWorld, TEXT("Location")));
 auto* WorldLocation = Pin(HingeWorld, TEXT("ReturnValue"));
 auto* BreakWorld = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakTransform"));
 Link(World, Pin(BreakWorld, TEXT("InTransform")));
 auto* Rot = Pin(BreakWorld, TEXT("Rotation"));
 auto* Scale = Pin(BreakWorld, TEXT("Scale"));
 auto* PivotTransform = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
 Link(WorldLocation, Pin(PivotTransform, TEXT("Location")));
 Link(Rot, Pin(PivotTransform, TEXT("Rotation")));
 Link(Scale, Pin(PivotTransform, TEXT("Scale")));
 auto* Surface = StoryFinale::Arg(G, UPrimitiveComponent::StaticClass(), TEXT("GetMaterial"), Original);
 for (const auto& Part : {TPair<const TCHAR*, UEdGraphPin*>(TEXT("DishPedestal"), World),
   {TEXT("DishReflector"), Pin(PivotTransform, TEXT("ReturnValue"))}})
 {
  auto* Component = V(G, Part.Key);
  Link(Part.Value, Pin(Flow(G, Exec, USceneComponent::StaticClass(), TEXT("K2_SetWorldTransform"), Component), TEXT("NewTransform")));
  Link(Surface, Pin(Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetMaterial"), Component), TEXT("Material")));
  Def(Flow(G, Exec, USceneComponent::StaticClass(), TEXT("SetVisibility"), Component), TEXT("bNewVisibility"), TEXT("true"));
 }
 Def(Flow(G, Exec, USceneComponent::StaticClass(), TEXT("SetVisibility"), Original), TEXT("bNewVisibility"), TEXT("false"));
 Assign(G, Exec, TEXT("InitialDish"), Rot);
 auto* Aim = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"));
 Link(WorldLocation, Pin(Aim, TEXT("Start")));
 Link(Vec(G, StationWindow.X, StationWindow.Y, StationWindow.Z), Pin(Aim, TEXT("Target")));
 auto* Target = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakRotator"));
 Link(Pin(Aim, TEXT("ReturnValue")), Pin(Target, TEXT("InRot")));
 auto* LocalAxis = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_VectorToRotator"));
 auto* Axis = Vec(G, ReflectorNormal.X, ReflectorNormal.Y, ReflectorNormal.Z);
 Link(Op(G, TEXT("Multiply_VectorVector"), Axis, Scale), Pin(LocalAxis, TEXT("InVec")));
 auto* Local = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakRotator"));
 Link(Pin(LocalAxis, TEXT("ReturnValue")), Pin(Local, TEXT("InRot")));
 auto* Rotation = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"));
 Link(Op(G, TEXT("Add_DoubleDouble"), Pin(Target, TEXT("Yaw")), nullptr, TEXT("180")), Pin(Rotation, TEXT("Yaw")));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Pin(Local, TEXT("Pitch")), Pin(Target, TEXT("Pitch"))), Pin(Rotation, TEXT("Pitch")));
 Assign(G, Exec, TEXT("FinalDish"), Pin(Rotation, TEXT("ReturnValue")));
 Assign(G, Exec, TEXT("DishStarted"), WorldSeconds(G));
 Def(Flow(G, Exec, AActor::StaticClass(), TEXT("SetActorTickEnabled"), Self(G)), TEXT("bEnabled"), TEXT("true"));
 StoryFinale::Spatial(G, Exec, TEXT("DishTurn"), Vec(G, 550, 370, 160));

 G = Graph(Scene, TEXT("AnimateDish"));
 auto* Old = LatestShiftIntegration::FindCall(G, TEXT("K2_SetActorRotation"));
 Exec = UnlinkInput(Pin(Old, TEXT("execute")));
 auto* NewAngle = UnlinkInput(Pin(Old, TEXT("NewRotation")));
 const auto Ends = Pin(Old, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(Scene, Old, true);
 auto* Apply = Flow(G, Exec, USceneComponent::StaticClass(), TEXT("K2_SetWorldRotation"), V(G, TEXT("DishReflector")));
 Link(NewAngle, Pin(Apply, TEXT("NewRotation")));
 for (auto* End : Ends) Link(Exec, End);
 for (const auto* Name : {TEXT("BindSet"), TEXT("StartDishTurn"), TEXT("AnimateDish")})
  BlueprintReadability::Layout(*Graph(Scene, Name), true);
 Compile(Scene);
 Save(Scene);
 UE_LOG(LogTemp, Display, TEXT("STATION DISH AIM COMPLETE"));
}
}
