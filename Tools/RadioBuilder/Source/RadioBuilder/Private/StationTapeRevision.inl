namespace StationTapeRevision {
using namespace StoryPilot;

const FVector SecondTrayOffset(-23, 0, 0);

void FitTray(const FStoryAssets& S)
{
 auto* Tray = StationBuild::SCS(S.Deck, TEXT("CassetteTray"));
 check(Tray);
 auto* Second = TerminalIntegration::Part(S.Deck, Tray, TEXT("SecondCassetteTray"), USceneComponent::StaticClass());
 CastChecked<USceneComponent>(Second->ComponentTemplate)->SetRelativeLocation(SecondTrayOffset);
}

UEdGraphPin* ActiveTray(UEdGraph* G)
{
 auto* Choose = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectObject"));
 Link(StoryFinale::ActorEqual(G, V(G, TEXT("CassetteReference")), V(G, TEXT("StoryPhysicalT1"))), Pin(Choose, TEXT("bSelectA")));
 Link(V(G, TEXT("SecondCassetteTray")), Pin(Choose, TEXT("A")));
 Link(V(G, TEXT("CassetteTray")), Pin(Choose, TEXT("B")));
 return MenuBuild::Cast(G, USceneComponent::StaticClass(), Pin(Choose, TEXT("ReturnValue")))->GetCastResultPin();
}

void DeclareDeck(const FStoryAssets& S)
{
 FitTray(S);
 auto TapeType = Type(UEdGraphSchema_K2::PC_Object, S.Cassette->GeneratedClass);
 for (const auto* Name : {TEXT("StoryOriginalTape"), TEXT("StoryPhysicalT1")}) Variable(S.Deck, Name, TapeType, TEXT("None"));
 TerminalIntegration::Function(S.Deck, TEXT("UsePhysicalCassette"), {{TEXT("Pickup"), TapeType}});
 TerminalIntegration::Function(S.Deck, TEXT("RestorePhysicalT1"), {{TEXT("UseT1"), Type(UEdGraphSchema_K2::PC_Boolean)}});
 Declare(S.Deck, {TEXT("SpawnPhysicalT1"), TEXT("UseOriginalCassette")});
}

void DeclareTape(const FStoryAssets& S)
{
 DeclareDeck(S);
 Declare(S.Manager, {TEXT("ShowNightShiftT1"), TEXT("RestoreStoryCassettes")});
}

void SpawnCassette(const FStoryAssets& S, const TCHAR* Function, const TCHAR* Reference,
 const TCHAR* Anchor, const TCHAR* Label = nullptr)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Deck, Function, Exec);
 auto* OriginalTape = V(G, TEXT("StoryOriginalTape"));
 auto* Ready = Branch(G, Exec, And(G, Not(G, Valid(G, V(G, Reference))), Valid(G, V(G, TEXT("CassetteReference")))));
 auto* Saved = Branch(G, Pin(Ready, TEXT("then")), Valid(G, OriginalTape));
 auto* Remember = Pin(Saved, TEXT("else"));
 Assign(G, Remember, TEXT("StoryOriginalTape"), V(G, TEXT("CassetteReference")));
 Exec = Remember;
 auto* Tray = V(G, Anchor);
 auto* Transform = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
 Link(StoryFinale::Arg(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), Tray), Pin(Transform, TEXT("Location")));
 Link(StoryFinale::Arg(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentRotation"), Tray), Pin(Transform, TEXT("Rotation")));
 Link(StoryFinale::Arg(G, AActor::StaticClass(), TEXT("GetActorScale3D"), OriginalTape), Pin(Transform, TEXT("Scale")));
 auto* At = Pin(Transform, TEXT("ReturnValue"));
 auto* Spawn = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"));
 Pin(Spawn, TEXT("ActorClass"))->DefaultObject = S.Cassette->GeneratedClass;
 Def(Spawn, TEXT("CollisionHandlingOverride"), TEXT("AlwaysSpawn"));
 Link(At, Pin(Spawn, TEXT("SpawnTransform")));
 Link(Pin(Saved, TEXT("then")), Pin(Spawn, TEXT("execute")));
 auto* Finish = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"));
 Link(Pin(Spawn, TEXT("ReturnValue")), Pin(Finish, TEXT("Actor")));
 Link(At, Pin(Finish, TEXT("SpawnTransform")));
 auto* Tape = MenuBuild::Cast(G, S.Cassette->GeneratedClass, Pin(Finish, TEXT("ReturnValue")))->GetCastResultPin();
 Exec = Pin(Branch(G, Exec, Valid(G, Tape)), TEXT("then"));
 Assign(G, Exec, Reference, Tape);
 Put(G, Exec, S.Cassette->GeneratedClass, TEXT("DeckReference"), Tape, Self(G));
 if (Label)
 {
  auto* Face = Ext(G, S.Cassette->GeneratedClass, TEXT("CassetteLabel"), Tape);
  auto* Set = Flow(G, Exec, UTextRenderComponent::StaticClass(), TEXT("K2_SetText"), Face);
  Link(Text(G, String(G, Label)), Pin(Set, TEXT("Value")));
 }
 auto* Attach = Flow(G, Exec, AActor::StaticClass(), TEXT("K2_AttachToComponent"), Tape);
 Link(Tray, Pin(Attach, TEXT("Parent")));
 for (const auto* Rule : {TEXT("LocationRule"), TEXT("RotationRule")}) Def(Attach, Rule, TEXT("SnapToTarget"));
 Def(Attach, TEXT("ScaleRule"), TEXT("KeepWorld"));
 Def(Attach, TEXT("bWeldSimulatedBodies"), TEXT("false"));
 auto* Shell = Ext(G, S.Cassette->GeneratedClass, TEXT("CassetteShell"), Tape);
 auto* Response = Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionResponseToChannel"), Shell);
 Def(Response, TEXT("Channel"), TEXT("ECC_Visibility"));
 Def(Response, TEXT("NewResponse"), TEXT("ECR_Block"));
 Def(Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), Shell), TEXT("NewType"), TEXT("QueryOnly"));
}

