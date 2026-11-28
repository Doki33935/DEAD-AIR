#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Curves/CurveVector.h"
#include "StationOperatorMesh.inl"

namespace StationFinish {
using namespace StoryPilot;

void Mail(const FStoryAssets& S)
{
 auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 auto* Tree = Row->WidgetTree.Get();
 if (Tree->FindWidget(TEXT("UnreadDot"))) return;
 auto* Button = CastChecked<UButton>(Tree->FindWidget(TEXT("SelectEntry")));
 auto* Title = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("EntryTitle")));
 Title->RemoveFromParent();
 auto* Overlay = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("MailContents"));
 Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
 auto* Content = CastChecked<UButtonSlot>(Button->AddChild(Overlay));
 Content->SetHorizontalAlignment(HAlign_Fill);
 Content->SetVerticalAlignment(VAlign_Fill);
 auto* TextSlot = Overlay->AddChildToOverlay(Title);
 TextSlot->SetPadding(FMargin(0, 0, 22, 0));
 TextSlot->SetVerticalAlignment(VAlign_Center);
 auto* Marker = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("UnreadDot"));
 Marker->bIsVariable = true;
 Marker->SetWidthOverride(11);
 Marker->SetHeightOverride(11);
 Marker->SetVisibility(ESlateVisibility::Hidden);
 auto* Dot = Tree->ConstructWidget<UImage>();
 Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.32, .94, .77, 1), 5.5f));
 Marker->AddChild(Dot);
 auto* MarkerSlot = Overlay->AddChildToOverlay(Marker);
 MarkerSlot->SetHorizontalAlignment(HAlign_Right);
 MarkerSlot->SetVerticalAlignment(VAlign_Top);
 MarkerSlot->SetPadding(FMargin(0, 6, 5, 0));
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
 Compile(Row);

 auto* G = Graph(S.Monitor, TEXT("RefreshUI"));
 UK2Node_CallFunction* SetTitle = nullptr;
 for (UEdGraphNode* Node : G->Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(Node); C && C->GetFunctionName() == TEXT("SetText"))
   for (auto* Source : Pin(C, TEXT("self"))->LinkedTo)
    if (auto* Get = Cast<UK2Node_VariableGet>(Source->GetOwningNode()); Get && Get->GetVarName() == TEXT("EntryTitle"))
     SetTitle = C;
 check(SetTitle);
 auto* Label = Pin(SetTitle, TEXT("InText"));
 auto* Text = UnlinkInput(Label)->GetOwningNode();
 auto* Prefix = Pin(Text, TEXT("InString"))->LinkedTo[0]->GetOwningNode();
 auto* OldTitle = Pin(Prefix, TEXT("B"))->LinkedTo[0]->GetOwningNode();
 Link(Pin(OldTitle, TEXT("InText"))->LinkedTo[0], Label);
 auto* Choice = Pin(Prefix, TEXT("A"))->LinkedTo[0]->GetOwningNode();
 auto* IsRead = Pin(Choice, TEXT("bPickA"))->LinkedTo[0];
 auto* Widget = Pin(Pin(SetTitle, TEXT("self"))->LinkedTo[0]->GetOwningNode(), TEXT("self"))->LinkedTo[0];
 auto* AfterTitle = Pin(SetTitle, TEXT("then"));
 const auto Next = AfterTitle->LinkedTo;
 AfterTitle->BreakAllPinLinks();
 auto* Exec = AfterTitle;
 WidgetVisibility(G, Exec, Ext(G, Row->GeneratedClass, TEXT("UnreadDot"), Widget), Not(G, IsRead), TEXT("HitTestInvisible"));
 for (auto* Input : Next) Link(Exec, Input);
 InteractionRefactor::PruneGraph(S.Monitor, G);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Monitor);
 Save(Row);
 Save(S.Monitor);
}

