#include "Algo/AnyOf.h"

namespace StationReviewMerge {
using namespace StoryPilot;

void FixRadioComparisons(UBlueprint* Radio)
{
 struct FOperandOrder { const TCHAR* GraphName; const TCHAR* Operation; const TCHAR* LeftInput; };
 const FOperandOrder Repairs[] = {
  {TEXT("ScanProfile"), TEXT("56186FCD46F97846CCF9AEBCD6C29D78"), TEXT("8AEAC54C4177077591EBFF99CAF17BBA")},
  {TEXT("ScanProfile"), TEXT("8C4B67B54665F8C0E4950F835742CE7D"), TEXT("C8F5688E4F39E7AF1A5239AC54D03C60")},
  {TEXT("ScanCaption"), TEXT("F1BAE94245E9FDFD08FF72A6D22D7B6A"), TEXT("E1DE077F4254CD3710EDDC8F1DE39EC8")},
  {TEXT("ScanCaption"), TEXT("33B5A8BD4CCEEE821CB5FA879D8E0E87"), TEXT("E1DE077F4254CD3710EDDC8F1DE39EC8")}
 };
 bool Changed = false;
 for (const auto& Repair : Repairs)
 {
  auto* G = Graph(Radio, Repair.GraphName);
  FGuid Operation, Left;
  check(FGuid::ParseExact(Repair.Operation, EGuidFormats::Digits, Operation));
  check(FGuid::ParseExact(Repair.LeftInput, EGuidFormats::Digits, Left));
  auto* Node = G->Nodes.FindByPredicate([&](const UEdGraphNode* Other) { return Other->NodeGuid == Operation; });
  if (!Node) continue;
  auto* A = Pin(*Node, TEXT("A"));
  auto* B = Pin(*Node, TEXT("B"));
  if (A->LinkedTo.Num() == 1 && A->LinkedTo[0]->GetOwningNode()->NodeGuid == Left) continue;
  check(B->LinkedTo.Num() == 1 && B->LinkedTo[0]->GetOwningNode()->NodeGuid == Left);
  auto* RightSource = UnlinkInput(A);
  auto* LeftSource = UnlinkInput(B);
  Link(LeftSource, A);
  Link(RightSource, B);
  Changed = true;
 }
 if (Changed)
 {
  Compile(Radio);
  Save(Radio);
 }
}

void FixReportLabels(UWidgetBlueprint* Screen)
{
 auto* G = Events(Screen);
 const auto Nodes = G->Nodes;
 bool Changed = false;
 for (auto Node : Nodes)
 {
  auto* Event = Cast<UK2Node_ComponentBoundEvent>(Node);
  if (!Event || !Algo::AnyOf(ReportKeys, [&](const TCHAR* Name) { return Event->ComponentPropertyName == Name; })) continue;
  auto* Button = CastChecked<UButton>(Screen->WidgetTree->FindWidget(Event->ComponentPropertyName));
  auto* Label = CastChecked<UTextBlock>(Button->GetContent());
  auto* Choice = CastChecked<UK2Node_VariableSet>(Pin(Event, TEXT("then"))->LinkedTo[0]->GetOwningNode());
  auto* AsString = Pin(Choice, TEXT("CurrentCode"))->LinkedTo[0]->GetOwningNode();
  auto* ReadText = Pin(AsString, TEXT("InText"))->LinkedTo[0]->GetOwningNode();
  auto* Target = Pin(ReadText, TEXT("self"));
  auto* Old = CastChecked<UK2Node_VariableGet>(Target->LinkedTo[0]->GetOwningNode());
  if (Old->GetVarName() == Label->GetFName()) continue;
  auto* Source = UnlinkInput(Target);
  auto* Corrected = V(G, *Label->GetName());
  Corrected->GetOwningNode()->NodePosX = Old->NodePosX;
  Corrected->GetOwningNode()->NodePosY = Old->NodePosY;
  Link(Corrected, Target);
  if (Source->LinkedTo.IsEmpty()) FBlueprintEditorUtils::RemoveNode(Screen, Old, true);
  Changed = true;
 }
 if (Changed)
 {
  Compile(Screen);
  Save(Screen);
 }
}

void RestoreMailFeatures(const FStoryAssets& S)
{
 auto Names = Type(UEdGraphSchema_K2::PC_Name);
 Names.ContainerType = EPinContainerType::Array;
 Variable(S.Monitor, TEXT("ReadMessages"), Names);
 Compile(S.Monitor);

 auto* G = Graph(S.Monitor, TEXT("InitializeMonitor"));
 auto* Materials = LatestShiftIntegration::FindCall(G, TEXT("AddEmail"));
 auto* Sink = Pin(Materials, TEXT("execute"));
 auto* Exec = UnlinkInput(Sink);
 Letter(S, G, Exec, Self(G), TEXT("Контрольный вызов"),
  TEXT("Дежурный канал 153 450 кГц. Примите контрольный вызов и внесите контрольную группу в рабочий журнал."));
 Link(Exec, Sink);

 G = Graph(S.Monitor, TEXT("OpenDocument"));
 auto* Finish = G->Nodes.FindByPredicate([](UEdGraphNode* Node)
 {
  auto* Fn = Cast<UK2Node_CallFunction>(Node);
  return Fn && Fn->GetFunctionName() == TEXT("SetText") && Pin(Fn, TEXT("then"))->LinkedTo.IsEmpty();
 });
 check(Finish);
 Exec = Pin(*Finish, TEXT("then"));
 auto* ToString = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Pin(Entry(G), TEXT("DocumentID")), Pin(ToString, TEXT("InInt")));
 auto* ToName = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"));
 Link(Pin(ToString, TEXT("ReturnValue")), Pin(ToName, TEXT("InString")));
 auto* MarkRead = LatestShiftIntegration::ArrayOperation(G, TEXT("Array_AddUnique"), V(G, TEXT("ReadMessages")));
 Link(Pin(ToName, TEXT("ReturnValue")), Pin(MarkRead, TEXT("NewItem")));
 Link(Exec, Pin(MarkRead, TEXT("execute")));

