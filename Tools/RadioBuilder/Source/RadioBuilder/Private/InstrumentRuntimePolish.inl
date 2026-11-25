#include "AudioDeviceManager.h"

namespace InstrumentRuntimePolish {
using namespace ReceiverUpgrade;

void RedrawOnChange(UBlueprint* Monitor)
{
 auto* G = Graph(Monitor, TEXT("UpdateCRTGlass"));
 auto* Mode = LatestShiftIntegration::FindCall(G, TEXT("SetManuallyRedraw"));
 auto* Manual = Pin(Mode, TEXT("bUseManualRedraw"));
 Manual->BreakAllPinLinks();
 Link(StoryPilot::Not(G, StoryPilot::And(G, V(G, TEXT("Powered")), V(G, TEXT("ControlsEnabled")))), Manual);

 G = Graph(Monitor, TEXT("RefreshUI"));
 UEdGraphPin* Continue = nullptr;
 auto* Exec = StoryPilot::After(Pin(Entry(G), TEXT("then")), Continue);
 Flow(G, Exec, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), V(G, TEXT("Actor_widget")));
 Link(Exec, Continue);
}

void SkipUnchangedHUD(UBlueprint* Controller)
{
 auto* G = Graph(Controller, TEXT("UpdateInteraction"));
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
 {
  auto* Set = Cast<UK2Node_CallFunction>(Item);
  if (!Set || Set->GetFunctionName() != TEXT("SetVisibility")) continue;
  auto* Read = Call(G, UWidget::StaticClass(), TEXT("GetVisibility"));
  Link(V(G, TEXT("View")), Pin(Read, TEXT("self")));
  auto* Difference = Call(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ByteByte"));
  Link(Pin(Read, TEXT("ReturnValue")), Pin(Difference, TEXT("A")));
  const auto Requested = Pin(Set, TEXT("InVisibility"))->DefaultValue.EndsWith(TEXT("Collapsed")) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
  Def(Difference, TEXT("B"), FString::FromInt(static_cast<int32>(Requested)));
  auto* Start = StoryPilot::UnlinkInput(Pin(Set, TEXT("execute")));
  auto* Gate = Branch(G, Start, Pin(Difference, TEXT("ReturnValue")));
  Link(Pin(Gate, TEXT("then")), Pin(Set, TEXT("execute")));
 }
}

void RemoveLegacyRecorder(const StoryPilot::FStoryAssets& S)
{
 const FName Hidden[] = {TEXT("CreateRec"), TEXT("UpdatePage_2"), TEXT("ArchRecText"), TEXT("RecordsBody"), TEXT("RecordsScroll")};
 auto IsHidden = [&](FName Name) { for (auto Item : Hidden) if (Item == Name) return true; return false; };
 auto* G = Events(S.Screen);
 const auto Nodes = G->Nodes;
 for (UEdGraphNode* Item : Nodes)
  if (auto* Event = Cast<UK2Node_ComponentBoundEvent>(Item); Event && IsHidden(Event->ComponentPropertyName))
   FBlueprintEditorUtils::RemoveNode(S.Screen, Event, true);
 InteractionRefactor::PruneGraph(S.Screen, G);
 for (const auto Name : Hidden)
  if (auto* Widget = S.Screen->WidgetTree->FindWidget(Name)) S.Screen->WidgetTree->RemoveWidget(Widget);
 S.Screen->Bindings.RemoveAll([&](const FDelegateEditorBinding& Binding) { return IsHidden(FName(*Binding.ObjectName)); });
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Screen);
 Compile(S.Screen);
 Save(S.Screen);

 const FName Legacy(TEXT("isRecording"));
 TArray<UEdGraph*> Graphs;
 S.Deck->GetAllGraphs(Graphs);
 for (auto* Graph : Graphs)
 {
  const auto OldNodes = Graph->Nodes;
  for (UEdGraphNode* Item : OldNodes)
   if (auto* Write = Cast<UK2Node_VariableSet>(Item); Write && Write->GetVarName() == Legacy)
   {
    const auto Incoming = Pin(Write, TEXT("execute"))->LinkedTo;
    const auto Outgoing = Pin(Write, TEXT("then"))->LinkedTo;
    FBlueprintEditorUtils::RemoveNode(S.Deck, Write, true);
    for (auto* From : Incoming) for (auto* To : Outgoing) Link(From, To);
   }
 }
 if (FBlueprintEditorUtils::FindNewVariableIndex(S.Deck, Legacy) != INDEX_NONE)
  FBlueprintEditorUtils::RemoveMemberVariable(S.Deck, Legacy);
 Compile(S.Deck);
 Save(S.Deck);
}

