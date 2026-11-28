namespace StationCorrections {
using namespace StoryPilot;

UEdGraphPin* T1Available(UEdGraph* G)
{
 return Or(G, V(G, TEXT("StoryT1ThoughtHeard")), Or(G, V(G, TEXT("StorySOS")),
  Or(G, V(G, TEXT("StorySOSPending")), Not(G, Eq(G, V(G, TEXT("StorySOSDecision")), TEXT("0"))))));
}

void Apply()
{
 const FStoryAssets S;
 check(!Graph(S.Manager, TEXT("ReleaseT1Orders")));
 for (auto* BP : {S.Manager, S.Monitor})
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   for (auto N : G->Nodes)
    for (auto* P : N->Pins)
     if (P->DefaultValue.Contains(TEXT("нажмите на кассету")) || P->DefaultTextValue.ToString().Contains(TEXT("нажмите на кассету")))
     {
      if (!P->DefaultValue.IsEmpty()) P->DefaultValue = StationLiveRevision::T0Instructions;
      if (!P->DefaultTextValue.IsEmpty()) P->DefaultTextValue = FText::FromString(StationLiveRevision::T0Instructions);
     }
 }

 auto* G = Graph(S.Manager, TEXT("WakeStory"));
 UK2Node_CallFunction* LetterNode = nullptr;
 for (auto N : G->Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(N); C && C->GetFunctionName() == TEXT("AddEmail") &&
      Pin(C, TEXT("Title"))->DefaultTextValue.ToString().Contains(TEXT("Сводка участка"))) LetterNode = C;
 check(LetterNode);
 const FString Title = Pin(LetterNode, TEXT("Title"))->DefaultTextValue.ToString();
 const FString Body = Pin(LetterNode, TEXT("Body"))->DefaultTextValue.ToString();
 StationManual::RemoveCall(S.Manager, LetterNode);
 Variable(S.Manager, TEXT("T1OrdersDelivered"), Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Declare(S.Manager, {TEXT("ReleaseT1Orders")});
 UEdGraphPin* Exec = nullptr;
 G = Reset(S.Manager, TEXT("ReleaseT1Orders"), Exec);
 auto* Ready = And(G, Eq(G, V(G, TEXT("CurrentShift")), TEXT("1")),
  And(G, T1Available(G), Not(G, V(G, TEXT("T1OrdersDelivered")))));
 Exec = Pin(Branch(G, Exec, Ready), TEXT("then"));
 auto* Monitor = V(G, TEXT("UnreadMailMonitor"));
 Exec = Pin(Branch(G, Exec, Valid(G, Monitor)), TEXT("then"));
 Letter(S, G, Exec, Monitor, *Title, *Body);
 Assign(G, Exec, TEXT("T1OrdersDelivered"), nullptr, TEXT("true"));
 NotifyPC(G, Exec, Monitor);
 for (const auto* Name : {TEXT("RestoreWorkstation"), TEXT("ResetDeskExtras")})
 {
  G = Graph(S.Manager, Name);
  UEdGraphPin* Tail = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  Assign(G, Exec, TEXT("T1OrdersDelivered"), nullptr, TEXT("false"));
  Link(Exec, Tail);
 }
 G = Graph(S.Manager, TEXT("WatchStoryRadio"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Invoke(S.Manager, G, Exec, TEXT("ReleaseT1Orders"));
 Link(Exec, Tail);

 G = Graph(S.Monitor, TEXT("InitializeReport"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Owner = Actor(G, Exec, S.Manager);
 auto* Found = Branch(G, Exec, Valid(G, Owner));
 Link(Pin(Found, TEXT("else")), Tail);
 Exec = Pin(Found, TEXT("then"));
 auto Read = [&](const TCHAR* Name) { return Ext(G, S.Manager->GeneratedClass, Name, Owner); };
 auto* Allowed = Or(G, Not(G, Eq(G, Read(TEXT("CurrentShift")), TEXT("1"))),
  Or(G, Read(TEXT("StoryT1ThoughtHeard")), Or(G, Read(TEXT("StorySOS")), Read(TEXT("StorySOSPending")))));
 auto* Gate = Branch(G, Exec, Allowed);
 Link(Pin(Gate, TEXT("then")), Tail);
 Exec = Pin(Gate, TEXT("else"));
 Put(G, Exec, S.Manager->GeneratedClass, TEXT("StoryStatus"), Owner,
  Text(G, String(G, TEXT("В архиве осталась непрослушанная запись."))));

 FString Audio;
 check(FParse::Value(FCommandLine::Get(), TEXT("CorrectionsAudio="), Audio));
 auto* Loop = StationSound::Import(Audio, TEXT("FinaleReadingLoop"), true);
 auto* Reading = StationSound::AddLoop(S.Manager, TEXT("FinaleReadingMusic"), Loop, 1.f, false);
 Reading->bIsUISound = true;
 Reading->bStopWhenOwnerDestroyed = true;
 Compile(S.Manager);
 G = Graph(S.Manager, TEXT("PresentFinale"));
 Exec = Pin(LatestShiftIntegration::FindStore(G, TEXT("FinaleRunning")), TEXT("then"));
 const auto Next = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Routes = Branch(G, Exec, Eq(G, V(G, TEXT("FinaleEnding")), TEXT("1")));
 for (const auto& Route : {TPair<UEdGraphPin*, USoundWave*>(Pin(Routes, TEXT("then")),
   LoadObject<USoundWave>(nullptr, TEXT("/Game/Story/Audio/Station/SW_GameplayMusic"))), {Pin(Routes, TEXT("else")), Loop}})
 {
  auto* X = Route.Key;
  Pin(Flow(G, X, UAudioComponent::StaticClass(), TEXT("SetSound"), V(G, TEXT("FinaleReadingMusic"))), TEXT("NewSound"))->DefaultObject = Route.Value;
  auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
  auto* Level = Op(G, TEXT("Multiply_DoubleDouble"), Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), V(G, TEXT("Prefs"))), nullptr, TEXT(".40"));
  auto* Fade = Flow(G, X, UAudioComponent::StaticClass(), TEXT("FadeIn"), V(G, TEXT("FinaleReadingMusic")));
  Def(Fade, TEXT("FadeInDuration"), TEXT("1.4"));
  Link(Level, Pin(Fade, TEXT("FadeVolumeLevel")));
  auto* OldFade = Flow(G, X, UAudioComponent::StaticClass(), TEXT("FadeOut"), V(G, TEXT("EndingMusic")));
  Def(OldFade, TEXT("FadeOutDuration"), TEXT("1.4"));
  Def(OldFade, TEXT("FadeVolumeLevel"), TEXT("0"));
  for (auto* N : Next) Link(X, N);
 }

 G = Graph(S.Manager, TEXT("ReturnMainMenu"));
 auto* SaveRequest = LatestShiftIntegration::FindCall(G, TEXT("SaveAuto"));
 auto* Success = LatestShiftIntegration::FindStore(G, TEXT("Busy"));
 auto* Before = UnlinkInput(Pin(SaveRequest, TEXT("execute")));
 auto* Completed = Branch(G, Before, V(G, TEXT("FinaleCompleted")));
 Link(Pin(Completed, TEXT("then")), Pin(Success, TEXT("execute")));
 Link(Pin(Completed, TEXT("else")), Pin(SaveRequest, TEXT("execute")));
 Exec = After(Pin(Success, TEXT("then")), Tail);
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), V(G, TEXT("FinaleReadingMusic")));
 Link(Exec, Tail);
 G = Graph(S.Manager, TEXT("ResetDeskExtras"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), V(G, TEXT("FinaleReadingMusic")));
 Link(Exec, Tail);
 for (auto* BP : {S.Manager, S.Monitor})
 {
  Compile(BP);
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* Graph : Graphs) BlueprintReadability::Layout(*Graph, true);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION CORRECTIONS COMPLETE"));
}

void Inspect()
{
 const FStoryAssets S;
 TArray<FString> Lines;
 for (auto* BP : {S.Manager, S.Monitor})
  for (const auto* Name : {TEXT("ReturnMainMenu"), TEXT("RequestMainMenu"), TEXT("PresentFinale"), TEXT("WakeStory"), TEXT("InitializeReport"), TEXT("WatchSOSTuning"), TEXT("RefreshStorySpeech")})
   if (auto* G = Graph(BP, Name))
   {
    Lines.Add(BP->GetName() + TEXT(" ") + Name);
    for (auto N : G->Nodes)
    {
     FString Kind = N->GetClass()->GetName();
     if (auto* C = Cast<UK2Node_CallFunction>(N)) Kind += TEXT(" ") + C->GetFunctionName().ToString();
     if (auto* V = Cast<UK2Node_Variable>(N)) Kind += TEXT(" ") + V->GetVarName().ToString();
     Lines.Add(N->GetName() + TEXT(" ") + Kind);
     for (auto* P : N->Pins)
     {
      FString Links;
      for (auto* L : P->LinkedTo) Links += L->GetOwningNode()->GetName() + TEXT(".") + L->PinName.ToString() + TEXT(" ");
      Lines.Add(P->PinName.ToString() + TEXT("=") + P->DefaultValue + P->DefaultTextValue.ToString() + TEXT(" -> ") + Links);
     }
    }
   }
 check(FFileHelper::SaveStringArrayToFile(Lines, *(FPaths::ProjectSavedDir() / TEXT("corrections.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
 UE_LOG(LogTemp, Display, TEXT("CORRECTIONS INSPECT COMPLETE"));
}
}
