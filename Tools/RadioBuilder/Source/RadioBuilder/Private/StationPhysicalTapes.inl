namespace StationPhysicalTapes {
using namespace StoryPilot;

const FRotator LabelRotation(90, -90, 0);
const FVector T2Offset(-2, -31, 0);
const FVector TXOffset(-25, -31, 0);

void LabelComponent(const FStoryAssets& S)
{
 auto* Shell = StationBuild::SCS(S.Cassette, TEXT("CassetteShell"));
 UStaticMesh* Mesh = CastChecked<UStaticMeshComponent>(Shell->ComponentTemplate)->GetStaticMesh();
 check(Mesh);
 const auto Bounds = Mesh->GetBoundingBox();
 auto* Node = TerminalIntegration::Part(S.Cassette, Shell, TEXT("CassetteLabel"), UTextRenderComponent::StaticClass());
 auto* Face = CastChecked<UTextRenderComponent>(Node->ComponentTemplate);
 Face->SetRelativeLocation(FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z + .20));
 Face->SetRelativeRotation(LabelRotation);
 Face->SetHorizontalAlignment(EHTA_Center);
 Face->SetVerticalAlignment(EVRTA_TextCenter);
 Face->SetWorldSize(Bounds.GetSize().GetMin() * 2.35);
 Face->SetTextRenderColor(FColor(241, 222, 178));
 Face->SetText(FText::FromString(TEXT("T0")));
 Compile(S.Cassette);
}

void FitTrays(const FStoryAssets& S)
{
 auto* Tray = StationBuild::SCS(S.Deck, TEXT("CassetteTray"));
 for (const auto& Tape : {TPair<const TCHAR*, FVector>(TEXT("ThirdCassetteTray"), T2Offset), {TEXT("NightCassetteTray"), TXOffset}})
 {
  auto* Node = TerminalIntegration::Part(S.Deck, Tray, Tape.Key, USceneComponent::StaticClass());
  CastChecked<USceneComponent>(Node->ComponentTemplate)->SetRelativeLocation(Tape.Value);
 }
}