void TapeCaptions(UBlueprint* Deck)
{
 UEdGraphPin* Exec;
 auto* G = Reset(Deck, TEXT("RefreshTapeCaption"), Exec);
 auto* Audible = StoryPilot::And(G, V(G, TEXT("Playing")), StoryPilot::And(G, StoryPilot::Eq(G, V(G, TEXT("TransportMode")), TEXT("1")),
   StoryPilot::Not(G, V(G, TEXT("StoryTXWriting")))));
 auto* Gate = Branch(G, Exec, Audible);
 auto* Inactive = Pin(Gate, TEXT("else"));
 Assign(G, Inactive, TEXT("CurrentCaption"), Text(G, String(G, TEXT(""))));
 auto SameTape = [&](const TCHAR* Name) { return Op(G, TEXT("EqualEqual_NameName"), V(G, TEXT("TapeID")), nullptr, Name); };
 auto InRange = [&](const TCHAR* Start, const TCHAR* End)
 {
  auto* At = V(G, TEXT("PositionSeconds"));
  return StoryPilot::And(G, Op(G, TEXT("GreaterEqual_DoubleDouble"), At, nullptr, Start), Op(G, TEXT("Less_DoubleDouble"), At, nullptr, End));
 };
 auto* Remaining = Pin(Gate, TEXT("then"));
 for (const auto& Cue : {TPair<UEdGraphPin*, const TCHAR*>(StoryPilot::And(G, SameTape(TEXT("TEST_LINK")), InRange(TEXT(".5"), TEXT("1.05"))), TEXT("[низкий тон]")),
   {StoryPilot::And(G, SameTape(TEXT("TEST_LINK")), InRange(TEXT("3.95"), TEXT("4.5"))), TEXT("[средний тон]")},
   {StoryPilot::And(G, SameTape(TEXT("TEST_LINK")), InRange(TEXT("7.4"), TEXT("7.95"))), TEXT("[высокий тон]")}})
 {
  auto* Match = Branch(G, Remaining, Cue.Key);
  auto* Matched = Pin(Match, TEXT("then"));
  Assign(G, Matched, TEXT("CurrentCaption"), Text(G, String(G, Cue.Value)));
  Remaining = Pin(Match, TEXT("else"));
 }
 Assign(G, Remaining, TEXT("CurrentCaption"), Text(G, String(G, TEXT(""))));
}

bool EnsureSpatialSpeaker(UBlueprint* Blueprint, const TCHAR* ComponentName)
{
 auto* Part = StationBuild::SCS(Blueprint, ComponentName);
 if (!Part) return false;
 auto* Speaker = CastChecked<UAudioComponent>(Part->ComponentTemplate);
 const auto* Attenuation = Speaker->GetAttenuationSettingsToApply();
 if (Speaker->bAllowSpatialization && Attenuation && Attenuation->bSpatialize) return false;
 Speaker->Modify();
 Speaker->bAllowSpatialization = true;
 if (Attenuation) Speaker->AttenuationOverrides = *Attenuation;
 else Speaker->AttenuationOverrides.bAttenuate = false;
 Speaker->bOverrideAttenuation = true;
 Speaker->AttenuationOverrides.bSpatialize = true;
 Speaker->AttenuationOverrides.SpatializationAlgorithm = ESoundSpatializationAlgorithm::SPATIALIZATION_Default;
 UE_LOG(LogTemp, Display, TEXT("STATION SPATIAL SPEAKER %s %s"), *Blueprint->GetName(), ComponentName);
 return true;
}

