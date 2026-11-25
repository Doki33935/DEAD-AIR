namespace StationManual {
using namespace StoryPilot;

void RemoveCall(UBlueprint* Blueprint, UK2Node_CallFunction* Node)
{
 const auto Tail = Pin(Node, TEXT("then"))->LinkedTo;
 auto* Before = UnlinkInput(Pin(Node, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
 for (auto* Next : Tail) Link(Before, Next);
}

void ReportValues(const FStoryAssets& S, TArray<FName>& Labels)
{
 auto* G = Events(S.Screen);
 for (const auto* Name : ReportKeys)
 {
  auto* Button = CastChecked<UButton>(S.Screen->WidgetTree->FindWidget(Name));
  auto* Label = CastChecked<UTextBlock>(Button->GetContent());
  Labels.Add(Label->GetFName());
  for (UEdGraphNode* N : G->Nodes)
  {
   auto* Event = Cast<UK2Node_ComponentBoundEvent>(N);
   if (!Event || Event->ComponentPropertyName != Name) continue;
   auto* Choice = CastChecked<UK2Node_VariableSet>(Pin(Event, TEXT("then"))->LinkedTo[0]->GetOwningNode());
   check(Choice->GetVarName() == TEXT("CurrentCode"));
   auto* Caption = Call(G, UTextBlock::StaticClass(), TEXT("GetText"));
   Link(V(G, *Label->GetName()), Pin(Caption, TEXT("self")));
   auto* ToString = Call(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"));
   Link(Pin(Caption, TEXT("ReturnValue")), Pin(ToString, TEXT("InText")));
   Link(Pin(ToString, TEXT("ReturnValue")), Pin(Choice, TEXT("CurrentCode")));
   break;
  }
 }
 G = Graph(S.Monitor, TEXT("InitializeReport"));
 int32 Changed = 0;
 for (UEdGraphNode* N : G->Nodes)
  if (auto* Test = Cast<UK2Node_CallFunction>(N); Test && Test->GetFunctionName() == TEXT("EqualEqual_StrStr") &&
      Pin(Test, TEXT("B"))->DefaultValue == TEXT("27") && Pin(Test, TEXT("A"))->LinkedTo.Contains(Pin(Entry(G), TEXT("Code"))) &&
      Pin(Test, TEXT("ReturnValue"))->LinkedTo.ContainsByPredicate([](UEdGraphPin* Port) {
       const auto* Condition = Cast<UK2Node_CallFunction>(Port->GetOwningNode());
       return Condition && Condition->GetFunctionName() == TEXT("BooleanAND");
      }))
  {
   Def(Test, TEXT("B"), BriefCodes[1]);
   ++Changed;
  }
 check(Changed == 1);
 G = Graph(S.Manager, TEXT("SubmitStoryReserve"));
 Def(LatestShiftIntegration::FindCall(G, TEXT("EqualEqual_StrStr")), TEXT("B"), TEXT("42"));

 G = Graph(S.Monitor, TEXT("CreateReport"));
 UEdGraphPin* Tail = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* UI = V(G, TEXT("Widget_0"));
 Put(G, Exec, S.Screen->GeneratedClass, TEXT("CurrentCode"), UI, String(G, TEXT("")));
 Put(G, Exec, S.Screen->GeneratedClass, TEXT("IsFull?"), UI, nullptr, TEXT("false"));
 Put(G, Exec, S.Screen->GeneratedClass, TEXT("WarningsRep"), UI, Text(G, String(G, TEXT(""))));
 Link(Exec, Tail);
}

void MonitorMouse(const FStoryAssets& S)
{
 auto* Rows = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 for (auto* UI : {S.Screen, Rows})
 {
  TArray<UWidget*> Children;
  UI->WidgetTree->GetAllWidgets(Children);
  for (auto* Widget : Children)
   if (auto* Button = Cast<UButton>(Widget)) Button->IsFocusable = false;
 }
 const auto Down = TEXT("OnMouseButtonDown");
 auto* G = FBlueprintEditorUtils::CreateNewGraph(S.Screen, Down, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
 FBlueprintEditorUtils::AddFunctionGraph<UClass>(S.Screen, G, false, UUserWidget::StaticClass());
 auto* Exec = Pin(Entry(G), TEXT("then"));
 // Slate may deliver RMB to the world widget while the pointer is over its glass.
 auto* Right = Branch(G, Exec, NotebookEraser::ButtonIs(G, TEXT("RightMouseButton")));
 Exec = Pin(Right, TEXT("then"));
 auto* Controller = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 auto* MonitorOwnsPointer = And(G, Valid(G, Controller), Ext(G, S.Monitor->GeneratedClass, TEXT("ControlsEnabled"), V(G, TEXT("MonitorReference"))));
 auto* Focused = Branch(G, Exec, MonitorOwnsPointer);
 Exec = Pin(Focused, TEXT("then"));
 auto* Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 Link(Controller, Pin(Timer, TEXT("Object")));
 Def(Timer, TEXT("FunctionName"), TEXT("ReturnToDesk"));
 Def(Timer, TEXT("Time"), TEXT(".02"));
 NotebookEraser::Reply(G, Exec, Down, TEXT("ReleaseMouseCapture"));
 auto* Return = Pin(Call(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("Unhandled")), TEXT("ReturnValue"));
 for (auto* Route : {Right, Focused})
  InteractionRefactor::Return(G, Pin(Route, TEXT("else")), Down,
   Type(UEdGraphSchema_K2::PC_Struct, FEventReply::StaticStruct()), Return);

 G = Graph(S.Controller, TEXT("ReturnToDesk"));
 auto* Cursor = LatestShiftIntegration::FindCall(G, TEXT("UpdateCursor"));
 Exec = Pin(Cursor, TEXT("then"));
 check(Exec->LinkedTo.IsEmpty());
 Timer = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"));
 Link(Self(G), Pin(Timer, TEXT("Object")));
 Def(Timer, TEXT("FunctionName"), TEXT("UpdateCursor"));
 Def(Timer, TEXT("Time"), TEXT(".05"));
 Compile(Rows);
 Save(Rows);
}

void ReceiverSweep(const FStoryAssets& S)
{
 auto* Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/RadioExample/M_ReceiverDisplay"));
 auto* Shader = CastChecked<UMaterialExpressionCustom>(Material->EmissiveColor.Expression);
 auto* Receive = WinterPass::Expression<UMaterialExpressionScalarParameter>(Material);
 Receive->ParameterName = TEXT("SpectrumReceiving");
 Receive->DefaultValue = 0.f;
 WinterPass::Input(Shader, TEXT("SpectrumReceiving"), Receive);
 const int32 Start = Shader->Code.Find(TEXT("if(y>.69)"));
 check(Start >= 0);
 const int32 End = Shader->Code.Find(TEXT("result+="), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
 check(End > Start);
 Shader->Code = Shader->Code.Left(Start) + TEXT(R"shader(
if (y > .69) {
 float fy = (y - .69) / .31;
 float cursor = 1.0 - frac(Clock * .31);
 float baseline = 1.0 - smoothstep(.009, .023, abs(fy - .83));
 float sweep = 1.0 - smoothstep(.002, .015, abs(x - cursor));
 float3 idle = bg + green * (baseline * (.10 + sweep * .42) + sweep * .045);
 float2 at = float2(saturate(BroadcastPhase + (x - 1.0) * .238), fy);
 float visible = step(0.0, BroadcastPhase + (x - 1.0) * .238);
 float energy = Texture2DSample(Spectro, SpectroSampler, at).r * visible;
 result = lerp(idle, bg + float3(.12, .8, .4) * energy * energy, saturate(SpectrumReceiving));
}
)shader") + Shader->Code.Mid(End);
 WinterPass::Finish(Material);

 auto* G = Graph(S.Radio, TEXT("SetStoryProgram"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("AudioPhase")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 Assign(G, Exec, TEXT("StorySignalStarted"), WorldSeconds(G));
 Link(Exec, Sink);

 G = Graph(S.Radio, TEXT("UpdateBroadcastTrace"));
 auto* Divide = LatestShiftIntegration::FindCall(G, TEXT("Divide_DoubleDouble"));
 auto* Time = UnlinkInput(Pin(Divide, TEXT("A")));
 Link(Op(G, TEXT("Subtract_DoubleDouble"), Time, V(G, TEXT("StorySignalStarted"))), Pin(Divide, TEXT("A")));
 auto* Draw = LatestShiftIntegration::FindCall(G, TEXT("SetScalarParameterValue"));
 check(Pin(Draw, TEXT("ParameterName"))->DefaultValue == TEXT("BroadcastPhase"));
 Exec = Pin(Draw, TEXT("then"));
 check(Exec->LinkedTo.IsEmpty());
 auto* Display = Pin(Draw, TEXT("self"))->LinkedTo[0];
 auto* Set = Flow(G, Exec, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), Display);
 Def(Set, TEXT("ParameterName"), TEXT("SpectrumReceiving"));
 auto* Live = Call(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"));
 Link(V(G, TEXT("ReceiverAudio")), Pin(Live, TEXT("self")));
 auto* Detuned = Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("FineFrequencyKHz")), V(G, TEXT("StoryFrequency"))));
 auto* Locked = Op(G, TEXT("LessEqual_DoubleDouble"), Detuned, nullptr, TEXT("1.4"));
 auto* Plot = And(G, V(G, TEXT("Powered")), And(G, V(G, TEXT("Receiving")), And(G, Locked, Pin(Live, TEXT("ReturnValue")))));
 Link(Select(G, Plot, Scalar(G, TEXT("1"))), Pin(Set, TEXT("Value")));
}

void Glass()
{
 using namespace WinterPass;
 auto* Window = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Materials/M_RoomClearGlass"));
 auto* Frost = CastChecked<UMaterialExpressionCustom>(Window->Opacity.Expression);
 for (const auto& In : Frost->Inputs) Window->Expressions.Remove(In.Input.Expression);
 Window->Expressions.Remove(Frost);
 Window->Opacity.Connect(0, Number(Window, .025f));
 auto* Tint = CastChecked<UMaterialExpressionConstant3Vector>(Window->EmissiveColor.Expression);
 Tint->Constant = FLinearColor(.075f, .093f, .112f);
 Finish(Window);

 auto* Monitor = LoadObject<UMaterial>(nullptr, TEXT("/Game/Computer/Art/M_CRTDisplay"));
 auto* Exposure = static_cast<UMaterialExpressionEyeAdaptationInverse*>(Monitor->EmissiveColor.Expression);
 auto* Surface = CastChecked<UMaterialExpressionCustom>(Exposure->LightValueInput.Expression);
 Surface->Description = TEXT("CRT glass with a convex highlight and fixed pointer coordinates");
 Surface->Code = TEXT(R"shader(
float luma = dot(Color.rgb, float3(.2126, .7152, .0722));
float3 picture = max(0.0, lerp(luma.xxx, Color.rgb, Chroma)) * Brightness;
float band = cos(UV.y * 6.283185 * 240.0);
float scanline = 1.0 - .053 * (.5 + .5 * band) * exp(-fwidth(UV.y) * 310.0);
float tracking = .990 + .010 * cos((UV.y * 8.0 - Clock * .52) * 6.283185);
float2 p = (UV - .5) * 2.0;
float3 normal = normalize(float3(p * float2(.46, .34), 1.0));
float edge = pow(1.0 - saturate(normal.z), 1.2);
float specular = pow(saturate(dot(normal, normalize(float3(-.19, -.26, 1.0)))), 38.0);
float3 glass = float3(.003, .004, .005) + float3(.012, .015, .019) * specular + edge * .018;
picture *= scanline * tracking * (1.0 - .50 * edge);
return lerp(glass, picture + glass * .57, saturate(Powered));
)shader");
 Finish(Monitor);
}

void RemoveTapeAutomation(const FStoryAssets& S)
{
 auto* G = Events(S.Screen);
 auto Nodes = G->Nodes;
 for (UEdGraphNode* N : Nodes)
 {
  auto* Event = Cast<UK2Node_ComponentBoundEvent>(N);
  if (!Event || Event->ComponentPropertyName != TEXT("StoryTrainingButton")) continue;
  // Also remove the generated call chain for the old button.
  TArray<UEdGraphNode*> Route;
  TArray<UEdGraphNode*> Pending{Event};
  while (!Pending.IsEmpty())
  {
   auto* Item = Pending.Pop();
   if (Route.Contains(Item)) continue;
   Route.Add(Item);
   for (auto* Port : Item->Pins)
    for (auto* Link : Port->LinkedTo)
     if (Port->Direction == EGPD_Output || Port->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
      Pending.Add(Link->GetOwningNode());
  }
  for (auto* Item : Route) FBlueprintEditorUtils::RemoveNode(S.Screen, Item, true);
 }
 auto* Button = S.Screen->WidgetTree->FindWidget(TEXT("StoryTrainingButton"));
 check(Button);
 S.Screen->WidgetTree->RemoveWidget(Button);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Screen);

 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 RemoveCall(S.Manager, LatestShiftIntegration::FindCall(G, TEXT("AdvanceTrainingTape")));
 for (const auto* Name : {TEXT("QueueTrainingTape"), TEXT("AdvanceTrainingTape")})
  FBlueprintEditorUtils::RemoveGraph(S.Manager, Graph(S.Manager, Name), EGraphRemoveFlags::MarkTransient);

 G = Graph(S.Deck, TEXT("BeginCassetteInsert"));
 Nodes = G->Nodes;
 for (UEdGraphNode* N : Nodes)
 {
  auto* Assist = Cast<UK2Node_VariableGet>(N);
  if (!Assist || Assist->GetVarName() != TEXT("StoryTrainingAssist")) continue;
  auto* Gate = CastChecked<UK2Node_CallFunction>(Pin(Assist, TEXT("StoryTrainingAssist"))->LinkedTo[0]->GetOwningNode());
  auto* Control = Pin(Gate, TEXT("A"))->LinkedTo[0];
  const auto Consumers = Pin(Gate, TEXT("ReturnValue"))->LinkedTo;
  FBlueprintEditorUtils::RemoveNode(S.Deck, Gate, true);
  FBlueprintEditorUtils::RemoveNode(S.Deck, Assist, true);
  for (auto* Consumer : Consumers) Link(Control, Consumer);
  break;
 }
 FBlueprintEditorUtils::RemoveMemberVariable(S.Deck, TEXT("StoryTrainingAssist"));
}

void PhysicalTape(const FStoryAssets& S)
{
 constexpr auto Blank = TEXT("StoryTXBlank");
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("StartStoryTX"), Exec);
 auto* Deck = V(G, TEXT("DeckReference"));
 auto ReadDeck = [&](const TCHAR* Name) { return Ext(G, S.Deck->GeneratedClass, Name, V(G, TEXT("DeckReference"))); };
 auto SetDeck = [&](const TCHAR* Name, const TCHAR* Value) { Put(G, Exec, S.Deck->GeneratedClass, Name, V(G, TEXT("DeckReference")), nullptr, Value); };
 auto* Ready = And(G, Valid(G, Deck), And(G, Not(G, V(G, TEXT("StoryTXReady"))), Not(G, ReadDeck(TEXT("StoryTXWriting")))));
 Exec = Pin(Branch(G, Exec, Ready), TEXT("then"));
 SetDeck(Blank, TEXT("true"));
 auto* Prepared = Branch(G, Exec, V(G, TEXT("StoryTXActive")));
 Exec = Pin(Prepared, TEXT("else"));
 Assign(G, Exec, TEXT("StoryTXActive"), nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StoryRecording"), nullptr, TEXT("false"));
 ChangeTape(S, G, Exec, TEXT("StoryTX"));
 auto* Monitor = Actor(G, Exec, S.Monitor);
 auto* Send = Branch(G, Exec, Valid(G, Monitor));
 auto* Mail = Pin(Send, TEXT("then"));
 Letter(S, G, Mail, Monitor, TEXT("00:50. Ночной эфир"),
  TEXT("На лотке у деки кассета TX. Вставьте её и нажмите REC на деке. Дождитесь, пока погаснет красный индикатор. Затем можно прослушать запись или сделать копию на ПК."));
 auto* Radio = V(G, TEXT("Radio"));
 Exec = Pin(Prepared, TEXT("then"));
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("Powered"), Radio, nullptr, TEXT("true"));
 auto* ChooseFrequency = Pin(Exec->GetOwningNode(), TEXT("execute"));
 Link(Mail, ChooseFrequency);
 Link(Pin(Send, TEXT("else")), ChooseFrequency);
 Put(G, Exec, S.Radio->GeneratedClass, TEXT("FineFrequencyKHz"), Radio, nullptr, TEXT("153450"));
 PlayProgram(S, G, Exec, nullptr, TEXT("153450"));
 CallTo(G, Exec, S.Radio, TEXT("RefreshReception"), Radio);
 CallTo(G, Exec, S.Radio, TEXT("UpdatePresentation"), Radio);
 Notice(G, Exec, TEXT("Вставьте TX из лотка и нажмите REC на деке."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Reset(S.Manager, TEXT("RecordNightTX"), Exec);
 Deck = V(G, TEXT("DeckReference"));
 auto* DeckReady = And(G, ReadDeck(TEXT("HasCassette")),
  Not(G, Or(G, ReadDeck(TEXT("CassetteMoving")), ReadDeck(TEXT("StoryTXWriting")))));
 auto* Idle = And(G, DeckReady, And(G, V(G, TEXT("StoryTXActive")), Not(G, V(G, TEXT("StoryTXReady")))));
 Exec = Pin(Branch(G, Exec, Idle), TEXT("then"));
 Assign(G, Exec, TEXT("StoryTXWriteStarted"), WorldSeconds(G));
 SetDeck(TEXT("PositionSeconds"), TEXT("0"));
 SetDeck(TEXT("StoryTXWriting"), TEXT("true"));
 SetDeck(TEXT("Playing"), TEXT("true"));
 SetDeck(TEXT("TransportMode"), TEXT("1"));
 SetDeck(TEXT("LatchedButton"), TEXT("5"));
 CallTo(G, Exec, S.Deck, TEXT("UpdateDeckKeyLighting"), Deck);
 PlayProgram(S, G, Exec, TEXT("NightTX"), TEXT("153450"));
 Notice(G, Exec, TEXT("Идёт запись диктовки на TX. Дождитесь, пока погаснет REC."));
 Invoke(S.Manager, G, Exec, TEXT("RefreshStoryArchive"));

 G = Graph(S.Manager, TEXT("AdvanceStoryTX"));
 auto* SetReady = LatestShiftIntegration::FindStore(G, TEXT("StoryTXReady"));
 auto* Sink = Pin(SetReady, TEXT("execute"));
 Exec = UnlinkInput(Sink);
 SetDeck(Blank, TEXT("false"));
 Link(Exec, Sink);
 auto* Complete = Pin(SetReady, TEXT("then"));
 // The existing TX completion route plays the thought and saves the recorded cassette.
 TArray<UEdGraphNode*> From{Complete->LinkedTo[0]->GetOwningNode()};
 for (int32 I = 0; I < From.Num(); ++I)
 {
  auto* N = From[I];
  if (auto* Set = Cast<UK2Node_VariableSet>(N); Set && Set->GetVarName() == TEXT("StoryStatus"))
  {
   auto* Value = Pin(Set, TEXT("StoryStatus"));
   Value->BreakAllPinLinks();
   Link(Text(G, String(G, TEXT("Запись на TX готова. Нажмите PLAY. Для цифровой копии сначала выберите «Кассета» и «Запись» на ПК."))), Value);
   break;
  }
  if (auto* Next = N->FindPin(TEXT("then")); Next && Next->LinkedTo.Num() == 1) From.Add(Next->LinkedTo[0]->GetOwningNode());
 }

 G = Reset(S.Deck, TEXT("DeckRecord"), Exec);
 auto* Accessible = And(G, V(G, TEXT("ControlsEnabled")), And(G, Not(G, V(G, TEXT("CassetteMoving"))), Not(G, V(G, TEXT("StoryTXWriting")))));
 Exec = Pin(Branch(G, Exec, Accessible), TEXT("then"));
 auto* Available = And(G, V(G, Blank), V(G, TEXT("HasCassette")));
 auto* Record = Branch(G, Exec, Available);
 auto* Explain = Pin(Record, TEXT("else"));
 Assign(G, Explain, TEXT("StatusText"), Text(G, LabelChoice(G, V(G, TEXT("HasCassette")),
  TEXT("Для цифровой копии выберите «Запись» на ПК."), TEXT("Вставьте кассету из лотка."))));
 Exec = Pin(Record, TEXT("then"));
 auto* Manager = Actor(G, Exec, S.Manager);
 Exec = Pin(Branch(G, Exec, Valid(G, Manager)), TEXT("then"));
 CallTo(G, Exec, S.Manager, TEXT("RecordNightTX"), Manager);

 for (const auto* Name : {TEXT("DeckPlay"), TEXT("DeckFastForward"), TEXT("DeckRewind")})
 {
  G = Graph(S.Deck, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  auto* BlankTape = Branch(G, Exec, V(G, Blank));
  Link(Pin(BlankTape, TEXT("else")), Tail);
  Exec = Pin(BlankTape, TEXT("then"));
  Assign(G, Exec, TEXT("StatusText"), Text(G, String(G, TEXT("TX пуста. Вставьте кассету и нажмите REC."))));
 }

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 auto* ResetWrite = LatestShiftIntegration::FindStore(G, TEXT("StoryTXWriting"));
 Sink = Pin(ResetWrite, TEXT("execute"));
 Exec = UnlinkInput(Sink);
 SetDeck(Blank, TEXT("false"));
 Link(Exec, Sink);
 auto* Queued = LatestShiftIntegration::FindStore(G, TEXT("StoryTrainingQueued"));
 const auto Tail = Pin(Queued, TEXT("then"))->LinkedTo;
 Exec = UnlinkInput(Pin(Queued, TEXT("execute")));
 FBlueprintEditorUtils::RemoveNode(S.Manager, Queued, true);
 for (auto* Next : Tail) Link(Exec, Next);
 FBlueprintEditorUtils::RemoveMemberVariable(S.Manager, TEXT("StoryTrainingQueued"));
 FBlueprintEditorUtils::RemoveMemberVariable(S.Manager, TEXT("StoryTapePrepareStarted"));
}

void Apply()
{
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("RecordNightTX"))) return;
 Variable(S.Deck, TEXT("StoryTXBlank"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Radio, TEXT("StorySignalStarted"), StationBuild::Real(), TEXT("0"));
 Compile(S.Deck);
 Compile(S.Radio);
 Declare(S.Manager, {TEXT("RecordNightTX")});
 TArray<FName> Labels;
 ReportValues(S, Labels);
 MonitorMouse(S);
 ScreenFunctions(S, Labels, true, true);
 StoryRecording(S, true, true, true);
 RemoveTapeAutomation(S);
 PhysicalTape(S);
 ReceiverSweep(S);
 Glass();
 for (auto* BP : {S.Deck, S.Radio, S.Controller, S.Manager, S.Monitor, static_cast<UBlueprint*>(S.Screen)}) { Compile(BP); Save(BP); }
 UE_LOG(LogTemp, Display, TEXT("STATION MANUAL CONTROLS COMPLETE"));
}
}
