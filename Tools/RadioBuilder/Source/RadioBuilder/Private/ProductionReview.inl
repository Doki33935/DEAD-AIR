#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "ProfilingDebugging/CsvProfiler.h"

namespace ProductionReview {
using namespace ReceiverUpgrade;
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