UEdGraphPin* InboxList(UEdGraph* G, const FStoryAssets& S)
{
 return Ext(G, S.Screen->GeneratedClass, TEXT("InboxEntries"), V(G, TEXT("Widget_0")));
}

void KeepMailboxRows(const FStoryAssets& S)
{
 constexpr auto RowFunction = TEXT("EnsureInboxRow");
 if (Graph(S.Monitor, RowFunction)) return;
 auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 const auto TypeOfRow = Type(UEdGraphSchema_K2::PC_Object, Row->GeneratedClass);
 InteractionRefactor::Signature(S.Monitor, RowFunction,
  {{TEXT("Index"), Type(UEdGraphSchema_K2::PC_Int)}}, TypeOfRow);
 Compile(S.Monitor);

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Monitor, RowFunction, Exec);
 auto* Find = Flow(G, Exec, UPanelWidget::StaticClass(), TEXT("GetChildAt"), InboxList(G, S));
 Link(Pin(Entry(G), TEXT("Index")), Pin(Find, TEXT("Index")));
 auto* Existing = MenuBuild::Cast(G, Row->GeneratedClass, Pin(Find, TEXT("ReturnValue")))->GetCastResultPin();
 auto* HaveRow = Branch(G, Exec, Valid(G, Existing));
 InteractionRefactor::Return(G, Pin(HaveRow, TEXT("then")), RowFunction, TypeOfRow, Existing);
 Exec = Pin(HaveRow, TEXT("else"));
 auto* Create = Flow(G, Exec, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"));
 Pin(Create, TEXT("WidgetType"))->DefaultObject = Row->GeneratedClass;
 Link(PC(G), Pin(Create, TEXT("OwningPlayer")));
 auto* NewRow = MenuBuild::Cast(G, Row->GeneratedClass, Pin(Create, TEXT("ReturnValue")))->GetCastResultPin();
 auto* Add = Flow(G, Exec, UVerticalBox::StaticClass(), TEXT("AddChildToVerticalBox"), InboxList(G, S));
 Link(NewRow, Pin(Add, TEXT("Content")));
 InteractionRefactor::Return(G, Exec, RowFunction, TypeOfRow, NewRow);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Monitor);

 G = Graph(S.Monitor, TEXT("RefreshUI"));
 auto* Empty = LatestShiftIntegration::FindCall(G, TEXT("ClearChildren"));
 auto* OriginalPath = UnlinkInput(Pin(Empty, TEXT("execute")));
 const auto Fill = Pin(Empty, TEXT("then"))->LinkedTo;
 Pin(Empty, TEXT("then"))->BreakAllPinLinks();
 auto* Actions = Node<UK2Node_ExecutionSequence>(G);
 Actions->AllocateDefaultPins();
 Link(OriginalPath, Pin(Actions, TEXT("execute")));
 Exec = Actions->GetThenPinGivenIndex(0);
 auto* Count = Flow(G, Exec, UPanelWidget::StaticClass(), TEXT("GetChildrenCount"), InboxList(G, S));
 auto* Emails = Pin(LatestShiftIntegration::ArrayOperation(G, TEXT("Array_Length"), V(G, TEXT("ST_term_ref"))), TEXT("ReturnValue"));
 auto* Shrunk = Op(G, TEXT("Greater_IntInt"), Pin(Count, TEXT("ReturnValue")), Emails);
 Link(Pin(Branch(G, Exec, Shrunk), TEXT("then")), Pin(Empty, TEXT("execute")));
 for (auto* Next : Fill) Link(Actions->GetThenPinGivenIndex(1), Next);

 auto* OldAdd = LatestShiftIntegration::FindCall(G, TEXT("AddChildToVerticalBox"));
 auto* OldRow = Pin(OldAdd, TEXT("Content"))->LinkedTo[0];
 auto* OldCast = Cast<UK2Node_DynamicCast>(OldRow->GetOwningNode());
 auto* OldCreate = OldCast ? OldCast->GetCastSourcePin()->LinkedTo[0]->GetOwningNode() : OldRow->GetOwningNode();
 auto* Document = FindFProperty<FIntProperty>(Row->GeneratedClass, TEXT("DocumentID"));
 check(Document);
 auto* RowID = LatestShiftIntegration::FindStore(G, TEXT("DocumentID"));
 auto* Index = Pin(RowID, TEXT("DocumentID"))->LinkedTo[0];
 auto* Continuation = OldCast && OldCast->FindPin(TEXT("then")) ? Pin(OldCast, TEXT("then")) : Pin(OldCreate, TEXT("then"));
 const auto Update = Continuation->LinkedTo;
 Continuation->BreakAllPinLinks();
 Exec = UnlinkInput(Pin(OldCreate, TEXT("execute")));
 auto* Ensure = Flow(G, Exec, S.Monitor->SkeletonGeneratedClass, RowFunction);
 Link(Index, Pin(Ensure, TEXT("Index")));
 for (auto* Next : Update) Link(Exec, Next);
 const auto OldTargets = OldRow->LinkedTo;
 for (auto* Target : OldTargets)
  if (Target != Pin(OldAdd, TEXT("Content")))
  {
   OldRow->BreakLinkTo(Target);
   Link(Pin(Ensure, TEXT("ReturnValue")), Target);
  }
 auto* AfterRow = UnlinkInput(Pin(OldAdd, TEXT("execute")));
 for (auto* Next : TArray<UEdGraphPin*>(Pin(OldAdd, TEXT("then"))->LinkedTo))
 {
  Pin(OldAdd, TEXT("then"))->BreakLinkTo(Next);
  Link(AfterRow, Next);
 }
 for (auto* Old : {static_cast<UEdGraphNode*>(OldAdd), OldCreate, static_cast<UEdGraphNode*>(OldCast)})
  if (Old) FBlueprintEditorUtils::RemoveNode(S.Monitor, Old, true);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Monitor, TEXT("OpenDocument"));
 auto* Redraw = LatestShiftIntegration::FindCall(G, TEXT("RefreshUI"));
 Exec = UnlinkInput(Pin(Redraw, TEXT("execute")));
 const auto Tail = Pin(Redraw, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(S.Monitor, Redraw, true);
 Find = Flow(G, Exec, UPanelWidget::StaticClass(), TEXT("GetChildAt"), InboxList(G, S));
 auto* OpenedID = Pin(Entry(G), TEXT("DocumentID"));
 Link(OpenedID, Pin(Find, TEXT("Index")));
 auto* Opened = MenuBuild::Cast(G, Row->GeneratedClass, Pin(Find, TEXT("ReturnValue")))->GetCastResultPin();
 auto* ActionsAfterRead = Node<UK2Node_ExecutionSequence>(G);
 ActionsAfterRead->AllocateDefaultPins();
 Link(Exec, Pin(ActionsAfterRead, TEXT("execute")));
 Exec = Pin(Branch(G, ActionsAfterRead->GetThenPinGivenIndex(0), Valid(G, Opened)), TEXT("then"));
 auto* Matches = Op(G, TEXT("EqualEqual_IntInt"), Ext(G, Row->GeneratedClass, TEXT("DocumentID"), Opened), OpenedID);
 Exec = Pin(Branch(G, Exec, Matches), TEXT("then"));
 Def(Flow(G, Exec, UWidget::StaticClass(), TEXT("SetVisibility"), Ext(G, Row->GeneratedClass, TEXT("UnreadDot"), Opened)),
  TEXT("InVisibility"), TEXT("Collapsed"));
 for (auto* Next : Tail) Link(ActionsAfterRead->GetThenPinGivenIndex(1), Next);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Monitor);
 Save(S.Monitor);
 UE_LOG(LogTemp, Display, TEXT("STATION MAIL ROWS COMPLETE"));
}