void SpawnT1Graph(const FStoryAssets& S)
{
 SpawnCassette(S, TEXT("SpawnPhysicalT1"), TEXT("StoryPhysicalT1"), TEXT("SecondCassetteTray"),
  StationBuild::SCS(S.Cassette, TEXT("CassetteLabel")) ? TEXT("T1") : nullptr);
}

void SpawnAndSelect(const FStoryAssets& S)
{
 SpawnT1Graph(S);
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Deck, TEXT("UseOriginalCassette"), Exec);
 auto* Original = V(G, TEXT("StoryOriginalTape"));
 Exec = Pin(Branch(G, Exec, Valid(G, Original)), TEXT("then"));
 Assign(G, Exec, TEXT("CassetteReference"), Original);

 G = Reset(S.Deck, TEXT("RestorePhysicalT1"), Exec);
 Invoke(S.Deck, G, Exec, TEXT("SpawnPhysicalT1"));
 auto* T1 = V(G, TEXT("StoryPhysicalT1"));
 Exec = Pin(Branch(G, Exec, Valid(G, T1)), TEXT("then"));
 auto* Select = Branch(G, Exec, Pin(Entry(G), TEXT("UseT1")));
 auto* Take = Pin(Select, TEXT("then"));
 Assign(G, Take, TEXT("CassetteReference"), T1);
 auto* OriginalPath = Pin(Select, TEXT("else"));
 Invoke(S.Deck, G, OriginalPath, TEXT("UseOriginalCassette"));

 G = Reset(S.Deck, TEXT("UsePhysicalCassette"), Exec);
 auto* Pickup = Pin(Entry(G), TEXT("Pickup"));
 auto* Eligible = And(G, V(G, TEXT("ControlsEnabled")), Valid(G, Pickup));
 Exec = Pin(Branch(G, Exec, Eligible), TEXT("then"));
 auto* Already = Branch(G, Exec, StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("CassetteReference"))));
 auto* Usual = Pin(Already, TEXT("then"));
 Invoke(S.Deck, G, Usual, TEXT("ToggleCassette"));
 auto* Free = Not(G, Or(G, V(G, TEXT("HasCassette")), V(G, TEXT("CassetteMoving"))));
 Exec = Pin(Branch(G, Pin(Already, TEXT("else")), Free), TEXT("then"));
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* Night = Ext(G, S.Manager->GeneratedClass, TEXT("StoryTXActive"), Manager);
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Manager), Not(G, Night))), TEXT("then"));
 auto* IsT1 = StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("StoryPhysicalT1")));
 auto* Known = Or(G, IsT1, StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("StoryOriginalTape"))));
 Exec = Pin(Branch(G, Exec, Known), TEXT("then"));
 auto* TapeID = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(LabelChoice(G, IsT1, TEXT("StoryT1"), TEXT("TEST_LINK")), Pin(TapeID, TEXT("InString")));
 Assign(G, Exec, TEXT("CassetteReference"), Pickup);
 Assign(G, Exec, TEXT("TapeID"), Pin(TapeID, TEXT("ReturnValue")));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryT1Selected"), Manager, IsT1);
 Invoke(S.Deck, G, Exec, TEXT("BeginCassetteInsert"));

 for (const auto* Name : {TEXT("UpdateCassettePlacement"), TEXT("BeginCassetteEject")})
 {
  G = Graph(S.Deck, Name);
  const auto Nodes = G->Nodes;
  for (auto Node : Nodes)
   if (auto* Get = Cast<UK2Node_VariableGet>(Node); Get && Get->GetVarName() == TEXT("CassetteTray"))
   {
    auto* Output = Pin(Get, TEXT("CassetteTray"));
    auto* Chosen = ActiveTray(G);
    const auto Uses = Output->LinkedTo;
    FBlueprintEditorUtils::RemoveNode(S.Deck, Get, true);
    for (auto* Use : Uses) Link(Chosen, Use);
   }
 }

 G = Events(S.Cassette);
 const auto Routes = G->Nodes;
 for (auto Node : Routes)
  if (auto* Old = Cast<UK2Node_CallFunction>(Node); Old && Old->GetFunctionName() == TEXT("ToggleCassette"))
  {
   Exec = UnlinkInput(Pin(Old, TEXT("execute")));
   auto* Deck = UnlinkInput(Pin(Old, TEXT("self")));
   const auto Ends = Pin(Old, TEXT("then"))->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Cassette, Old, true);
   auto* Use = CallTo(G, Exec, S.Deck, TEXT("UsePhysicalCassette"), Deck);
   Link(Self(G), Pin(Use, TEXT("Pickup")));
   for (auto* End : Ends) Link(Exec, End);
  }
}