void ChoosePhysicalTape(const FStoryAssets& S)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Deck, TEXT("UsePhysicalCassette"), Exec);
 auto* Pickup = Pin(Entry(G), TEXT("Pickup"));
 auto* Eligible = And(G, V(G, TEXT("ControlsEnabled")), Valid(G, Pickup));
 Exec = Pin(Branch(G, Exec, Eligible), TEXT("then"));
 auto* Already = Branch(G, Exec, StoryFinale::ActorEqual(G, Pickup, V(G, TEXT("CassetteReference"))));
 auto* Usual = Pin(Already, TEXT("then"));
 Invoke(S.Deck, G, Usual, TEXT("ToggleCassette"));
 auto* Free = Not(G, Or(G, V(G, TEXT("HasCassette")), V(G, TEXT("CassetteMoving"))));
 Exec = Pin(Branch(G, Pin(Already, TEXT("else")), Free), TEXT("then"));
 auto* Manager = Actor(G, Exec, S.Manager);
 Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
 auto Field = [&](const TCHAR* Name) { return Ext(G, S.Manager->GeneratedClass, Name, Manager); };
 auto Is = [&](const TCHAR* Name) { return StoryFinale::ActorEqual(G, Pickup, V(G, Name)); };
 auto* Night = Field(TEXT("StoryTXActive"));
 auto* T2 = And(G, Is(TEXT("StoryPhysicalT2")), Field(TEXT("FinaleTapeFound")));
 auto* T1 = And(G, Is(TEXT("StoryPhysicalT1")), Not(G, Night));
 auto* TX = And(G, Is(TEXT("StoryPhysicalTX")), Field(TEXT("StoryTXReady")));
 auto* Original = And(G, Is(TEXT("StoryOriginalTape")), Not(G, Night));
 auto* Allowed = And(G, Not(G, Field(TEXT("StoryRecording"))), Or(G, Or(G, T2, TX), Or(G, T1, Original)));
 Exec = Pin(Branch(G, Exec, Allowed), TEXT("then"));
 auto* DayID = LabelChoice(G, T1, TEXT("StoryT1"), TEXT("TEST_LINK"));
 auto* PriorID = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(TX, Pin(PriorID, TEXT("bPickA")));
 Def(PriorID, TEXT("A"), TEXT("StoryTX"));
 Link(DayID, Pin(PriorID, TEXT("B")));
 auto* Choose = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
 Link(T2, Pin(Choose, TEXT("bPickA")));
 Def(Choose, TEXT("A"), TEXT("StoryT2"));
 Link(Pin(PriorID, TEXT("ReturnValue")), Pin(Choose, TEXT("B")));
 auto* ID = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(Pin(Choose, TEXT("ReturnValue")), Pin(ID, TEXT("InString")));
 Assign(G, Exec, TEXT("CassetteReference"), Pickup);
 Assign(G, Exec, TEXT("TapeID"), Pin(ID, TEXT("ReturnValue")));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryT1Selected"), Manager, T1);
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("FinaleT2Selected"), Manager, T2);
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("FinaleT2Started"), Manager, nullptr, TEXT("false"));
 Invoke(S.Deck, G, Exec, TEXT("BeginCassetteInsert"));
 CallTo(G, Exec, S.Manager, TEXT("RefreshStoryArchive"), Manager);

 for (const auto* Name : {TEXT("UpdateCassettePlacement"), TEXT("BeginCassetteEject")})
 {
  G = Graph(S.Deck, Name);
  const auto Nodes = G->Nodes;
  for (auto Node : Nodes)
   if (auto* Pick = Cast<UK2Node_CallFunction>(Node); Pick && Pick->GetFunctionName() == TEXT("SelectObject"))
   {
    auto* A = Pin(Pick, TEXT("A"));
    auto* First = A->LinkedTo.Num() ? Cast<UK2Node_VariableGet>(A->LinkedTo[0]->GetOwningNode()) : nullptr;
    if (!First || First->GetVarName() != TEXT("SecondCassetteTray")) continue;
    auto* Default = Pin(Pick, TEXT("ReturnValue"));
    const auto Readers = Default->LinkedTo;
    Default->BreakAllPinLinks();
    for (const auto& Tape : {TPair<const TCHAR*, const TCHAR*>(TEXT("StoryPhysicalT2"), TEXT("ThirdCassetteTray")), {TEXT("StoryPhysicalTX"), TEXT("NightCassetteTray")}})
    {
     auto* Tray = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectObject"));
     Link(StoryFinale::ActorEqual(G, V(G, TEXT("CassetteReference")), V(G, Tape.Key)), Pin(Tray, TEXT("bSelectA")));
     Link(V(G, Tape.Value), Pin(Tray, TEXT("A")));
     Link(Default, Pin(Tray, TEXT("B")));
     Default = Pin(Tray, TEXT("ReturnValue"));
    }
    for (auto* Reader : Readers) Link(Default, Reader);
   }
 }
}

void ApplyDeck(const FStoryAssets& S)
{
 LabelComponent(S);
 FitTrays(S);
 const auto TapeType = Type(UEdGraphSchema_K2::PC_Object, S.Cassette->GeneratedClass);
 Variable(S.Deck, TEXT("StoryPhysicalT2"), TapeType, TEXT("None"));
 Variable(S.Deck, TEXT("StoryPhysicalTX"), TapeType, TEXT("None"));
 Declare(S.Deck, {TEXT("SpawnPhysicalT2"), TEXT("SpawnPhysicalTX"), TEXT("SelectPhysicalTX")});
 StationTapeRevision::SpawnT1Graph(S);
 StationTapeRevision::SpawnCassette(S, TEXT("SpawnPhysicalT2"), TEXT("StoryPhysicalT2"), TEXT("ThirdCassetteTray"), TEXT("T2"));
 StationTapeRevision::SpawnCassette(S, TEXT("SpawnPhysicalTX"), TEXT("StoryPhysicalTX"), TEXT("NightCassetteTray"), TEXT("TX"));
 ChoosePhysicalTape(S);

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Deck, TEXT("SelectPhysicalTX"), Exec);
 Invoke(S.Deck, G, Exec, TEXT("SpawnPhysicalTX"));
 auto* PhysicalTX = V(G, TEXT("StoryPhysicalTX"));
 Exec = Pin(Branch(G, Exec, Valid(G, PhysicalTX)), TEXT("then"));
 Assign(G, Exec, TEXT("CassetteReference"), PhysicalTX);
}

