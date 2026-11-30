#include "AudioThread.h"
#include "AudioDevice.h"
#include "ActiveSound.h"
#include "K2Node_GetArrayItem.h"
#include "Kismet/DataTableFunctionLibrary.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"
#include "Engine/PointLight.h"
#include "Components/TextRenderComponent.h"
#include "ShaderCompiler.h"
#include "Editor/EditorPerformanceSettings.h"
#include "Engine/InheritableComponentHandler.h"
#include "Engine/UserDefinedStruct.h"
#include "Engine/DataTable.h"
#include "Kismet2/StructureEditorUtils.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_GetDataTableRow.h"
#include "K2Node_BreakStruct.h"
#include "PhysicsEngine/BodySetup.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Camera/CameraActor.h"
#include "Components/ChildActorComponent.h"

#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Kismet2/CompilerResultsLog.h"
#include "HAL/FileManager.h"
#include "Audio.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionSine.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/Script.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_Event.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_Self.h"
#include "Engine/Blueprint.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "WidgetBlueprint.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/WidgetComponent.h"
#include "Editor.h"
#include "PlayInEditorDataTypes.h"
#include "UnrealClient.h"
#include "FileHelpers.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AssetImportTask.h"
#include "Sound/SoundWave.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/StaticMeshActor.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/BoxComponent.h"
#include "K2Node_CallArrayFunction.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetInputLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/SaveGame.h"
#include "Engine/GameInstance.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Fonts/CompositeFont.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundClass.h"
#include "Components/WidgetSwitcher.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/BorderSlot.h"
#include "Components/ButtonSlot.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "FileMediaSource.h"

