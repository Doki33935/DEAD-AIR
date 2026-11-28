namespace StationNightRevision {
using namespace StoryPilot;

void RefreshInstruments(const FStoryAssets& S, UEdGraph* G, UEdGraphPin*& Exec)
{
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 auto* Present = Branch(G, Exec, Valid(G, Controller));
 auto* Has = Pin(Present, TEXT("then"));
 CallTo(G, Has, S.Controller, TEXT("ApplyInstrumentStates"), Controller);
 auto* Merge = Node<UK2Node_ExecutionSequence>(G);
 Merge->AllocateDefaultPins();
 Link(Has, Pin(Merge, TEXT("execute")));
 Link(Pin(Present, TEXT("else")), Pin(Merge, TEXT("execute")));
 Exec = Pin(Merge, TEXT("then_0"));
}

void UnlockBoxAfterTX(const FStoryAssets& S, UBlueprint* Scene)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = InteractionRefactor::Body(Scene, TEXT("GetInstrumentView"), Exec);
 auto* Owner = Actor(G, Exec, S.Manager);
 auto* Access = Branch(G, Exec, And(G, Valid(G, Owner), Ext(G, S.Manager->GeneratedClass, TEXT("StoryTXReady"), Owner)));
 const auto View = Type(UEdGraphSchema_K2::PC_Object, AActor::StaticClass());
 InteractionRefactor::Return(G, Pin(Access, TEXT("then")), TEXT("GetInstrumentView"), View,
  Ext(G, UChildActorComponent::StaticClass(), TEXT("ChildActor"), V(G, TEXT("BoxView"))));
 InteractionRefactor::Return(G, Pin(Access, TEXT("else")), TEXT("GetInstrumentView"), View, nullptr, TEXT("None"));

 G = InteractionRefactor::Body(Scene, TEXT("SetInstrumentState"), Exec);
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* Ready = And(G, Valid(G, Manager), Ext(G, S.Manager->GeneratedClass, TEXT("StoryTXReady"), Manager));
 auto* Overview = And(G, Ready, And(G, V(G, TEXT("BoxAvailable")), Pin(Entry(G), TEXT("Overview"))));
 auto* Seen = Branch(G, Exec, Overview);
 for (const auto& Side : {TPair<UEdGraphPin*, const TCHAR*>(Pin(Seen, TEXT("then")), TEXT("QueryOnly")), {Pin(Seen, TEXT("else")), TEXT("NoCollision")}})
 {
  Exec = Side.Key;
  Def(Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), V(G, TEXT("BoxHit"))), TEXT("NewType"), Side.Value);
  auto* Present = Branch(G, Exec, Valid(G, Manager));
  Exec = Pin(Present, TEXT("then"));
  auto* Open = CallTo(G, Exec, S.Manager, TEXT("ShowBox07"), Manager);
  Link(And(G, Ready, Pin(Entry(G), TEXT("Enabled"))), Pin(Open, TEXT("Show")));
  for (auto* End : {Exec, Pin(Present, TEXT("else"))})
   InteractionRefactor::Return(G, End, TEXT("SetInstrumentState"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("true"));
 }
 G = Graph(Scene, TEXT("BindSet"));
 Def(LatestShiftIntegration::FindCall(G, TEXT("SetCollisionEnabled")), TEXT("NewType"), TEXT("NoCollision"));

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* SetReady = LatestShiftIntegration::FindStore(G, TEXT("StoryTXReady"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(SetReady, TEXT("then")), Tail);
 RefreshInstruments(S, G, Exec);
 Link(Exec, Tail);

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 auto* Sync = LatestShiftIntegration::FindCall(G, TEXT("SyncStoryProgram"), false);
 if (Sync)
 {
  auto* Done = Pin(Sync, TEXT("then"));
  const auto Continuations = Done->LinkedTo;
  Done->BreakAllPinLinks();
  RefreshInstruments(S, G, Done);
  for (auto* Path : Continuations) Link(Done, Path);
 }
}

