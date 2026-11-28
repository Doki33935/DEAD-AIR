#include "K2Node_MakeStruct.h"
#include "Kismet/KismetInputLibrary.h"

// Generates Blueprint functions in the existing notebook. No runtime module is needed.
namespace NotebookEraser {
using namespace ReceiverUpgrade;
constexpr auto Scratch = TEXT("EraserFragments");
constexpr auto HintText = TEXT("ЛКМ - Стирать    ПКМ - Положить");

void UpdateHint()
{
 auto* Notes = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));
 auto* Hint = CastChecked<UTextBlock>(Notes->WidgetTree->FindWidget(TEXT("EraserHint")));
 Hint->SetText(FText::FromString(HintText));
 Compile(Notes);
 DeskControlsFinish::SaveAsset(Notes);
}
using Input = TPair<const TCHAR*, UEdGraphPin*>;

UEdGraphPin* Pure(UEdGraph* G, UClass* Owner, const TCHAR* Name, std::initializer_list<Input> Inputs)
{
 auto* N = Call(G, Owner, Name);
 for (const auto& I : Inputs) Link(I.Value, Pin(N, I.Key));
 return Pin(N, TEXT("ReturnValue"));
}

UEdGraphPin* Pair(UEdGraph* G, double X, double Y)
{
 auto* N = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"));
 Def(N, TEXT("X"), FString::SanitizeFloat(X));
 Def(N, TEXT("Y"), FString::SanitizeFloat(Y));
 return Pin(N, TEXT("ReturnValue"));
}

UK2Node_CallFunction* Split(UEdGraph* G, UEdGraphPin* Point)
{
 auto* N = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakVector2D"));
 Link(Point, Pin(N, TEXT("InVec")));
 return N;
}

UEdGraphPin* AddScaled(UEdGraph* G, UEdGraphPin* Start, UEdGraphPin* Direction, UEdGraphPin* Amount)
{
 return Op(G, TEXT("Add_Vector2DVector2D"), Start, Op(G, TEXT("Multiply_Vector2DFloat"), Direction, Amount));
}

void ArrayAction(UEdGraph* G, UEdGraphPin*& Exec, const TCHAR* Name, UEdGraphPin* Item = nullptr)
{
 auto* N = Node<UK2Node_CallArrayFunction>(G);
 N->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(Name));
 N->AllocateDefaultPins();
 Link(V(G, Scratch), Pin(N, TEXT("TargetArray")));
 if (Item) Link(Item, Pin(N, TEXT("NewItem")));
 Link(Exec, Pin(N, TEXT("execute")));
 Exec = Pin(N, TEXT("then"));
}

UEdGraphPin* Fragment(UEdGraph* G, UScriptStruct* Struct, FName A, FName B, UEdGraphPin* Start, UEdGraphPin* End)
{
 auto* N = Node<UK2Node_MakeStruct>(G);
 N->StructType = Struct;
 N->AllocateDefaultPins();
 Link(Start, Pin(N, *A.ToString()));
 Link(End, Pin(N, *B.ToString()));
 return Pin(N, *Struct->GetName());
}