namespace RadioBuild {
const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
int32 Position=0;
FEdGraphPinType Type(FName Cat, UObject* Obj=nullptr) { FEdGraphPinType T; T.PinCategory=Cat; T.PinSubCategoryObject=Obj; return T; }
template<class T> T* Node(UEdGraph* G) { T* N=NewObject<T>(G); G->AddNode(N,false,false); N->CreateNewGuid(); N->NodePosX=(Position++%5)*500; N->NodePosY=(Position/5)*380; return N; }
UEdGraphPin* Pin(UEdGraphNode* N, const TCHAR* Name) { auto P=N->FindPin(Name); if(!P) { UE_LOG(LogTemp,Error,TEXT("Missing pin %s on %s"),Name,*N->GetName()); for(auto Q:N->Pins) UE_LOG(LogTemp,Error,TEXT("  %s"),*Q->PinName.ToString()); check(P); } return P; }
void Link(UEdGraphPin* A, UEdGraphPin* B) { check(A&&B); if(!Schema->TryCreateConnection(A,B)) { UE_LOG(LogTemp,Error,TEXT("Cannot link %s.%s -> %s.%s"),*A->GetOwningNode()->GetName(),*A->PinName.ToString(),*B->GetOwningNode()->GetName(),*B->PinName.ToString()); check(false); } }
void Def(UEdGraphNode* N,const TCHAR* P,const FString& V) { Schema->TrySetDefaultValue(*Pin(N,P),V); }
UK2Node_CallFunction* Call(UEdGraph* G,UClass* C,const TCHAR* Name) { auto N=Node<UK2Node_CallFunction>(G); auto F=C->FindFunctionByName(Name); checkf(F,TEXT("Missing reflected function %s::%s"),*C->GetName(),Name); N->SetFromFunction(F); N->AllocateDefaultPins(); return N; }
UK2Node_VariableGet* Get(UEdGraph* G,FName Name,UClass* C=nullptr) { auto N=Node<UK2Node_VariableGet>(G); if(C) N->VariableReference.SetExternalMember(Name,C); else N->VariableReference.SetSelfMember(Name); N->AllocateDefaultPins(); return N; }
UK2Node_VariableSet* Set(UEdGraph* G,FName Name) { auto N=Node<UK2Node_VariableSet>(G); N->VariableReference.SetSelfMember(Name); N->AllocateDefaultPins(); return N; }
UEdGraph* Fun(UBlueprint* BP,FName Name,UK2Node_FunctionEntry*& Entry) { Position=0; auto G=FBlueprintEditorUtils::CreateNewGraph(BP,Name,UEdGraph::StaticClass(),UEdGraphSchema_K2::StaticClass()); FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP,G,true,nullptr); Entry=nullptr; for(auto N:G->Nodes) if(auto E=Cast<UK2Node_FunctionEntry>(N)) Entry=E; check(Entry); Entry->NodePosX=-300; return G; }
UEdGraph* Events(UBlueprint* BP) { if(BP->UbergraphPages.Num())return BP->UbergraphPages[0]; auto G=FBlueprintEditorUtils::CreateNewGraph(BP,TEXT("EventGraph"),UEdGraph::StaticClass(),UEdGraphSchema_K2::StaticClass()); FBlueprintEditorUtils::AddUbergraphPage(BP,G); return G; }
UK2Node_Event* Event(UEdGraph* G,UClass* C,FName Name) { auto E=Node<UK2Node_Event>(G); E->EventReference.SetExternalMember(Name,C); E->bOverrideFunction=true; E->AllocateDefaultPins(); return E; }
void Compile(UBlueprint* B) { FKismetEditorUtilities::CompileBlueprint(B); check(B->Status!=BS_Error); }
void Save(UObject* O) { auto P=O->GetOutermost(); FSavePackageArgs A; A.TopLevelFlags=RF_Public|RF_Standalone; A.SaveFlags=SAVE_NoError; FString File=FPackageName::LongPackageNameToFilename(P->GetName(),FPackageName::GetAssetPackageExtension()); check(UPackage::SavePackage(P,O,*File,A)); }
void Var(UBlueprint* B,FName Name,FEdGraphPinType T,FString Default) { check(FBlueprintEditorUtils::AddMemberVariable(B,Name,T,Default)); }
void BindText(UWidgetBlueprint* B,UTextBlock* Text,FName Function) { FDelegateEditorBinding Bind; Bind.ObjectName=Text->GetName(); Bind.PropertyName=TEXT("Text"); Bind.FunctionName=Function; B->Bindings.Add(Bind); }
void TextReturn(UWidgetBlueprint* B,FName Name,TFunction<UEdGraphPin*(UEdGraph*)> Make) { UK2Node_FunctionEntry* E; auto G=Fun(B,Name,E); E->AddExtraFlags(FUNC_BlueprintPure|FUNC_Const); auto R=Node<UK2Node_FunctionResult>(G); R->FunctionReference.SetSelfMember(Name); R->AllocateDefaultPins(); R->CreateUserDefinedPin(TEXT("ReturnValue"),Type(UEdGraphSchema_K2::PC_Text),EGPD_Input); Link(Pin(E,TEXT("then")),Pin(R,TEXT("execute"))); Link(Make(G),Pin(R,TEXT("ReturnValue"))); }
}
#include "BlueprintAuthoring.inl"
#include "InteractionAccess.inl"
#include "MenuVerify.inl"
#include "ReceiverVerify.inl"
#include "TransportVerify.inl"
#include "CassetteMotionVerify.inl"
#include "RoomBridge.inl"
#include "RoomPolish.inl"
#include "ModelPreparation.inl"
#include "InteractionRefactor.inl"
#include "InteractionVerify.inl"
#include "FurnitureFit.inl"
#include "ProductionReview.inl"
#include "TerminalIntegration.inl"
#include "TerminalLook.inl"
#include "TerminalPersistence.inl"
#include "DeskFinish.inl"
#include "VisualPolish.inl"
#include "InstrumentPresentation.inl"
#include "DeskControlsFinish.inl"
#include "WinterPass.inl"
#include "CRTGlass.inl"
#include "NotebookEraser.inl"
#include "MenuCursorFinish.inl"
#include "TerminalVerify.inl"
#include "BlueprintReadability.inl"
#include "StoryBlueprintLayout.inl"
#include "ArtistTexturing.inl"
namespace WinterTerminalFinish {
void Build()
{
 TerminalLook::Build();
 TerminalLook::UpdateTemplate();
 auto* Snow = WinterPass::FallingSnow();
 auto* Flurries = WinterPass::SnowVolume(Snow);
 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  auto* Monitor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
  check(Monitor);
  TerminalLook::Supersample(CastChecked<UWidgetComponent>(MenuVerify::Obj(Monitor, TEXT("Actor_widget"))));
  WinterPass::PlaceSnow(World, Flurries, Snow);
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 }
 UE_LOG(LogTemp, Display, TEXT("WINTER TERMINAL FINISH COMPLETE"));
}