void Mouse(const FStoryAssets& S)
{
 for (auto* BP : {S.Controller, S.Manager})
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   for (UEdGraphNode* N : G->Nodes)
    if (auto* CallNode = Cast<UK2Node_CallFunction>(N); CallNode && CallNode->GetFunctionName() == TEXT("SetInputMode_GameAndUIEx"))
     Def(CallNode, TEXT("InMouseLockMode"), TEXT("LockAlways"));
 }
 auto* Poll = Graph(S.Controller, TEXT("PollInstrumentInput"));
 for (UEdGraphNode* Node : Poll->Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(Node); C && C->GetFunctionName() == TEXT("K2_SetTimer") &&
      Pin(C, TEXT("FunctionName"))->DefaultValue == TEXT("RestoreDeskMouse")) return;
 auto* G = Graph(S.Controller, TEXT("UpdateCursor"));
 auto* Captured = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameOnly"));
 auto* Exec = Pin(Captured, TEXT("then"));
 const auto Next = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Flow(G, Exec, AController::StaticClass(), TEXT("ResetIgnoreLookInput"), Self(G));
 for (auto* Input : Next) Link(Exec, Input);
 auto* Visible = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameAndUIEx"));
 Def(Visible, TEXT("bHideCursorDuringCapture"), TEXT("false"));

 // Reacquire Slate's relative pointer after the release reply as well as after the camera change.
 G = Poll;
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 auto* Sequence = Node<UK2Node_ExecutionSequence>(G);
 Sequence->AllocateDefaultPins();
 Link(Start, Pin(Sequence, TEXT("execute")));
 auto* Released = Call(G, APlayerController::StaticClass(), TEXT("WasInputKeyJustReleased"));
 Link(Self(G), Pin(Released, TEXT("self")));
 Def(Released, TEXT("Key"), TEXT("RightMouseButton"));
 Exec = Pin(Branch(G, Sequence->GetThenPinGivenIndex(0), Pin(Released, TEXT("ReturnValue"))), TEXT("then"));
 StoryFinale::Timer(G, Exec, TEXT("RestoreDeskMouse"), TEXT(".035"));
 for (auto* Input : Tail) Link(Sequence->GetThenPinGivenIndex(1), Input);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Controller);
 Save(S.Controller);
}

