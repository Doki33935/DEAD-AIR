namespace StoryFinale {
using namespace StoryPilot;

UEdGraphPin* Arg(UEdGraph* G, UClass* Class, const TCHAR* Function, UEdGraphPin* Target, const TCHAR* Output = TEXT("ReturnValue"))
{
 auto* Node = Call(G, Class, Function);
 if (Target) Link(Target, Pin(Node, TEXT("self")));
 return Pin(Node, Output);
}

void Timer(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Next, const TCHAR* Seconds, UEdGraphPin* Object = nullptr)
{
 auto* Node = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 Link(Object ? Object : Self(G), Pin(Node, TEXT("Object")));
 Def(Node, TEXT("FunctionName"), Next);
 Def(Node, TEXT("Time"), Seconds);
}

void SetShown(UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Widget, bool Show)
{
 Def(Flow(G, Exec, UWidget::StaticClass(), TEXT("SetVisibility"), Widget), TEXT("InVisibility"),
  Show ? TEXT("Visible") : TEXT("Collapsed"));
}

UEdGraphPin* IsAsset(UEdGraph* G, UEdGraphPin* Value, UObject* Asset)
{
 auto* Node = Call(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"));
 Link(Value, Pin(Node, TEXT("A")));
 Pin(Node, TEXT("B"))->DefaultObject = Asset;
 return Pin(Node, TEXT("ReturnValue"));
}

void Spatial(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Name, UEdGraphPin* Place)
{
 auto* Attenuation = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/SA_FinaleWindow"));
 if (!Attenuation)
 {
  Attenuation = NewObject<USoundAttenuation>(CreatePackage(TEXT("/Game/Story/SA_FinaleWindow")), TEXT("SA_FinaleWindow"), RF_Public | RF_Standalone);
  Attenuation->Attenuation.bSpatialize = true;
  Attenuation->Attenuation.AttenuationShapeExtents = FVector(160, 0, 0);
  Attenuation->Attenuation.FalloffDistance = 550;
  FAssetRegistryModule::AssetCreated(Attenuation);
  Save(Attenuation);
 }
 auto* Play = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"));
 Pin(Play, TEXT("Sound"))->DefaultObject = Sound(Name);
 Pin(Play, TEXT("AttenuationSettings"))->DefaultObject = Attenuation;
 Link(Place, Pin(Play, TEXT("Location")));
}

void FrameCamera(UBlueprint* Scene, const TCHAR* Name, const FVector& Location, const FRotator& Rotation, float FOV)
{
 auto* View = CastChecked<UChildActorComponent>(Scene->SimpleConstructionScript->FindSCSNode(Name)->ComponentTemplate);
 if (!View->GetChildActorClass()) View->SetChildActorClass(ACameraActor::StaticClass());
 View->SetRelativeLocationAndRotation(Location, Rotation);
 CastChecked<ACameraActor>(View->GetChildActorTemplate())->GetCameraComponent()->SetFieldOfView(FOV);
}

void FrameWindows(UBlueprint* Scene)
{
 FrameCamera(Scene, TEXT("InspectorView"), FVector(527, 394, 170), FRotator(0,5,0), 65);
 FrameCamera(Scene, TEXT("DishView"), FVector(534, 385, 160), FRotator(11,28,0), 61);

 auto* Surface = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Ending/M_InspectorSilhouette"));
 check(Surface);
 if (!Surface->TwoSided)
 {
  Surface->TwoSided = true;
  Surface->PostEditChange();
  Save(Surface);
 }
 auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/Ending/SM_InspectorCard"));
 if (!Plane)
 {
  FMeshDescription Description;
  FStaticMeshAttributes Attributes(Description);
  Attributes.Register();
  auto Positions = Attributes.GetVertexPositions();
  auto UV = Attributes.GetVertexInstanceUVs();
  const auto Group = Description.CreatePolygonGroup();
  Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Silhouette");
  const FVector3f Corners[] = {{0,-90,-90}, {0,90,-90}, {0,90,90}, {0,-90,90}};
  const FVector2f Coordinates[] = {{0,1}, {1,1}, {1,0}, {0,0}};
  FVertexInstanceID Vertices[4];
  for (int32 Index = 0; Index < 4; ++Index)
  {
   const auto Vertex = Description.CreateVertex();
   Positions[Vertex] = Corners[Index];
   Vertices[Index] = Description.CreateVertexInstance(Vertex);
   UV.Set(Vertices[Index], 0, Coordinates[Index]);
  }
  const FVertexInstanceID First[] = {Vertices[0], Vertices[1], Vertices[2]};
  const FVertexInstanceID Second[] = {Vertices[0], Vertices[2], Vertices[3]};
  Description.CreateTriangle(Group, First);
  Description.CreateTriangle(Group, Second);
  Plane = WinterPass::SaveExteriorMesh(TEXT("SM_InspectorCard"), MoveTemp(Description), Surface, TEXT("/Game/RoomArt/Ending/"), TEXT("Silhouette"));
 }
 auto Component = [&](const TCHAR* Name) { return Scene->SimpleConstructionScript->FindSCSNode(Name)->ComponentTemplate; };
 auto* Person = CastChecked<UStaticMeshComponent>(Component(TEXT("Inspector")));
 Person->SetStaticMesh(Plane);
 Person->SetMaterial(0, Surface);
 const auto* Portrait = LoadObject<UTexture2D>(nullptr, TEXT("/Game/RoomArt/Ending/T_InspectorSilhouette"));
 check(Portrait && Portrait->Source.GetSizeY() > 0);
 const double Aspect = double(Portrait->Source.GetSizeX()) / Portrait->Source.GetSizeY();
 Person->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(735,412,151), FVector(1,Aspect,1)));
 CastChecked<USceneComponent>(Component(TEXT("TorchFill")))->SetRelativeLocation(FVector(605,425,157));
 auto* Lens = CastChecked<UStaticMeshComponent>(Component(TEXT("TorchLens")));
 Lens->SetRelativeLocation(FVector(729,434,150));
 auto* Glow = CastChecked<UMaterial>(Lens->GetMaterial(0));
 float Power = 0;
 if (Glow->GetScalarParameterDefaultValue(FName(TEXT("Powered")), Power) && Power != 1.6f)
 {
  Glow->SetScalarParameterValueEditorOnly(FName(TEXT("Powered")), 1.6f);
  Glow->PostEditChange();
  Save(Glow);
 }
}