void Apply(const FStoryAssets& S)
{
 ApplyDeck(S);
 auto* G = Graph(S.Manager, TEXT("InspectBox07"));
 UEdGraphPin* Tail = nullptr;
 auto* Exec = After(Pin(LatestShiftIntegration::FindStore(G, TEXT("FinaleTapeFound")), TEXT("then")), Tail);
 CallTo(G, Exec, S.Deck, TEXT("SpawnPhysicalT2"), V(G, TEXT("DeckReference")));
 Link(Exec, Tail);
 StationLiveRevision::EditText(G,
  TEXT("Освободите деку и выберите «T2 в лоток» в «Записях» на ПК. Вставьте кассету и прослушайте её целиком."),
  TEXT("T2 лежит рядом с декой. Освободите деку, вставьте T2 и прослушайте её целиком."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("ShowBox07")), TEXT("Выберите её в «Записях»."), TEXT("Кассета у деки."));
 StationNightRevision::RemoveArchiveControl(S, TEXT("FinaleSelectTape"));
 FBlueprintEditorUtils::RemoveGraph(S.Manager, Graph(S.Manager, TEXT("SelectT2")), EGraphRemoveFlags::MarkTransient);

 G = Graph(S.Manager, TEXT("StartStoryTX"));
 auto* UseOriginal = LatestShiftIntegration::FindCall(G, TEXT("UseOriginalCassette"));
 Exec = UnlinkInput(Pin(UseOriginal, TEXT("execute")));
 Tail = Pin(UseOriginal, TEXT("then"))->LinkedTo[0];
 FBlueprintEditorUtils::RemoveNode(S.Manager, UseOriginal, true);
 CallTo(G, Exec, S.Deck, TEXT("SelectPhysicalTX"), V(G, TEXT("DeckReference")));
 Link(Exec, Tail);

 // CassetteReference must resolve to the physical pickup before the saved transport is applied.
 Declare(S.Manager, {TEXT("RestoreFinaleTapes")});
 G = Reset(S.Manager, TEXT("RestoreFinaleTapes"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto* Night = Branch(G, Exec, V(G, TEXT("StoryTXActive")));
 auto* Join = Node<UK2Node_ExecutionSequence>(G);
 Join->AllocateDefaultPins();
 auto* NightPath = Pin(Night, TEXT("then"));
 CallTo(G, NightPath, S.Deck, TEXT("SelectPhysicalTX"), Deck);
 Link(NightPath, Pin(Join, TEXT("execute")));
 auto* TX = Ext(G, S.Deck->GeneratedClass, TEXT("StoryPhysicalTX"), Deck);
 auto* HasTX = Branch(G, Pin(Night, TEXT("else")), Valid(G, TX));
 auto* ClearTX = Pin(HasTX, TEXT("then"));
 Flow(G, ClearTX, AActor::StaticClass(), TEXT("K2_DestroyActor"), TX);
 Put(G, ClearTX, S.Deck->GeneratedClass, TEXT("StoryPhysicalTX"), Deck, nullptr, TEXT("None"));
 Link(ClearTX, Pin(Join, TEXT("execute")));
 Link(Pin(HasTX, TEXT("else")), Pin(Join, TEXT("execute")));
 auto* Found = Branch(G, Pin(Join, TEXT("then_0")), V(G, TEXT("FinaleTapeFound")));
 Exec = Pin(Found, TEXT("then"));
 CallTo(G, Exec, S.Deck, TEXT("SpawnPhysicalT2"), Deck);
 auto* T2 = Ext(G, S.Deck->GeneratedClass, TEXT("StoryPhysicalT2"), Deck);
 Exec = Pin(Branch(G, Exec, And(G, V(G, TEXT("FinaleT2Selected")), Valid(G, T2))), TEXT("then"));
 Put(G, Exec, S.Deck->GeneratedClass, TEXT("CassetteReference"), Deck, T2);
 auto* Remove = Pin(Branch(G, Pin(Found, TEXT("else")), Valid(G, T2)), TEXT("then"));
 Flow(G, Remove, AActor::StaticClass(), TEXT("K2_DestroyActor"), T2);
 Put(G, Remove, S.Deck->GeneratedClass, TEXT("StoryPhysicalT2"), Deck, nullptr, TEXT("None"));

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 const auto Nodes = G->Nodes;
 for (auto Node : Nodes)
  if (auto* RestoreCall = Cast<UK2Node_CallFunction>(Node); RestoreCall && RestoreCall->GetFunctionName() == TEXT("RestoreStoryCassettes"))
  {
   Exec = After(Pin(RestoreCall, TEXT("then")), Tail);
   Invoke(S.Manager, G, Exec, TEXT("RestoreFinaleTapes"));
   Link(Exec, Tail);
  }
}
}