void ClipStrokes(UWidgetBlueprint* Notes, UScriptStruct* Segment)
{
 FName A, B;
 for (TFieldIterator<FStructProperty> P(Segment); P; ++P)
 {
  if (P->GetName().StartsWith(TEXT("A_"))) A = P->GetFName();
  if (P->GetName().StartsWith(TEXT("B_"))) B = P->GetFName();
 }
 check(!A.IsNone() && !B.IsNone());
 UEdGraphPin* X;
 auto* G = Reset(Notes, TEXT("EraseAtTip"), X);
 auto* Tip = Pin(Entry(G), TEXT("Tip"));
 auto* Segments = V(G, TEXT("Segments"));
 ArrayAction(G, X, TEXT("Array_Clear"));
 auto* Loop = InteractionRefactor::Each(G, X, Segments);
 auto* Stroke = Pin(Loop, TEXT("Array Element"));
 auto* Fields = Node<UK2Node_BreakStruct>(G);
 Fields->StructType = Segment;
 Fields->AllocateDefaultPins();
 Link(Stroke, Pin(Fields, *Segment->GetName()));
 auto* Start = Pin(Fields, *A.ToString());
 auto* End = Pin(Fields, *B.ToString());
 auto* Direction = Op(G, TEXT("Subtract_Vector2DVector2D"), End, Start);
 auto* RelativeTip = Op(G, TEXT("Subtract_Vector2DVector2D"), Tip, Start);
 auto* LengthSq = Op(G, TEXT("FMax"), Op(G, TEXT("DotProduct2D"), Direction, Direction), nullptr, TEXT("0.0001"));
 auto* Projection = Op(G, TEXT("Divide_DoubleDouble"), Op(G, TEXT("DotProduct2D"), RelativeTip, Direction), LengthSq);
 auto DistanceSq = [&](UEdGraphPin* T)
 {
  auto* Nearest = AddScaled(G, Start, Direction, T);
  return Pure(G, UKismetMathLibrary::StaticClass(), TEXT("VSize2DSquared"),
              {{TEXT("A"), Op(G, TEXT("Subtract_Vector2DVector2D"), Tip, Nearest)}});
 };
 auto* Hit = Branch(G, Pin(Loop, TEXT("LoopBody")), Op(G, TEXT("Less_DoubleDouble"), DistanceSq(Clamp(G, Projection, TEXT("0"), TEXT("1"))), nullptr, TEXT("484")));
 X = Pin(Hit, TEXT("else"));
 ArrayAction(G, X, TEXT("Array_Add"), Stroke);

 // Intersect the supporting line with the tip circle, then retain both outside fragments.
 auto* RadiusAlongLine = Op(G, TEXT("Subtract_DoubleDouble"), Scalar(G, TEXT("484")), DistanceSq(Projection));
 auto* Half = Pure(G, UKismetMathLibrary::StaticClass(), TEXT("Sqrt"),
                   {{TEXT("A"), Op(G, TEXT("FMax"), Op(G, TEXT("Divide_DoubleDouble"), RadiusAlongLine, LengthSq), nullptr, TEXT("0"))}});
 auto* LeftEnd = Clamp(G, Op(G, TEXT("Subtract_DoubleDouble"), Projection, Half), TEXT("0"), TEXT("1"));
 auto* RightStart = Clamp(G, Op(G, TEXT("Add_DoubleDouble"), Projection, Half), TEXT("0"), TEXT("1"));
 auto* Left = Fragment(G, Segment, A, B, Start, AddScaled(G, Start, Direction, LeftEnd));
 auto* Right = Fragment(G, Segment, A, B, AddScaled(G, Start, Direction, RightStart), End);
 auto* HasLeft = Op(G, TEXT("Greater_DoubleDouble"), LeftEnd, nullptr, TEXT("0.0001"));
 auto* HasRight = Op(G, TEXT("Less_DoubleDouble"), RightStart, nullptr, TEXT("0.9999"));
 auto* Both = Branch(G, Pin(Hit, TEXT("then")), Op(G, TEXT("BooleanAND"), HasLeft, HasRight));
 auto* Unprocessed = Op(G, TEXT("Subtract_IntInt"), ArrayLength(G, Segments), Pin(Loop, TEXT("Array Index")));
 auto* Reserved = Op(G, TEXT("Add_IntInt"), ArrayLength(G, V(G, Scratch)), Unprocessed);
 auto* Space = Branch(G, Pin(Both, TEXT("then")), Op(G, TEXT("Less_IntInt"), Reserved, nullptr, TEXT("4096")));
 X = Pin(Space, TEXT("then"));
 ArrayAction(G, X, TEXT("Array_Add"), Left);
 ArrayAction(G, X, TEXT("Array_Add"), Right);
 auto* Longer = Branch(G, Pin(Space, TEXT("else")), Op(G, TEXT("GreaterEqual_DoubleDouble"),
                     Op(G, TEXT("Add_DoubleDouble"), LeftEnd, RightStart), nullptr, TEXT("1")));
 X = Pin(Longer, TEXT("then"));
 ArrayAction(G, X, TEXT("Array_Add"), Left);
 X = Pin(Longer, TEXT("else"));
 ArrayAction(G, X, TEXT("Array_Add"), Right);
 auto* SingleLeft = Branch(G, Pin(Both, TEXT("else")), HasLeft);
 X = Pin(SingleLeft, TEXT("then"));
 ArrayAction(G, X, TEXT("Array_Add"), Left);
 auto* SingleRight = Branch(G, Pin(SingleLeft, TEXT("else")), HasRight);
 X = Pin(SingleRight, TEXT("then"));
 ArrayAction(G, X, TEXT("Array_Add"), Right);
 X = Pin(Loop, TEXT("Completed"));
 Assign(G, X, TEXT("Segments"), V(G, Scratch));
}

