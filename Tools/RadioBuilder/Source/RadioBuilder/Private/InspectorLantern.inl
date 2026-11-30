#include "Components/SpotLightComponent.h"

namespace InspectorLantern {
using namespace StoryPilot;

void Cels(const FString& Source)
{
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Source / TEXT("T_InspectorSilhouette.png");
 Task->DestinationPath = TEXT("/Game/RoomArt/Ending");
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 check(FPaths::FileExists(Task->Filename));
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 auto* Atlas = LoadObject<UTexture2D>(nullptr, TEXT("/Game/RoomArt/Ending/T_InspectorSilhouette"));
 check(Atlas && Atlas->Source.GetSizeX() == 1024 && Atlas->Source.GetSizeY() == 4096);
 Atlas->MipGenSettings = TMGS_NoMipmaps;
 Atlas->AddressX = TA_Clamp;
 Atlas->AddressY = TA_Clamp;
 Atlas->PostEditChange();
 Save(Atlas);

 auto* Surface = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/Ending/M_InspectorSilhouette"));
 check(Surface);
 auto* Paint = CastChecked<UMaterialExpressionTextureSample>(Surface->OpacityMask.Expression);
 Paint->Texture = Atlas;
 if (!Paint->Coordinates.Expression)
 {
  auto* UV = WinterPass::Expression<UMaterialExpressionCustom>(Surface);
  UV->Description = TEXT("Six hand-painted frames with a ping-pong return");
  UV->OutputType = CMOT_Float2;
  UV->Code = TEXT(R"shader(
float time = fmod(floor(Clock * 5.0), 10.0);
float frame = min(time, 10.0 - time);
float2 tile = float2(fmod(frame, 2.0), floor(frame * 0.5));
float2 inset = 0.5 / float2(512.0, 1024.0);
return (tile + lerp(inset, 1.0 - inset, saturate(UV))) / float2(2.0, 4.0);
)shader");
  WinterPass::Input(UV, TEXT("UV"), WinterPass::Expression<UMaterialExpressionTextureCoordinate>(Surface));
  WinterPass::Input(UV, TEXT("Clock"), WinterPass::Expression<UMaterialExpressionTime>(Surface));
  Paint->Coordinates.Connect(0, UV);
 }
 Surface->PostEditChange();
 Save(Surface);
}

void AttachLamp(UBlueprint* Scene, UBlueprint* Manager)
{
 auto* Person = CastChecked<UStaticMeshComponent>(StationBuild::SCS(Scene, TEXT("Inspector"))->ComponentTemplate);
 Person->SetRelativeScale3D(FVector(1, .5, 1));
 auto* LensNode = StationBuild::SCS(Scene, TEXT("TorchLens"));
 auto* Lens = CastChecked<UStaticMeshComponent>(LensNode->ComponentTemplate);
 const FVector Lamp(729, 434, 153);
 Lens->SetRelativeLocation(Lamp);
 Lens->SetRelativeScale3D(FVector(.024));
 auto* Glow = CastChecked<UMaterial>(Lens->GetMaterial(0));
 Glow->SetScalarParameterValueEditorOnly(FName(TEXT("Powered")), 3.0f);
 Glow->PostEditChange();
 Save(Glow);

 auto* Fill = CastChecked<UPointLightComponent>(StationBuild::SCS(Scene, TEXT("TorchFill"))->ComponentTemplate);
 Fill->SetRelativeLocation(Lamp);
 Fill->SetIntensity(1.6f);
 Fill->SetAttenuationRadius(95.f);
 auto* BeamNode = StationBuild::SCS(Scene, TEXT("TorchBeam"));
 if (!BeamNode) BeamNode = StationBuild::Part(Scene, LensNode, TEXT("TorchBeam"), USpotLightComponent::StaticClass());
 auto* Beam = CastChecked<USpotLightComponent>(BeamNode->ComponentTemplate);
 Beam->SetMobility(EComponentMobility::Movable);
 Beam->SetAbsolute(false, false, true);
 Beam->SetRelativeRotation((FVector(525, 396, 146) - Lamp).Rotation());
 Beam->SetIntensityUnits(ELightUnits::Candelas);
 Beam->SetIntensity(74.f);
 Beam->SetAttenuationRadius(420.f);
 Beam->SetInnerConeAngle(7.f);
 Beam->SetOuterConeAngle(19.f);
 Beam->SetLightColor(FLinearColor(.72, .82, 1));
 Beam->SetCastShadows(true);
 Beam->SetVisibility(false);
 Lens->SetMobility(EComponentMobility::Movable);
 Compile(Scene);
 Save(Scene);

 TArray<UEdGraph*> Graphs;
 Manager->GetAllGraphs(Graphs);
 int32 Switches = 0;
 for (auto* G : Graphs)
  for (UEdGraphNode* Node : G->Nodes)
   if (auto* Call = Cast<UK2Node_CallFunction>(Node); Call && Call->GetFunctionName() == TEXT("SetVisibility"))
   {
    const auto* Target = Call->FindPin(TEXT("self"));
    if (!Target || Target->LinkedTo.Num() != 1) continue;
    const auto* Part = Cast<UK2Node_VariableGet>(Target->LinkedTo[0]->GetOwningNode());
    if (!Part || Part->GetVarName() != TEXT("TorchLens")) continue;
    Def(Call, TEXT("bPropagateToChildren"), TEXT("true"));
    ++Switches;
   }
 check(Switches > 0);
 Compile(Manager);
 Save(Manager);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("InspectorSource="), Source));
 Cels(Source);
 const FStoryAssets S;
 auto* Scene = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_FinaleScene"));
 check(Scene);
 AttachLamp(Scene, S.Manager);
 UE_LOG(LogTemp, Display, TEXT("INSPECTOR LANTERN COMPLETE"));
}
}
