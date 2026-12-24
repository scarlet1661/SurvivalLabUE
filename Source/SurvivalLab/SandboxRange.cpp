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
void ARidgeController::RangeBench()
{
    if(Stage==9999)return;
    auto* Ch=Runner();
    auto* World=GetWorld();
    static const TCHAR* Names[]={TEXT("QuayVista"),TEXT("ContainerYard"),TEXT("WarehouseHall"),TEXT("PumpRoom"),TEXT("NorthTerrace"),TEXT("CoveredWalkway")};
    static const TCHAR* Stems[]={TEXT("quay"),TEXT("yard"),TEXT("hall"),TEXT("pump"),TEXT("terrace"),TEXT("walkway")};
    static const FVector Poses[]={
        FVector(-2200.,-6100.,100.),FVector(-850.,-3200.,100.),FVector(0.,380.,130.),
        FVector(-3000.,4680.,-200.),FVector(6000.,5200.,500.),FVector(4650.,1600.,130.)};
    static const float Yaws[]={74.f,38.f,90.f,45.f,160.f,0.f};
    static const float Pitches[]={-3.f,-2.f,1.f,-2.f,-4.f,0.f};
    const int32 PoseCount=UE_ARRAY_COUNT(Poses);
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
    auto ResetPerf=[&](){PerfLast=0.0;PerfSum=0.0;PerfMax=0.0;PerfFrames=0;};
    switch(Stage)
    {
    case 0:
        if(Elapsed<2.2f)return;
        Require(World&&World->GetMapName().EndsWith(TEXT("L_DepotRange")),TEXT("depot range map loads"));
        Require(World&&World->GetAuthGameMode()&&World->GetAuthGameMode()->IsA(ARidgeGymMode::StaticClass()),
            TEXT("existing game mode starts the depot range"));
        Require(Ch&&Ch->GetCharacterMovement()&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("player is grounded at the range start"));
        if(Ch)
        {
            const float Distance=FVector::Dist2D(Ch->GetActorLocation(),Poses[0]);
            Require(Distance<220.f,FString::Printf(TEXT("player enters at the range start (%.1f cm)"),Distance));
        }
        Require(PlayerCameraManager&&FMath::IsNearlyEqual(
            float(PlayerCameraManager->GetCameraCacheView().PostProcessSettings.ColorSaturation.W),.92f,.005f),
            TEXT("range camera uses the rebalanced colour grade"));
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
            UE_LOG(LogTemp,Display,TEXT("RANGE_RENDER rhi=%s gi=%d reflection=%d virtual_shadows=%d nanite=%d aa=%d"),
                *Rhi,GI,Reflection,VirtualShadows,Nanite,AA);
            Require(Rhi.Contains(TEXT("D3D12")),TEXT("depot range runs on D3D12"));
            Require(GI==1&&Reflection==2&&VirtualShadows==0,
                TEXT("Lumen GI, SSR reflections and cascaded shadows are active"));
            Require(AA==4,TEXT("TSR is the active antialiasing method"));
            for(const TCHAR* Name:{TEXT("r.ScreenPercentage"),TEXT("r.DynamicGlobalIlluminationMethod"),TEXT("r.ReflectionMethod"),
                TEXT("r.Shadow.Virtual.Enable"),TEXT("r.Lumen.Reflections.Allow"),TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),
                TEXT("r.LumenScene.SurfaceCache.AtlasSize"),TEXT("r.Streaming.PoolSize"),TEXT("r.VolumetricCloud"),
                TEXT("r.VolumetricFog"),TEXT("r.SSR.Quality"),TEXT("sg.GlobalIlluminationQuality"),
                TEXT("sg.ReflectionQuality"),TEXT("sg.ShadowQuality"),TEXT("sg.PostProcessQuality"),
                TEXT("sg.EffectsQuality"),TEXT("t.MaxFPS"),TEXT("r.DontLimitOnBattery")})
            {
                const auto* C=IConsoleManager::Get().FindConsoleVariable(Name);
                const FString Value=C?C->GetString():FString(TEXT("missing"));
                UE_LOG(LogTemp,Display,TEXT("RANGE_CVAR %s=%s"),Name,*Value);
            }
        }
        if(auto* H=GetHUD())H->bShowHUD=FParse::Param(FCommandLine::Get(),TEXT("RidgeHudView"));
        Place(Poses[0],Yaws[0],Pitches[0]);
        ResetPerf();
        Advance(1);
        return;
    case 19:
        if(Elapsed<.25f)return;
        Place(FVector(-2200.,3700.,-40.),90.f,0.f);
        Advance(20);
        return;
    case 20:
        if(Elapsed<.8f)return;
        Require(Ch&&Ch->GetCharacterMovement()&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("tunnel ramp midpoint grounded"));
        if(Ch)
        {
            UE_LOG(LogTemp,Display,TEXT("RANGE_POSE tunnel pos=%s zvel=%.1f mode=%d"),
                *Ch->GetActorLocation().ToString(),Ch->GetVelocity().Z,int32(Ch->GetCharacterMovement()->MovementMode));
        }
        Place(FVector(-1200.,6100.,145.),90.f,0.f);
        Advance(21);
        return;
    case 21:
        if(Elapsed<.8f)return;
        Require(Ch&&Ch->GetCharacterMovement()&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("trench stair midpoint grounded"));
        if(Ch)
        {
            UE_LOG(LogTemp,Display,TEXT("RANGE_POSE stair pos=%s zvel=%.1f mode=%d"),
                *Ch->GetActorLocation().ToString(),Ch->GetVelocity().Z,int32(Ch->GetCharacterMovement()->MovementMode));
        }
        EndBench();
        return;
    }
    if(Stage>=1&&Stage<=18)
    {
        const int32 Slot=(Stage-1)%3;
        const int32 Pose=(Stage-1)/3;
        if(Slot==0)
        {
            if(Elapsed<.9f)return;
            const bool Grounded=Ch&&Ch->GetCharacterMovement()&&Ch->GetCharacterMovement()->IsMovingOnGround();
            Require(Grounded,FString::Printf(TEXT("range %s grounded"),Names[Pose]));
            if(Ch)UE_LOG(LogTemp,Display,TEXT("RANGE_POSE %s loc=%s cam=%s rot=%s"),Names[Pose],*Ch->GetActorLocation().ToString(),PlayerCameraManager?*PlayerCameraManager->GetCameraLocation().ToString():TEXT("none"),*GetControlRotation().ToString());
            if(!Grounded&&Ch)
            {
                UE_LOG(LogTemp,Display,TEXT("RANGE_POSE %s ungrounded pos=%s zvel=%.1f mode=%d"),
                    Names[Pose],*Ch->GetActorLocation().ToString(),Ch->GetVelocity().Z,int32(Ch->GetCharacterMovement()->MovementMode));
            }
            Advance();
            return;
        }
        if(Slot==1)
        {
            if(Elapsed<.1f)return;
            const double Avg=PerfFrames>0?PerfSum/PerfFrames:0.0;
            UE_LOG(LogTemp,Display,TEXT("RANGE_PERF point=%s frames=%d avg_ms=%.2f fps=%.1f worst_ms=%.2f"),
                Names[Pose],PerfFrames,Avg*1000.0,Avg>0.0?1.0/Avg:0.0,PerfMax*1000.0);
            TakeFrame(FString::Printf(TEXT("range-%02d-%s"),Pose+1,Stems[Pose]));
            Advance();
            return;
        }
        // Slot 2: let the screenshot request complete before moving the camera.
        if(Elapsed<.25f)return;
        if(Pose+1<PoseCount)Place(Poses[Pose+1],Yaws[Pose+1],Pitches[Pose+1]);
        ResetPerf();
        Advance();
        return;
    }
    EndBench();
}
#endif
