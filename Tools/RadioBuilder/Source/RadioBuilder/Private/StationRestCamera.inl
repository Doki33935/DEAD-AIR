namespace StationRestCamera {
using namespace StoryPilot;

void Apply()
{
 const FStoryAssets S;
 auto* Bed = S.Bed;
 if (Graph(Bed, TEXT("BeginRestCamera"))) return;

 auto* Root = Bed->SimpleConstructionScript->GetRootNodes()[0];
 auto* StandView = CastChecked<UChildActorComponent>(
  StationBuild::Part(Bed, Root, TEXT("StandingView"), UChildActorComponent::StaticClass())->ComponentTemplate);
 StandView->SetChildActorClass(ACameraActor::StaticClass());
 CastChecked<ACameraActor>(StandView->GetChildActorTemplate())->GetCameraComponent()->bConstrainAspectRatio = false;
 Variable(Bed, TEXT("RestPreviousView"), Type(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
 Declare(Bed, {TEXT("BeginRestCamera"), TEXT("EndRestCamera")});

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Bed, TEXT("BeginRestCamera"), Exec);
 auto* Player = PC(G);
 auto* Camera = Pin(Call(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager")), TEXT("ReturnValue"));
 auto* View = Ext(G, UChildActorComponent::StaticClass(), TEXT("ChildActor"), V(G, TEXT("StandingView")));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Player), And(G, Valid(G, Camera), Valid(G, View)))), TEXT("then"));
 auto* Previous = Flow(G, Exec, AController::StaticClass(), TEXT("GetViewTarget"), Player);
 Assign(G, Exec, TEXT("RestPreviousView"), Pin(Previous, TEXT("ReturnValue")));
 auto* Location = Flow(G, Exec, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"), Camera);
 auto* Rotation = Flow(G, Exec, APlayerCameraManager::StaticClass(), TEXT("GetCameraRotation"), Camera);
 auto* SetPose = Flow(G, Exec, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), View);
 Link(Op(G, TEXT("Add_VectorVector"), Pin(Location, TEXT("ReturnValue")), Vec(G, 0, 0, 28)), Pin(SetPose, TEXT("NewLocation")));
 Link(Pin(Rotation, TEXT("ReturnValue")), Pin(SetPose, TEXT("NewRotation")));
 auto* StandCamera = MenuBuild::Cast(G, ACameraActor::StaticClass(), View)->GetCastResultPin();
 auto* FOV = Flow(G, Exec, APlayerCameraManager::StaticClass(), TEXT("GetFOVAngle"), Camera);
 auto* Lens = Flow(G, Exec, UCameraComponent::StaticClass(), TEXT("SetFieldOfView"),
  Ext(G, ACameraActor::StaticClass(), TEXT("CameraComponent"), StandCamera));
 Link(Pin(FOV, TEXT("ReturnValue")), Pin(Lens, TEXT("InFieldOfView")));
 auto* Blend = Flow(G, Exec, APlayerController::StaticClass(), TEXT("SetViewTargetWithBlend"), Player);
 Link(View, Pin(Blend, TEXT("NewViewTarget")));
 Def(Blend, TEXT("BlendTime"), TEXT("0.62"));
 Def(Blend, TEXT("BlendFunc"), TEXT("VTBlend_Cubic"));
 Def(Blend, TEXT("bLockOutgoing"), TEXT("true"));
 BlueprintReadability::Layout(*G, true);

 G = Reset(Bed, TEXT("EndRestCamera"), Exec);
 Player = PC(G);
 auto* Original = V(G, TEXT("RestPreviousView"));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Player), Valid(G, Original))), TEXT("then"));
 auto* Restore = Flow(G, Exec, APlayerController::StaticClass(), TEXT("SetViewTargetWithBlend"), Player);
 Link(Original, Pin(Restore, TEXT("NewViewTarget")));
 Assign(G, Exec, TEXT("RestPreviousView"), nullptr, TEXT("None"));
 BlueprintReadability::Layout(*G, true);

 G = Events(Bed);
 auto* Fade = LatestShiftIntegration::FindCall(G, TEXT("StartCameraFade"));
 check(FCString::Atof(*Pin(Fade, TEXT("ToAlpha"))->DefaultValue) == 1.f);
 auto* FadeInput = Pin(Fade, TEXT("execute"));
 Exec = UnlinkInput(FadeInput);
 Invoke(Bed, G, Exec, TEXT("BeginRestCamera"));
 Delay(G, Exec, TEXT("0.42"));
 Link(Exec, FadeInput);
 // Restore the original view after fade to black, before the shift advances.
 auto* Dark = Pin(Fade, TEXT("then"))->LinkedTo[0]->GetOwningNode();
 const auto Next = Pin(Dark, TEXT("then"))->LinkedTo;
 Exec = Pin(Dark, TEXT("then"));
 Exec->BreakAllPinLinks();
 Invoke(Bed, G, Exec, TEXT("EndRestCamera"));
 for (auto* Input : Next) Link(Exec, Input);
 BlueprintReadability::Layout(*G, true);
 Compile(Bed);
 Save(Bed);
 UE_LOG(LogTemp, Display, TEXT("STATION REST CAMERA COMPLETE"));
}
}