 StationLiveRevision::FixT0Mail(S);
 StationLiveRevision::DisplayT0Mail(S);
 for (const auto* Name : {TEXT("InitializeMonitor"), TEXT("OpenDocument")})
  BlueprintReadability::Layout(*Graph(S.Monitor, Name), true);
}

void Apply()
{
 const FStoryAssets S;
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 if (Graph(S.Deck, TEXT("SpawnPhysicalT2")))
 {
  FixRadioComparisons(S.Radio);
  FixReportLabels(S.Screen);
  return;
 }
 RestoreMailFeatures(S);
 for (const auto* Name : {TEXT("FinaleFindHint"), TEXT("FinaleSelectTape"), TEXT("StoryPrepareT1")})
  StationNightRevision::RemoveArchiveControl(S, Name);
 auto* Mouse = LatestShiftIntegration::FindCall(Graph(S.Screen, TEXT("OnMouseButtonDown")), TEXT("K2_SetTimer"));
 Def(Mouse, TEXT("FunctionName"), TEXT("ExitFocusedMonitor"));
 Def(Mouse, TEXT("Time"), TEXT(".01"));

 StationTapeRevision::DeclareDeck(S);
 StationTapeRevision::SpawnAndSelect(S);
 StationPhysicalTapes::ApplyDeck(S);
 StationNightRevision::ThreatVolumeGraph(S);

 auto* Finale = Events(Scene);
 const auto Nodes = Finale->Nodes;
 for (auto Node : Nodes)
  if (auto* Event = Cast<UK2Node_Event>(Node); Event &&
   (Event->EventReference.GetMemberName() == TEXT("ReceiveBeginPlay") ||
    Event->EventReference.GetMemberName() == TEXT("ReceiveTick") ||
    Event->EventReference.GetMemberName() == TEXT("ReceiveActorBeginOverlap")) &&
   Event->Pins.FindByPredicate([](const UEdGraphPin* Pin) { return !Pin->LinkedTo.IsEmpty(); }) == nullptr)
   FBlueprintEditorUtils::RemoveNode(Scene, Event, true);
 for (const auto* Name : {TEXT("BeginCassetteEject"), TEXT("UpdateCassettePlacement"), TEXT("RestorePhysicalT1"),
   TEXT("SelectPhysicalTX"), TEXT("SpawnPhysicalT1"), TEXT("SpawnPhysicalT2"), TEXT("SpawnPhysicalTX"),
   TEXT("UseOriginalCassette"), TEXT("UsePhysicalCassette")})
  BlueprintReadability::Layout(*Graph(S.Deck, Name), true);
 BlueprintReadability::Layout(*Events(S.Cassette), true);
 BlueprintReadability::Layout(*Graph(S.Radio, TEXT("UpdateAudioLevel")), true);
 for (auto* BP : {S.Cassette, S.Deck, S.Monitor, S.Radio, Scene, S.Manager, static_cast<UBlueprint*>(S.Screen)})
  Compile(BP);
 for (auto* BP : {S.Cassette, S.Deck, S.Monitor, S.Radio, Scene, static_cast<UBlueprint*>(S.Screen)})
  Save(BP);
 FixRadioComparisons(S.Radio);
 FixReportLabels(S.Screen);
 UE_LOG(LogTemp, Display, TEXT("STATION REVIEW MERGE COMPLETE"));
}
}
