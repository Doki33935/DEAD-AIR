namespace StationStoryRevision {
using namespace StoryPilot;

void Apply()
{
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("NoticePhysicalT1")))
 {
  auto* Tray = StationBuild::SCS(S.Deck, TEXT("SecondCassetteTray"));
  check(Tray);
  if (CastChecked<USceneComponent>(Tray->ComponentTemplate)->GetRelativeLocation().Equals(StationTapeRevision::SecondTrayOffset)) return;
  StationTapeRevision::FitTray(S);
  StationTapeRevision::SpawnT1Graph(S);
  BlueprintReadability::Layout(*Graph(S.Deck, TEXT("SpawnPhysicalT1")), true);
  Compile(S.Deck);
  Save(S.Deck);
  UE_LOG(LogTemp, Display, TEXT("STATION STORY REVISION COMPLETE"));
  return;
 }
 const bool Existing = Graph(S.Manager, TEXT("WatchSOSTuning")) != nullptr;
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 check(Scene);
 const TArray<UBlueprint*> Assets = Existing ? TArray<UBlueprint*>{S.Manager, S.Monitor} :
   TArray<UBlueprint*>{S.Checkpoint, S.Controller, S.Cassette, S.Deck, S.Radio, S.Manager, S.Monitor, S.Screen, Scene};
 TMap<FString, FString> Prior;
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs) Prior.Add(G->GetPathName(), StoryBlueprintLayout::Logic(*G));
 }

 if (!Existing)
 {
  StationLiveRevision::FixT0Mail(S);
  StationLiveRevision::FixMonitorExit(S);
  StationLiveRevision::SosTuning(S);
  StationLiveRevision::LiveRecording(S);
  StationTapeRevision::DeclareTape(S);
  StationTapeRevision::SpawnAndSelect(S);
  StationTapeRevision::StoryHooks(S);
  StationNightRevision::AutoTX(S);
  StationNightRevision::UnlockBoxAfterTX(S, Scene);
  StationNightRevision::RemoveArchiveControl(S, TEXT("FinaleFindHint"));
  StationNightRevision::RemoveArchiveControl(S, TEXT("StoryPrepareT1"));
  FBlueprintEditorUtils::RemoveGraph(S.Manager, Graph(S.Manager, TEXT("CycleFinaleHint")), EGraphRemoveFlags::MarkTransient);
  const auto HintNodes = Graph(S.Manager, TEXT("RefreshStoryArchive"))->Nodes;
  for (auto Node : HintNodes)
   if (auto* Value = Cast<UK2Node_VariableGet>(Node); Value && Value->GetVarName() == TEXT("FinaleHintStep"))
    FBlueprintEditorUtils::RemoveNode(S.Manager, Value, true);
  FBlueprintEditorUtils::RemoveMemberVariable(S.Manager, TEXT("FinaleHintStep"));
  StationNightRevision::ThreatVolume(S);
 }

 StationLiveRevision::DisplayT0Mail(S);
 StationLiveRevision::BriefOffsetOnWake(S);
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("StartStationSOS")),
  TEXT("Входящий вызов на 153,450 МГц. Сохраните его через «Записи»."),
  TEXT("Входящий вызов на 153,450 МГц. В «Записях» выберите «Радио» и нажмите «Запись»."));
 StationTapeRevision::RefineT1(S);
 auto* Finale = Graph(S.Manager, TEXT("PresentFinale"));
 auto* Input = LatestShiftIntegration::FindCall(Finale, TEXT("SetInputMode_UIOnlyEx"));
 Link(Ext(Finale, S.Menu->GeneratedClass, TEXT("FinaleToMenu"), V(Finale, TEXT("View"))), Pin(Input, TEXT("InWidgetToFocus")));

 for (auto* BP : Assets) Compile(BP);
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   if (Prior.FindRef(G->GetPathName()) != StoryBlueprintLayout::Logic(*G)) BlueprintReadability::Layout(*G, true);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION STORY REVISION COMPLETE"));
}
}
