#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Engine/World.h"
#include "DynamicRHI.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::SandboxBench()
{
    if(Stage==9999)return;
    auto* Ch=Runner();
    auto* World=GetWorld();
    const FVector StartPos(-1150.,-850.,92.);
    // Real-time frame pacing after the initial load; independent of fixed-step input tests.
    static double PerfLast=0.0,PerfSum=0.0,PerfMax=0.0;
    static int32 PerfFrames=0;
    const double PerfNow=FPlatformTime::Seconds();
    if(Stage>=1&&PerfLast>0.0)
    {
        const double Frame=PerfNow-PerfLast;
        if(Frame>0.0&&Frame<2.0){++PerfFrames;PerfSum+=Frame;PerfMax=FMath::Max(PerfMax,Frame);}
    }
    PerfLast=PerfNow;
    auto Place=[&](const FVector& At,float Yaw,float Pitch)
    {
        if(!Ch)return;
        Ch->View=ERidgeCamera::Eye;
        Ch->ResetCamera();
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(At,FRotator(0.,Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(Pitch,Yaw,0.));
    };
    switch(Stage)
    {
    case 0:
        if(Elapsed<1.2f)return;
        Require(World&&World->GetMapName().EndsWith(TEXT("L_QualityTest")),TEXT("sandbox map loads"));
        Require(World&&World->GetAuthGameMode()&&World->GetAuthGameMode()->IsA(ARidgeGymMode::StaticClass()),
            TEXT("existing game mode starts the sandbox"));
        Require(Ch&&Ch->GetCharacterMovement()&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("player is grounded at the sandbox start"));
        if(Ch)
        {
            const float Distance=FVector::Dist2D(Ch->GetActorLocation(),StartPos);
            Require(Distance<220.f,FString::Printf(TEXT("player enters at the authored start (%.1f cm)"),Distance));
        }
        Require(PlayerCameraManager&&FMath::IsNearlyEqual(
            float(PlayerCameraManager->GetCameraCacheView().PostProcessSettings.ColorSaturation.W),.92f,.005f),
            TEXT("player camera uses the rebalanced colour grade"));
        {
            const FString Rhi=GDynamicRHI?FString(GDynamicRHI->GetName()):FString(TEXT("none"));
            auto IntCV=[](const TCHAR* Name)
            {
                const auto* C=IConsoleManager::Get().FindConsoleVariable(Name);
                return C?C->GetInt():-1;
            };
            const int32 GI=IntCV(TEXT("r.DynamicGlobalIlluminationMethod"));
            const int32 Reflection=IntCV(TEXT("r.ReflectionMethod"));
            const int32 VirtualShadows=IntCV(TEXT("r.Shadow.Virtual.Enable"));
            const int32 Nanite=IntCV(TEXT("r.Nanite.ProjectEnabled"));
            const int32 AA=IntCV(TEXT("r.AntiAliasingMethod"));
            UE_LOG(LogTemp,Display,TEXT("SANDBOX_RENDER rhi=%s gi=%d reflection=%d virtual_shadows=%d nanite=%d aa=%d"),
                *Rhi,GI,Reflection,VirtualShadows,Nanite,AA);
            Require(Rhi.Contains(TEXT("D3D12")),TEXT("sandbox runs on D3D12"));
            Require(GI==1&&Reflection==2&&VirtualShadows==0,
                TEXT("Lumen GI, SSR reflections and cascaded shadows are active"));
            Require(AA==4,TEXT("TSR is the active antialiasing method"));
            for(const TCHAR* Name:{TEXT("r.ScreenPercentage"),TEXT("r.DynamicGlobalIlluminationMethod"),TEXT("r.ReflectionMethod"),
                TEXT("r.Shadow.Virtual.Enable"),TEXT("r.Lumen.Reflections.Allow"),TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),
                TEXT("r.LumenScene.SurfaceCache.AtlasSize"),TEXT("r.Streaming.PoolSize"),TEXT("r.VolumetricCloud"),
                TEXT("r.VolumetricFog"),TEXT("r.Shadow.MaxCSMResolution"),TEXT("r.SSR.Quality"),
                TEXT("sg.GlobalIlluminationQuality"),TEXT("sg.ReflectionQuality"),TEXT("sg.ShadowQuality"),
                TEXT("sg.PostProcessQuality"),TEXT("sg.EffectsQuality"),TEXT("sg.ResolutionQuality")})
            {
                const auto* C=IConsoleManager::Get().FindConsoleVariable(Name);
                const FString Value=C?C->GetString():FString(TEXT("missing"));
                UE_LOG(LogTemp,Display,TEXT("SANDBOX_CVAR %s=%s"),Name,*Value);
            }
        }
        // Keep HUD hidden for clean captures; -RidgeHudView keeps it for HUD/FPS checks.
        if(auto* H=GetHUD())H->bShowHUD=FParse::Param(FCommandLine::Get(),TEXT("RidgeHudView"));
        if(Ch){Ch->View=ERidgeCamera::Eye;Ch->ResetCamera();SetControlRotation(FRotator(-3.,18.,0.));}
        Advance();
        return;
    case 1:
        if(Elapsed<.5f)return;
        TakeFrame(TEXT("sandbox-01-entry"));
        Advance();
        return;
    case 2:
        if(Elapsed<.6f)return;
        Place(FVector(-1100.,-500.,100.),22.f,-3.f);
        Advance();
        return;
    case 3:
        if(Elapsed<.6f)return;
        TakeFrame(TEXT("sandbox-02-yard"));
        Advance();
        return;
    case 4:
        if(Elapsed<.6f)return;
        Place(FVector(150.,850.,100.),40.f,-4.f);
        Advance();
        return;
    case 5:
        if(Elapsed<.6f)return;
        TakeFrame(TEXT("sandbox-03-quay"));
        Advance();
        return;
    case 6:
        if(Elapsed<.6f)return;
        Place(FVector(930.,-80.,100.),8.f,-2.f);
        Advance();
        return;
    case 7:
        if(Elapsed<.6f)return;
        TakeFrame(TEXT("sandbox-04-door"));
        Advance();
        return;
    case 8:
        if(Elapsed<.6f)return;
        {
            const double Avg=PerfFrames>0?PerfSum/PerfFrames:0.0;
            UE_LOG(LogTemp,Display,TEXT("SANDBOX_PERF frames=%d avg_ms=%.2f fps=%.1f worst_ms=%.2f"),
                PerfFrames,Avg*1000.0,Avg>0.0?1.0/Avg:0.0,PerfMax*1000.0);
        }
        EndBench();
        return;
    }
}
#endif