void Antialiasing(const FStoryAssets& S)
{
 auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
 auto* Tree = S.Menu->WidgetTree.Get();
 auto SetDefaultOptions = [](UComboBoxString* Combo)
 {
  auto* Property = FindFProperty<FArrayProperty>(UComboBoxString::StaticClass(), TEXT("DefaultOptions"));
  *Property->ContainerPtrToValuePtr<TArray<FString>>(Combo) = {TEXT("Выкл."), TEXT("FXAA"), TEXT("TAA")};
  FindFProperty<FStrProperty>(UComboBoxString::StaticClass(), TEXT("SelectedOption"))
     ->SetPropertyValue_InContainer(Combo, TEXT("FXAA"));
 };
 if (Graph(S.Manager, TEXT("SaveAntialiasing")))
 {
  SetDefaultOptions(CastChecked<UComboBoxString>(Tree->FindWidget(TEXT("VideoAntialiasing"))));
  Compile(S.Menu);
  Save(S.Menu);
  return;
 }
 if (!Tree->FindWidget(TEXT("VideoAntialiasing")))
 {
  auto* Template = CastChecked<UComboBoxString>(Tree->FindWidget(TEXT("VideoResolution")));
  auto* LabelTemplate = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("VideoResolutionLabel")));
  auto* Canvas = CastChecked<UCanvasPanel>(Template->GetParent());
  auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VideoAntialiasingLabel"));
  Label->SetText(FText::FromString(TEXT("Сглаживание")));
  Label->SetFont(LabelTemplate->Font);
  Label->SetColorAndOpacity(LabelTemplate->ColorAndOpacity);
  MenuCursorFinish::SetRect(Canvas->AddChildToCanvas(Label), {845, 773}, {325, 62});
  auto* Combo = Tree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("VideoAntialiasing"));
  Combo->bIsVariable = true;
  Combo->Font = Template->Font;
  Combo->WidgetStyle = Template->WidgetStyle;
  Combo->ForegroundColor = Template->ForegroundColor;
  Combo->ContentPadding = Template->ContentPadding;
  SetDefaultOptions(Combo);
  MenuCursorFinish::SetRect(Canvas->AddChildToCanvas(Combo), {1175, 766}, {470, 68});
  CastChecked<UCanvasPanelSlot>(Tree->FindWidget(TEXT("VideoApply"))->Slot)->SetPosition({1160, 850});
  auto* Hint = Tree->FindWidget(TEXT("VideoFullscreenHint"));
  CastChecked<UCanvasPanelSlot>(Hint->Slot)->SetPosition({880, 931});
  FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
  Variable(Prefs, TEXT("AntialiasingMethod"), Type(UEdGraphSchema_K2::PC_Int), TEXT("1"));
  Compile(Prefs);
  Save(Prefs);
  Compile(S.Menu);
 }

 auto* G = Graph(S.Manager, TEXT("ApplyPreferences"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 auto* Exec = Start;
 auto* Choice = Ext(G, Prefs->GeneratedClass, TEXT("AntialiasingMethod"), V(G, TEXT("Prefs")));
 auto* String = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Choice, Pin(String, TEXT("InInt")));
 auto* Command = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
 Def(Command, TEXT("A"), TEXT("r.AntiAliasingMethod "));
 Link(Pin(String, TEXT("ReturnValue")), Pin(Command, TEXT("B")));
 auto* Apply = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("ExecuteConsoleCommand"));
 Link(Pin(Command, TEXT("ReturnValue")), Pin(Apply, TEXT("Command")));
 for (auto* Input : Tail) Link(Exec, Input);

 auto* Sync = Graph(S.Manager, TEXT("OpenSettings"));
 auto* AfterSync = Pin(LatestShiftIntegration::FindCall(Sync, TEXT("SyncVideoSettings")), TEXT("then"));
 const auto AfterSyncTail = AfterSync->LinkedTo;
 AfterSync->BreakAllPinLinks();
 Exec = AfterSync;
 auto* Control = Ext(Sync, S.Menu->GeneratedClass, TEXT("VideoAntialiasing"), V(Sync, TEXT("View")));
 Choice = Ext(Sync, Prefs->GeneratedClass, TEXT("AntialiasingMethod"), V(Sync, TEXT("Prefs")));
 Link(Choice, Pin(Flow(Sync, Exec, UComboBoxString::StaticClass(), TEXT("SetSelectedIndex"), Control), TEXT("Index")));
 for (auto* Input : AfterSyncTail) Link(Exec, Input);

 Declare(S.Manager, {TEXT("SaveAntialiasing")});
 G = Reset(S.Manager, TEXT("SaveAntialiasing"), Exec);
 Control = Ext(G, S.Menu->GeneratedClass, TEXT("VideoAntialiasing"), V(G, TEXT("View")));
 Choice = VideoSettings::GetValue(G, UComboBoxString::StaticClass(), TEXT("GetSelectedIndex"), Control);
 Put(G, Exec, Prefs->GeneratedClass, TEXT("AntialiasingMethod"), V(G, TEXT("Prefs")), Choice);
 Invoke(S.Manager, G, Exec, TEXT("ApplyPreferences"));
 Invoke(S.Manager, G, Exec, TEXT("SavePreferences"));
 Compile(S.Manager);

 G = Graph(S.Menu, TEXT("ApplyVideoSettings"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Node : Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(Node); C && C->GetFunctionName() == TEXT("SaveAntialiasing"))
   FBlueprintEditorUtils::RemoveNode(S.Menu, C, true);
 for (UEdGraphNode* Node : Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(Node); C && C->GetFunctionName() == TEXT("SaveSettings"))
  {
   Exec = Pin(C, TEXT("then"));
   Flow(G, Exec, S.Manager->GeneratedClass, TEXT("SaveAntialiasing"), V(G, TEXT("ManagerReference")));
  }
 Compile(S.Menu);
 Compile(S.Manager);
 Save(S.Manager);
 Save(S.Menu);
}

