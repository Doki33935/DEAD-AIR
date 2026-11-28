// Editor-only wiring around the incoming mail, report, and bed Blueprints.
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_CustomEvent.h"
#include "Components/ButtonSlot.h"

namespace LatestShiftIntegration {
using namespace ReceiverUpgrade;

UK2Node_CallFunction* FindCall(UEdGraph* Graph, FName Name, bool Required = true)
{
 for (UEdGraphNode* Node : Graph->Nodes)
  if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == Name)
   return Call;
 check(!Required);
 return nullptr;
}

UK2Node_VariableSet* FindStore(UEdGraph* Graph, FName Name, bool Required = true)
{
 for (UEdGraphNode* Node : Graph->Nodes)
  if (auto* Store = Cast<UK2Node_VariableSet>(Node); Store && Store->GetVarName() == Name)
   return Store;
 check(!Required);
 return nullptr;
}

UEdGraphPin* UnlinkInput(UEdGraphPin* Input)
{
 check(Input->LinkedTo.Num() == 1);
 auto* Upstream = Input->LinkedTo[0];
 Input->BreakAllPinLinks();
 return Upstream;
}

UK2Node_CallArrayFunction* ArrayOperation(UEdGraph* Graph, const TCHAR* Name, UEdGraphPin* Array)
{
 auto* Call = Node<UK2Node_CallArrayFunction>(Graph);
 Call->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(Name));
 Call->AllocateDefaultPins();
 Link(Array, Pin(Call, TEXT("TargetArray")));
 return Call;
}

void MonitorBridge(UBlueprint* Monitor, UWidgetBlueprint* Screen)
{
 if (Graph(Monitor, TEXT("ResetShiftReport"))) return;
 auto* Open = Graph(Monitor, TEXT("OpenDocument"));
 auto* Index = Pin(Entry(Open), TEXT("DocumentID"));
 auto* ValidIndex = ArrayOperation(Open, TEXT("Array_IsValidIndex"), V(Open, TEXT("ST_term_ref")));
 Link(Index, Pin(ValidIndex, TEXT("IndexToTest")));
 auto* Play = FindCall(Open, TEXT("PlayComputerClick"));
 auto* Gate = Branch(Open, UnlinkInput(Pin(Play, TEXT("execute"))), Pin(ValidIndex, TEXT("ReturnValue")));
 Link(Pin(Gate, TEXT("then")), Pin(Play, TEXT("execute")));

 // The previous save format used names. Keep the field and record the new row index as a name.
 auto* MarkRead = FindCall(Open, TEXT("Array_AddUnique"));
 auto* IndexText = Call(Open, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Index, Pin(IndexText, TEXT("InInt")));
 auto* IndexName = Call(Open, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(Pin(IndexText, TEXT("ReturnValue")), Pin(IndexName, TEXT("InString")));
 Link(Pin(IndexName, TEXT("ReturnValue")), Pin(MarkRead, TEXT("NewItem")));
 for (UEdGraphNode* Node : Open->Nodes)
  if (auto* Write = Cast<UK2Node_CallFunction>(Node); Write && Write->GetFunctionName() == TEXT("SetText") && !Pin(Write, TEXT("then"))->LinkedTo.Num())
  {
   Link(Pin(Write, TEXT("then")), Pin(MarkRead, TEXT("execute")));
   break;
  }

 auto* Add = Graph(Monitor, TEXT("AddEmail"));
 auto* OldOpen = FindCall(Add, TEXT("OpenDocument"));
 auto* Exec = UnlinkInput(Pin(OldOpen, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(Monitor, OldOpen, true);
 Invoke(Monitor, Add, Exec, TEXT("RefreshUI"));

 auto* Button = CastChecked<UButton>(Screen->WidgetTree->FindWidget(TEXT("Zapischik_1")));
 if (!Button->GetContent())
 {
  auto* Label = Screen->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CreateReportLabel"));
  auto Font = CastChecked<UTextBlock>(Screen->WidgetTree->FindWidget(TEXT("JournalBody")))->Font;
  Font.Size = 20;
  Label->SetFont(Font);
  Label->SetText(FText::FromString(TEXT("Отчёт")));
  Label->SetColorAndOpacity(FSlateColor(FLinearColor(.07f, .08f, .06f)));
  auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Label));
  Slot->SetHorizontalAlignment(HAlign_Center);
  Slot->SetVerticalAlignment(VAlign_Center);
  FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Screen);
  Compile(Screen);
  Save(Screen);
 }

 UEdGraphPin* ResetExec;
 auto* ResetShift = Reset(Monitor, TEXT("ResetShiftReport"), ResetExec);
 Assign(ResetShift, ResetExec, TEXT("currentShiftTask"), nullptr, TEXT("false"));
 Assign(ResetShift, ResetExec, TEXT("DisableMail"), nullptr, TEXT("false"));
 auto* Widget = V(ResetShift, TEXT("Widget_0"));
 UClass* ScreenClass = Screen->GeneratedClass;
 ResetExec = Pin(Branch(ResetShift, ResetExec, Valid(ResetShift, Widget)), TEXT("then"));
 Put(ResetShift, ResetExec, ScreenClass, TEXT("IsFull?"), Widget, nullptr, TEXT("false"));
 Put(ResetShift, ResetExec, ScreenClass, TEXT("CurrentCode"), Widget);
 Put(ResetShift, ResetExec, ScreenClass, TEXT("WarningsRep"), Widget);
 Invoke(Monitor, ResetShift, ResetExec, TEXT("CloseReport"));
 Compile(Monitor);
 Save(Monitor);
}

