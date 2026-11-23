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
#include "ProjectMaintenance.inl"
#include "ModelPreparation.inl"
#include "InteractionRefactor.inl"
#include "InteractionVerify.inl"
#include "FurnitureFit.inl"
#include "ProductionReview.inl"
#include "TerminalIntegration.inl"
#include "TerminalPersistence.inl"
#include "DeskFinish.inl"
#include "VisualPolish.inl"
#include "InstrumentPresentation.inl"
#include "DeskControlsFinish.inl"
#include "WinterPass.inl"
#include "NotebookEraser.inl"
#include "MenuCursorFinish.inl"
#include "TerminalVerify.inl"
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
  if(Param(TEXT("TerminalUpgrade")))Once([](){TerminalPersistence::Upgrade();});
  if(Param(TEXT("TerminalAuthoring")))Once([](){TerminalIntegration::Build();});
  if(Param(TEXT("ProductionProfile")))Check([](){return ProductionReview::Profile();});
  if(Param(TEXT("ProductionReview")))Once([](){ProductionReview::Audit();});
  if(Param(TEXT("FurnitureWidenTop")))Once([](){FurnitureFit::WidenTop();});
  if(Param(TEXT("FurnitureSeatAudit")))Check([](){return FurnitureFit::SeatAudit();});
  if(Param(TEXT("FurnitureGeometryAudit")))Once([](){FurnitureFit::Audit();});
  if(Param(TEXT("ProjectAudit")))Once([](){ProjectMaintenance::Audit();});
  if(Param(TEXT("TidyInteractionGraphs")))Once([](){ProjectMaintenance::Tidy();});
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