UCurveVector* RestCurve(const TCHAR* Name, bool Rotation)
{
 const FString Path = FString(TEXT("/Game/Bed_mechanic/")) + Name;
 auto* Curve = LoadObject<UCurveVector>(nullptr, *Path);
 if (!Curve)
 {
  Curve = NewObject<UCurveVector>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
  FAssetRegistryModule::AssetCreated(Curve);
 }
 for (auto& Axis : Curve->FloatCurves) Axis.Reset();
 const auto Ease = [](double A, double B, double Seconds)
 {
  const double T = FMath::Clamp((Seconds - A) / (B - A), 0., 1.);
  return T * T * (3. - 2. * T);
 };
 for (int Frame = 0; Frame <= 84; ++Frame)
 {
  const double T = Frame / 60.;
  const double Lean = Ease(0., .27, T) * (1. - Ease(.31, .92, T));
  const double Rise = Ease(.21, 1.16, T);
  const double Weight = Ease(.22, .52, T) * (1. - Ease(.64, 1.26, T));
  const double Sway = Weight * FMath::Sin((T - .20) * 9.);
  const double Bounce = Weight * FMath::Sin((T - .20) * 11.);
  const FVector Sample = Rotation
    ? FVector(.16 * Sway, -2.5 * Lean + .8 * Rise + .12 * Bounce, -.20 * Sway)
    : FVector(7.0 * Lean + 9. * Rise, .40 * Sway, -2.5 * Lean + 24. * Rise + .45 * Bounce);
  for (int Axis = 0; Axis < 3; ++Axis)
   Curve->FloatCurves[Axis].AddKey(T, Sample[Axis]);
 }
 WinterPass::SaveAsset(Curve);
 return Curve;
}

