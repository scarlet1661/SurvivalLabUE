#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#if WITH_EDITOR
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#endif

#if !UE_BUILD_SHIPPING
namespace
{
    struct FClimbTrial
    {
        int Lane;
        float Yaw;
        float Range;
        bool Air;
        bool Run;
    };
    const FClimbTrial Trials[]={
        {2,0,56,false,false},{1,0,65,false,false},{0,0,51,false,false},{3,0,38,false,false},
        {1,48,64,false,false},{2,-51,35,false,false},{2,0,48,true,false},{1,0,230,false,true},
        {0,0,221,false,true},{2,0,145,true,true},{3,-15,63,false,false}
    };
    // Independent geometric evidence, in addition to the capsule and action checks.
    // Read the actual LOD after skinning, including clothes and soles, in the editor only.
    float LedgePenetration(USkeletalMeshComponent* Mesh,const ARidgeBarrier& Block,FVector& Worst,float& Floor)
    {
        float Deep=0;
#if WITH_EDITOR
        auto* Render=Mesh->GetSkeletalMeshAsset()->GetResourceForRendering();
        if(!Render||!Render->LODRenderData.Num())return -1;
        const auto& Data=Render->LODRenderData[0];
        const auto* Weights=Mesh->GetSkinWeightBuffer(0);
        if(!Weights||!Weights->GetNeedsCPUAccess()||!Data.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess())return -1;
        TArray<FMatrix44f> Matrices;
        Mesh->GetCurrentRefToLocalMatrices(Matrices,0);
        if(Matrices.IsEmpty())return -1;
        TArray<FVector3f> XYZ;
        USkinnedMeshComponent::ComputeSkinnedPositions(Mesh,XYZ,Matrices,Data,*Weights);
        if(XYZ.Num()<1000)return -1;
        const FTransform Into=Mesh->GetComponentTransform().GetRelativeTransform(Block.GetActorTransform());
        const auto Half=Block.HalfSize;
        for(const auto& V:XYZ)
        {
            const FVector Local=Into.TransformPosition(FVector(V));
            Floor=FMath::Min(Floor,float(Local.Z+Half.Z));
            const float Depth=FMath::Min3(Half.X-FMath::Abs(Local.X),Half.Y-FMath::Abs(Local.Y),Half.Z-FMath::Abs(Local.Z));
            if(Depth>Deep){Deep=Depth;Worst=Local+FVector(Half.X,0,-Half.Z);}
        }
#endif
        return Deep;
    }
}
void ARidgeController::ClimbBench()
{
    auto* Ch=Runner();
    auto* Mesh=Ch->GetMesh();
    auto* Movement=Ch->GetCharacterMovement();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("RidgeGeometry"));
    TStaticArray<ARidgeBarrier*,4> Walls{};
    for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
        if(It->Lane>=0&&It->Lane<4)Walls[It->Lane]=*It;
    for(auto* Wall:Walls)if(!Wall)return;
    auto Place=[&](FVector At,FRotator Rot)
    {
        At.Z=92;
        Movement->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(At,Rot,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(Rot);
        Movement->SetMovementMode(MOVE_Walking);
        Ch->ResetCamera();
    };
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    if(Stage==0)
    {
        if(Elapsed<.58f||!Movement->IsMovingOnGround())return;
        int Clear=0,Rear=0,Far=0,Tests=0;
        for(auto* B:Walls)for(int I=0;I<4;++I)
        {
            const FRotator In(0,B->GetActorRotation().Yaw+I*90,0);
            const auto Face=B->GetActorLocation()-In.Vector()*(I%2?B->HalfSize.Y:B->HalfSize.X);
            FRidgeTransit Plan;
            for(float Range:{35.f,66.f})for(float Angle:{-50.f,0.f,50.f})
            {
                Place(Face-In.Vector()*Range,In+FRotator(0,Angle,0));
                if(Ch->CanTraverse(Plan)&&Plan.Lane==B->Lane)++Clear;
                ++Tests;
            }
            Place(Face-In.Vector()*40,In+FRotator(0,180,0));
            if(!Ch->CanTraverse(Plan)||Plan.Lane!=B->Lane)++Rear;
            Place(Face-In.Vector()*140,In);
            if(!Ch->CanTraverse(Plan)||Plan.Lane!=B->Lane)++Far;
        }
        Require(Clear==Tests,FString::Printf(TEXT("4 heights x 4 faces x 2 distances x 3 yaw = %d/%d"),Clear,Tests));
        Require(Rear==16&&Far==16,FString::Printf(TEXT("reject back %d and out of range %d"),Rear,Far));
        // Add a new obstruction *after* level construction, so a hard-coded lane path cannot pass this check.
        auto BlockProbe=[&](int Lane,FVector P,FVector Extent)
        {
            auto* B=Walls[Lane];
            auto* Extra=GetWorld()->SpawnActor<ARidgeBarrier>(B->GetActorLocation()+P,FRotator::ZeroRotator);
            Extra->Shape->SetBoxExtent(Extent,true);
            Place(B->GetActorLocation()-FVector(B->HalfSize.X+40,0,0),FRotator::ZeroRotator);
            FRidgeTransit Plan;
            const bool Stopped=!Ch->CanTraverse(Plan);
            Extra->SetActorEnableCollision(false);Extra->Destroy();
            return Stopped;
        };
        Require(BlockProbe(2,{0,0,201},{41,60,8}),TEXT("ceiling obstructs high climb"));
        Require(BlockProbe(0,{78,0,35},{13,48,45}),TEXT("obstructed far landing blocks vault"));
        bAutoManageActiveCameraTarget=false;
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
        Cam->GetCameraComponent()->SetFieldOfView(60);
        Cam->GetCameraComponent()->bConstrainAspectRatio=false;
        if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        SetViewTarget(Cam);
        StrideData=TEXT("trial,t,alpha,deep,x,y,z,ground");
        for(auto Bone:{TEXT("Pelvis"),TEXT("Head"),TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Shin_L"),TEXT("Shin_R"),TEXT("Foot_L"),TEXT("Foot_R")})
            for(auto Axis:{TEXT("_x"),TEXT("_y"),TEXT("_z")})StrideData+=FString(TEXT(","))+Bone+Axis;
        StrideData+=TEXT("\n");Subtest=0;Advance();return;
    }
    if(Subtest>=UE_ARRAY_COUNT(Trials))
    {
        Require((Ch->Record()->LaneBits&15)==15&&!bCaptured,TEXT("all four recorded and cursor free"));
        const auto Path=FPaths::ProjectSavedDir()/TEXT("RidgeTests/ledge.csv");
        Require(FFileHelper::SaveStringToFile(StrideData,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("write ledge telemetry"));
        EndBench();return;
    }
    const auto& Trial=Trials[Subtest];
    auto* B=Walls[Trial.Lane];
    const auto Lip=B->GetActorLocation()+FVector(-B->HalfSize.X,0,B->HalfSize.Z);
    if(Stage==1)
    {
        ResetHeld();Forward=Side=0;bSprintLock=bTapSprint=false;
        Place(Lip-FVector(Trial.Range,0,0),FRotator(0,Trial.Yaw,0));
        if(Subtest==10){Ch->Pack()->Change(ERidgeItem::Scanner,1);Tap(EKeys::One);Tap(EKeys::H);}
        FrameTimes.Reset();MaxZ=0;ClockProbe=0;ProbeOrigin=FVector::ZeroVector;
        Advance();return;
    }
    if(auto* Cam=GetViewTarget();Cam&&Cam!=Ch)
    {
        auto Focus=Ch->FootPoint()+FVector(19,0,81);
        if(Ch->Transit.IsClimb())Focus.Z=FMath::Lerp(Focus.Z,Lip.Z+35,0.49);
        const auto At=Focus+FVector(Subtest==4?156:-84,Subtest%2?352:-352,41);
        Cam->SetActorLocationAndRotation(At,(Focus-At).Rotation());
    }
    if(Stage==2)
    {
        if(Elapsed<.28f)return;
        if(Trial.Run){Tap(EKeys::CapsLock);Inject(EKeys::W,true);}
        Advance();return;
    }
    if(Stage==3)
    {
        if(Trial.Air)
        {
            if(!bObserved)
            {
                if(Trial.Run&&Lip.X-Ch->GetActorLocation().X>107)return;
                Tap(EKeys::SpaceBar);bObserved=true;ClockProbe=Overall;return;
            }
            if(Overall-ClockProbe<.12)return;
            Require(Movement->IsFalling(),TEXT("tap leaves ground before second press"));
        }
        Inject(EKeys::SpaceBar,true);Advance();return;
    }
    if(Stage==4)
    {
        if(!Ch->Transit.IsClimb()&&Elapsed<.96f)return;
        Require(Ch->Transit.IsClimb()&&Ch->Transit.Lane==Trial.Lane&&(!Trial.Air||Ch->Transit.Start.Z>101),
            FString::Printf(TEXT("catch trial=%d lane=%d airborne=%d"),Subtest,Trial.Lane,Trial.Air));
        Inject(EKeys::SpaceBar,false);
        if(Trial.Run)Inject(EKeys::W,false);
        Forward=0;
        if(!Ch->Transit.IsClimb()){++Subtest;Advance(1);return;}
        MaxZ=0;ClockProbe=0;
        Advance();return;
    }
    if(Stage==5)
    {
        const float A=Ch->Transit.IsClimb()?Ch->TransitAlpha():1.f;
        if(!bObserved&&A>.32f)
        {
            Tap(EKeys::LeftShift);
            Require(Ch->Transit.IsClimb()&&Ch->Stance==ERidgeStance::Standing,TEXT("release and Shift cannot replace committed climb"));bObserved=true;
        }
        if(Render&&Subtest<=6)
        {
            const float Frames[]={.19f,.31f,.43f,.55f,.67f,.77f,.88f};
            if(FrameTimes.Num()<UE_ARRAY_COUNT(Frames)&&A>=Frames[FrameTimes.Num()])
            {
                if(Subtest<=2||FrameTimes.Num()==3)TakeFrame(FString::Printf(TEXT("ledge-%02d-%d"),Subtest,FrameTimes.Num()));
                FrameTimes.Add(A);
            }
        }
        float Ground=90;FVector Point=FVector::ZeroVector;
        const float Depth=Measure?LedgePenetration(Mesh,*B,Point,Ground):0;
        MaxZ=FMath::Max(MaxZ,Depth);ClockProbe=FMath::Min(ClockProbe,double(Ground));
        if(Measure&&Depth<0){Require(false,TEXT("CPU skinned vertices unavailable"));EndBench();return;}
        StrideData+=FString::Printf(TEXT("%d,%.4f,%.4f,%.3f,%.2f,%.2f,%.2f,%.2f"),Subtest,Elapsed,A,Depth,Point.X,Point.Y,Point.Z,Ground);
        for(auto Bone:{TEXT("Pelvis"),TEXT("Head"),TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Shin_L"),TEXT("Shin_R"),TEXT("Foot_L"),TEXT("Foot_R")})
        {
            const auto P=Mesh->GetSocketLocation(Bone)-Lip;
            StrideData+=FString::Printf(TEXT(",%.3f,%.3f,%.3f"),P.X,P.Y,P.Z);
        }
        StrideData+=TEXT("\n");
        if(!Ch->Transit.IsClimb())Advance();
        return;
    }
    if(Stage==6&&Elapsed>.37f)
    {
        const auto Delta=Ch->FootPoint()-Lip;
        const bool Low=Trial.Lane==0;
        Require(Movement->IsMovingOnGround()&&FMath::Abs(Ch->FootPoint().Z-(Low?0:Lip.Z))<2&&
            (Low?Delta.X>B->HalfSize.X*2+30:Delta.X>10&&Delta.X<B->HalfSize.X*2-10),
            FString::Printf(TEXT("trial %d exits at %.1f %.1f %.1f"),Subtest,Delta.X,Delta.Y,Delta.Z));
        if(Measure)Require(MaxZ<1.f&&ClockProbe>-1.5,FString::Printf(TEXT("trial %d skin wall=%.2f cm floor=%.2f cm"),Subtest,MaxZ,ClockProbe));
        ++Subtest;Advance(1);
    }
}
#endif