void AutoTX(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("StartStoryTX"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto Field = [&](const TCHAR* Name) { return Ext(G, S.Deck->GeneratedClass, Name, V(G, TEXT("DeckReference"))); };
 auto* Allowed = And(G, Valid(G, Deck), And(G, Not(G, V(G, TEXT("StoryTXReady"))), Not(G, Field(TEXT("StoryTXWriting")))));
 Exec = Pin(Branch(G, Exec, Allowed), TEXT("then"));
 Assign(G, Exec, TEXT("StoryTXActive"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StoryT1Selected"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("FinaleT2Selected"), nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("false"));
 CallTo(G, Exec, S.Deck, TEXT("UseOriginalCassette"), Deck);
 ChangeTape(S, G, Exec, TEXT("StoryTX"));
 auto* Seated = Branch(G, Exec, Field(TEXT("HasCassette")));
 auto* Insert = Pin(Seated, TEXT("else"));
 CallTo(G, Insert, S.Deck, TEXT("InsertTape"), Deck);
 auto* Ready = Branch(G, Insert, Field(TEXT("HasCassette")));
 Link(Pin(Seated, TEXT("then")), Pin(Ready, TEXT("execute")));
 Exec = Pin(Ready, TEXT("then"));
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("StoryTXBlank"), Deck, nullptr, TEXT("true"));
 auto* Radio = V(G, TEXT("Radio"));
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("Powered"), Radio, nullptr, TEXT("true"));
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("FineFrequencyKHz"), Radio, nullptr, TEXT("153450"));
 Invoke(S.Manager, G, Exec, TEXT("RecordNightTX"));
 CallTo(G, Exec, S.Radio, TEXT("RefreshReception"), Radio);
 CallTo(G, Exec, S.Radio, TEXT("UpdatePresentation"), Radio);

 StationLiveRevision::EditText(Graph(S.Manager, TEXT("RecordNightTX")),
  TEXT("Идёт запись диктовки на TX. Дождитесь, пока погаснет REC."),
  TEXT("00:50. Радио и дека включились сами. На деке горит REC."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("ToggleStoryRecording")),
  TEXT("Копия TX в архиве. Выпишите первые буквы имён и две цифры из диктовки."),
  TEXT("Копия TX сохранена в архиве."));
}

void RemoveArchiveControl(const FStoryAssets& S, const TCHAR* Name)
{
 const FString Label = FString(Name) + TEXT("_Text");
 auto* G = Graph(S.Manager, TEXT("RefreshStoryArchive"));
 const auto Archive = G->Nodes;
 TSet<UK2Node_VariableGet*> RemovedWidgets;
 for (auto Node : Archive)
 {
  auto* Call = Cast<UK2Node_CallFunction>(Node);
  if (!Call || (Call->GetFunctionName() != TEXT("SetVisibility") && Call->GetFunctionName() != TEXT("SetText"))) continue;
  auto* Widget = Call->FindPin(TEXT("self"));
  auto* Value = Widget && Widget->LinkedTo.Num() == 1 ? Cast<UK2Node_VariableGet>(Widget->LinkedTo[0]->GetOwningNode()) : nullptr;
  if (!Value || (Value->GetVarName() != Name && Value->GetVarName() != *Label)) continue;
  auto* Exec = UnlinkInput(Pin(Call, TEXT("execute")));
  const auto Ends = Pin(Call, TEXT("then"))->LinkedTo;
  RemovedWidgets.Add(Value);
  FBlueprintEditorUtils::RemoveNode(S.Manager, Call, true);
  for (auto* End : Ends) Link(Exec, End);
 }
 for (auto* Value : RemovedWidgets) FBlueprintEditorUtils::RemoveNode(S.Manager, Value, true);
 G = Events(S.Screen);
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* Event = Cast<UK2Node_ComponentBoundEvent>(Node); Event && Event->ComponentPropertyName == Name)
  {
   TArray<UEdGraphNode*> Chain{Event};
   for (int32 I = 0; I < Chain.Num(); ++I)
    for (auto* Pin : Chain[I]->Pins)
     if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
      for (auto* Link : Pin->LinkedTo)
       if (Link->LinkedTo.Num() == 1) Chain.AddUnique(Link->GetOwningNode());
   for (auto* Entry : Chain) FBlueprintEditorUtils::RemoveNode(S.Screen, Entry, true);
  }
 if (auto* Button = S.Screen->WidgetTree->FindWidget(Name)) S.Screen->WidgetTree->RemoveWidget(Button);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Screen);
}

void ThreatVolumeGraph(const FStoryAssets& S)
{
 auto* G = Graph(S.Radio, TEXT("UpdateAudioLevel"));
 auto* Adjust = LatestShiftIntegration::FindCall(G, TEXT("SetVolumeMultiplier"));
 auto* Sink = Pin(Adjust, TEXT("NewVolumeMultiplier"));
 auto* Normal = UnlinkInput(Sink);
 auto* Select = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
 auto* Match = Call(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
 Link(V(G, TEXT("StoryCaptionProgram")), Pin(Match, TEXT("A")));
 Def(Match, TEXT("B"), TEXT("OffWarning_"));
 auto* Raised = Call(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"));
 Link(Normal, Pin(Raised, TEXT("A")));
 Def(Raised, TEXT("B"), TEXT(".34"));
 Link(Pin(Match, TEXT("ReturnValue")), Pin(Select, TEXT("bPickA")));
 Link(Pin(Raised, TEXT("ReturnValue")), Pin(Select, TEXT("A")));
 Link(Normal, Pin(Select, TEXT("B")));
 Link(Pin(Select, TEXT("ReturnValue")), Sink);
}

void ThreatVolume(const FStoryAssets& S)
{
 auto* Wave = Sound(TEXT("OffWarning"));
 Wave->Volume = 2.65f;
 Wave->PostEditChange();
 Save(Wave);
 ThreatVolumeGraph(S);
}
}