void StandAnimation(const FStoryAssets& S)
{
 auto* Bed = S.Bed;
 if (Graph(Bed, TEXT("UpdateStandingPose"))) return;
 auto* OffsetCurve = RestCurve(TEXT("CV_StandOffset"), false);
 auto* AngleCurve = RestCurve(TEXT("CV_StandRotation"), true);
 Variable(Bed, TEXT("StandStartTime"), StationBuild::Real(), TEXT("0"));
 Variable(Bed, TEXT("StandStartPosition"), Type(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()));
 Variable(Bed, TEXT("StandStartRotation"), Type(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FRotator>::Get()));
 Declare(Bed, {TEXT("UpdateStandingPose")});
 auto View = [](UEdGraph* G)
 {
  return Ext(G, UChildActorComponent::StaticClass(), TEXT("ChildActor"), V(G, TEXT("StandingView")));
 };
 auto* G = Graph(Bed, TEXT("BeginRestCamera"));
 auto* Setup = LatestShiftIntegration::FindCall(G, TEXT("K2_SetActorLocationAndRotation"));
 auto* Pose = Pin(Setup, TEXT("NewLocation"));
 auto* OldLift = UnlinkInput(Pose)->GetOwningNode();
 auto* Before = UnlinkInput(Pin(Setup, TEXT("execute")));
 auto* Exec = Before;
 auto* StartPosition = Pin(OldLift, TEXT("A"))->LinkedTo[0];
 Assign(G, Exec, TEXT("StandStartPosition"), StartPosition);
 Assign(G, Exec, TEXT("StandStartRotation"), Pin(Setup, TEXT("NewRotation"))->LinkedTo[0]);
 Assign(G, Exec, TEXT("StandStartTime"), WorldSeconds(G));
 Link(Exec, Pin(Setup, TEXT("execute")));
 Link(StartPosition, Pose);
 FBlueprintEditorUtils::RemoveNode(Bed, OldLift, true);
 auto* Blend = LatestShiftIntegration::FindCall(G, TEXT("SetViewTargetWithBlend"));
 Def(Blend, TEXT("BlendTime"), TEXT("0"));
 Exec = Pin(Blend, TEXT("then"));
 auto* Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 Link(Self(G), Pin(Timer, TEXT("Object")));
 Def(Timer, TEXT("FunctionName"), TEXT("UpdateStandingPose"));
 Def(Timer, TEXT("Time"), TEXT("0.0166667"));
 Def(Timer, TEXT("bLooping"), TEXT("true"));
 BlueprintReadability::Layout(*G, true);

 G = Reset(Bed, TEXT("UpdateStandingPose"), Exec);
 auto* ActorView = View(G);
 Exec = Pin(Branch(G, Exec, Valid(G, ActorView)), TEXT("then"));
 auto* Elapsed = Op(G, TEXT("Subtract_DoubleDouble"), WorldSeconds(G), V(G, TEXT("StandStartTime")));
 auto Sample = [&](UCurveVector* Curve)
 {
  auto* Read = Flow(G, Exec, UCurveVector::StaticClass(), TEXT("GetVectorValue"));
  Pin(Read, TEXT("self"))->DefaultObject = Curve;
  Link(Elapsed, Pin(Read, TEXT("InTime")));
  auto* Value = Pin(Read, TEXT("ReturnValue"));
  Schema->SplitPin(Value, false);
  return Value->SubPins;
 };
 const auto Offset = Sample(OffsetCurve);
 const auto Angles = Sample(AngleCurve);
 auto* StartRotation = V(G, TEXT("StandStartRotation"));
 Schema->SplitPin(StartRotation, false);
 auto* Heading = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"));
 Link(StartRotation->SubPins[2], Pin(Heading, TEXT("Yaw")));
 auto* Local = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"));
 for (int Axis = 0; Axis < 3; ++Axis)
  Link(Offset[Axis], Pin(Local, Axis == 0 ? TEXT("X") : Axis == 1 ? TEXT("Y") : TEXT("Z")));
 auto* Rotate = Call(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterGreater_VectorRotator"));
 Link(Pin(Local, TEXT("ReturnValue")), Pin(Rotate, TEXT("A")));
 Link(Pin(Heading, TEXT("ReturnValue")), Pin(Rotate, TEXT("B")));
 auto* Tilt = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"));
 for (int Axis = 0; Axis < 3; ++Axis)
  Link(Op(G, TEXT("Add_DoubleDouble"), StartRotation->SubPins[Axis], Angles[Axis]),
      Pin(Tilt, Axis == 0 ? TEXT("Roll") : Axis == 1 ? TEXT("Pitch") : TEXT("Yaw")));
 auto* Move = Flow(G, Exec, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), ActorView);
 Link(Op(G, TEXT("Add_VectorVector"), V(G, TEXT("StandStartPosition")), Pin(Rotate, TEXT("ReturnValue"))), Pin(Move, TEXT("NewLocation")));
 Link(Pin(Tilt, TEXT("ReturnValue")), Pin(Move, TEXT("NewRotation")));
 BlueprintReadability::Layout(*G, true);

 G = Graph(Bed, TEXT("EndRestCamera"));
 auto* Start = Pin(Entry(G), TEXT("then"));
 const auto Tail = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Exec = Start;
 auto* Clear = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"));
 Link(Self(G), Pin(Clear, TEXT("Object")));
 Def(Clear, TEXT("FunctionName"), TEXT("UpdateStandingPose"));
 for (auto* Input : Tail) Link(Exec, Input);
 BlueprintReadability::Layout(*G, true);
 G = Events(Bed);
 auto* Fade = LatestShiftIntegration::FindCall(G, TEXT("StartCameraFade"));
 Def(Pin(Fade, TEXT("execute"))->LinkedTo[0]->GetOwningNode(), TEXT("Duration"), TEXT("1.14"));
 BlueprintReadability::Layout(*G, true);
 Compile(Bed);
 Save(Bed);
}