void BrushMotion(UWidgetBlueprint* Notes)
{
 UEdGraphPin* X;
 auto* G = Reset(Notes, TEXT("MoveEraserTip"), X);
 auto* Point = Split(G, Pin(Entry(G), TEXT("Tip")));
 auto* Paper = V(G, TEXT("EraserPaper"));
 auto* Extent = Split(G, Pure(G, UWidgetComponent::StaticClass(), TEXT("GetDrawSize"), {{TEXT("self"), Paper}}));
 auto* Local = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"));
 Def(Local, TEXT("X"), TEXT("8"));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Op(G, TEXT("Multiply_DoubleDouble"), Pin(Extent, TEXT("X")), nullptr, TEXT("0.5")), Pin(Point, TEXT("X"))), Pin(Local, TEXT("Y")));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Op(G, TEXT("Multiply_DoubleDouble"), Pin(Extent, TEXT("Y")), nullptr, TEXT("0.5")), Pin(Point, TEXT("Y"))), Pin(Local, TEXT("Z")));
 auto* Transform = Pure(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"), {{TEXT("self"), Paper}});
 auto* WorldTip = Pure(G, UKismetMathLibrary::StaticClass(), TEXT("TransformLocation"), {{TEXT("T"), Transform}, {TEXT("Location"), Pin(Local, TEXT("ReturnValue"))}});
 auto* Eraser = V(G, TEXT("HeldEraser"));
 auto* Forward = Pure(G, USceneComponent::StaticClass(), TEXT("GetForwardVector"), {{TEXT("self"), Eraser}});
 auto* Center = Op(G, TEXT("Add_VectorVector"), WorldTip, Op(G, TEXT("Multiply_VectorFloat"), Forward, nullptr, TEXT("2.05")));
 Link(Center, Pin(Flow(G, X, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), Eraser), TEXT("NewLocation")));

 G = Reset(Notes, TEXT("SweepEraserTip"), X);
 auto* Tip = Pin(Entry(G), TEXT("Tip"));
 auto* Previous = V(G, TEXT("PreviousEraserTip"));
 auto* Delta = Op(G, TEXT("Subtract_Vector2DVector2D"), Tip, Previous);
 auto* Distance = Pure(G, UKismetMathLibrary::StaticClass(), TEXT("VSize2D"), {{TEXT("A"), Delta}});
 auto* Steps = Pure(G, UKismetMathLibrary::StaticClass(), TEXT("FCeil"), {{TEXT("A"), Clamp(G, Op(G, TEXT("Divide_DoubleDouble"), Distance, nullptr, TEXT("17")), TEXT("1"), TEXT("32"))}});
 auto* Standard = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
 auto* Macro = Standard->MacroGraphs.FindByPredicate([](const UEdGraph* M){return M->GetFName()==TEXT("ForLoop");})->Get();
 auto* Loop = Node<UK2Node_MacroInstance>(G);
 Loop->SetMacroGraph(Macro);
 Loop->AllocateDefaultPins();
 Link(X, Pin(Loop, TEXT("execute")));
 Def(Loop, TEXT("FirstIndex"), TEXT("1"));
 Link(Steps, Pin(Loop, TEXT("LastIndex")));
 auto ToReal = [&](UEdGraphPin* P) { return Pure(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToDouble"), {{TEXT("InInt"), P}}); };
 auto* PointOnStroke = AddScaled(G, Previous, Delta, Op(G, TEXT("Divide_DoubleDouble"), ToReal(Pin(Loop, TEXT("Index"))), ToReal(Steps)));
 X = Pin(Loop, TEXT("LoopBody"));
 Link(PointOnStroke, Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("EraseAtTip")), TEXT("Tip")));
 X = Pin(Loop, TEXT("Completed"));
 Assign(G, X, TEXT("PreviousEraserTip"), Tip);
 Flow(G, X, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), V(G, TEXT("EraserPaper")));
}

