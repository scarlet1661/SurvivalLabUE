#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "RidgeRival.h"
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
        int Side=0;
        float Offset=0;
    };
    const FClimbTrial CourtTrials[]={
        {2,0,56,false,false},{1,0,65,false,false},{0,0,51,false,false},{3,0,38,false,false},
        {1,48,64,false,false},{2,-51,35,false,false},{2,0,48,true,false},{1,0,230,false,true},
        {0,0,221,false,true},{2,0,145,true,true},{3,-15,63,false,false},
        {1,0,47,true,false},{3,33,56,true,false},{0,0,36,false,false,1},
        {0,-48,49,false,false,2,65},{2,36,44,false,false,3,-33},
        {5,0,42,false,false,3},{5,-35,48,false,false,1},{6,26,63,false,false,1},
        {7,5,51,false,false,1}
    };
    const FClimbTrial FieldTrials[]={
        {5,0,52,false,false},{6,32,59,false,false},{7,0,44,false,false,1},
        {8,-42,51,false,false},{9,0,52,false,false},{9,0,53,false,false,1},
        {10,-49,47,false,false},{17,0,53,false,false,2},{18,14,65,false,false},
        {32,39,50,false,false,2},{18,0,46,true,false},{13,0,47,true,false,3},
        {15,0,211,false,true},{11,0,191,false,true,2},
        {24,-46,35,false,false,2,85},{31,43,56,false,false,0,-88}
    };
    // Basin barriers are measured independently: a long face can use a
    // step-up while the same low obstacle approached across its cap vaults.
    const FClimbTrial BasinTrials[]={
        {5,0,43,false,false},{6,0,55,false,false},{7,0,48,false,false,1},
        {8,41,60,false,false,3},{9,-34,50,false,false},{10,31,60,false,false,1},
        {11,0,42,true,false,1},{12,18,46,false,false,2},{13,0,55,false,false},
        {14,-49,49,false,false,2},{15,0,53,false,false,3},{16,12,44,true,false,1},
        {17,0,55,false,false,1},{18,-45,44,false,false,2},{19,0,38,false,false,3},
        {20,-32,53,false,false,1},{21,36,50,false,false,1},{22,-14,50,true,false,2},
        {23,0,188,false,true,0},{24,0,52,false,false,3},{25,0,61,false,false},
        {26,-40,43,false,false,3},{6,0,38,false,false,1},{15,0,48,false,false}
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
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeApron")))
    {
        // Preserve the exact same sight lines across asset rebuilds. Both
        // centres of the rubber tops and their edges must hold up in motion.
        const FVector From[]={{-104,247,511},{-95,255,511},{-731,334,413},{397,1037,393},{-822,-637,525}};
        const FVector At[]={{-86,811,141},{-86,811,141},{-236,811,109},{-321,811,104},{35,92,50}};
        const int32 Index=Stage/2;
        if(Index>=UE_ARRAY_COUNT(At)){EndBench();return;}
        if(Stage%2==0)
        {
            bAutoManageActiveCameraTarget=false;
            auto* Cam=Stage==0?GetWorld()->SpawnActor<ACameraActor>():Cast<ACameraActor>(GetViewTarget());
            if(!Cam){Require(false,TEXT("apron camera unavailable"));EndBench();return;}
            Cam->GetCameraComponent()->SetFieldOfView(Index<2?58:76);
            Cam->GetCameraComponent()->bConstrainAspectRatio=false;
            Cam->SetActorLocationAndRotation(From[Index],(At[Index]-From[Index]).Rotation());
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Cam);Advance();
        }
        else if(Elapsed>(Index==0?1.2f:.35f))
        {
            Require(Cast<ACameraActor>(GetViewTarget())!=nullptr,TEXT("apron view ready"));
            TakeFrame(FString::Printf(TEXT("apron-%02d"),Index));Advance();
        }
        return;
    }
    auto* Ch=Runner();
    auto* Mesh=Ch->GetMesh();
    auto* Movement=Ch->GetCharacterMovement();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("RidgeGeometry"));
    const bool Field=FParse::Param(FCommandLine::Get(),TEXT("RidgeTerrain"));
    const bool Basin=Field&&GetWorld()->GetMapName().EndsWith(TEXT("TidalBasin"));
    const auto* Trials=Basin?BasinTrials:Field?FieldTrials:CourtTrials;
    const int32 Count=Basin?UE_ARRAY_COUNT(BasinTrials):Field?UE_ARRAY_COUNT(FieldTrials):UE_ARRAY_COUNT(CourtTrials);
    TStaticArray<ARidgeBarrier*,33> Walls{};
    for(auto& Slot:Walls)Slot=nullptr;
    for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
        if(It->Lane>=0&&It->Lane<33)Walls[It->Lane]=*It;
    const int32 FirstWall=Field?5:0,EndWall=Basin?27:Field?33:9;
    for(int32 I=FirstWall;I<EndWall;++I)if(!Walls[I])
    {
        if(Elapsed>2.f){Require(false,FString::Printf(TEXT("missing obstacle %d"),I));EndBench();}
        return;
    }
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
        if(Field)
        {
            auto* Run=Fog();
            if(!Run||!Run->bReady)return;
            Require(Run->R().bPractice&&Run->R().Runners.Num()>1,TEXT("live map in an isolated practice round"));
            // Keep all world geometry and the player's input live while separating
            // static clearance evidence from the independent moving rival tests.
            Run->SetActorTickEnabled(false);
            for(const auto& W:Run->R().Runners)if(W.Id!=0)
            {
                if(auto* AI=W.Pilot.Get())AI->SetActorTickEnabled(false);
                if(auto* Ch2=W.Body.Get()){Ch2->SetActorEnableCollision(false);Ch2->GetCharacterMovement()->DisableMovement();}
            }
        }
    }
    if(Field&&FParse::Param(FCommandLine::Get(),TEXT("RidgeDodge")))
    {
        // Leave the real west entrance and lane 5 untouched. Isolated pads above
        // each map allow identical measurements for apertures and unsupported lips.
        if(Stage==0){ResetHeld();Tap(EKeys::Z);Subtest=0;Advance();return;}
        const int Fixture=Subtest/2,Sign=Subtest%2?1:-1;
        const FKey Look=Sign<0?EKeys::Q:EKeys::E;
        const FString Name=FString::Printf(TEXT("dodge %s %d %+d"),Basin?TEXT("basin"):TEXT("ridge"),Fixture,Sign);
        const bool Blocked=Fixture<5||Fixture==9||Fixture==11;
        const FKey Opposite=Sign>0?EKeys::Q:EKeys::E;
        const bool Late=Fixture==6;
        const FVector Pad(-2400+Fixture*500,Sign*660,860);
        const FRotator Tilt(0,0,Fixture==3||Fixture==5?-6*Sign:Fixture==12?6*Sign:0);
        auto Box=[&](double X,double Y,double Z,double W,double D,double H)
        {
            auto* Fence=GetWorld()->SpawnActor<ARidgeBarrier>(Pad+Tilt.RotateVector({X,Y*Sign,Z}),Tilt);
            Fence->Shape->SetBoxExtent(FVector(W,D,H),true);
        };
        if(Stage==1)
        {
            if(Elapsed<(Subtest?.18f:1.f)||Ch->Transit.IsBusy())return;
            if(Ch->Stance!=ERidgeStance::Prone){Ch->PressProne();return;}
            FVector At=Pad;FRotator Rot=FRotator::ZeroRotator;
            if(!Fixture)
            {
                const auto* Wall=Walls[5];
                const FRotator Into(0,Wall->GetActorRotation().Yaw,0);
                At=Wall->GetActorLocation()-Into.Vector()*(Wall->HalfSize.X+89);
                At.Z=0;
                Rot.Yaw=Into.Yaw-90*Sign;
            }
            else if(Fixture==7||Fixture==8||Fixture==10||Fixture==11)At=FVector(-4820,0,0);
            else
            {
                if(Fixture==2){Box(0,-70,-12,170,110,12);Box(0,154,-12,170,70,12);}
                else if(Fixture==3)Box(0,-27,-12,170,150,12);
                else Box(0,0,-12,170,240,12);
                if(Fixture==1){Box(-64,62,34,36,7,34);Box(64,62,34,36,7,34);}
                if(Fixture==4)Box(65,60,29,8,9,29);
                if(Fixture==9)Box(-115,60,17,8,8,17);
            }
            Movement->StopMovementImmediately();
            Ch->SetActorLocationAndRotation(At+FVector(0,0,37),Rot,false,nullptr,ETeleportType::TeleportPhysics);
            SetControlRotation(Rot);Movement->SetMovementMode(MOVE_Walking);
            Movement->bForceNextFloorCheck=true;
            Ch->ResetCamera();
            if(Fixture!=7)Inject(Fixture==10?Opposite:Look,true);
            if(Render&&Fixture==8&&Sign>0)
            {
                bAutoManageActiveCameraTarget=false;
                auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
                Lens->GetCameraComponent()->SetFieldOfView(85);
                Lens->GetCameraComponent()->bConstrainAspectRatio=false;
                const FVector Eye=At+FVector(15,100,257);
                Lens->SetActorLocationAndRotation(Eye,(At+FVector(-22,60,27)-Eye).Rotation());
                if(auto* Hud=GetHUD())Hud->bShowHUD=false;
                SetViewTarget(Lens);
            }
            Advance();return;
        }
        if(Stage==2)
        {
            // ResetCamera also resets the animation pose. Let the prone pose
            // and contact points settle fully before measuring the chord.
            if(Elapsed<1.02f)return;
            Require(Movement->IsMovingOnGround()&&Ch->Stance==ERidgeStance::Prone&&Ch->Pose.Prone>.99f&&
                Ch->Lean==(Fixture==7?0:Fixture==10?-Sign:Sign),Name+TEXT(" starts prone with expected peek"));
            ProbeOrigin=Ch->GetActorLocation();ClockProbe=Ch->LastBurst;
            if(Fixture==10)Inject(Opposite,false);
            if(Fixture==11)Inject(Opposite,true);
            if(Fixture==7||Fixture==10)Inject(Look,true);
            if(Render&&Fixture==8&&Sign>0)TakeFrame(TEXT("dodge-peek"));
            Tap(EKeys::SpaceBar);Advance();return;
        }
        const FVector Delta=Ch->GetActorLocation()-ProbeOrigin;
        const float Across=Sign*(Delta|Ch->GetActorRightVector());
        if(Stage==3)
        {
            if(Elapsed<.07f)return;
            const auto Kind=Sign>0?ERidgeAction::DodgeRight:ERidgeAction::DodgeLeft;
            Require(Blocked?!Ch->Transit.IsBusy()&&Ch->LastBurst==ClockProbe&&Delta.Size2D()<.2:
                Ch->Transit.Kind==Kind&&Ch->LastBurst>ClockProbe,Name+TEXT(" admission before movement and cooldown"));
            if(Late)Box(0,107,50,105,5,50);
            ClockProbe=Ch->LastBurst;MaxZ=Across;
            Tap(EKeys::SpaceBar);Advance();return;
        }
        MaxZ=FMath::Max(MaxZ,Across);
        if(Stage==4&&Elapsed>.135f&&!bObserved&&!Blocked&&!Late)
        {
            bObserved=true;
            Require(Ch->Pose.Dodge*Sign>.65f&&Ch->Pose.Occupied()>=1.f&&Across>18&&Across<103,
                Name+TEXT(" mid-stride body follows direction"));
            if(Render&&Fixture==8&&Sign>0)TakeFrame(TEXT("dodge-shift"));
        }
        if(Elapsed<(Stage==4?.45f:.26f))return;
        if(Stage==4){Tap(EKeys::SpaceBar);Advance();return;}
        if(Stage==5)
        {
            Require(!Ch->Transit.IsBusy()&&Ch->LastBurst==ClockProbe&&Ch->Stance==ERidgeStance::Prone&&
                Movement->IsMovingOnGround(),Name+TEXT(" no queued jump or repeated action"));
            const bool Range=Blocked?MaxZ<.2f&&Delta.Size2D()<.2:Late?Across>1&&MaxZ<70:
                FMath::Abs(Across-118)<1.f&&FMath::Abs(Delta.Z-(Fixture==5?12.4:Fixture==12?-12.4:0))<1.5f;
            Require(Range,Name+FString::Printf(TEXT(" travel %.2f max %.2f height %.2f"),Across,MaxZ,Delta.Z));
            if(Render&&Fixture==8&&Sign>0)TakeFrame(TEXT("dodge-settle"));
            Inject(Look,false);
            if(Fixture==11)Inject(Opposite,false);
            if(++Subtest==26){EndBench();return;}
            Advance(1);return;
        }
    }
    if(Stage==0)
    {
        int Clear=0,Rear=0,Far=0,Tests=0,Blocked=0;
        const int32 Courses=Field?EndWall-FirstWall:4;
        for(int32 Lane=FirstWall;Lane<FirstWall+Courses;++Lane)for(int I=0;I<4;++I)
        {
            auto* B=Walls[Lane];
            const FRotator In(0,B->GetActorRotation().Yaw+I*90,0);
            const float HalfDepth=I%2?B->HalfSize.Y:B->HalfSize.X;
            const auto Face=B->GetActorLocation()-In.Vector()*HalfDepth;
            const bool Low=B->HalfSize.Z*2<=63&&HalfDepth<=81;
            FRidgeTransit Plan;
            for(float Range:{35.f,66.f})for(float Angle:{-50.f,0.f,50.f})
            {
                Place(Face-In.Vector()*Range,In+FRotator(0,Angle,0));
                if(Field&&GetWorld()->OverlapBlockingTestByChannel(Ch->GetActorLocation(),FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(34.f,90.f),FCollisionQueryParams(SCENE_QUERY_STAT(StartClearance),false,Ch)))
                {++Blocked;continue;}
                const bool Right=Ch->CanTraverse(Plan)&&Plan.Lane==B->Lane&&
                    Plan.Kind==(Low?ERidgeAction::Vault:ERidgeAction::Climb);
                if(Right)++Clear;
                else UE_LOG(LogTemp,Display,TEXT("RIDGE_SURFACE miss lane=%d side=%d distance=%.0f yaw=%.0f chosen=%d"),Lane,I,Range,Angle,Plan.Lane);
                ++Tests;
            }
            Place(Face-In.Vector()*40,In+FRotator(0,180,0));
            if(!Ch->CanTraverse(Plan)||Plan.Lane!=B->Lane)++Rear;
            Place(Face-In.Vector()*140,In);
            if(!Ch->CanTraverse(Plan)||Plan.Lane!=B->Lane)++Far;
        }
        Require(Clear==Tests&&Tests+Blocked==Courses*24&&Blocked<=6,
            FString::Printf(TEXT("%d obstacles x four faces x two distances x three yaws = %d/%d (%d occupied starts)"),Courses,Clear,Tests,Blocked));
        Require(Rear==Courses*4&&Far==Courses*4,FString::Printf(TEXT("reject back %d and out of range %d"),Rear,Far));
        if(!Field)
        {
            FRidgeTransit TooHigh;
            Place(Walls[8]->GetActorLocation()-FVector(0,156,0),FRotator(0,90,0));
            Require(!Ch->CanTraverse(TooHigh),TEXT("two metre wall remains out of reach from ground"));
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
        }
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
    if(Subtest>=Count)
    {
        if(Field)Require(!(Ch->Record()->LaneBits&15)&&!bCaptured,TEXT("field obstacles never grant court credit or capture mouse"));
        else Require((Ch->Record()->LaneBits&15)==15&&!bCaptured,TEXT("all four recorded and cursor free"));
        const auto Path=FPaths::ProjectSavedDir()/(Basin?TEXT("RidgeTests/banks.csv"):Field?TEXT("RidgeTests/terrain.csv"):TEXT("RidgeTests/ledge.csv"));
        Require(FFileHelper::SaveStringToFile(StrideData,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("write ledge telemetry"));
        EndBench();return;
    }
    const auto& Trial=Trials[Subtest];
    auto* B=Walls[Trial.Lane];
    const auto Axis=FRotator(0,B->GetActorRotation().Yaw+Trial.Side*90,0);
    const float FaceDepth=Trial.Side%2?B->HalfSize.Y:B->HalfSize.X;
    const auto Lip=B->GetActorLocation()+Axis.RotateVector(FVector(-FaceDepth,0,B->HalfSize.Z));
    const bool Low=Basin?(Subtest==1||Subtest==10):Field?(Trial.Lane==9||Trial.Lane==15)&&Trial.Side%2==0:
        Trial.Lane==0;
    if(Stage==1)
    {
        ResetHeld();Forward=Side=0;bSprintLock=bTapSprint=false;
        Place(Lip+Axis.RotateVector(FVector(-Trial.Range,Trial.Offset,0)),Axis+FRotator(0,Trial.Yaw,0));
        if(!Field&&Subtest==10){Ch->Pack()->Change(ERidgeItem::Scanner,1);Tap(EKeys::One);Tap(EKeys::H);}
        FrameTimes.Reset();MaxZ=0;ClockProbe=0;ProbeOrigin=FVector::ZeroVector;
        Advance();return;
    }
    if(auto* Cam=GetViewTarget();Cam&&Cam!=Ch)
    {
        auto Focus=Ch->FootPoint()+FVector(19,0,81);
        if(Ch->Transit.IsClimb())Focus.Z=FMath::Lerp(Focus.Z,Lip.Z+35,0.49);
        const auto At=Focus+Axis.RotateVector(FVector(Subtest==4?156:-84,Subtest%2?352:-352,41));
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
                if(Trial.Run&&Axis.UnrotateVector(Lip-Ch->GetActorLocation()).X>107&&Elapsed<.8f)return;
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
        Require(Ch->Transit.Kind==(Low?ERidgeAction::Vault:ERidgeAction::Climb)&&Ch->Transit.Lane==Trial.Lane&&(!Trial.Air||Ch->Transit.Start.Z>101),
            FString::Printf(TEXT("catch trial=%d lane=%d airborne=%d"),Subtest,Trial.Lane,Trial.Air));
        Inject(EKeys::SpaceBar,false);
        if(Trial.Run)Inject(EKeys::W,false);
        Forward=0;
        if(!Ch->Transit.IsClimb()){++Subtest;Advance(1);return;}
        MaxZ=0;ClockProbe=0;KitMin=1000.f;KitPeak=-1.f;
        Advance();return;
    }
    if(Stage==5)
    {
        const float A=Ch->Transit.IsClimb()?Ch->TransitAlpha():1.f;
        // The observer camera is external here. Sample the player's actual
        // eye solver, including both transitions, against the whole obstacle.
        const FVector Eye=Ch->FieldEye();
        const FVector Local=B->GetActorQuat().UnrotateVector(Eye-B->GetActorLocation()).GetAbs();
        const FVector Outside=Local-FVector(B->HalfSize);
        KitMin=FMath::Min(KitMin,float(Outside.GetMax()));
        if(Ch->Transit.IsClimb()&&Ch->Pose.Ledge.Weight>.77f)
            KitPeak=FMath::Max(KitPeak,float(FVector::Dist(Eye,Mesh->GetSocketLocation(TEXT("Head")))));
        if(!bObserved&&A>.32f)
        {
            Tap(EKeys::LeftShift);
            Require(Ch->Transit.IsClimb()&&Ch->Stance==ERidgeStance::Standing,TEXT("release and Shift cannot replace committed climb"));bObserved=true;
        }
        if(Render&&(Subtest<=6||Subtest==11||Subtest==16))
        {
            const float Frames[]={.19f,.31f,.43f,.55f,.67f,.77f,.88f};
            if(FrameTimes.Num()<UE_ARRAY_COUNT(Frames)&&A>=Frames[FrameTimes.Num()])
            {
                if(Subtest<=2||FrameTimes.Num()==3)TakeFrame(FString::Printf(TEXT("%s-%02d-%d"),Basin?TEXT("banks"):Field?TEXT("terrain"):TEXT("ledge"),Subtest,FrameTimes.Num()));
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
            const auto P=Axis.UnrotateVector(Mesh->GetSocketLocation(Bone)-Lip);
            StrideData+=FString::Printf(TEXT(",%.3f,%.3f,%.3f"),P.X,P.Y,P.Z);
        }
        StrideData+=TEXT("\n");
        if(!Ch->Transit.IsClimb())Advance();
        return;
    }
    if(Stage==6&&Elapsed>.37f)
    {
        const auto Delta=Axis.UnrotateVector(Ch->FootPoint()-Lip);
        Require(Movement->IsMovingOnGround()&&FMath::Abs(Ch->FootPoint().Z-(Low?0:Lip.Z))<2&&
            (Low?Delta.X>FaceDepth*2+30:Delta.X>10&&Delta.X<FaceDepth*2-10),
            FString::Printf(TEXT("trial %d exits at %.1f %.1f %.1f"),Subtest,Delta.X,Delta.Y,Delta.Z));
        Require(KitMin>0.f&&KitMin<1000.f&&KitPeak>0.f&&KitPeak<25.f,
            FString::Printf(TEXT("trial %d eye clearance=%.2f cm head gap=%.2f cm"),Subtest,KitMin,KitPeak));
        if(Measure)Require(MaxZ<1.f&&ClockProbe>-1.5,FString::Printf(TEXT("trial %d skin wall=%.2f cm floor=%.2f cm"),Subtest,MaxZ,ClockProbe));
        ++Subtest;Advance(1);
    }
}
#endif