void StoryHooks(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("ShowNightShiftT1"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto* NoT1 = Not(G, Valid(G, Ext(G, S.Deck->GeneratedClass, TEXT("StoryPhysicalT1"), Deck)));
 Exec = Pin(Branch(G, Exec, And(G, Valid(G, Deck), And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")), NoT1))), TEXT("then"));
 CallTo(G, Exec, S.Deck, TEXT("SpawnPhysicalT1"), Deck);
 StationRevision::PlayThought(G, Exec, TEXT("ThoughtTX"), TEXT("[Я] Этой кассеты здесь не было."));

 G = Graph(S.Manager, TEXT("WakeStory"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Invoke(S.Manager, G, Exec, TEXT("ShowNightShiftT1"));
 Link(Exec, Tail);

 G = Reset(S.Manager, TEXT("RestoreStoryCassettes"), Exec);
 Deck = V(G, TEXT("DeckReference"));
 auto* T1 = Ext(G, S.Deck->GeneratedClass, TEXT("StoryPhysicalT1"), Deck);
 auto* SavedShift = Ext(G, S.Checkpoint->GeneratedClass, TEXT("CurrentShift"), V(G, TEXT("Data")));
 auto* AfterRest = Not(G, Eq(G, SavedShift, TEXT("0")));
 auto* Finished = Branch(G, Exec, AfterRest);
 Exec = Pin(Finished, TEXT("then"));
 auto* Choose = CallTo(G, Exec, S.Deck, TEXT("RestorePhysicalT1"), Deck);
 Link(And(G, V(G, TEXT("StoryT1Selected")), Not(G, V(G, TEXT("StoryTXActive")))), Pin(Choose, TEXT("UseT1")));
 Exec = Pin(Finished, TEXT("else"));
 CallTo(G, Exec, S.Deck, TEXT("UseOriginalCassette"), Deck);
 Exec = Pin(Branch(G, Exec, Valid(G, T1)), TEXT("then"));
 Flow(G, Exec, AActor::StaticClass(), TEXT("K2_DestroyActor"), T1);
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("StoryPhysicalT1"), Deck, nullptr, TEXT("None"));

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 const auto Restore = G->Nodes;
 for (auto Node : Restore)
  if (auto* Write = Cast<UK2Node_VariableSet>(Node); Write && Write->GetVarName() == TEXT("TapeID"))
  {
   auto* At = Pin(Write, TEXT("execute"));
   Exec = UnlinkInput(At);
   Invoke(S.Manager, G, Exec, TEXT("RestoreStoryCassettes"));
   Link(Exec, At);
  }

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* Thought = LatestShiftIntegration::FindCall(G, TEXT("ThoughtAfterTX"), false);
 if (Thought)
 {
  Exec = UnlinkInput(Pin(Thought, TEXT("execute")));
  const auto Ends = Pin(Thought, TEXT("then"))->LinkedTo;
  FBlueprintEditorUtils::RemoveNode(S.Manager, Thought, true);
  Assign(G, Exec, TEXT("StoryThoughtCaption"), Text(G, String(G, TEXT("[Я] Радио и дека включились сами."))));
  Assign(G, Exec, TEXT("StoryThoughtUntil"), Op(G, TEXT("Add_DoubleDouble"), WorldSeconds(G), nullptr, TEXT("3.2")));
  for (auto* End : Ends) Link(Exec, End);
 }
}

void RefineT1(const FStoryAssets& S)
{
 Declare(S.Manager, {TEXT("NoticePhysicalT1")});
 auto* G = Graph(S.Manager, TEXT("ShowNightShiftT1"));
 auto* Voice = LatestShiftIntegration::FindCall(G, TEXT("PlaySound2D"));
 auto* Exec = UnlinkInput(Pin(Voice, TEXT("execute")));
 auto* Caption = LatestShiftIntegration::FindStore(G, TEXT("StoryThoughtCaption"));
 auto* Until = LatestShiftIntegration::FindStore(G, TEXT("StoryThoughtUntil"));
 for (auto* Step : {static_cast<UEdGraphNode*>(Voice), static_cast<UEdGraphNode*>(Caption), static_cast<UEdGraphNode*>(Until)})
  FBlueprintEditorUtils::RemoveNode(S.Manager, Step, true);
 StoryFinale::Timer(G, Exec, TEXT("NoticePhysicalT1"), TEXT("1.32"));
 G = Reset(S.Manager, TEXT("NoticePhysicalT1"), Exec);
 Exec = Pin(Branch(G, Exec, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1"))), TEXT("then"));
 StationRevision::PlayThought(G, Exec, TEXT("ThoughtTX"), TEXT("[Я] Этой кассеты здесь не было."));

 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  G = Graph(S.Manager, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  StationRevision::ConnectTimer(G, Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer")), TEXT("NoticePhysicalT1"));
  Link(Exec, Tail);
 }

 G = Graph(S.Manager, TEXT("RestoreStoryCassettes"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Read = Cast<UK2Node_VariableGet>(Node); Read && Read->GetVarName() == TEXT("CurrentShift") && Read->VariableReference.IsSelfContext())
  {
   auto* Out = Pin(Read, TEXT("CurrentShift"));
   const auto Readers = Out->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Manager, Read, true);
   auto* Saved = Ext(G, S.Checkpoint->GeneratedClass, TEXT("CurrentShift"), V(G, TEXT("Data")));
   for (auto* Reader : Readers) Link(Saved, Reader);
  }

 G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 Exec = Pin(LatestShiftIntegration::FindStore(G, TEXT("StoryT1Captured")), TEXT("then"));
 const auto Ends = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 StoryFinale::Timer(G, Exec, TEXT("SaveAuto"), TEXT(".25"));
 for (auto* End : Ends) Link(Exec, End);
}
}