void PickupAndDrop(UWidgetBlueprint* Notes)
{
 UEdGraphPin* X;
 auto* G = Reset(Notes, TEXT("TakeEraser"), X);
 auto* Ready = Branch(G, X, Op(G, TEXT("Not_PreBool"), V(G, TEXT("bEraserHeld"))));
 X = Pin(Ready, TEXT("then"));
 auto* Eraser = Pin(Entry(G), TEXT("Eraser"));
 Assign(G, X, TEXT("HeldEraser"), Eraser);
 Assign(G, X, TEXT("EraserPaper"), Pin(Entry(G), TEXT("Paper")));
 Assign(G, X, TEXT("EraserRest"), Pure(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"), {{TEXT("self"), Eraser}}));
 auto* Collision = Flow(G, X, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), Eraser);
 Def(Collision, TEXT("NewType"), TEXT("NoCollision"));
 Assign(G, X, TEXT("bIsDrawing"), nullptr, TEXT("false"));
 Assign(G, X, TEXT("bEraserHeld"), nullptr, TEXT("true"));
 Def(Flow(G, X, UWidget::StaticClass(), TEXT("SetVisibility"), V(G, TEXT("EraserHint"))), TEXT("InVisibility"), TEXT("HitTestInvisible"));
 auto* Ray = Flow(G, X, APlayerController::StaticClass(), TEXT("DeprojectMousePositionToWorld"), PC(G));
 X = Pin(Branch(G, X, Pin(Ray, TEXT("ReturnValue"))), TEXT("then"));
 auto* Paper = V(G, TEXT("EraserPaper"));
 auto* Plane = Flow(G, X, UKismetMathLibrary::StaticClass(), TEXT("LinePlaneIntersection_OriginNormal"));
 auto* RayStart = Pin(Ray, TEXT("WorldLocation"));
 Link(RayStart, Pin(Plane, TEXT("LineStart")));
 Link(Op(G, TEXT("Add_VectorVector"), RayStart, Op(G, TEXT("Multiply_VectorFloat"), Pin(Ray, TEXT("WorldDirection")), nullptr, TEXT("10000"))), Pin(Plane, TEXT("LineEnd")));
 Link(Pure(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), {{TEXT("self"), Paper}}), Pin(Plane, TEXT("PlaneOrigin")));
 Link(Pure(G, USceneComponent::StaticClass(), TEXT("GetForwardVector"), {{TEXT("self"), Paper}}), Pin(Plane, TEXT("PlaneNormal")));
 X = Pin(Branch(G, X, Pin(Plane, TEXT("ReturnValue"))), TEXT("then"));
 auto* Transform = Pure(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"), {{TEXT("self"), Paper}});
 auto* Local = Call(G, UKismetMathLibrary::StaticClass(), TEXT("BreakVector"));
 Link(Pure(G, UKismetMathLibrary::StaticClass(), TEXT("InverseTransformLocation"), {{TEXT("T"), Transform}, {TEXT("Location"), Pin(Plane, TEXT("Intersection"))}}), Pin(Local, TEXT("InVec")));
 auto* Draw = Split(G, Pure(G, UWidgetComponent::StaticClass(), TEXT("GetDrawSize"), {{TEXT("self"), Paper}}));
 auto* Tip = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Op(G, TEXT("Multiply_DoubleDouble"), Pin(Draw, TEXT("X")), nullptr, TEXT("0.5")), Pin(Local, TEXT("Y"))), Pin(Tip, TEXT("X")));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Op(G, TEXT("Multiply_DoubleDouble"), Pin(Draw, TEXT("Y")), nullptr, TEXT("0.5")), Pin(Local, TEXT("Z"))), Pin(Tip, TEXT("Y")));
 Link(Pin(Tip, TEXT("ReturnValue")), Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("MoveEraserTip")), TEXT("Tip")));

 G = Reset(Notes, TEXT("PutAwayEraser"), X);
 auto* Held = Branch(G, X, V(G, TEXT("bEraserHeld")));
 X = Pin(Held, TEXT("then"));
 Eraser = V(G, TEXT("HeldEraser"));
 Link(V(G, TEXT("EraserRest")), Pin(Flow(G, X, USceneComponent::StaticClass(), TEXT("K2_SetWorldTransform"), Eraser), TEXT("NewTransform")));
 Def(Flow(G, X, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), Eraser), TEXT("NewType"), TEXT("QueryAndPhysics"));
 Assign(G, X, TEXT("bEraserPressed"), nullptr, TEXT("false"));
 Assign(G, X, TEXT("bEraserHasSample"), nullptr, TEXT("false"));
 Assign(G, X, TEXT("bEraserHeld"), nullptr, TEXT("false"));
 Def(Flow(G, X, UWidget::StaticClass(), TEXT("SetVisibility"), V(G, TEXT("EraserHint"))), TEXT("InVisibility"), TEXT("Collapsed"));
}

