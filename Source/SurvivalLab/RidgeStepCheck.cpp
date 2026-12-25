#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// The initial position of each exercise is assisted. Within a run the pawn must
// pass the entire flight on input, gravity and collision, never on a teleport.
void ARidgeController::StepBench()
{
    auto* Ch=Runner();
    auto* M=Ch->GetCharacterMovement();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const bool Ballast=FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast"));
    TStaticArray<ARidgeBarrier*,9> Wall{};
    for(auto& B:Wall)B=nullptr;
    for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
        if(It->Lane>=0&&It->Lane<Wall.Num())Wall[It->Lane]=*It;
    for(auto* B:Wall)if(!B)
    {
        if(Elapsed>2.f){Require(false,TEXT("missing real court wall"));EndBench();}
        return;
    }
    const auto Lip=[&](int N)
    {
        auto* B=Wall[4+N];
        return B->GetActorLocation()+FVector(-B->HalfSize.X,0,B->HalfSize.Z);
    };
    const auto Feet=Ch->FootPoint();
    auto Place=[&](FVector P,float Yaw=0.f)
    {
        const FRotator Facing(0,Yaw,0);
        ResetHeld();Ch->Modifiers(false,false,0,0,false);
        M->StopMovementImmediately();Ch->StopJumping();
        Ch->SetActorLocationAndRotation(P+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2),Facing,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(Facing);M->SetMovementMode(MOVE_Walking);
        M->bForceNextFloorCheck=true;
        Ch->ResetCamera();
    };
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    if(Stage==0)
    {
        if(Elapsed<.5f||!M->IsMovingOnGround())return;
        Require(!bCaptured&&!Ch->Transit.IsBusy()&&Ch->Stance==ERidgeStance::Standing,TEXT("idle start"));
        if(Ballast)
        {
            if(!Ch->Pack()||!Ch->Pack()->Change(ERidgeItem::Weight,3))
            { Require(false,TEXT("equip step load"));EndBench();return; }
            Require(Ch->Pack()->Kg()>=15.f,TEXT("15 kg across five steps"));
        }
        UE_LOG(LogTemp,Display,TEXT("RIDGE_STEPS jump=%.2f gravity=%.2f rise=%.2f step=%.2f"),M->JumpZVelocity,M->GetGravityZ(),M->GetMaxJumpHeight(),M->MaxStepHeight);
        for(int I=0;I<5;++I)
        {
            const auto Target=Lip(I);
            const double Floor=I?Lip(I-1).Z:0.;
            Require(FMath::Abs(Target.Z-Floor-40)<.1,TEXT("physical top rises 40cm"));
            int Unwanted=0;
            for(float Range:{41.f,64.f,89.f})for(float Yaw:{-25.f,0.f,25.f})
            {
                Place({Target.X-Range,Target.Y,Floor},Yaw);
                FRidgeTransit Plan;
                if(Ch->CanTraverse(Plan))++Unwanted;
            }
            Require(!Unwanted,FString::Printf(TEXT("top %d relative 40cm: %d/9 false grip offers"),I+1,Unwanted));
        }
        // The same top is 80 cm high from the side, but 40 from box one.
        FRidgeTransit P;
        const auto First=Lip(0);
        Place({First.X-42,First.Y,0});
        Require(Ch->ProbeLedge(P)==ERidgeApproach::Jump&&!P.IsClimb()&&!Ch->CanTraverse(P),
                TEXT("first box at former 42cm grip pose offers an ordinary jump only"));
        const float Prior=M->JumpZVelocity;
        M->JumpZVelocity=260.f;
        Require(Ch->CanTraverse(P)&&P.Lane==4&&P.Kind==ERidgeAction::Climb,TEXT("40cm is too high with weaker jump"));
        M->JumpZVelocity=Prior;
        Place({First.X-42,First.Y,0},175);
        Require(Ch->ProbeLedge(P)==ERidgeApproach::None,TEXT("no jump or grip when looking away"));
        Place({First.X-42,First.Y+Wall[4]->HalfSize.Y-8,0});
        Require(Ch->ProbeLedge(P)==ERidgeApproach::None,TEXT("edge needs space for feet"));
        Place({First.X-42,First.Y,0});
        auto Obstruct=[&](FVector Position,FVector Extent)
        {
            auto* Block=GetWorld()->SpawnActor<ARidgeBarrier>(Position,FRotator::ZeroRotator);
            Block->Shape->SetBoxExtent(Extent,true);
            const auto Choice=Ch->ProbeLedge(P);
            Block->SetActorEnableCollision(false);Block->Destroy();
            return Choice;
        };
        Require(Obstruct({First.X-42,First.Y,206},{26,67,6})==ERidgeApproach::None,TEXT("ceiling blocks platform prompt"));
        Require(Obstruct({First.X+46,First.Y,104},{14,32,62})==ERidgeApproach::None,TEXT("occupied landing blocks platform prompt"));
        Require(Obstruct({First.X+42,First.Y,233},{12,31,4})==ERidgeApproach::None,TEXT("headroom needed over the front of a platform"));
        const auto Second=Wall[5]->GetActorLocation();
        auto SideApproach=[&](double Distance)
        {
            Place({Second.X,Second.Y-Wall[5]->HalfSize.Y-Distance,0},90);
        };
        SideApproach(42);
        Require(Ch->CanTraverse(P)&&P.Lane==5&&P.Kind==ERidgeAction::Climb,TEXT("80cm side approach retains grip"));
        M->JumpZVelocity=425;
        Require(Ch->ProbeLedge(P)==ERidgeApproach::Jump&&!P.IsClimb(),TEXT("higher jump changes 80cm choice, no lane exceptions"));
        M->JumpZVelocity=Prior;
        M->Velocity={0,-150,0};
        Require(Ch->ProbeLedge(P)==ERidgeApproach::None,TEXT("retreat cannot be pulled back onto the wall"));
        SideApproach(83);
        Require(!Ch->CanTraverse(P),TEXT("stationary player cannot grab from 83cm"));
        M->Velocity={0,300,0};
        Require(Ch->CanTraverse(P)&&P.Lane==5,TEXT("running approach can reach the same wall"));
        SideApproach(105);
        M->Velocity={0,540,0};
        Require(!Ch->CanTraverse(P),TEXT("sprint never grants remote grip at 105cm"));
        Place({First.X+45,First.Y,First.Z},180);
        Require(Ch->ProbeLedge(P)==ERidgeApproach::None,TEXT("downhill is never a grab"));
        Subtest=0;Advance();return;
    }
    enum class EInput : uint8 { Forward, Sprint, LongHold, Repress, InPlace };
    struct FPass{const TCHAR* Name;float Start,Trigger,Hold;int Steps;EInput Input=EInput::Forward;};
    static const FPass Passes[]={
        {TEXT("hold"),243,139,.39f,5},
        {TEXT("tap"),243,130,.065f,5},
        {TEXT("close"),36,40,.40f,1},
        {TEXT("stand"),69,75,.38f,1},
        {TEXT("sprint"),518,244,.46f,1,EInput::Sprint},
        {TEXT("long"),201,142,1.21f,1,EInput::LongHold},
        {TEXT("former"),42,50,.42f,1},
        {TEXT("retap"),243,129,.067f,5,EInput::Repress},
        {TEXT("inplace"),42,50,.40f,1,EInput::InPlace},
        {TEXT("sprintTap"),518,244,.06f,1,EInput::Sprint},
        {TEXT("late"),243,49,.34f,1}
    };
    if(Subtest>=UE_ARRAY_COUNT(Passes))
    {
        Require(!Ch->Transit.IsBusy()&&!(Ch->Record()->LaneBits&15)&&!bCaptured,TEXT("five boxes never credit a training wall"));
        if(Ballast)
            Require(Ch->Pack()->Change(ERidgeItem::Weight,-3),TEXT("return step load"));
        EndBench();return;
    }
    const auto& Pass=Passes[Subtest];
    if(Stage==1)
    {
        const auto A=Lip(0);
        Forward=Side=0;bSprintLock=bTapSprint=false;
        Place({A.X-Pass.Start,A.Y,0});
        if(Render&&Subtest==0)
        {
            bAutoManageActiveCameraTarget=false;
            auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
            const auto Aim=Lip(2)+FVector(16,0,56);
            const auto At=Aim+FVector(-198,-580,129);
            Cam->GetCameraComponent()->SetFieldOfView(57);
            Cam->SetActorLocationAndRotation(At,(Aim-At).Rotation());
            SetViewTarget(Cam);
        }
        if(Render&&Subtest==1)SetViewTarget(Ch);
        Ch->View=ERidgeCamera::Follow;
        FrameTimes.Reset();SamplePatches=0;Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.25f)return;
        Require(M->IsMovingOnGround()&&FMath::Abs(Feet.Z)<2&&Ch->GetVelocity().IsNearlyZero(),TEXT("stable floor on entry"));
        if(Render&&Subtest==6)TakeFrame(TEXT("steps-prompt"));
        if(Pass.Input==EInput::Sprint)Tap(EKeys::CapsLock);
        if(Pass.Input!=EInput::InPlace)Inject(EKeys::W,true);
        Advance();return;
    }
    if(Stage==6)
    {
        if(Elapsed<.43f)return;
        Require(!Ch->Transit.IsBusy()&&!Ch->bHoldingSpace&&M->IsMovingOnGround(),FString::Printf(TEXT("%s finished without repeated space"),Pass.Name));
        ++Subtest;Advance(1);return;
    }
    const int Index=FrameTimes.Num();
    const auto Face=Lip(Index);
    const float X=Feet.X-Face.X;
    if(Stage==3)
    {
        // Same five landings, same clearances. A loaded runner has a
        // shorter approach in the air, so launch closer to the edge.
        const float TakeoffAt=Ballast&&Pass.Trigger>90.f?FMath::Min(Pass.Trigger,float(Ch->GetVelocity().Size2D())*.48f):Pass.Trigger;
        if(X< -TakeoffAt&&Elapsed<1.9f)return;
        Require(M->IsMovingOnGround()&&FMath::Abs(Feet.Z-Face.Z+40)<2.f&&!Ch->Transit.IsBusy(),
                FString::Printf(TEXT("%s step %d started from previous top"),Pass.Name,Index+1));
        Inject(EKeys::SpaceBar,true);ProbeOrigin=Feet;
        SamplePatches=0;MaxZ=Feet.Z;ClockProbe=0;Advance();return;
    }
    if(Stage==4)
    {
        const float Height=Feet.Z-ProbeOrigin.Z;
        MaxZ=FMath::Max(MaxZ,float(Feet.Z));
        if(Ch->Transit.IsBusy())SamplePatches|=1;
        if(M->IsFalling()&&Ch->GetVelocity().Z>50&&!(SamplePatches&2))
        {
            ClockProbe=Overall;SamplePatches|=2;
            UE_LOG(LogTemp,Display,TEXT("RIDGE_LAUNCH %s step=%d distance=%.1f speed=%.1f vz=%.1f"),Pass.Name,Index+1,-X,Ch->GetVelocity().Size2D(),Ch->GetVelocity().Z);
        }
        if(Elapsed>=Pass.Hold&&!(SamplePatches&4)){Inject(EKeys::SpaceBar,false);SamplePatches|=4;}
        if(Pass.Input==EInput::Repress&&Elapsed>.17f&&!(SamplePatches&16))
        {
            Require(M->IsFalling()&&!Ch->Transit.IsBusy(),TEXT("fresh press during ascent"));
            Inject(EKeys::SpaceBar,true);SamplePatches|=16;
        }
        if(Pass.Input==EInput::Repress&&Elapsed>.42f&&!(SamplePatches&32))
        {
            Inject(EKeys::SpaceBar,false);SamplePatches|=32;
        }
        if(Render&&Index==2)
        {
            if(Subtest==0&&Height>5&&!(SamplePatches&64))
            {TakeFrame(TEXT("steps-lift"));SamplePatches|=64;}
            if(Subtest<2&&Height>61.f&&!(SamplePatches&8))
            {TakeFrame(Subtest==0?TEXT("steps-middle"):TEXT("steps-play"));SamplePatches|=8;}
        }
        const bool Landed=(SamplePatches&3)&&!Ch->Transit.IsBusy()&&M->IsMovingOnGround()&&Elapsed>.21f;
        if(!Landed&&Elapsed<2.15f)return;
        if(Render&&Subtest==0&&Index==2)TakeFrame(TEXT("steps-land"));
        if(Render&&Subtest==0)
        {
            auto* Body=Ch->GetMesh();
            const float Boot=FMath::Min(Body->GetSocketLocation(TEXT("Foot_L")).Z,
                Body->GetSocketLocation(TEXT("Foot_R")).Z)-Face.Z;
            Require(Boot>0&&Boot<13&&Ch->Pose.Airborne<.2f,
                FString::Printf(TEXT("box %d lead ankle %.1f cm above top, air blend %.2f"),Index+1,Boot,Ch->Pose.Airborne));
        }
        const bool AtTop=FMath::Abs(Feet.Z-Face.Z)<2&&X>=-4&&X<2*Wall[4+Index]->HalfSize.X;
        const float Apex=MaxZ-ProbeOrigin.Z;
        const bool InPlace=Pass.Input==EInput::InPlace&&(Feet-ProbeOrigin).Size()<1.f&&Ch->GetVelocity().IsNearlyZero();
        Require(Landed&&(Pass.Input==EInput::InPlace?InPlace:AtTop)&&(SamplePatches&3)==2&&Apex>57&&Apex<65,
                FString::Printf(TEXT("%s step %d jump=%d grip=%d apex=%.1f landing=%.1f z=%.1f flight=%.3f"),
                    Pass.Name,Index+1,!!(SamplePatches&2),SamplePatches&1,Apex,X,Feet.Z,ClockProbe>0?Overall-ClockProbe:0));
        FrameTimes.Add(Apex);
        if(!Landed||!AtTop||FrameTimes.Num()==Pass.Steps)
        {
            Inject(EKeys::W,false);
            if(!(SamplePatches&4)&&Pass.Input!=EInput::LongHold)Inject(EKeys::SpaceBar,false);
            Advance(Pass.Input==EInput::LongHold?5:6);
        }
        else Advance(3);
        return;
    }
    if(Stage==5)
    {
        if(Ch->Transit.IsBusy()||M->IsFalling())bObserved=true;
        if(Elapsed<.64f)return;
        Require(!bObserved&&Ch->bHoldingSpace&&Ch->bConsumedSpace,TEXT("held key cannot repeat on a new platform"));
        Inject(EKeys::SpaceBar,false);Advance(6);return;
    }
    Require(false,TEXT("unexpected step test stage"));EndBench();
}
#endif
