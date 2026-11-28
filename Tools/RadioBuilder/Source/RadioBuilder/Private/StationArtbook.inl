// Editor-only capture of the shipped models and a real cassette insertion in PIE.
namespace StationArtbook {
using namespace MenuVerify;

struct FProduct
{
 FString Filename;
 FBox Bounds = FBox(ForceInit);
 FVector Face = FVector(1, -1, 0).GetSafeNormal();
};

AStaticMeshActor* CopyMesh(UWorld* W, FProduct& Product, UStaticMeshComponent* Source, const FVector& Offset)
{
 if (!Source || !Source->IsVisible() || !Source->GetStaticMesh()) return nullptr;
 auto* Actor = W->SpawnActor<AStaticMeshActor>();
 auto* Mesh = Actor->GetStaticMeshComponent();
 Mesh->SetMobility(EComponentMobility::Movable);
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Mesh->SetStaticMesh(Source->GetStaticMesh());
 for (int Index = 0; Index < Source->GetNumMaterials(); ++Index)
  Mesh->SetMaterial(Index, Source->GetMaterial(Index));
 FTransform Pose = Source->GetComponentTransform();
 Pose.AddToTranslation(Offset);
 Actor->SetActorTransform(Pose);
 Product.Bounds += Source->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
 return Actor;
}

FProduct Stage(UWorld* W, const TCHAR* Name, AActor* Actor, const FVector& Position, UStaticMeshComponent* Extra = nullptr)
{
 FProduct Product;
 Product.Filename = Name;
 if (!Actor) return Product;
 const auto Placement = Position - Actor->GetActorLocation();
 TArray<UStaticMeshComponent*> Parts;
 TArray<AStaticMeshActor*> Copies;
 Actor->GetComponents(Parts);
 for (auto* Source : Parts)
  if (auto* Copy = CopyMesh(W, Product, Source, Placement)) Copies.Add(Copy);
 if (auto* Copy = CopyMesh(W, Product, Extra, Placement)) Copies.Add(Copy);
 if (!Product.Bounds.IsValid) return Product;
 auto* View = FindFProperty<FObjectProperty>(Actor->GetClass(), TEXT("InteractionView"));
 if (auto* Mount = View ? Cast<USceneComponent>(View->GetObjectPropertyValue_InContainer(Actor)) : nullptr)
 {
  auto Face = Mount->GetComponentLocation() - (Product.Bounds.GetCenter() - Placement);
  Face.Z = 0;
  Product.Face = Face.GetSafeNormal();
 }
 const auto OriginalCenter = Product.Bounds.GetCenter();
 const double Size = 40.;
 const double Scale = Size / Product.Bounds.GetExtent().Size();
 const auto Center = Position;
 Product.Bounds = FBox::BuildAABB(Center, Product.Bounds.GetExtent() * Scale);
 for (auto* Copy : Copies)
 {
  Copy->SetActorLocation(Center + (Copy->GetActorLocation() - OriginalCenter) * Scale);
  Copy->SetActorScale3D(Copy->GetActorScale3D() * Scale);
 }
 auto* Backdrop = W->SpawnActor<AStaticMeshActor>();
 auto* Floor = Backdrop->GetStaticMeshComponent();
 Floor->SetMobility(EComponentMobility::Movable);
 Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
 auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
 auto* Charcoal = UMaterialInstanceDynamic::Create(Base, Floor);
 Charcoal->SetVectorParameterValue(TEXT("Color"), FLinearColor(.025, .034, .047));
 Floor->SetMaterial(0, Charcoal);
 Backdrop->SetActorLocation(FVector(Center.X, Center.Y, Product.Bounds.Min.Z - 5.25));
 Backdrop->SetActorScale3D(FVector(60., 60., .1));
 const auto Right = FVector::CrossProduct(FVector::UpVector, Product.Face);
 const FVector LightLocations[] = {
  Center + Size * (Product.Face * 1.8 + Right * .9 + FVector(0, 0, 2.1)),
  Center + Size * (Product.Face * 1.7 - Right * 1.9 + FVector(0, 0, 1.2)),
  Center + Size * (-Product.Face * 1.7 + Right * .6 + FVector(0, 0, 2.0))
 };
 const float Temperatures[] = {4300, 6900, 5400};
 const double Strengths[] = {2.1, 1.05, 1.8};
 for (int I = 0; I < 3; ++I)
 {
  auto* Light = W->SpawnActor<APointLight>(LightLocations[I], FRotator::ZeroRotator);
  auto* Source = CastChecked<UPointLightComponent>(Light->GetLightComponent());
  Source->SetIntensityUnits(ELightUnits::Candelas);
  Source->SetIntensity(Strengths[I]);
  Source->SetAttenuationRadius(Size * 10.);
  Source->SetSourceRadius(Size * .27);
  Source->SetUseTemperature(true);
  Source->SetTemperature(Temperatures[I]);
  Source->SetCastShadows(I == 0);
 }
 return Product;
}

void Frame(ACameraActor* Camera, FVector Eye, FVector Focus, float FOV)
{
 Camera->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
 auto* Lens = Camera->GetCameraComponent();
 Lens->bConstrainAspectRatio = false;
 Lens->SetFieldOfView(FOV);
}

bool Tick()
{
 static const auto Started = FPlatformTime::Seconds();
 static int StageId = -1;
 static double Ready = 0, MotionStart = 0;
 static TWeakObjectPtr<ACameraActor> Camera;
 static TArray<FProduct> Products;
 const double Now = FPlatformTime::Seconds();
 if (StageId == 99)
 {
  if (GEditor->PlayWorld) return true;
  FPlatformMisc::RequestExit(false);
  return false;
 }
 if (Now > Started + 240)
 {
  UE_LOG(LogTemp, Error, TEXT("ARTBOOK capture timed out at stage %d"), StageId);
  FPlatformMisc::RequestExitWithStatus(false, 1);
  return false;
 }
 if (StageId == -1)
 {
  GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;
  FRequestPlaySessionParams Session;
  Session.GlobalMapOverride = TEXT("/Game/StationIntegration/StationIntegrationMap");
  auto* Settings = DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
  Settings->AddToRoot();
  Settings->NewWindowWidth = 1920;
  Settings->NewWindowHeight = 1080;
  Session.EditorPlaySettings = Settings;
  GEditor->RequestPlaySession(Session);
  StageId = 0;
  return true;
 }
 UWorld* W = GEditor->PlayWorld;
 if (!W || Now < Ready || W->GetTimeSeconds() < 2.6f ||
     (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())) return true;
 auto* Rig = InteractionAccess::Find(W, TEXT("BP_DeskWorkstationRig_C"));
 auto* Deck = InteractionAccess::Find(W, TEXT("BP_TapeDeckIntegrated_C"));
 auto* Radio = InteractionAccess::Find(W, TEXT("BP_RadioIntegrated_C"));
 auto* CRT = InteractionAccess::Find(W, TEXT("BP_Monitor_C"));
 auto* Manager = InteractionAccess::Find(W, TEXT("BP_MenuManager_C"));
 auto* PC = UGameplayStatics::GetPlayerController(W, 0);
 if (!Rig || !Deck || !Radio || !CRT || !Manager || !PC) return true;
 auto* Tape = Cast<AActor>(Obj(Deck, TEXT("CassetteReference")));
 if (!Tape) return true;
 const auto Output = FPaths::ProjectSavedDir() / TEXT("StationArtbook");
 auto Shot = [&](const FString& Name)
 {
  IFileManager::Get().MakeDirectory(*Output, true);
  FScreenshotRequest::RequestScreenshot(Output / (Name + TEXT(".png")), false, false);
  UE_LOG(LogTemp, Display, TEXT("ARTBOOK capture %s"), *Name);
 };
 const auto Focus = [&](FVector Eye, FVector Aim, float FOV)
 {
  Frame(Camera.Get(), Eye, Aim, FOV);
  PC->SetViewTarget(Camera.Get());
 };
 auto Click = [](AActor* Object, const TCHAR* Name)
 {
  auto* Shape = CastChecked<UPrimitiveComponent>(Obj(Object, Name));
  Shape->OnClicked.Broadcast(Shape, EKeys::LeftMouseButton);
 };
 if (StageId == 0)
 {
  if (DismissStoryIntro(Manager)) return true;
  if (auto* UI = Cast<UUserWidget>(Obj(Manager, TEXT("View")))) UI->SetVisibility(ESlateVisibility::Collapsed);
  if (auto* UI = Cast<UUserWidget>(Obj(PC, TEXT("View")))) UI->SetVisibility(ESlateVisibility::Collapsed);
  PC->bEnableClickEvents = false;
  if (auto* Body = Cast<UStaticMeshComponent>(Obj(Rig, TEXT("SeatedOperator")))) Body->SetVisibility(false);
  Bool(Radio, TEXT("Powered"), true);
  Run(Radio, TEXT("RefreshReception"));
  Run(Radio, TEXT("UpdatePresentation"));
  Bool(CRT, TEXT("Powered"), true);
  Run(CRT, TEXT("ApplyPowerState"));
  Camera = W->SpawnActor<ACameraActor>();
  Focus({251, 232, 157}, {505, 365, 123}, 82);
 }
 else if (StageId == 1)
 {
  Shot(TEXT("03-01-room-window"));
 }
 else if (StageId == 2)
 {
  Focus({330, 257, 163}, {490, 365, 108}, 84);
 }
 else if (StageId == 3)
 {
  Shot(TEXT("03-02-workbench"));
 }
 else if (StageId == 4)
 {
  Focus({320, 220, 157}, {72, 80, 103}, 68);
 }
 else if (StageId == 5)
 {
  Shot(TEXT("03-03-rest-area"));
 }
 else if (StageId == 6)
 {
  PC->bEnableClickEvents = true;
  check(InteractionAccess::FocusActor(W, Deck));
 }
 else if (StageId == 7)
 {
  check(!Flag(Deck, TEXT("HasCassette")));
  Shot(TEXT("06-01-cassette-in-tray"));
 }
 else if (StageId == 8)
 {
  Click(Tape, TEXT("CassetteShell"));
  check(Flag(Deck, TEXT("CassetteMoving")));
  MotionStart = W->GetTimeSeconds();
  Ready = Now + .02;
  ++StageId;
  return true;
 }
 else if (StageId == 9)
 {
  if (W->GetTimeSeconds() < MotionStart + .34) return true;
  check(Flag(Deck, TEXT("CassetteMoving")));
  Shot(TEXT("06-02-cassette-inserting"));
 }
 else if (StageId == 10)
 {
  if (!Flag(Deck, TEXT("HasCassette"))) return true;
  Run(Deck, TEXT("DeckPlay"));
  check(Flag(Deck, TEXT("Playing")));
 }
 else if (StageId == 11)
 {
  Shot(TEXT("06-03-cassette-playing"));
 }
 else if (StageId == 12)
 {
  UStaticMeshComponent* Keyboard = nullptr;
  AStaticMeshActor* Dish = nullptr;
  for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
  {
   UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
   if (!Mesh) continue;
   if (Mesh->GetName().Contains(TEXT("Keyboard"))) Keyboard = It->GetStaticMeshComponent();
   if (Mesh->GetFName() == TEXT("SM_WinterDish")) Dish = *It;
  }
  Products = {Stage(W, TEXT("04-01-radio"), Radio, {-19000, 0, 22000}),
   Stage(W, TEXT("04-02-deck"), Deck, {-12000, 0, 22000}),
   Stage(W, TEXT("04-03-crt"), CRT, {-5000, 0, 22000}, Keyboard),
   Stage(W, TEXT("04-04-cassette"), Tape, {8000, 0, 22000}),
   Stage(W, TEXT("04-05-dish"), Dish, {16000, 0, 22000})};
  check(Keyboard && Dish);
 }
 else if (StageId >= 13 && StageId < 33)
 {
  const int FrameIndex = (StageId - 13) / 2;
  const int Angle = FrameIndex % 2;
  const auto& Product = Products[FrameIndex / 2];
  check(Product.Bounds.IsValid);
  if ((StageId - 13) % 2 == 0)
  {
   const auto Center = Product.Bounds.GetCenter();
   const double Size = Product.Bounds.GetExtent().Size();
   const auto Side = FVector::CrossProduct(FVector::UpVector, Product.Face);
   const auto Direction = (Product.Face * (Angle ? .58 : 1.) + Side * (Angle ? -1. : .42) +
                           FVector(0, 0, Angle ? .7 : .45)).GetSafeNormal();
   Focus(Center + Direction * Size * 4.2, Center, 39);
  }
  else Shot(Product.Filename + (Angle ? TEXT("-b") : TEXT("-a")));
 }
 else if (StageId == 33)
 {
  auto* Body = CastChecked<UStaticMeshComponent>(Obj(Rig, TEXT("SeatedOperator")));
  Body->SetVisibility(true);
  const auto Eye = Body->GetComponentLocation();
  const auto Down = FRotator(-52, Body->GetComponentRotation().Yaw, 0).Vector();
  Focus(Eye, Eye + Down, 85);
 }
 else if (StageId == 34)
 {
  Shot(TEXT("qa-operator-seated"));
 }
 else
 {
  UE_LOG(LogTemp, Display, TEXT("ARTBOOK CAPTURE COMPLETE"));
  GEditor->RequestEndPlayMap();
  StageId = 99;
  return true;
 }
 ++StageId;
 Ready = Now + .56;
 return true;
}
}