UEdGraphPin* ButtonIs(UEdGraph* G, const TCHAR* Key)
{
 auto* Mouse = Pin(Entry(G), TEXT("MouseEvent"));
 auto* N = Call(G, UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"));
 Link(Pure(G, UKismetInputLibrary::StaticClass(), TEXT("PointerEvent_GetEffectingButton"), {{TEXT("Input"), Mouse}}), Pin(N, TEXT("A")));
 Def(N, TEXT("B"), Key);
 return Pin(N, TEXT("ReturnValue"));
}

UEdGraphPin* LocalTip(UEdGraph* G)
{
 auto* Mouse = Pin(Entry(G), TEXT("MouseEvent"));
 return Pure(G, USlateBlueprintLibrary::StaticClass(), TEXT("AbsoluteToLocal"),
             {{TEXT("Geometry"), Pin(Entry(G), TEXT("MyGeometry"))},
              {TEXT("AbsoluteCoordinate"), Pure(G, UKismetInputLibrary::StaticClass(), TEXT("PointerEvent_GetScreenSpacePosition"), {{TEXT("Input"), Mouse}})}});
}

UEdGraphPin* TipOnPaper(UEdGraph* G, UEdGraphPin* Tip)
{
 auto* P = Split(G, Tip);
 auto* D = Split(G, Pure(G, USlateBlueprintLibrary::StaticClass(), TEXT("GetLocalSize"), {{TEXT("Geometry"), Pin(Entry(G), TEXT("MyGeometry"))}}));
 auto In = [&](const TCHAR* Axis)
 {
  return Op(G, TEXT("BooleanAND"), Op(G, TEXT("GreaterEqual_DoubleDouble"), Pin(P, Axis), nullptr, TEXT("0")),
            Op(G, TEXT("LessEqual_DoubleDouble"), Pin(P, Axis), Pin(D, Axis)));
 };
 return Op(G, TEXT("BooleanAND"), In(TEXT("X")), In(TEXT("Y")));
}

void Reply(UEdGraph* G, UEdGraphPin* X, const TCHAR* Name, const TCHAR* Capture = nullptr)
{
 auto* R = Pin(Call(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("Handled")), TEXT("ReturnValue"));
 if (Capture)
 {
  auto* N = Call(G, UWidgetBlueprintLibrary::StaticClass(), Capture);
  Link(R, Pin(N, TEXT("Reply")));
  if (auto* Widget = N->FindPin(TEXT("CapturingWidget"))) Link(Self(G), Widget);
  R = Pin(N, TEXT("ReturnValue"));
 }
 InteractionRefactor::Return(G, X, Name, Type(UEdGraphSchema_K2::PC_Struct, FEventReply::StaticStruct()), R);
}

UEdGraph* RouteEraser(UWidgetBlueprint* Notes, const TCHAR* Event, UEdGraphPin*& X)
{
 auto* G = Graph(Notes, Event);
 auto* EntryExec = Pin(Entry(G), TEXT("then"));
 check(EntryExec->LinkedTo.Num() == 1);
 auto* Original = EntryExec->LinkedTo[0];
 EntryExec->BreakAllPinLinks();
 auto* Mode = Branch(G, EntryExec, V(G, TEXT("bEraserHeld")));
 Link(Pin(Mode, TEXT("else")), Original);
 X = Pin(Mode, TEXT("then"));
 return G;
}

void EraseInitial(UWidgetBlueprint* Notes, UEdGraph* G, UEdGraphPin*& X, UEdGraphPin* Tip)
{
 Assign(G, X, TEXT("PreviousEraserTip"), Tip);
 Assign(G, X, TEXT("bEraserHasSample"), nullptr, TEXT("true"));
 Link(Tip, Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("EraseAtTip")), TEXT("Tip")));
 Flow(G, X, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), V(G, TEXT("EraserPaper")));
}