bool Preview()
{
 static bool Requested = false;
 static int32 Frame = 0;
 static double Next = 0;
 static TWeakObjectPtr<ACameraActor> Camera;
 const bool Station = FParse::Param(FCommandLine::Get(), TEXT("SnowStation"));
 if (!Requested)
 {
  GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;
  FRequestPlaySessionParams Params;
  Params.GlobalMapOverride = Station ? TEXT("/Game/StationIntegration/StationIntegrationMap") : TEXT("/Game/RoomIntegration/RoomIntegrationMap");
  GEditor->RequestPlaySession(Params);
  Requested = true;
  return true;
 }
 UWorld* World = GEditor->PlayWorld;
 const double Now = FPlatformTime::Seconds();
 if (Frame == 6)
 {
  if (!World && Now >= Next) { FPlatformMisc::RequestExit(false); return false; }
  return true;
 }
 if (!World || World->GetTimeSeconds() < 3.f || Now < Next || GShaderCompilingManager->IsCompiling()) return true;
 if (!Camera.IsValid())
 {
  int32 Volumes = 0;
  for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
  {
   const auto Label = It->GetActorLabel();
   if (Label.StartsWith(TEXT("WINTER — snow layer "))) checkNoEntry();
   if (Label == TEXT("WINTER — flurries outside both windows"))
   {
    const auto* Part = It->GetStaticMeshComponent();
    check(Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName() == TEXT("SM_WinterFlurries"));
    check(!Part->CastShadow && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    ++Volumes;
   }
  }
  check(Volumes == 1);
  Camera = World->SpawnActor<ACameraActor>(FVector(429.95, 324.97, 137.31), FRotator(4, 0, 0));
  Camera->GetCameraComponent()->SetFieldOfView(85);
  Camera->GetCameraComponent()->bConstrainAspectRatio = false;
  auto* Player = UGameplayStatics::GetPlayerController(World, 0);
  Player->bEnableClickEvents = false;
  Player->SetViewTargetWithBlend(Camera.Get(), 0);
  Next = Now + .5;
  return true;
 }
 if (Frame == 5)
 {
  UE_LOG(LogTemp, Display, TEXT("SNOW PREVIEW COMPLETE: both windows on %s"), Station ? TEXT("StationIntegrationMap") : TEXT("RoomIntegrationMap"));
  GEditor->RequestEndPlayMap();
  Next = Now + 1.;
  ++Frame;
  return true;
 }
 if (Frame == 2)
 {
  Camera->SetActorRotation(FRotator(4, 91, 0));
  ++Frame;
  Next = Now + .55;
  return true;
 }
 const auto Dir = FPaths::ProjectSavedDir() / TEXT("SnowChecks") / (Station ? TEXT("Station") : TEXT("Room"));
 IFileManager::Get().MakeDirectory(*Dir, true);
 const TCHAR* Photos[] = {TEXT("left.png"), TEXT("left-later.png"), TEXT("right.png"), TEXT("right-later.png")};
 FScreenshotRequest::RequestScreenshot(Dir / Photos[Frame < 2 ? Frame : Frame - 1], false, false);
 ++Frame;
 Next = Now + .65;
 return true;
}
}
#include "RoomPolish24.inl"
#include "NightRoom.inl"
#include "LatestShiftIntegration.inl"
#include "LatestShiftVerify.inl"
#include "StoryPilot.inl"
#include "StoryPilotVerify.inl"
#include "InstrumentRuntimePolish.inl"
#include "StationRevision.inl"
#include "StationSpeech.inl"
#include "StationManual.inl"
#include "FinaleScene.inl"
#include "FinaleProgress.inl"
#include "FinaleUI.inl"
#include "FinaleGameplay.inl"
#include "FinaleEnding.inl"
#include "FinaleVerify.inl"
#include "StationLiveRevision.inl"
#include "StationTapeRevision.inl"
#include "StationNightRevision.inl"
#include "StationStoryRevision.inl"
#include "StationPresentationRevision.inl"
#include "StationPhysicalTapes.inl"
#include "StationDishAim.inl"
#include "StationReviewMerge.inl"
#include "StationComputerAudio.inl"
#include "StationFinalePolish.inl"
#include "StationSpokenCaptions.inl"
#include "StationAcceptance.inl"
#include "StationRestCamera.inl"

