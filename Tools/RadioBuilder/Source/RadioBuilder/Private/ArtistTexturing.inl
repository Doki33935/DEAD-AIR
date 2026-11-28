#include "AssetExportTask.h"
#include "Exporters/Exporter.h"
#include "Exporters/FbxExportOption.h"
#include "MeshUtilitiesCommon.h"
#include "OverlappingCorners.h"
#include "StaticMeshCompiler.h"
#include "StaticMeshOperations.h"

namespace ArtistTexturing {
void ExportDish()
{
 auto* InGame = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/RoomArt/Winter/SM_WinterDish"));
 check(InGame && InGame->GetMeshDescription(0));
 auto Description = *InGame->GetMeshDescription(0);
 FOverlappingCorners Corners;
 FStaticMeshOperations::FindOverlappingCorners(Corners, Description, THRESH_POINTS_ARE_SAME);
 // The packer reads UV0 before writing it. It handles n-gons and shared
 // vertex instances without changing the dish geometry or material slots.
 check(FStaticMeshOperations::CreateLightMapUVLayout(Description, 0, 0, 1024, ELightmapUVVersion::Latest, Corners));
 auto* Copy = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("Satellite_Dish"), RF_Transient);
 Copy->AddSourceModel();
 Copy->GetStaticMaterials() = InGame->GetStaticMaterials();
 Copy->CreateMeshDescription(0, MoveTemp(Description));
 Copy->CommitMeshDescription(0);
 auto& Settings = Copy->GetSourceModel(0).BuildSettings;
 Settings.bRecomputeNormals = false;
 Settings.bRecomputeTangents = true;
 Settings.bGenerateLightmapUVs = false;
 Settings.bUseFullPrecisionUVs = true;
 Copy->Build(false);
 Copy->PostEditChange();
 FStaticMeshCompilingManager::Get().FinishCompilation({Copy});
 auto* Task = NewObject<UAssetExportTask>();
 auto* Options = NewObject<UFbxExportOption>(Task);
 Options->LevelOfDetail = false;
 Options->Collision = false;
 Task->Object = Copy;
 Task->Options = Options;
 const FString Folder = FPaths::ProjectSavedDir() / TEXT("ArtistTexturing");
 IFileManager::Get().MakeDirectory(*Folder, true);
 Task->Filename = Folder / TEXT("Satellite_Dish_Paint.fbx");
 Task->bAutomated = true;
 Task->bPrompt = false;
 Task->bReplaceIdentical = true;
 check(UExporter::RunAssetExportTask(Task));
 UE_LOG(LogTemp, Display, TEXT("DISH PAINT EXPORT COMPLETE %s"), *Task->Filename);
}
}