void MouseRoutes(UWidgetBlueprint* Notes)
{
 UEdGraphPin* X;
 constexpr auto Down = TEXT("OnMouseButtonDown");
 auto* G = RouteEraser(Notes, Down, X);
 auto* Right = Branch(G, X, ButtonIs(G, TEXT("RightMouseButton")));
 X = Pin(Right, TEXT("then"));
 Invoke(Notes, G, X, TEXT("PutAwayEraser"));
 Reply(G, X, Down, TEXT("ReleaseMouseCapture"));
 auto* Tip = LocalTip(G);
 auto* Left = Branch(G, Pin(Right, TEXT("else")), Op(G, TEXT("BooleanAND"), ButtonIs(G, TEXT("LeftMouseButton")), TipOnPaper(G, Tip)));
 X = Pin(Left, TEXT("then"));
 Assign(G, X, TEXT("bEraserPressed"), nullptr, TEXT("true"));
 Link(Tip, Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("MoveEraserTip")), TEXT("Tip")));
 EraseInitial(Notes, G, X, Tip);
 Reply(G, X, Down, TEXT("CaptureMouse"));
 Reply(G, Pin(Left, TEXT("else")), Down);

 constexpr auto Move = TEXT("OnMouseMove");
 G = RouteEraser(Notes, Move, X);
 Tip = LocalTip(G);
 auto* Inside = Branch(G, X, TipOnPaper(G, Tip));
 X = Pin(Inside, TEXT("else"));
 Assign(G, X, TEXT("bEraserHasSample"), nullptr, TEXT("false"));
 Reply(G, X, Move);
 X = Pin(Inside, TEXT("then"));
 Link(Tip, Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("MoveEraserTip")), TEXT("Tip")));
 auto* Pressed = Branch(G, X, V(G, TEXT("bEraserPressed")));
 auto* Continue = Branch(G, Pin(Pressed, TEXT("then")), V(G, TEXT("bEraserHasSample")));
 X = Pin(Continue, TEXT("then"));
 Link(Tip, Pin(Flow(G, X, Notes->SkeletonGeneratedClass, TEXT("SweepEraserTip")), TEXT("Tip")));
 Reply(G, X, Move);
 X = Pin(Continue, TEXT("else"));
 EraseInitial(Notes, G, X, Tip);
 Reply(G, X, Move);
 Reply(G, Pin(Pressed, TEXT("else")), Move);

 constexpr auto Up = TEXT("OnMouseButtonUp");
 G = RouteEraser(Notes, Up, X);
 Assign(G, X, TEXT("bEraserPressed"), nullptr, TEXT("false"));
 Assign(G, X, TEXT("bEraserHasSample"), nullptr, TEXT("false"));
 Reply(G, X, Up, TEXT("ReleaseMouseCapture"));
}