namespace StationDialogue {
void FocusNarrativeButtons(const StoryPilot::FStoryAssets& S)
{
 using namespace StoryPilot;
 for (const auto* Name : {TEXT("StoryIntroContinue"), TEXT("FinaleToMenu")})
  CastChecked<UButton>(S.Menu->WidgetTree->FindWidget(Name))->IsFocusable = true;

 auto* G = Graph(S.Manager, TEXT("BeginDeskReveal"));
 auto* Old = LatestShiftIntegration::FindCall(G, TEXT("SetInputMode_GameAndUIEx"));
 auto* Exec = UnlinkInput(Pin(Old, TEXT("execute")));
 const auto Next = Pin(Old, TEXT("then"))->LinkedTo;
 FBlueprintEditorUtils::RemoveNode(S.Manager, Old, true);
 auto* Mode = Flow(G, Exec, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_UIOnlyEx"));
 Link(PC(G), Pin(Mode, TEXT("PlayerController")));
 Link(Ext(G, S.Menu->GeneratedClass, TEXT("StoryIntroContinue"), V(G, TEXT("View"))), Pin(Mode, TEXT("InWidgetToFocus")));
 for (auto* Input : Next) Link(Exec, Input);
}

void Apply()
{
 using namespace StoryPilot;
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("FindSpokenCaption")))
 {
  auto* Speech = Graph(S.Manager, TEXT("ReadCurrentSpeech"));
  if (!LatestShiftIntegration::FindCall(Speech, TEXT("Fraction"), false))
  {
   StationSpokenCaptions::ReadCurrentSpeech(S);
   BlueprintReadability::Layout(*Speech, true);
   Compile(S.Manager);
   Save(S.Manager);
  }
  auto* Caption = CastChecked<UTextBlock>(S.Menu->WidgetTree->FindWidget(TEXT("SubtitleText")));
  if (Caption->GetAutoWrapText() || Caption->GetVisibility() != ESlateVisibility::HitTestInvisible)
  {
   StationSpokenCaptions::StyleCaption(S);
   Compile(S.Menu);
   Save(S.Menu);
  }
  auto* Intro = Graph(S.Manager, TEXT("BeginDeskReveal"));
  if (!LatestShiftIntegration::FindCall(Intro, TEXT("SetInputMode_UIOnlyEx"), false))
  {
   FocusNarrativeButtons(S);
   BlueprintReadability::Layout(*Intro, true);
   Compile(S.Menu);
   Compile(S.Manager);
   Save(S.Menu);
   Save(S.Manager);
  }
  auto* Journal = Graph(S.Monitor, TEXT("OpenJournal"));
  if (!LatestShiftIntegration::FindCall(Journal, TEXT("GetContent"), false))
  {
   StationFinalePolish::JournalEntryWording(S);
   BlueprintReadability::Layout(*Journal, true);
   Compile(S.Monitor);
   Save(S.Monitor);
   auto* Report = Graph(S.Manager, TEXT("RefreshFinalReport"));
   StationLiveRevision::EditText(Report,
    TEXT("SOS группы «Кедр-четыре» остался в журнале. «Запросить помощь» передаст вызов спасателям у старой опоры и вызовет проверяющего на станцию. «Отправить итог» завершит смену с текущим решением."),
    TEXT("SOS группы «Кедр-четыре» у старой опоры остался в журнале. «Запросить помощь» передаст SOS спасателям и вызовет проверяющего на станцию. «Отправить итог» зафиксирует текущее решение."));
   Compile(S.Manager);
   Save(S.Manager);
  }
  return;
 }
 const TArray<UBlueprint*> Assets{S.Manager, S.Monitor, S.Screen, S.Menu, S.Checkpoint};
 TMap<FString, FString> Prior;
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs) Prior.Add(G->GetPathName(), StoryBlueprintLayout::Logic(*G));
 }
 StationComputerAudio::ComputerSpeaker(S);
 StationComputerAudio::Routing(S);
 StationComputerAudio::CaptureFromComputer(S);
 StationFinalePolish::ReportWording(S);
 StationFinalePolish::JournalEntryWording(S);
 StationFinalePolish::InsertPlea(S);
 StationFinalePolish::RestoreThoughtVoice(S);
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("RefreshStorySpeech")), TEXT("[Голос из радио] Я здесь."),
  TEXT("[Голос из радио] Там кто-то есть."));
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("WakeStory")), TEXT("При ошибке нажмите «Повтор передачи» и запишите сводку на 153,475 МГц."),
  TEXT("Если таймер пропустил сводку, запросите повтор в «Записях» и запишите её с компьютера."));
 StationSpokenCaptions::Apply(S);
 FocusNarrativeButtons(S);
 for (auto* BP : Assets) Compile(BP);
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   if (Prior.FindRef(G->GetPathName()) != StoryBlueprintLayout::Logic(*G)) BlueprintReadability::Layout(*G, true);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION DIALOGUE COMPLETE"));
}
}