void Build()
{
 const StoryPilot::FStoryAssets S;
 if (!S.Screen->WidgetTree->FindWidget(TEXT("CreateRec"))) return;
 RedrawOnChange(S.Monitor);
 SkipUnchangedHUD(S.Controller);
 RemoveLegacyRecorder(S);
 TapeCaptions(S.Deck);
 EnsureSpatialSpeaker(S.Deck, TEXT("player_mp3"));
 Compile(S.Deck);
 Save(S.Deck);
 bool RadioChanged = false;
 for (auto* Name : {TEXT("ReceiverAudio"), TEXT("HumAudio"), TEXT("HissAudio"), TEXT("CrackleAudio")})
  RadioChanged |= EnsureSpatialSpeaker(S.Radio, Name);
 if (RadioChanged) { Compile(S.Radio); Save(S.Radio); }
 StoryPilot::ScreenFunctions(S, StoryPilot::ArchiveTree(S), true);
 StoryPilot::SafeTXTransportCheckpoint(S);
 StoryPilot::StoryRecording(S, true);
 for (auto* Blueprint : {S.Manager, S.Monitor, S.Controller}) { Compile(Blueprint); Save(Blueprint); }
 UE_LOG(LogTemp, Display, TEXT("INSTRUMENT RUNTIME POLISH COMPLETE"));
}

class FOutputProbe final : public ISubmixBufferListener
{
 FCriticalSection Guard;
 double Left = 0, Right = 0, Difference = 0;
 int32 Channels = 0;
 int64 Frames = 0;
 bool bActive = false;
public:
 void OnNewSubmixBuffer(const USoundSubmix*, float* Samples, int32 SampleCount, int32 NumChannels, const int32, double) override
 {
  FScopeLock Lock(&Guard);
  if (!bActive) return;
  Channels = NumChannels;
  if (Channels < 2) return;
  for (int32 Index = 0; Index + 1 < SampleCount; Index += Channels)
  {
   const double L = Samples[Index], R = Samples[Index + 1];
   Left += L * L;
   Right += R * R;
   Difference += FMath::Square(L - R);
   ++Frames;
  }
 }
 void Start()
 {
  FScopeLock Lock(&Guard);
  Left = Right = Difference = 0;
  Frames = 0;
  Channels = 0;
  bActive = true;
 }
 double Finish(const TCHAR* Name)
 {
  FScopeLock Lock(&Guard);
  bActive = false;
  const double Sum = Left + Right;
  const double Pan = Sum > 0 ? (Right - Left) / Sum : 0;
  UE_LOG(LogTemp, Display, TEXT("STATION AUDIO %s channels=%d frames=%lld leftRMS=%.6f rightRMS=%.6f difference=%.6f pan=%+.4f"), Name, Channels, Frames,
   Frames ? FMath::Sqrt(Left / Frames) : 0, Frames ? FMath::Sqrt(Right / Frames) : 0, Frames ? FMath::Sqrt(Difference / Frames) : 0, Pan);
  return Pan;
 }
};