void CheckpointBridge(UBlueprint* Manager, UBlueprint* Monitor, UBlueprint* Checkpoint)
{
 auto* Capture = Graph(Manager, TEXT("CaptureDeskExtras"));
 if (FindStore(Capture, TEXT("ShiftInbox"), false)) return;
 const auto* Inbox = Monitor->NewVariables.FindByPredicate([](const FBPVariableDescription& V) { return V.VarName == TEXT("ST_term_ref"); });
 check(Inbox && Inbox->VarType.ContainerType == EPinContainerType::Array);
 Variable(Checkpoint, TEXT("ShiftInbox"), Inbox->VarType);
 Variable(Checkpoint, TEXT("CurrentShift"), Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 Variable(Checkpoint, TEXT("isShiftComplete"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Compile(Checkpoint);
 Save(Checkpoint);

 UClass* MonitorClass = Monitor->GeneratedClass;
 UClass* SaveClass = Checkpoint->GeneratedClass;
 auto* Store = FindStore(Capture, TEXT("ReadDocuments"));
 auto* Target = Pin(FindStore(Capture, TEXT("MonitorPowered")), TEXT("MonitorPowered"))->LinkedTo[0];
 auto* Actor = Pin(Target->GetOwningNode(), TEXT("self"))->LinkedTo[0];
 auto* Data = V(Capture, TEXT("Data"));
 auto* Exec = UnlinkInput(Pin(Store, TEXT("execute")));
 Put(Capture, Exec, SaveClass, TEXT("ShiftInbox"), Data, Ext(Capture, MonitorClass, TEXT("ST_term_ref"), Actor));
 for (const TCHAR* Field : {TEXT("CurrentShift"), TEXT("isShiftComplete")})
  Put(Capture, Exec, SaveClass, Field, Data, V(Capture, Field));
 Link(Exec, Pin(Store, TEXT("execute")));

 auto* Restore = Graph(Manager, TEXT("RestoreDeskExtras"));
 Store = FindStore(Restore, TEXT("ReadMessages"));
 Actor = Pin(Store, TEXT("self"))->LinkedTo[0];
 Data = V(Restore, TEXT("Data"));
 auto* Refresh = FindCall(Restore, TEXT("RefreshUI"));
 Exec = UnlinkInput(Pin(Refresh, TEXT("execute")));
 for (const TCHAR* Field : {TEXT("CurrentShift"), TEXT("isShiftComplete")})
  Assign(Restore, Exec, Field, Ext(Restore, SaveClass, Field, Data));
 Put(Restore, Exec, MonitorClass, TEXT("ST_term_ref"), Actor, Ext(Restore, SaveClass, TEXT("ShiftInbox"), Data));
 // An older slot has an empty array. The imported initializer restores the starter table and de-duplicates it.
 Flow(Restore, Exec, MonitorClass, TEXT("InitializeMonitor"), Actor);
 Link(Exec, Pin(Refresh, TEXT("execute")));

 auto* NewGame = Graph(Manager, TEXT("ResetDeskExtras"));
 auto* Start = Pin(Entry(NewGame), TEXT("then"));
 const auto Next = Start->LinkedTo;
 Start->BreakAllPinLinks();
 Exec = Start;
 Assign(NewGame, Exec, TEXT("CurrentShift"), nullptr, TEXT("0"));
 Assign(NewGame, Exec, TEXT("isShiftComplete"), nullptr, TEXT("false"));
 for (auto* PinToRestore : Next) Link(Exec, PinToRestore);
 Refresh = FindCall(NewGame, TEXT("RefreshUI"));
 Actor = Pin(Refresh, TEXT("self"))->LinkedTo[0];
 Exec = UnlinkInput(Pin(Refresh, TEXT("execute")));
 auto* Clear = ArrayOperation(NewGame, TEXT("Array_Clear"), Ext(NewGame, MonitorClass, TEXT("ST_term_ref"), Actor));
 Link(Exec, Pin(Clear, TEXT("execute")));
 Exec = Pin(Clear, TEXT("then"));
 Flow(NewGame, Exec, MonitorClass, TEXT("InitializeMonitor"), Actor);
 Flow(NewGame, Exec, MonitorClass, TEXT("ResetShiftReport"), Actor);
 Link(Exec, Pin(Refresh, TEXT("execute")));
 Compile(Manager);
 Save(Manager);
}

void BedBridge(UBlueprint* Bed, UBlueprint* Monitor, UBlueprint* Manager, UBlueprint* Controller)
{
 auto* Focus = ReceiverUpgrade::Graph(Controller, TEXT("FocusInstrument"));
 if (FindCall(Focus, TEXT("BeginRest"), false)) return;
 auto* Graph = Events(Bed);
 UK2Node_ComponentBoundEvent* OldClick = nullptr;
 for (UEdGraphNode* Node : Graph->Nodes)
  if (auto* Event = Cast<UK2Node_ComponentBoundEvent>(Node); Event && Event->ComponentPropertyName == TEXT("BedBase")) OldClick = Event;
 check(OldClick);
 auto* Rest = Node<UK2Node_CustomEvent>(Graph);
 Rest->CustomFunctionName = TEXT("BeginRest");
 Rest->NodePosX = OldClick->NodePosX;
 Rest->NodePosY = OldClick->NodePosY;
 Rest->AllocateDefaultPins();
 const auto AfterClick = Pin(OldClick, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(Bed, OldClick, true);
 for (auto* Next : AfterClick) Link(Pin(Rest, TEXT("then")), Next);

 auto* Reset = FindStore(Graph, TEXT("isShiftComplete"));
 auto* SaveCall = FindCall(Graph, TEXT("CaptureAndSave"));
 auto* ManagerRef = Pin(SaveCall, TEXT("self"))->LinkedTo[0];
 auto* Advance = UnlinkInput(Pin(SaveCall, TEXT("execute")));
 Pin(SaveCall, TEXT("then"))->BreakAllPinLinks();
 FBlueprintEditorUtils::RemoveNode(Bed, SaveCall, true);
 Link(Advance, Pin(Reset, TEXT("execute")));
 auto* Exec = Pin(Reset, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* MonitorRef = MenuBuild::Cast(Graph, Monitor->GeneratedClass, V(Graph, TEXT("MonitorRef")))->GetCastResultPin();
 auto* HasMonitor = Branch(Graph, Exec, Valid(Graph, MonitorRef));
 Exec = Pin(HasMonitor, TEXT("then"));
 Flow(Graph, Exec, Monitor->GeneratedClass, TEXT("ResetShiftReport"), MonitorRef);
 auto* Autosave = Flow(Graph, Exec, Manager->GeneratedClass, TEXT("SaveAuto"), ManagerRef);
 Link(Pin(HasMonitor, TEXT("else")), Pin(Autosave, TEXT("execute")));
 auto* Outcome = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(Ext(Graph, Manager->GeneratedClass, TEXT("LastSaveSucceeded"), ManagerRef), Pin(Outcome, TEXT("bPickA")));
 Def(Outcome, TEXT("A"), TEXT("Смена началась. Игра сохранена."));
 Def(Outcome, TEXT("B"), TEXT("Смена началась. Не удалось сохранить игру."));
 Put(Graph, Exec, Manager->GeneratedClass, TEXT("StatusMessage"), ManagerRef, Text(Graph, Pin(Outcome, TEXT("ReturnValue"))));
 for (auto* Next : Tail) Link(Exec, Next);

 auto* CanRest = CastChecked<UK2Node_IfThenElse>(Pin(FindCall(Graph, TEXT("UpdateScreenFade")), TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 auto* ValidManager = Branch(Graph, UnlinkInput(Pin(CanRest, TEXT("execute"))), Valid(Graph, ManagerRef));
 Link(Pin(ValidManager, TEXT("then")), Pin(CanRest, TEXT("execute")));

 InstrumentPresentation::BuildHover(Bed, {TEXT("BedBase")});
 auto* Body = CastChecked<UStaticMeshComponent>(StationBuild::SCS(Bed, TEXT("BedBase"))->ComponentTemplate);
 Body->SetCollisionProfileName(TEXT("BlockAll"));
 Body->SetRenderCustomDepth(false);
 CastChecked<UPrimitiveComponent>(StationBuild::SCS(Bed, TEXT("TriggerBox"))->ComponentTemplate)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Compile(Bed);
 Save(Bed);

 auto* Instrument = Pin(Entry(Focus), TEXT("Instrument"));
 auto* View = FindCall(Focus, TEXT("GetInstrumentView"));
 auto* SelectedBed = MenuBuild::Cast(Focus, Bed->GeneratedClass, Instrument)->GetCastResultPin();
 auto* IsBed = Branch(Focus, UnlinkInput(Pin(View, TEXT("execute"))), Valid(Focus, SelectedBed));
 Exec = Pin(IsBed, TEXT("then"));
 Flow(Focus, Exec, Bed->GeneratedClass, TEXT("BeginRest"), SelectedBed);
 InteractionRefactor::Return(Focus, Exec, TEXT("FocusInstrument"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("true"));
 Link(Pin(IsBed, TEXT("else")), Pin(View, TEXT("execute")));

 auto* Hover = ReceiverUpgrade::Graph(Controller, TEXT("SetHoveredInstrument"));
 const auto Nodes = Hover->Nodes;
 auto* Selected = MenuBuild::Cast(Hover, Bed->GeneratedClass, Pin(Entry(Hover), TEXT("Instrument")))->GetCastResultPin();
 for (UEdGraphNode* Node : Nodes)
  if (auto* Store = Cast<UK2Node_VariableSet>(Node); Store && Store->GetVarName() == TEXT("InstrumentHint"))
  {
   auto* Hint = Pin(Store, TEXT("InstrumentHint"));
   if (!Hint->LinkedTo.Num()) continue;
   auto* Convert = Hint->LinkedTo[0]->GetOwningNode();
   auto* StringPin = Pin(Convert, TEXT("InString"));
   if (!StringPin->LinkedTo.Num() || Pin(StringPin->LinkedTo[0]->GetOwningNode(), TEXT("A"))->DefaultValue.IsEmpty()) continue;
   auto* Choice = Call(Hover, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
   Def(Choice, TEXT("A"), TEXT("ЛКМ - Отдых"));
   Def(Choice, TEXT("B"), TEXT("ЛКМ - Приблизить"));
   Link(Valid(Hover, Selected), Pin(Choice, TEXT("bPickA")));
   Hint->BreakAllPinLinks();
   Link(Text(Hover, Pin(Choice, TEXT("ReturnValue"))), Hint);
  }
 BlueprintReadability::Layout(*Focus);
 BlueprintReadability::Layout(*Hover);
 Compile(Controller);
 Save(Controller);
}

void ExtendGazeInBedView(UBlueprint* Controller)
{
 auto* Gaze = Graph(Controller, TEXT("UpdateInstrumentGaze"));
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 check(Gaze && Rig);
 for (UEdGraphNode* Node : Gaze->Nodes)
  if (auto* Multiply = Cast<UK2Node_CallFunction>(Node); Multiply && Multiply->GetFunctionName() == TEXT("Multiply_VectorFloat"))
  {
   auto* Distance = Pin(Multiply, TEXT("B"));
   if (Distance->LinkedTo.Num()) return;
   // The overview turns from the desk to the other end of the room without moving the eye.
   auto* Turn = Ext(Gaze, Rig->GeneratedClass, TEXT("RoomTurn"), V(Gaze, TEXT("CameraRig")));
   auto* BedView = Op(Gaze, TEXT("GreaterEqual_DoubleDouble"), Turn, nullptr, TEXT("0.85"));
   auto* Length = Call(Gaze, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
   Def(Length, TEXT("A"), TEXT("620"));
   Def(Length, TEXT("B"), Distance->DefaultValue);
   Link(BedView, Pin(Length, TEXT("bPickA")));
   Link(Pin(Length, TEXT("ReturnValue")), Distance);
   BlueprintReadability::Layout(*Gaze);
   Compile(Controller);
   Save(Controller);
   return;
  }
 checkNoEntry();
}

void PlaceBed(UBlueprint* Bed)
{
 for (const TCHAR* Map : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Map, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  if (auto* Existing = InteractionAccess::Find(World, TEXT("BedBP_C")))
  {
   UE_LOG(LogTemp, Display, TEXT("SHIFT BED KEPT %s %s"), Map, *Existing->GetName());
   continue;
  }
  AStaticMeshActor* Prop = nullptr;
  for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
   if (UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh(); Mesh && Mesh->GetFName() == TEXT("SM_Military_Bed_2"))
   {
    check(!Prop);
    Prop = *It;
   }
  check(Prop);
  auto* OldMesh = Prop->GetStaticMeshComponent();
  const auto Pose = Prop->GetActorTransform();
  FActorSpawnParameters Params;
  Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Actor = World->SpawnActor<AActor>(Bed->GeneratedClass, Pose, Params);
  check(Actor);
  Actor->SetActorLabel(Prop->GetActorLabel());
  Actor->SetFolderPath(Prop->GetFolderPath());
  Actor->Tags = Prop->Tags;
  auto* Mesh = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(Actor, TEXT("BedBase")));
  Mesh->SetStaticMesh(OldMesh->GetStaticMesh());
  Mesh->SetWorldTransform(OldMesh->GetComponentTransform());
  for (int32 I = 0; I < OldMesh->GetNumMaterials(); ++I) Mesh->SetMaterial(I, OldMesh->GetMaterial(I));
  check(Actor->GetActorTransform().Equals(Pose, .0001));
  check(World->EditorDestroyActor(Prop, true));
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
  UE_LOG(LogTemp, Display, TEXT("SHIFT BED SAVED %s %s %s"), Map, *Actor->GetName(), *Pose.ToHumanReadableString());
 }
}

void Build()
{
 auto* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 auto* Screen = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"));
 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 auto* Bed = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Bed_mechanic/BedBP"));
 auto* Controller = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 auto* Checkpoint = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_StationCheckpoint"));
 check(Monitor && Screen && Manager && Bed && Controller && Checkpoint);
 MonitorBridge(Monitor, Screen);
 CheckpointBridge(Manager, Monitor, Checkpoint);
 BedBridge(Bed, Monitor, Manager, Controller);
 ExtendGazeInBedView(Controller);
 PlaceBed(Bed);
 UE_LOG(LogTemp, Display, TEXT("LATEST SHIFT INTEGRATION COMPLETE"));
}
}