UBlueprint* MakeScene()
{
 auto* Scene = InteractionRefactor::Make(TEXT("BP_FinaleScene"), AActor::StaticClass());
 auto* Root = StationBuild::Part(Scene, nullptr, TEXT("SceneRoot"), USceneComponent::StaticClass());
 for (const auto* Name : {TEXT("BoxView"), TEXT("InspectorView"), TEXT("DishView")})
  StationBuild::Part(Scene, Root, Name, UChildActorComponent::StaticClass());
 FrameCamera(Scene, TEXT("BoxView"), FVector(165, 151, 58), FRotator(-17,-133,0), 54);

 auto* Hit = CastChecked<UBoxComponent>(StationBuild::Part(Scene, Root, TEXT("BoxHit"), UBoxComponent::StaticClass())->ComponentTemplate);
 Hit->InitBoxExtent(FVector(1));
 Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
 Hit->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
 Hit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Hit->SetGenerateOverlapEvents(false);
 auto* Person = CastChecked<UStaticMeshComponent>(StationBuild::Part(Scene, Root, TEXT("Inspector"), UStaticMeshComponent::StaticClass())->ComponentTemplate);
 Person->SetVisibility(false);
 Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Person->SetCastShadow(false);
 auto* Lamp = CastChecked<UPointLightComponent>(StationBuild::Part(Scene, Root, TEXT("TorchFill"), UPointLightComponent::StaticClass())->ComponentTemplate);
 Lamp->SetMobility(EComponentMobility::Movable);
 Lamp->SetIntensityUnits(ELightUnits::Candelas);
 Lamp->SetIntensity(.48);
 Lamp->SetLightColor(FLinearColor(.55,.70,1.0));
 Lamp->SetAttenuationRadius(175);
 Lamp->SetCastShadows(false);
 Lamp->SetVisibility(false);
 auto* Lens = CastChecked<UStaticMeshComponent>(StationBuild::Part(Scene, Root, TEXT("TorchLens"), UStaticMeshComponent::StaticClass())->ComponentTemplate);
 Lens->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
 Lens->SetMaterial(0, TerminalIntegration::FlatMaterial(TEXT("M_InspectorTorch"), FLinearColor(.43,.66,1.0), true));
 Lens->SetRelativeScale3D(FVector(.029));
 Lens->SetVisibility(false);
 Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 FrameWindows(Scene);

 for (const auto* Field : {TEXT("Box"), TEXT("Dish")})
  Variable(Scene, Field, Type(UEdGraphSchema_K2::PC_Object, AStaticMeshActor::StaticClass()), TEXT("None"));
 for (const auto* Field : {TEXT("InitialDish"), TEXT("FinalDish")})
  Variable(Scene, Field, Type(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FRotator>::Get()));
 Variable(Scene, TEXT("DishStarted"), StationBuild::Real(), TEXT("0"));
 Variable(Scene, TEXT("BoxAvailable"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 auto* Contract = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BPI_Instrument"));
 Compile(Scene);
 check(FBlueprintEditorUtils::ImplementNewInterface(Scene, Contract->GeneratedClass->GetFName()));
 Declare(Scene, {TEXT("BindSet"), TEXT("StartDishTurn"), TEXT("AnimateDish")});
 return Scene;
}

void SceneGeometry(UBlueprint* Scene)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Scene, TEXT("BindSet"), Exec);
 auto* All = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"));
 Pin(All, TEXT("ActorClass"))->DefaultObject = AStaticMeshActor::StaticClass();
 auto* Walk = InteractionRefactor::Each(G, Exec, Pin(All, TEXT("OutActors")));
 auto* Static = MenuBuild::Cast(G, AStaticMeshActor::StaticClass(), Pin(Walk, TEXT("Array Element")))->GetCastResultPin();
 auto* Component = Ext(G, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"), Static);
 auto* Mesh = Ext(G, UStaticMeshComponent::StaticClass(), TEXT("StaticMesh"), Component);
 auto* IsBox = Branch(G, Pin(Walk, TEXT("LoopBody")), IsAsset(G, Mesh, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/ArtistFinish/SM_Box07"))));
 Exec = Pin(IsBox, TEXT("then"));
 Assign(G, Exec, TEXT("Box"), Static);
 Assign(G, Exec, TEXT("BoxAvailable"), nullptr, TEXT("true"));
 auto* Bounds = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("GetComponentBounds"));
 Link(Component, Pin(Bounds, TEXT("Component")));
 auto* Origin = Pin(Bounds, TEXT("Origin"));
 auto* Move = Flow(G, Exec, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), V(G, TEXT("BoxHit")));
 Link(Origin, Pin(Move, TEXT("NewLocation")));
 auto* Size = Flow(G, Exec, UBoxComponent::StaticClass(), TEXT("SetBoxExtent"), V(G, TEXT("BoxHit")));
 Link(Op(G, TEXT("Add_VectorVector"), Pin(Bounds, TEXT("BoxExtent")), Vec(G, 3, 3, 2)), Pin(Size, TEXT("InBoxExtent")));
 auto* Eye = Op(G, TEXT("Add_VectorVector"), Origin, Vec(G, 92, 92, 46));
 auto* Look = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"));
 Link(Eye, Pin(Look, TEXT("Start")));
 Link(Origin, Pin(Look, TEXT("Target")));
 auto* Camera = Flow(G, Exec, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocationAndRotation"), V(G, TEXT("BoxView")));
 Link(Eye, Pin(Camera, TEXT("NewLocation")));
 Link(Pin(Look, TEXT("ReturnValue")), Pin(Camera, TEXT("NewRotation")));

 Exec = Pin(Branch(G, Pin(IsBox, TEXT("else")), IsAsset(G, Mesh, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/Winter/SM_WinterDish")))), TEXT("then"));
 Assign(G, Exec, TEXT("Dish"), Static);
 Assign(G, Exec, TEXT("InitialDish"), Arg(G, AActor::StaticClass(), TEXT("K2_GetActorRotation"), Static));
 auto* Aim = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"));
 Link(Arg(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), Static), Pin(Aim, TEXT("Start")));
 Link(Vec(G, 450, 330, 150), Pin(Aim, TEXT("Target")));
 auto* Break = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakRotator"));
 Link(Pin(Aim, TEXT("ReturnValue")), Pin(Break, TEXT("InRot")));
 auto* Upright = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"));
 Link(Op(G, TEXT("Add_DoubleDouble"), Pin(Break, TEXT("Yaw")), nullptr, TEXT("180")), Pin(Upright, TEXT("Yaw")));
 Assign(G, Exec, TEXT("FinalDish"), Pin(Upright, TEXT("ReturnValue")));

 G = Reset(Scene, TEXT("StartDishTurn"), Exec);
 auto* Dish = V(G, TEXT("Dish"));
 Exec = Pin(Branch(G, Exec, Valid(G, Dish)), TEXT("then"));
 auto* Moveable = Flow(G, Exec, USceneComponent::StaticClass(), TEXT("SetMobility"),
  Ext(G, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"), Dish));
 Def(Moveable, TEXT("NewMobility"), TEXT("Movable"));
 Assign(G, Exec, TEXT("DishStarted"), WorldSeconds(G));
 Def(Flow(G, Exec, AActor::StaticClass(), TEXT("SetActorTickEnabled"), Self(G)), TEXT("bEnabled"), TEXT("true"));
 Spatial(G, Exec, TEXT("DishTurn"), Vec(G, 550, 370, 160));

 G = Reset(Scene, TEXT("AnimateDish"), Exec);
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("DishStarted")));
 auto* Progress = Clamp(G, Op(G, TEXT("Divide_DoubleDouble"), Elapsed, nullptr, TEXT("8.2")), TEXT("0"), TEXT("1"));
 auto* ProgressSquared = Op(G, TEXT("Multiply_DoubleDouble"), Progress, Progress);
 auto* Twice = Op(G, TEXT("Multiply_DoubleDouble"), Progress, nullptr, TEXT("2"));
 auto* Ease = Op(G, TEXT("Multiply_DoubleDouble"), ProgressSquared, Op(G, TEXT("Subtract_DoubleDouble"), Scalar(G, TEXT("3")), Twice));
 auto* Lean = Call(G, UKismetMathLibrary::StaticClass(), TEXT("RLerp"));
 Link(V(G, TEXT("InitialDish")), Pin(Lean, TEXT("A")));
 Link(V(G, TEXT("FinalDish")), Pin(Lean, TEXT("B")));
 Link(Ease, Pin(Lean, TEXT("Alpha")));
 Def(Lean, TEXT("bShortestPath"), TEXT("true"));
 auto* Rotation = Flow(G, Exec, AActor::StaticClass(), TEXT("K2_SetActorRotation"), V(G, TEXT("Dish")));
 Link(Pin(Lean, TEXT("ReturnValue")), Pin(Rotation, TEXT("NewRotation")));
 Def(Rotation, TEXT("bTeleportPhysics"), TEXT("true"));
 Exec = Pin(Branch(G, Exec, Op(G, TEXT("GreaterEqual_DoubleDouble"), Progress, nullptr, TEXT("1"))), TEXT("then"));
 Def(Flow(G, Exec, AActor::StaticClass(), TEXT("SetActorTickEnabled"), Self(G)), TEXT("bEnabled"), TEXT("false"));

 G = Events(Scene);
 Exec = Pin(Event(G, AActor::StaticClass(), TEXT("ReceiveTick")), TEXT("then"));
 Invoke(Scene, G, Exec, TEXT("AnimateDish"));
 Compile(Scene);
 auto* Defaults = CastChecked<AActor>(Scene->GeneratedClass->GetDefaultObject());
 Defaults->PrimaryActorTick.bCanEverTick = true;
 Defaults->PrimaryActorTick.bStartWithTickEnabled = false;
}

}
