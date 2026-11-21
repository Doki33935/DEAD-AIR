#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "ProfilingDebugging/CsvProfiler.h"
// Editor-only integration review: inspect actual Blueprint graphs and branch deltas.
namespace ProductionReview {
FString Clean(FString S){S.ReplaceInline(TEXT("\r"),TEXT(""));S.ReplaceInline(TEXT("\n"),TEXT("\\n"));S.ReplaceInline(TEXT("\t"),TEXT(" "));return S;}
void Dump(UBlueprint* B,const FString& File){
 check(B);TArray<FString> Lines;
 Lines.Add(TEXT("BP\t")+B->GetPathName()+TEXT("\t")+B->ParentClass->GetPathName());
 for(auto& V:B->NewVariables)Lines.Add(FString::Printf(TEXT("VAR\t%s\t%s\t%s\t%s"),*V.VarName.ToString(),*V.VarType.PinCategory.ToString(),V.VarType.PinSubCategoryObject.IsValid()?*V.VarType.PinSubCategoryObject->GetPathName():TEXT(""),*Clean(V.DefaultValue)));
 if(B->SimpleConstructionScript)for(auto S:B->SimpleConstructionScript->GetAllNodes()){
  Lines.Add(TEXT("COMP\t")+S->GetVariableName().ToString()+TEXT("\t")+S->ComponentClass->GetName());
  if(auto C=Cast<USceneComponent>(S->ComponentTemplate))Lines.Add(TEXT("TRANSFORM\t")+S->GetVariableName().ToString()+TEXT("\t")+Clean(C->GetRelativeTransform().ToHumanReadableString()));
  if(auto C=Cast<UWidgetComponent>(S->ComponentTemplate))Lines.Add(FString::Printf(TEXT("WIDGETCOMP\t%s\t%s\t%s\t%.4f\t%d\t%d"),*S->GetVariableName().ToString(),*GetPathNameSafe(C->GetWidgetClass()),*C->GetDrawSize().ToString(),C->GetRedrawTime(),C->GetManuallyRedraw(),int(C->PrimaryComponentTick.bCanEverTick)));
 }
 TArray<UEdGraph*> Graphs;B->GetAllGraphs(Graphs);for(auto G:Graphs){Lines.Add(TEXT("GRAPH\t")+G->GetName());TMap<UEdGraphNode*,int> IDs;int Index=0;for(auto N:G->Nodes)IDs.Add(N,Index++);
  for(auto N:G->Nodes){FString Detail=N->GetNodeTitle(ENodeTitleType::ListView).ToString();if(auto C=Cast<UK2Node_CallFunction>(N))Detail=C->FunctionReference.GetMemberParentClass()?C->FunctionReference.GetMemberParentClass()->GetPathName()+TEXT("::")+C->GetFunctionName().ToString():C->GetFunctionName().ToString();
   Lines.Add(FString::Printf(TEXT("NODE\t%d\t%s\t%s"),IDs[N],*N->GetClass()->GetName(),*Clean(Detail)));
   for(auto P:N->Pins){FString Links;for(auto L:P->LinkedTo)Links+=FString::Printf(TEXT("%d:%s,"),IDs.FindRef(L->GetOwningNode()),*L->PinName.ToString());Lines.Add(FString::Printf(TEXT("PIN\t%d\t%s\t%d\t%s\t%s\t%s\t%s"),IDs[N],*P->PinName.ToString(),int(P->Direction),*P->PinType.PinCategory.ToString(),*Clean(P->DefaultValue),*GetPathNameSafe(P->DefaultObject),*Links));}
  }
 }
 if(auto WB=Cast<UWidgetBlueprint>(B))if(WB->WidgetTree){TArray<UWidget*> Widgets;WB->WidgetTree->GetAllWidgets(Widgets);Lines.Add(FString::Printf(TEXT("WIDGETCOUNT\t%d"),Widgets.Num()));for(auto Widget:Widgets)Lines.Add(TEXT("WIDGET\t")+Widget->GetName()+TEXT("\t")+Widget->GetClass()->GetName());}
 check(FFileHelper::SaveStringArrayToFile(Lines,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
}
void Audit(){
 auto Dir=FPaths::ProjectSavedDir()/TEXT("TerminalIntegration/Review");IFileManager::Get().MakeDirectory(*Dir,true);
 TArray<FString> Paths;FFileHelper::LoadFileToStringArray(Paths,*(FPaths::ProjectSavedDir()/TEXT("ProjectAudit/blueprints.txt")));
 Paths.Append({TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"),TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"),TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"),TEXT("/Game/My_content/BPS/workable_character"),TEXT("/Game/My_content/BPS/slav_gm"),TEXT("/Game/My_content/BPS/blocknote_test_2/triger_block"),TEXT("/Game/Interaction/BP_OperatorController")});
 for(auto Path:Paths)if(auto B=LoadObject<UBlueprint>(nullptr,*Path))Dump(B,Dir/(B->GetName()+TEXT(".tsv")));
 for(auto Side:{TEXT("Slava"),TEXT("Base")}){
  const auto Mount=FString(TEXT("/Branch"))+Side+TEXT("/");const auto Folder=FPaths::ProjectSavedDir()/TEXT("TerminalIntegration/BranchReview")/Side;FPackageName::RegisterMountPoint(Mount,Folder+TEXT("/"));
  for(auto Name:{TEXT("BP_RadioExample"),TEXT("BP_TapeDeckIntegrated"),TEXT("BP_CassetteIntegrated"),TEXT("BP_Monitor"),TEXT("WBP_Screen"),TEXT("BP_Blocknote")})if(auto B=LoadObject<UBlueprint>(nullptr,*(Mount+Name+TEXT(".")+Name)))Dump(B,Dir/(FString(Side)+TEXT("_")+Name+TEXT(".tsv")));
 }
 auto W=GEditor->GetEditorWorldContext().World();
 for(TActorIterator<AStaticMeshActor> It(W);It;++It)if(auto Mesh=It->GetStaticMeshComponent()->GetStaticMesh()){
  auto Name=Mesh->GetName();if(Name==TEXT("SM_television_2_32fe98")||Name.Contains(TEXT("notepad"))){auto MD=Mesh->GetMeshDescription(0);FStaticMeshAttributes A(*MD);auto Pos=A.GetVertexPositions();TArray<FString> Rows;
   for(auto Tri:MD->Triangles().GetElementIDs())for(auto VI:MD->GetTriangleVertexInstances(Tri)){auto P=It->GetActorTransform().TransformPosition(FVector(Pos[MD->GetVertexInstanceVertex(VI)]));Rows.Add(FString::Printf(TEXT("%.6f %.6f %.6f %d"),P.X,P.Y,P.Z,MD->GetTrianglePolygonGroup(Tri).GetValue()));}
   FFileHelper::SaveStringArrayToFile(Rows,*(Dir/(Name+TEXT(".geom"))));
  }
 }
 UE_LOG(LogTemp,Display,TEXT("PRODUCTION REVIEW COMPLETE"));
}
bool Profile(){
 static int Stage=0;static bool Requested=false;static double At=0;auto Now=FPlatformTime::Seconds();
 if(Stage==99){if(!GEditor->PlayWorld&&Now>At+3){FPlatformMisc::RequestExit(false);return false;}return true;}
 if(!Requested){GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground=false;FRequestPlaySessionParams P;P.GlobalMapOverride=TEXT("/Game/StationIntegration/StationIntegrationMap");GEditor->RequestPlaySession(P);Requested=true;return true;}
 auto W=GEditor->PlayWorld;if(!W||W->GetTimeSeconds()<5)return true;
 if(Stage==0&&FParse::Param(FCommandLine::Get(),TEXT("WaitActiveProfile"))&&!FSlateApplication::Get().IsActive())return true;
 if(Stage==0){for(auto Name:{TEXT("r.DynamicGlobalIlluminationMethod"),TEXT("r.ReflectionMethod"),TEXT("r.Shadow.Virtual.Enable"),TEXT("r.ScreenPercentage"),TEXT("t.MaxFPS"),TEXT("t.IdleWhenNotForeground")})if(auto CV=IConsoleManager::Get().FindConsoleVariable(Name))UE_LOG(LogTemp,Display,TEXT("PROFILE CVAR %s=%s"),Name,*CV->GetString());auto PC=UGameplayStatics::GetPlayerController(W,0);PC->bEnableClickEvents=false;FString Name=TEXT("pie-before.csv");FParse::Value(FCommandLine::Get(),TEXT("ProfileName="),Name);FCsvProfiler::Get()->BeginCapture(-1,FPaths::ProjectSavedDir()/TEXT("TerminalIntegration"),Name);At=Now;Stage=1;return true;}
 if(Stage==1&&Now>At+12){FCsvProfiler::Get()->EndCapture();FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TerminalIntegration/profile-room.png"),false,false);At=Now;Stage=2;return true;}
 if(Stage==2&&Now>At+2){UE_LOG(LogTemp,Display,TEXT("PRODUCTION PIE PROFILE COMPLETE"));GEditor->RequestEndPlayMap();At=Now;Stage=99;return true;}return true;
}

}