void ActorRoutes(UBlueprint* Notebook, UWidgetBlueprint* Notes)
{
 TerminalIntegration::Function(Notebook, TEXT("ReturnNotebookEraser"));
 Compile(Notebook);
 UEdGraphPin* X;
 auto* G = Reset(Notebook, TEXT("ReturnNotebookEraser"), X);
 auto* Target = V(G, TEXT("NotesWidget"));
 X = Pin(Branch(G, X, Valid(G, Target)), TEXT("then"));
 Flow(G, X, Notes->GeneratedClass, TEXT("PutAwayEraser"), Target);

 G = Reset(Notebook, TEXT("EraseNotebook"), X);
 Target = V(G, TEXT("NotesWidget"));
 auto* Ready = Branch(G, X, Op(G, TEXT("BooleanAND"), V(G, TEXT("ControlsEnabled")), Valid(G, Target)));
 X = Pin(Ready, TEXT("then"));
 auto* Take = Flow(G, X, Notes->GeneratedClass, TEXT("TakeEraser"), Target);
 Link(V(G, TEXT("Eraser")), Pin(Take, TEXT("Eraser")));
 Link(V(G, TEXT("PaperWidget")), Pin(Take, TEXT("Paper")));

 G = InteractionRefactor::AnyGraph(Notebook, TEXT("SetInstrumentState"));
 check(G);
 for (auto N : G->Nodes)
  if (auto* Setter = Cast<UK2Node_VariableSet>(N); Setter && Setter->GetVarName() == TEXT("bIsDrawing"))
  {
   AfterNode(Notebook, G, Setter, TEXT("ReturnNotebookEraser"));
   break;
  }
 Append(Notebook, Graph(Notebook, TEXT("ApplyStoredNotes")), TEXT("ReturnNotebookEraser"));
}