namespace StationPlayerFeedback {
void Apply()
{
 using namespace StoryPilot;
 const FStoryAssets S;
 if (Graph(S.Manager, TEXT("RefreshMailBadge")))
 {
  auto* Label = StationBuild::SCS(S.Cassette, TEXT("CassetteLabel"));
  if (!CastChecked<USceneComponent>(Label->ComponentTemplate)->GetRelativeRotation().Equals(StationPhysicalTapes::LabelRotation))
  {
   StationPhysicalTapes::LabelComponent(S);
   StationPhysicalTapes::FitTrays(S);
   Compile(S.Deck);
   Save(S.Cassette);
   Save(S.Deck);
  }
  auto* Hint = CastChecked<UTextBlock>(S.Menu->WidgetTree->FindWidget(TEXT("StoryStartComputer")));
  if (Hint->GetText().ToString() != StationPresentationRevision::ComputerHint)
  {
   Hint->SetText(FText::FromString(StationPresentationRevision::ComputerHint));
   Compile(S.Menu);
   Save(S.Menu);
  }
  return;
 }
 const TArray<UBlueprint*> Assets{S.Cassette, S.Deck, S.Controller, S.Menu, S.Screen, S.Manager};
 TMap<FString, FString> Prior;
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs) Prior.Add(G->GetPathName(), StoryBlueprintLayout::Logic(*G));
 }
 StationPresentationRevision::MonitorExit(S);
 StationPresentationRevision::MailBadge(S);
 StationPresentationRevision::NightReaction(S);
 StationPhysicalTapes::Apply(S);
 for (auto* BP : Assets) Compile(BP);
 for (auto* BP : Assets)
 {
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (auto* G : Graphs)
   if (Prior.FindRef(G->GetPathName()) != StoryBlueprintLayout::Logic(*G)) BlueprintReadability::Layout(*G, true);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION PLAYER FEEDBACK COMPLETE"));
}
}
#include "VideoSettings.inl"
#include "StationFinish.inl"
#include "StationArtbook.inl"
#include "StationSound.inl"
#include "CassetteMenuRevision.inl"
#include "StationSettingsPolish.inl"
#include "StationDelivery.inl"
#include "StationRelease.inl"
#include "StationFinalPass.inl"
#include "ProjectReview.inl"
#include "StationCorrections.inl"
#include "SubmittedSfx.inl"
#include "StationSoundRevision.inl"
#include "PlaytestAudioPolish.inl"
#include "FinalAudioPass.inl"
#include "InspectorLantern.inl"
class FRadioBuilderModule : public IModuleInterface {
public:
 void StartupModule() override {
  auto Param=[](const TCHAR* N){return FParse::Param(FCommandLine::Get(),N);};
  auto Once=[](TFunction<void()> Action){FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Action](float){Action();FPlatformMisc::RequestExit(false);return false;}),2.f);};
  auto Check=[](TFunction<bool()> Action){FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Action](float){return Action();}),.05f);};
  if(Param(TEXT("InteractionRefactor")))Once([](){InteractionRefactor::Build();});
  if(Param(TEXT("PrepareModels")))Once([](){ModelPreparation::Keyboard();ModelPreparation::Dish();});
  if(Param(TEXT("TerminalVerify")))Check([](){return TerminalVerify::Tick();});
  if(Param(TEXT("TerminalPolish")))Once([](){TerminalIntegration::Polish();});
  if(Param(TEXT("PortraitPaper")))Once([](){TerminalIntegration::PortraitPaper();});
  if(Param(TEXT("DeskFinish")))Once([](){DeskFinish::Build();});
  if(Param(TEXT("NotebookEraser")))Once([](){NotebookEraser::Build();});
  if(Param(TEXT("MenuCursorFinish")))Once([](){MenuCursorFinish::Build();NotebookEraser::Build();});
  if(Param(TEXT("VisualPolish")))Once([](){VisualPolish::Build();});
  if(Param(TEXT("InstrumentPresentation")))Once([](){InstrumentPresentation::Build();});
  if(Param(TEXT("MenuViewportFinish")))Once([](){InstrumentPresentation::BuildMenuViewport();});
  if(Param(TEXT("DeskControlsFinish")))Once([](){DeskControlsFinish::Build();});
  if(Param(TEXT("PauseMenuFinish")))Once([](){DeskControlsFinish::FormatPauseMenu();});
  if(Param(TEXT("WinterPass")))Once([](){WinterPass::Build();});
  if(Param(TEXT("WinterTerminalFinish")))Once([](){WinterTerminalFinish::Build();});
  if(Param(TEXT("CRTGlassFinish")))Once([](){CRTGlass::Build();});
  if(Param(TEXT("RoomPolish24")))Once([](){RoomPolish24::Build();});
  if(Param(TEXT("NightRoom")))Once([](){NightRoom::Build();});
  if(Param(TEXT("PosterDishFinish")))Once([](){NightRoom::PolishPostersAndDish();});
  if(Param(TEXT("ArtistRadioPanorama")))Once([](){RoomPolish24::RadioBodyFinish();WinterPass::WinterSky();});
  if(Param(TEXT("StoryNight")))Once([](){NightRoom::DarkenLandscape();});
  if(Param(TEXT("MoonlightPass")))Once([](){NightRoom::MoonlightPass();});
  if(Param(TEXT("StoryPilot")))Once([](){StoryPilot::Build();});
  if(Param(TEXT("StorySecondShift")))Once([](){StoryPilot::BuildSecondShift();});
  if(Param(TEXT("StorySecondShiftRoutes")))Once([](){StoryPilot::FixSecondShiftRoutes();});
  if(Param(TEXT("InstrumentRuntimePolish")))Once([](){InstrumentRuntimePolish::Build();});
  if(Param(TEXT("StationPresentation")))Once([](){StationRevision::Presentation();});
  if(Param(TEXT("StationSpeech")))Once([](){StationRevision::Speech();});
  if(Param(TEXT("StationManual")))Once([](){StationManual::Apply();});
  if(Param(TEXT("StoryFinale")))Once([](){StoryFinale::Build();});
  if(Param(TEXT("StoryFinaleVerify")))Check([](){return FinaleVerify::Tick();});
  if(Param(TEXT("StationStoryRevision")))Once([](){StationStoryRevision::Apply();});
  if(Param(TEXT("StationPlayerFeedback")))Once([](){StationPlayerFeedback::Apply(); StationDishAim::Apply();});
  if(Param(TEXT("StationReviewMerge")))Once([](){StationReviewMerge::Apply();});
  if(Param(TEXT("StationDialogue")))Once([](){StationDialogue::Apply();});
  if(Param(TEXT("StationAcceptance")))Once([](){StationAcceptance::Apply();});
  if(Param(TEXT("StationRestCamera")))Once([](){StationRestCamera::Apply();});
  if(Param(TEXT("StationFinish")))Once([](){
   StationFinish::Apply();
   if(FParse::Param(FCommandLine::Get(), TEXT("StationComputerSounds"))) StationSound::UpdateComputerSounds();
  });
  if(Param(TEXT("StationArtbook")))Check([](){return StationArtbook::Tick();});
  if(Param(TEXT("StationSound")))Once([](){StationSound::Apply();});
  if(Param(TEXT("StationDevicePlayback")))Once([](){StationSound::UpdateDevicePlayback();});
  if(Param(TEXT("CassetteMenuRevision")))Once([](){CassetteMenuRevision::Apply();});
  if(Param(TEXT("StationSettingsPolish")))Once([](){StationSettingsPolish::Apply();});
  if(Param(TEXT("StationDimRoom")))Once([](){StationSettingsPolish::DimRoom();});
  if(Param(TEXT("StationDelivery")))Once([](){StationDelivery::Apply();});
  if(Param(TEXT("StationRelease")))Once([](){StationRelease::Apply();});
  if(Param(TEXT("StationFinalPass")))Once([](){StationFinalPass::Apply();});
  if(Param(TEXT("StationFinalPolish")))Once([](){StationFinalPass::Polish();});
  if(Param(TEXT("ProjectReview")))Once([](){ProjectReview::Audit();});
  if(Param(TEXT("StationCorrectionsInspect")))Once([](){StationCorrections::Inspect();});
  if(Param(TEXT("StationCorrections")))Once([](){StationCorrections::Apply();});
  if(Param(TEXT("StationSoundRevision")))Once([](){StationSoundRevision::Apply();});
  if(Param(TEXT("StationSaveMenuRevision")))Once([](){StationSoundRevision::ApplySaveMenu();});
  if(Param(TEXT("PlaytestAudioPolish")))Once([](){PlaytestAudioPolish::Apply();});
  if(Param(TEXT("FinalAudioPass")))Once([](){FinalAudioPass::Apply();});
  if(Param(TEXT("InspectorLantern")))Once([](){InspectorLantern::Apply();});
  if(Param(TEXT("SubmittedSfx")))Once([](){SubmittedSfx::Apply();});
  if(Param(TEXT("StationInteractionProfile")))FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float){return InstrumentRuntimePolish::Profile();}),0.f);
  if(Param(TEXT("StoryReceptionData")))Once([](){StoryPilot::UpdateBriefFrequency();});
  if(Param(TEXT("StoryPilotVerify")))Check([](){return StoryPilotVerify::Tick();});
  if(Param(TEXT("LatestShiftIntegration")))Once([](){LatestShiftIntegration::Build();});
  if(Param(TEXT("LatestShiftVerify")))Check([](){return LatestShiftVerify::Tick();});
  if(Param(TEXT("VideoSettings")))Once([](){VideoSettings::Build();});
  if(Param(TEXT("RepairInstrumentInput")))Once([](){RoomPolish24::InputCapture();RoomPolish24::FitRadioHitboxes();});
  if(Param(TEXT("MenuPosterFinish")))Once([](){RoomPolish24::MenuPoster();});
  if(Param(TEXT("MenuPosterVerify")))Check([](){return RoomPolish24::CheckMenuPoster();});
  if(Param(TEXT("BlueprintReadability")))Once([](){BlueprintReadability::UpdateInteractionHint();DeskControlsFinish::BuildEscapePause();NotebookEraser::UpdateHint();BlueprintReadability::Build();});
  if(Param(TEXT("StoryBlueprintLayout")))Once([](){StoryBlueprintLayout::Run(true);});
  if(Param(TEXT("StoryBlueprintLayoutSnapshot")))Once([](){StoryBlueprintLayout::Run(false);});
  if(Param(TEXT("DishPaintExport")))Once([](){ArtistTexturing::ExportDish();});
  if(Param(TEXT("SnowPreview")))Check([](){return WinterTerminalFinish::Preview();});
  if(Param(TEXT("TerminalUpgrade")))Once([](){TerminalPersistence::Upgrade();});
  if(Param(TEXT("TerminalAuthoring")))Once([](){TerminalIntegration::Build();});
  if(Param(TEXT("ProductionProfile")))Check([](){return ProductionReview::Profile();});
  if(Param(TEXT("FurnitureWidenTop")))Once([](){FurnitureFit::WidenTop();});
  if(Param(TEXT("FurnitureSeatAudit")))Check([](){return FurnitureFit::SeatAudit();});
  if(Param(TEXT("FurnitureGeometryAudit")))Once([](){FurnitureFit::Audit();});
  if(Param(TEXT("RoomRecoverTextures")))Once([](){RoomBridge::RecoverTextures();});
  if(Param(TEXT("RoomRecoverMeshes")))Once([](){RoomBridge::RecoverMeshes();});
  if(Param(TEXT("RoomPayloadProbe")))Once([](){RoomBridge::Probe();});
  if(Param(TEXT("InteractionVerify")))Check([](){return InteractionVerify::Tick();});
  if(Param(TEXT("RoomPolishVerify")))Check([](){return RoomPolish::Verify();});
  if(Param(TEXT("ReceiverVerify")))Check([](){return ReceiverVerify::Tick();});
  if(Param(TEXT("TransportVerify")))Check([](){return TransportVerify::Tick();});
  if(Param(TEXT("CassetteMotionVerify")))Check([](){return CassetteMotionVerify::Tick();});
  if(Param(TEXT("MenuVerify")))Check([](){return MenuVerify::Tick();});
  if(Param(TEXT("RoomPreview")))Check([](){return RoomBridge::Preview();});
 }
};
IMPLEMENT_MODULE(FRadioBuilderModule,RadioBuilder)
