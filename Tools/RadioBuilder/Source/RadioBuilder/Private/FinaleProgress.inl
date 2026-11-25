namespace StoryFinale {

constexpr const TCHAR* FinaleFlags[] = {
 TEXT("FinaleBoxOpen"), TEXT("FinaleTapeFound"), TEXT("FinaleT2Selected"), TEXT("FinaleT2Heard"),
 TEXT("FinaleReportClosed"), TEXT("FinaleRadioOff"), TEXT("FinaleThreatPlayed"), TEXT("FinaleCompleted")
};
constexpr auto Ending = TEXT("FinaleEnding");

void DeclareProgress(const FStoryAssets& S, UBlueprint* Scene)
{
 for (auto* BP : {S.Checkpoint, S.Manager})
 {
  for (const auto* Flag : FinaleFlags) Variable(BP, Flag, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
  Variable(BP, Ending, Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 }
 for (const auto* Runtime : {TEXT("FinaleRunning"), TEXT("FinaleT2Started")})
  Variable(S.Manager, Runtime, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Variable(S.Manager, TEXT("FinaleVoiceStart"), StationBuild::Real(), TEXT("0"));
 Variable(S.Manager, TEXT("FinaleHintStep"), Type(UEdGraphSchema_K2::PC_Int), TEXT("0"));
 Variable(S.Manager, TEXT("FinaleScene"), Type(UEdGraphSchema_K2::PC_Object, Scene->GeneratedClass), TEXT("None"));
 Compile(S.Checkpoint);
 TerminalIntegration::Function(S.Manager, TEXT("ShowBox07"), {{TEXT("Show"), Type(UEdGraphSchema_K2::PC_Boolean)}});
 TerminalIntegration::Function(S.Manager, TEXT("TrackFinaleTape"), {{TEXT("Completed"), Type(UEdGraphSchema_K2::PC_Boolean)}});
 Declare(S.Manager, {TEXT("BindFinale"), TEXT("InspectBox07"), TEXT("CycleFinaleHint"), TEXT("SelectT2"),
  TEXT("StartT2Playback"), TEXT("OpenFinalReport"), TEXT("RefreshFinalReport"), TEXT("RequestFinalHelp"),
  TEXT("CloseFinalReport"), TEXT("FinalRadioPower"), TEXT("WatchFinale"), TEXT("BeginFinale"), TEXT("ShowDeparture"),
  TEXT("StartBadVoices"), TEXT("FadeFinale"), TEXT("FinishFinale"), TEXT("PresentFinale")});
}

UEdGraphPin* TapeIDIs(UEdGraph* G, UEdGraphPin* Id, const TCHAR* Key)
{
 return Op(G, TEXT("EqualEqual_NameName"), Id, nullptr, Key);
}

void RegisterScene(const FStoryAssets& S, UBlueprint* Scene)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, TEXT("BindFinale"), Exec);
 Exec = Pin(Branch(G, Exec, Not(G, Valid(G, V(G, TEXT("FinaleScene"))))), TEXT("then"));
 auto* Spawn = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"));
 Pin(Spawn, TEXT("ActorClass"))->DefaultObject = Scene->GeneratedClass;
 Def(Spawn, TEXT("CollisionHandlingOverride"), TEXT("AlwaysSpawn"));
 auto* Origin = Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
 auto* Transform = Pin(Origin, TEXT("ReturnValue"));
 Link(Transform, Pin(Spawn, TEXT("SpawnTransform")));
 auto* Finish = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"));
 Link(Pin(Spawn, TEXT("ReturnValue")), Pin(Finish, TEXT("Actor")));
 Link(Transform, Pin(Finish, TEXT("SpawnTransform")));
 auto* Instance = MenuBuild::Cast(G, Scene->GeneratedClass, Pin(Finish, TEXT("ReturnValue")))->GetCastResultPin();
 Exec = Pin(Branch(G, Exec, Valid(G, Instance)), TEXT("then"));
 Assign(G, Exec, TEXT("FinaleScene"), Instance);
 CallTo(G, Exec, Scene, TEXT("BindSet"), V(G, TEXT("FinaleScene")));
 auto* Control = MenuBuild::Cast(G, S.Controller->GeneratedClass, PC(G))->GetCastResultPin();
 Exec = Pin(Branch(G, Exec, Valid(G, Control)), TEXT("then"));
 auto* Array = Node<UK2Node_CallArrayFunction>(G);
 Array->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(TEXT("Array_AddUnique")));
 Array->AllocateDefaultPins();
 Link(Ext(G, S.Controller->GeneratedClass, TEXT("Instruments"), Control), Pin(Array, TEXT("TargetArray")));
 Link(Instance, Pin(Array, TEXT("NewItem")));
 Link(Exec, Pin(Array, TEXT("execute")));

 G = Graph(S.Manager, TEXT("BindWorkstation"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Invoke(S.Manager, G, Exec, TEXT("BindFinale"));
 Link(Exec, Tail);
}

void SceneInstrument(const FStoryAssets& S, UBlueprint* Scene)
{
 UEdGraphPin* Exec = nullptr;
 auto* G = InteractionRefactor::Body(Scene, TEXT("GetInstrumentView"), Exec);
 InteractionRefactor::Return(G, Exec, TEXT("GetInstrumentView"), Type(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()),
  Ext(G, UChildActorComponent::StaticClass(), TEXT("ChildActor"), V(G, TEXT("BoxView"))));

 G = InteractionRefactor::Body(Scene, TEXT("SetInstrumentHover"), Exec);
 auto* Ready = Branch(G, Exec, Valid(G, V(G, TEXT("Box"))));
 Exec = Pin(Ready, TEXT("then"));
 auto* Glow = Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"),
  Ext(G, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"), V(G, TEXT("Box"))));
 Link(Pin(Entry(G), TEXT("Hovered")), Pin(Glow, TEXT("bValue")));
 for (auto* End : {Exec, Pin(Ready, TEXT("else"))})
  InteractionRefactor::Return(G, End, TEXT("SetInstrumentHover"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("true"));

 G = InteractionRefactor::Body(Scene, TEXT("SetInstrumentState"), Exec);
 auto* Overview = And(G, V(G, TEXT("BoxAvailable")), Pin(Entry(G), TEXT("Overview")));
 auto* Hit = Branch(G, Exec, Overview);
 for (const auto& Route : {TPair<UEdGraphPin*, const TCHAR*>(Pin(Hit, TEXT("then")), TEXT("QueryOnly")),
   {Pin(Hit, TEXT("else")), TEXT("NoCollision")}})
 {
  auto* Step = Route.Key;
  Def(Flow(G, Step, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), V(G, TEXT("BoxHit"))), TEXT("NewType"), Route.Value);
  auto* Manager = Actor(G, Step, S.Manager);
  auto* HasManager = Branch(G, Step, Valid(G, Manager));
  Step = Pin(HasManager, TEXT("then"));
  auto* Show = CallTo(G, Step, S.Manager, TEXT("ShowBox07"), Manager);
  Link(Pin(Entry(G), TEXT("Enabled")), Pin(Show, TEXT("Show")));
  for (auto* End : {Step, Pin(HasManager, TEXT("else"))})
   InteractionRefactor::Return(G, End, TEXT("SetInstrumentState"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("true"));
 }

 G = Graph(Scene, TEXT("BindSet"));
 auto* Body = LatestShiftIntegration::FindCall(G, TEXT("SetBoxExtent"));
 Exec = Pin(Body, TEXT("then"));
 const auto Continuations = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 Def(Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), V(G, TEXT("BoxHit"))), TEXT("NewType"), TEXT("QueryOnly"));
 auto* Stencil = Flow(G, Exec, UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"),
  Ext(G, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"), V(G, TEXT("Box"))));
 Def(Stencil, TEXT("Value"), TEXT("42"));
 for (auto* Node : Continuations) Link(Exec, Node);
}

void ProgressPersistence(const FStoryAssets& S)
{
 auto* G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 auto* Sink = Pin(LatestShiftIntegration::FindStore(G, TEXT("ShiftInbox")), TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 auto Fields = TArray<const TCHAR*>();
 Fields.Append(FinaleFlags, UE_ARRAY_COUNT(FinaleFlags));
 Fields.Add(Ending);
 for (auto* Field : Fields) Put(G, Exec, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data")), V(G, Field));
 Link(Exec, Sink);

 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  const bool Restore = FCString::Strcmp(Name, TEXT("RestoreWorkstation")) == 0;
  G = Graph(S.Manager, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  for (const auto* Field : Fields)
   Assign(G, Exec, Field, Restore ? Ext(G, S.Checkpoint->GeneratedClass, Field, V(G, TEXT("Data"))) : nullptr,
    Restore ? nullptr : (Field == Ending ? TEXT("0") : TEXT("false")));
  Assign(G, Exec, TEXT("FinaleT2Started"), nullptr, TEXT("false"));
  Assign(G, Exec, TEXT("FinaleRunning"), nullptr, TEXT("false"));
  Assign(G, Exec, TEXT("FinaleVoiceStart"), nullptr, TEXT("0"));
  Link(Exec, Tail);
 }

 G = Graph(S.Manager, TEXT("RestoreWorkstation"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Node : Nodes)
 {
  auto* Write = Cast<UK2Node_VariableSet>(Node);
  if (!Write || Write->GetVarName() != TEXT("TapeID")) continue;
  auto* Value = Pin(Write, TEXT("TapeID"));
  auto* Prior = UnlinkInput(Value);
  auto* ToString = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"));
  Link(Prior, Pin(ToString, TEXT("InName")));
  auto* Select = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Def(Select, TEXT("A"), TEXT("StoryT2"));
  Link(Pin(ToString, TEXT("ReturnValue")), Pin(Select, TEXT("B")));
  Link(V(G, TEXT("FinaleT2Selected")), Pin(Select, TEXT("bPickA")));
  auto* ToName = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
  Link(Pin(Select, TEXT("ReturnValue")), Pin(ToName, TEXT("InString")));
  Link(Pin(ToName, TEXT("ReturnValue")), Value);
 }
 // The completed autosave is retained, but it cannot offer Continue or load the finished scene.
 G = Graph(S.Manager, TEXT("ValidateData"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Data = V(G, TEXT("Data"));
 auto* HasData = Branch(G, Exec, Valid(G, Data));
 Link(Pin(HasData, TEXT("else")), Tail);
 auto* Finished = Branch(G, Pin(HasData, TEXT("then")), Ext(G, S.Checkpoint->GeneratedClass, TEXT("FinaleCompleted"), Data));
 Link(Pin(Finished, TEXT("else")), Tail);
 InteractionRefactor::Return(G, Pin(Finished, TEXT("then")), TEXT("ValidateData"), Type(UEdGraphSchema_K2::PC_Boolean), nullptr, TEXT("false"));
}

struct FFinalCue { FString Program; FString First; FString Last; FString Words; };
TArray<FFinalCue> Cues()
{
 TArray<FString> Lines;
 check(FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("StoryFinale/Audio/captions.tsv"))));
 TArray<FFinalCue> Result;
 for (const auto& Line : Lines)
 {
  TArray<FString> Columns;
  Line.ParseIntoArray(Columns, TEXT("\t"), false);
  if (Columns.Num() == 4) Result.Add({Columns[0], Columns[1], Columns[2], Columns[3]});
 }
 check(Result.Num() >= 15);
 return Result;
}

UEdGraphPin* CueText(UEdGraph* G, const TArray<FFinalCue>& Lines, const TCHAR* Program, UEdGraphPin* At)
{
 auto* Next = String(G, TEXT(""));
 for (const auto& Cue : Lines)
 {
  if (Cue.Program != Program) continue;
  auto* Active = And(G, Op(G, TEXT("GreaterEqual_DoubleDouble"), At, nullptr, *Cue.First),
   Op(G, TEXT("Less_DoubleDouble"), At, nullptr, *Cue.Last));
  auto* Choice = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
  Def(Choice, TEXT("A"), Cue.Words);
  Link(Next, Pin(Choice, TEXT("B")));
  Link(Active, Pin(Choice, TEXT("bPickA")));
  Next = Pin(Choice, TEXT("ReturnValue"));
 }
 return Text(G, Next);
}

void TapeAndCaptions(const FStoryAssets& S, const TArray<FFinalCue>& Lines)
{
 auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/StationIntegration/DT_Tapes"));
 FStructOnScope Row(Table->GetRowStruct());
 for (TFieldIterator<FProperty> P(Table->GetRowStruct()); P; ++P)
 {
  auto* Field = P->ContainerPtrToValuePtr<void>(Row.GetStructMemory());
  if (P->GetName().StartsWith(TEXT("Clip_"))) CastFieldChecked<FObjectPropertyBase>(*P)->SetObjectPropertyValue(Field, Sound(TEXT("TapeT2")));
  else if (P->GetName().StartsWith(TEXT("Duration_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, Sound(TEXT("TapeT2"))->Duration);
  else if (P->GetName().StartsWith(TEXT("Title_"))) CastFieldChecked<FTextProperty>(*P)->SetPropertyValue(Field, FText::FromString(TEXT("T2. Не разбирайся один")));
  else if (P->GetName().StartsWith(TEXT("ReadOnly_"))) CastFieldChecked<FBoolProperty>(*P)->SetPropertyValue(Field, true);
 }
 Table->AddRow(TEXT("StoryT2"), *reinterpret_cast<FTableRowBase*>(Row.GetStructMemory()));
 Save(Table);

 Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/RadioExample/DT_ReceiverCaptions"));
 for (const auto& Cue : Lines)
 {
  if (!Cue.Program.StartsWith(TEXT("Off"))) continue;
  FStructOnScope Caption(Table->GetRowStruct());
  for (TFieldIterator<FProperty> P(Table->GetRowStruct()); P; ++P)
  {
   auto* Field = P->ContainerPtrToValuePtr<void>(Caption.GetStructMemory());
   if (P->GetName().StartsWith(TEXT("Start_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, FCString::Atod(*Cue.First));
   else if (P->GetName().StartsWith(TEXT("End_"))) CastFieldChecked<FNumericProperty>(*P)->SetFloatingPointPropertyValue(Field, FCString::Atod(*Cue.Last));
   else if (P->GetName().StartsWith(TEXT("Caption_"))) CastFieldChecked<FTextProperty>(*P)->SetPropertyValue(Field, FText::FromString(Cue.Words));
  }
  Table->AddRow(FName(*(Cue.Program + TEXT("_Finale"))), *reinterpret_cast<FTableRowBase*>(Caption.GetStructMemory()));
 }
 Save(Table);

 auto* G = Graph(S.Deck, TEXT("RefreshTapeCaption"));
 UEdGraphPin* Prior = nullptr;
 auto* Exec = After(Pin(Entry(G), TEXT("then")), Prior);
 auto* Tape = Branch(G, Exec, TapeIDIs(G, V(G, TEXT("TapeID")), TEXT("StoryT2")));
 Link(Pin(Tape, TEXT("else")), Prior);
 auto* Reading = Branch(G, Pin(Tape, TEXT("then")), And(G, V(G, TEXT("Playing")), Eq(G, V(G, TEXT("TransportMode")), TEXT("1"))));
 Exec = Pin(Reading, TEXT("then"));
 Assign(G, Exec, TEXT("CurrentCaption"), CueText(G, Lines, TEXT("TapeT2"), V(G, TEXT("PositionSeconds"))));
 Exec = Pin(Reading, TEXT("else"));
 Assign(G, Exec, TEXT("CurrentCaption"), Text(G, String(G, TEXT(""))));
}

}
