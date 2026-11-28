// Editor-only evidence collection for the current project.
namespace ProjectReview {
using namespace StoryPilot;

void Audit()
{
 auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
 Registry.SearchAllAssets(true);
 const FString Folder = FPaths::ProjectSavedDir() / TEXT("ProjectReview");
 IFileManager::Get().MakeDirectory(*Folder, true);
 TArray<FAssetData> Assets;
 Registry.GetAssetsByPath(TEXT("/Game"), Assets, true);
 TArray<FString> Inventory{TEXT("package\tclass\tdependencies")}, Blueprints, Tables;
 for (const auto& Asset : Assets)
 {
  TArray<FName> References;
  Registry.GetDependencies(Asset.PackageName, References, UE::AssetRegistry::EDependencyCategory::All);
  TArray<FString> Local;
  for (const auto Name : References)
   if (Name.ToString().StartsWith(TEXT("/Game/"))) Local.Add(Name.ToString());
  Local.Sort();
  const FString Dependencies = Local.IsEmpty() ? TEXT("\"\"") : FString::Join(Local, TEXT("|"));
  Inventory.Add(Asset.PackageName.ToString() + TEXT("\t") + Asset.AssetClass.ToString() + TEXT("\t") + Dependencies);
  if (Asset.AssetClass == TEXT("DataTable"))
  {
   auto* Table = CastChecked<UDataTable>(Asset.GetAsset());
   check(FFileHelper::SaveStringToFile(Table->GetTableAsJSON(), *(Folder / (Asset.AssetName.ToString() + TEXT(".json"))), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
   check(FFileHelper::SaveStringToFile(Table->GetTableAsCSV(), *(Folder / (Asset.AssetName.ToString() + TEXT(".csv"))), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
   for (TFieldIterator<FProperty> P(Table->GetRowStruct()); P; ++P)
    Tables.Add(Asset.PackageName.ToString() + TEXT("\t") + P->GetName() + TEXT("\t") + P->GetCPPType());
  }
  if (Asset.AssetClass != TEXT("Blueprint") && Asset.AssetClass != TEXT("WidgetBlueprint")) continue;
  auto* BP = CastChecked<UBlueprint>(Asset.GetAsset());
  Compile(BP);
  TArray<UEdGraph*> Graphs;
  BP->GetAllGraphs(Graphs);
  for (const auto* G : Graphs)
   Blueprints.Add(Asset.PackageName.ToString() + TEXT("\t") + G->GetName() + TEXT("\t") + FString::FromInt(G->Nodes.Num()));
 }
 auto Write = [&](const TCHAR* Name, const TArray<FString>& Rows)
 {
  check(FFileHelper::SaveStringArrayToFile(Rows, *(Folder / Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
 };
 Write(TEXT("assets.tsv"), Inventory);
 Write(TEXT("blueprints.tsv"), Blueprints);
 Write(TEXT("schemas.tsv"), Tables);
 UE_LOG(LogTemp, Display, TEXT("PROJECT REVIEW COMPLETE assets=%d graphs=%d"), Assets.Num(), Blueprints.Num());
}
}