void PauseRoute(UBlueprint* Notebook)
{
 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 auto* Pause = Graph(Manager, TEXT("OpenPause"));
 check(Pause);
 UK2Node_CallFunction* PauseCall = nullptr;
 for (auto N : Pause->Nodes)
  if (auto* CallNode = Cast<UK2Node_CallFunction>(N))
  {
   if (CallNode->GetFunctionName() == TEXT("ReturnNotebookEraser")) return;
   if (CallNode->GetFunctionName() == TEXT("SetGamePaused")) PauseCall = CallNode;
  }
 check(PauseCall);
 auto* In = Pin(PauseCall, TEXT("execute"));
 check(In->LinkedTo.Num() == 1);
 auto* X = In->LinkedTo[0];
 In->BreakAllPinLinks();
 auto* Find = Flow(Pause, X, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"));
 Pin(Find, TEXT("ActorClass"))->DefaultObject = Notebook->GeneratedClass;
 auto* Pad = MenuBuild::Cast(Pause, Notebook->GeneratedClass, Pin(Find, TEXT("ReturnValue")))->GetCastResultPin();
 auto* Present = Branch(Pause, X, Valid(Pause, Pad));
 X = Pin(Present, TEXT("then"));
 Flow(Pause, X, Notebook->GeneratedClass, TEXT("ReturnNotebookEraser"), Pad);
 Link(X, In);
 Link(Pin(Present, TEXT("else")), In);
 Compile(Manager);
 DeskControlsFinish::SaveAsset(Manager);
}

void FitHint(UTextBlock* Hint)
{
 auto* Slot = CastChecked<UCanvasPanelSlot>(Hint->Slot);
 Slot->SetPosition(FVector2D(20, 46));
 Slot->SetSize(FVector2D(790, 28));
 Hint->SetJustification(ETextJustify::Left);
}

void Build()
{
 auto* Notes = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));
 auto* Notebook = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Computer/BP_NotebookInstrument"));
 check(Notes && Notebook);
 if (Graph(Notes, TEXT("EraseAtTip")))
 {
  FitHint(CastChecked<UTextBlock>(Notes->WidgetTree->FindWidget(TEXT("EraserHint"))));
  BrushMotion(Notes);
  PickupAndDrop(Notes);
  Compile(Notes);
  DeskControlsFinish::SaveAsset(Notes);
  PauseRoute(Notebook);
  UE_LOG(LogTemp, Display, TEXT("NOTEBOOK ERASER COMPLETE"));
  return;
 }
 const auto XY = Type(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector2D>::Get());
 for (auto Name : {TEXT("bEraserHeld"), TEXT("bEraserPressed"), TEXT("bEraserHasSample")})
  Variable(Notes, Name, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 const auto EraserType = Type(UEdGraphSchema_K2::PC_Object, UPrimitiveComponent::StaticClass());
 const auto PaperType = Type(UEdGraphSchema_K2::PC_Object, UWidgetComponent::StaticClass());
 Variable(Notes, TEXT("HeldEraser"), EraserType);
 Variable(Notes, TEXT("EraserPaper"), PaperType);
 Variable(Notes, TEXT("EraserRest"), Type(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FTransform>::Get()));
 Variable(Notes, TEXT("PreviousEraserTip"), XY);
 const auto* Existing = Notes->NewVariables.FindByPredicate([](const FBPVariableDescription& V){return V.VarName == TEXT("Segments");});
 check(Existing);
 const FEdGraphPinType SegmentType = Existing->VarType;
 auto* Segment = CastChecked<UScriptStruct>(SegmentType.PinSubCategoryObject.Get());
 Variable(Notes, Scratch, SegmentType);
 auto* Canvas = CastChecked<UCanvasPanel>(Notes->WidgetTree->RootWidget);
 auto* Hint = TerminalIntegration::Label(Notes, Canvas, TEXT("EraserHint"), HintText, 19, 20, 46, 790, 28);
 Hint->SetVisibility(ESlateVisibility::Collapsed);
 for (auto Name : {TEXT("EraseAtTip"), TEXT("MoveEraserTip"), TEXT("SweepEraserTip")})
  TerminalIntegration::Function(Notes, Name, {{TEXT("Tip"), XY}});
 TerminalIntegration::Function(Notes, TEXT("TakeEraser"), {{TEXT("Eraser"), EraserType}, {TEXT("Paper"), PaperType}});
 TerminalIntegration::Function(Notes, TEXT("PutAwayEraser"));
 Compile(Notes);
 ClipStrokes(Notes, Segment);
 BrushMotion(Notes);
 PickupAndDrop(Notes);
 MouseRoutes(Notes);
 Append(Notes, Graph(Notes, TEXT("ClearDrawing")), TEXT("PutAwayEraser"));
 Compile(Notes);
 ActorRoutes(Notebook, Notes);
 Compile(Notebook);
 DeskControlsFinish::SaveAsset(Notes);
 DeskControlsFinish::SaveAsset(Notebook);
 PauseRoute(Notebook);
 UE_LOG(LogTemp, Display, TEXT("NOTEBOOK ERASER COMPLETE"));
}
}