bool Profile()
{
 using namespace MenuVerify;
 static int32 Stage = 0, Step = 0;
 static double At = 0, Previous = 0, RadioPan = 0;
 static double Started = FPlatformTime::Seconds();
 static TArray<double> Frames;
 static FOutputProbe Probe;
 const double Now = FPlatformTime::Seconds();
 if (Stage == 0)
 {
  GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;
  FRequestPlaySessionParams P;
  P.GlobalMapOverride = TEXT("/Game/StationIntegration/StationIntegrationMap");
  GEditor->RequestPlaySession(P);
  Stage = 1;
  return true;
 }
 if (Stage == 99)
 {
  if (!GEditor->PlayWorld && Now > At + 2) { FPlatformMisc::RequestExit(false); return false; }
  return true;
 }
 UWorld* World = GEditor->PlayWorld;
 if (Now - Started > 70)
 {
  GEditor->RequestEndPlayMap();
  FPlatformMisc::RequestExitWithStatus(false, 1);
  return false;
 }
 if (!World || World->GetTimeSeconds() < 5 || GShaderCompilingManager->IsCompiling()) return true;
 auto* Radio = InteractionAccess::Find(World, TEXT("BP_RadioIntegrated_C"));
 auto* Deck = InteractionAccess::Find(World, TEXT("BP_TapeDeckIntegrated_C"));
 auto* Monitor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
 auto* Notebook = InteractionAccess::Find(World, TEXT("BP_NotebookInstrument_C"));
 if (!Radio || !Deck || !Monitor || !Notebook) return true;
 if (Stage == 1)
 {
  auto Audio = World->GetAudioDevice();
  FApp::SetUnfocusedVolumeMultiplier(1.f);
  FApp::SetVolumeMultiplier(1.f);
  if (Audio.IsValid())
  {
   auto* Devices = GEngine->GetAudioDeviceManager();
   Devices->SetActiveDevice(Audio.GetDeviceID());
   Devices->SetSoloDevice(Audio.GetDeviceID());
   Audio->SetDeviceMuted(false);
   Audio->RegisterSubmixBufferListener(&Probe);
  }
  Bool(Radio, TEXT("Powered"), true);
  Number(Radio, TEXT("FineFrequencyKHz"), 153450);
  Run(Radio, TEXT("RefreshReception"));
  Run(Radio, TEXT("UpdateAudioLevel"));
  Probe.Start();
  At = Now;
  Stage = 2;
  return true;
 }
 if (Stage == 2 && Now > At + 2.4)
 {
  RadioPan = Probe.Finish(TEXT("radio"));
  Bool(Radio, TEXT("Powered"), false);
  Run(Radio, TEXT("UpdateAudioLevel"));
  Run(Deck, TEXT("InsertTape"));
  Run(Deck, TEXT("DeckPlay"));
  Probe.Start();
  At = Now;
  Stage = 3;
  return true;
 }
 if (Stage == 3 && Now > At + 2.4)
 {
  const double DeckPan = Probe.Finish(TEXT("deck"));
  UE_LOG(LogTemp, Display, TEXT("STATION AUDIO source separation pan difference=%.4f"), FMath::Abs(DeckPan - RadioPan));
  auto Audio = World->GetAudioDevice();
  if (Audio.IsValid()) Audio->UnregisterSubmixBufferListener(&Probe);
  Run(Deck, TEXT("DeckStop"));
  auto* Switch = CastChecked<UPrimitiveComponent>(Obj(Monitor, TEXT("Toggle")));
  if (!Flag(Monitor, TEXT("Powered"))) Switch->OnClicked.Broadcast(Switch, EKeys::LeftMouseButton);
  At = Previous = Now;
  Stage = 4;
  return true;
 }
 if (Stage == 4)
 {
  Frames.Add((Now - Previous) * 1000);
  Previous = Now;
  if (Now <= At + .58) return true;
  AActor* Devices[] = {Radio, Deck, Monitor, Notebook};
  if (Step == 24)
  {
   Frames.Sort();
   const int Slow = Frames.Num() - Frames.FilterByPredicate([](double Frame) { return Frame < 50; }).Num();
   UE_LOG(LogTemp, Display, TEXT("STATION INTERACTION PROFILE frames=%d p95=%.2fms max=%.2fms frames>=50ms=%d"), Frames.Num(), Frames[Frames.Num()*95/100], Frames.Last(), Slow);
   GEditor->RequestEndPlayMap();
   Stage = 99;
   At = Now;
   return true;
  }
  if (Step % 2 == 0) InteractionAccess::FocusActor(World, Devices[(Step / 2) % UE_ARRAY_COUNT(Devices)]);
  else InteractionAccess::Back(World);
  ++Step;
  At = Now;
 }
 return true;
}
}