void Frost()
{
 auto* Glass = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Materials/M_RoomClearGlass"));
 auto* Frost = Cast<UMaterialExpressionCustom>(Glass->Opacity.Expression);
 if (!Frost || Frost->Description != TEXT("Ice crystals at the edges of each window"))
 {
  using namespace WinterPass;
  Frost = Expression<UMaterialExpressionCustom>(Glass);
  Frost->Description = TEXT("Ice crystals at the edges of each window");
  Frost->OutputType = CMOT_Float1;
  for (const auto& Source : {TPair<const TCHAR*, const TCHAR*>(TEXT("Center"), TEXT("ObjectPositionWS")),
       {TEXT("Bounds"), TEXT("ObjectBounds")}})
  {
   const FString Path = FString(TEXT("/Script/Engine.MaterialExpression")) + Source.Value;
   auto* Class = LoadClass<UMaterialExpression>(nullptr, *Path);
   auto* Expression = NewObject<UMaterialExpression>(Glass, Class);
   Glass->Expressions.Add(Expression);
   Input(Frost, Source.Key, Expression);
  }
  Input(Frost, TEXT("P"), Expression<UMaterialExpressionWorldPosition>(Glass));
  Glass->Opacity.Connect(0, Frost);
 }
 Frost->Code = TEXT(R"shader(
struct FrostPattern {
 float Noise(float2 p) {
  float2 cell = floor(p);
  float2 f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  float base = dot(cell, float2(127.1, 311.7));
  float4 seed = frac(sin(base + float4(0.0, 127.1, 311.7, 438.8)) * 43758.5453);
  return lerp(lerp(seed.x, seed.y, f.x), lerp(seed.z, seed.w, f.x), f.y);
 }
};
FrostPattern ice;
float u = Bounds.x < Bounds.y ? P.y - Center.y : P.x - Center.x;
float v = P.z - Center.z;
float side = max(Bounds.x, Bounds.y) - abs(u);
float bottom = Bounds.z + v;
float top = Bounds.z - v;
float2 uv = float2(u, v) + Center.xy * .06;
float cloud = ice.Noise(uv * .062);
float flecks = ice.Noise(uv * .33 + 21.0);
float grain = lerp(ice.Noise(uv * 1.12 - 13.0), .5, saturate(length(fwidth(uv)) * .8));
float accumulated = 1.0 - smoothstep(0.0, lerp(5.0, 17.0, cloud), bottom);
float rim = 1.0 - smoothstep(0.0, lerp(2.0, 8.0, cloud), side);
float head = 1.0 - smoothstep(0.0, lerp(1.8, 5.5, cloud), top);
float corners = accumulated * rim;
float softIce = max(accumulated * .62, max(rim * .40, head * .22)) + corners * .27;
float crystalCoverage = .28 + .48 * smoothstep(.16, .86, flecks) + .17 * grain;
return .018 + .62 * saturate(softIce * crystalCoverage);
)shader");
 auto* Tint = Cast<UMaterialExpressionConstant3Vector>(Glass->EmissiveColor.Expression);
 const FLinearColor GlassColor(.23f, .29f, .33f);
 if (Tint) Tint->Constant = GlassColor;
 else Glass->EmissiveColor.Connect(0, WinterPass::Color(Glass, GlassColor));
 WinterPass::Finish(Glass);
}

void Apply()
{
 const FStoryAssets S;
 Mail(S);
 Mouse(S);
 Antialiasing(S);
 VideoSettings::StylePublishedSettings(S.Menu);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);
 Save(S.Menu);
 StandAnimation(S);
 Frost();
 StationOperatorMesh::Install();
 Save(S.Manager);
 UE_LOG(LogTemp, Display, TEXT("STATION FINISH COMPLETE"));
}
}
