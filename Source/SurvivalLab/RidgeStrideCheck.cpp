#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

#if !UE_BUILD_SHIPPING
// A review camera observes the actual post-animation sockets. It never affects movement axes.
void ARidgeController::StrideBench()
{
    auto* Ch=Runner();
    auto* Body=Ch->GetMesh();
    if(!Body||!Ch->BodyAsset)return;
    const auto Feet=Ch->FootPoint();
    const auto Vel=Ch->GetVelocity();
    const bool Draw=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto* M=Ch->GetCharacterMovement();
    if(Stage==0)
    {
        if(Elapsed<.62f)return;
        Ch->SetActorLocation(FVector(-1160,986,92),false,nullptr,ETeleportType::TeleportPhysics);
        M->StopMovementImmediately();Ch->ResetCamera();SetControlRotation(FRotator::ZeroRotator);
        bAutoManageActiveCameraTarget=false;
        auto* Observe=GetWorld()->SpawnActor<ACameraActor>();
        Observe->GetCameraComponent()->SetFieldOfView(66);
        Observe->GetCameraComponent()->bConstrainAspectRatio=false;
        if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        SetViewTarget(Observe);
        StrideData=TEXT("t,stage,x,y,z,speed,yaw,phase,stance,sprinting,air,action");
        for(auto Key:{TEXT("Pelvis"),TEXT("Spine"),TEXT("Chest"),TEXT("Head"),TEXT("Thigh_L"),TEXT("Shin_L"),TEXT("Foot_L"),TEXT("Thigh_R"),TEXT("Shin_R"),TEXT("Foot_R"),
            TEXT("Arm_L"),TEXT("Forearm_L"),TEXT("Hand_L"),TEXT("Arm_R"),TEXT("Forearm_R"),TEXT("Hand_R"),TEXT("Tail_03")})
        {
            if(Body->GetBoneIndex(Key)<0){Require(false,FString(TEXT("Expected bone "))+Key);EndBench();return;}
            for(auto Axis:{TEXT("_x"),TEXT("_y"),TEXT("_z")})StrideData+=FString(TEXT(","))+Key+Axis;
        }
        StrideData+=TEXT("\n");
        Advance();return;
    }
    FVector Look=Feet+FVector(0,0,94);
    const auto Cam=GetViewTarget();
    if(Cam&&Cam!=Ch)
    {
        const auto Here=Look+(Stage<3?FVector(276,187,18):Stage<5?FVector(-276,187,18):Stage<12?FVector(95,-356,26):FVector(-111,-320,39));
        Cam->SetActorLocationAndRotation(Here,(Look-Here).Rotation());
    }
    StrideData+=FString::Printf(TEXT("%.5f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%d,%d,%d,%d"),
        Overall,Stage,Feet.X,Feet.Y,Feet.Z,Vel.Size2D(),Ch->GetActorRotation().Yaw,Ch->Pose.Phase,int32(Ch->Stance),Ch->Sprinting(),M->IsFalling(),int32(Ch->Transit.Kind));
    for(auto Key:{TEXT("Pelvis"),TEXT("Spine"),TEXT("Chest"),TEXT("Head"),TEXT("Thigh_L"),TEXT("Shin_L"),TEXT("Foot_L"),TEXT("Thigh_R"),TEXT("Shin_R"),TEXT("Foot_R"),
        TEXT("Arm_L"),TEXT("Forearm_L"),TEXT("Hand_L"),TEXT("Arm_R"),TEXT("Forearm_R"),TEXT("Hand_R"),TEXT("Tail_03")})
    {
        const FVector Point=Body->GetSocketLocation(FName(Key));
        StrideData+=FString::Printf(TEXT(",%.4f,%.4f,%.4f"),Point.X,Point.Y,Point.Z);
    }
    StrideData+=TEXT("\n");
    auto Shot=[&](int When,int Index,float At)
    {
        if(Stage!=When||Elapsed<At||Subtest>=Index)return;
        Subtest=Index;
        if(Draw)TakeFrame(FString::Printf(TEXT("motion-%02d"),Index));
    };
    Shot(1,1,.3f);Shot(2,2,.51f);Shot(2,3,1.32f);Shot(2,4,1.41f);
    Shot(3,5,.8f);Shot(3,6,.88f);Shot(3,7,.96f);Shot(3,8,1.04f);
    Shot(4,9,.34f);Shot(5,10,.34f);Shot(7,11,.4f);Shot(8,12,.4f);
    Shot(10,13,.31f);Shot(10,14,.84f);Shot(12,15,.47f);
    Shot(12,16,.81f);Shot(12,17,1.11f);Shot(12,18,1.40f);
    auto Down=[&](FKey Key){Inject(Key,true);};
    auto Up=[&](FKey Key){Inject(Key,false);};
    auto Tap=[&](FKey Key){Down(Key);Up(Key);};
    if(Stage>=20&&Stage<50)
    {
        const int Trial=(Stage-20)/3;
        switch((Stage-20)%3)
        {
            case 0:
                if(Elapsed<.45f)break;
                Ch->SetActorLocation(FVector(-1130,986,92),false,nullptr,ETeleportType::TeleportPhysics);
                M->StopMovementImmediately();Ch->ResetCamera();SetControlRotation(FRotator::ZeroRotator);
                Down(EKeys::W);if(Trial<7)Tap(EKeys::CapsLock);Advance();break;
            case 1:
                if(Elapsed>1.18f+.071f*Trial)
                {
                    Up(EKeys::W);if(Trial<7)Tap(EKeys::CapsLock);Advance();
                }
                break;
            case 2:
                if(Elapsed>.9f)
                {
                    Require(Vel.Size2D()<1&&M->IsMovingOnGround()&&Feet.X>-830,FString::Printf(TEXT("staggered stop %d"),Trial));
                    Advance();
                }
                break;
        }
        return;
    }
    switch(Stage)
    {
        case 1:if(Elapsed>.51f){Down(EKeys::W);Advance();}break;
        case 2:if(Elapsed>2.12f)
        {
            Require(Vel.X>294&&Vel.X<306,TEXT("normal running speed from rest"));
            Tap(EKeys::CapsLock);Advance();
        }break;
        case 3:if(Elapsed>1.82f)
        {
            Require(Vel.X>535&&Ch->Sprinting(),TEXT("sprint remains distinct"));
            Up(EKeys::W);Tap(EKeys::CapsLock);Advance();
        }break;
        case 4:if(Elapsed>.95f)
        {
            Require(Vel.Size2D()<1,TEXT("braked to standing"));
            ProbeOrigin=Feet;Advance();
        }break;
        case 5:
            SetControlRotation(FRotator(0,118*FMath::SmoothStep(0.f,.79f,Elapsed),0));
            if(Elapsed>.87f)Advance();
            break;
        case 6:if(Elapsed>.63f)
        {
            Require(FVector::Dist2D(Feet,ProbeOrigin)<1,TEXT("pivot does not drag collision root"));
            Down(EKeys::LeftAlt);Down(EKeys::D);Down(EKeys::E);Advance();
        }break;
        case 7:if(Elapsed>.62f){Tap(EKeys::LeftShift);Advance();}break;
        case 8:if(Elapsed>.56f)
        {
            Require(Ch->Stance==ERidgeStance::Low&&Ch->Reach==1&&Ch->Pose.Reach>.98f,TEXT("cross-step survives Shift"));
            Up(EKeys::E);Up(EKeys::D);Up(EKeys::LeftAlt);Tap(EKeys::LeftShift);Advance();
        }break;
        case 9:if(Elapsed>.65f)
        {
            Require(Ch->Reach==0&&FMath::Abs(Ch->Pose.Reach)<.01f,TEXT("step recovers before jumping"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStops")))
            {Down(EKeys::LeftAlt);Down(EKeys::A);Advance(14);}
            else {Tap(EKeys::SpaceBar);Advance();}
        }break;
        case 14:if(Elapsed>.23f)
        {
            Require(Ch->Reach<0&&Ch->Pose.Reach<-.15f,TEXT("opposite step begins before interruption"));
            Up(EKeys::A);Up(EKeys::LeftAlt);Advance();
        }break;
        case 15:if(Elapsed>.63f)
        {
            Require(Ch->Reach==0&&Ch->Pose.Ankle[0].Y> -19,TEXT("interrupted step returns to stance"));
            Down(EKeys::LeftAlt);Down(EKeys::A);Advance();
        }break;
        case 16:if(Elapsed>.66f)
        {
            Require(Ch->Reach<0&&Ch->Pose.Ankle[0].Y< -72,TEXT("left cross-step reaches full width"));
            Up(EKeys::A);Up(EKeys::LeftAlt);Down(EKeys::W);Advance();
        }break;
        case 17:if(Elapsed>.36f){Up(EKeys::W);Advance();}break;
        case 18:if(Elapsed>.75f)
        {
            Require(Ch->Reach==0&&Vel.Size2D()<1,TEXT("moving from a wide step comes to rest"));
            Tap(EKeys::SpaceBar);Advance(10);
        }break;
        case 10:
            MaxZ=FMath::Max(MaxZ,float(Feet.Z));
            if(Elapsed>1.21f)
            {
                Require(MaxZ>54&&M->IsMovingOnGround(),TEXT("jump to grounded recovery"));
                SetControlRotation(FRotator::ZeroRotator);Tap(EKeys::F3);Advance();
            }break;
        case 11:if(Elapsed>.64f){Down(EKeys::W);Down(EKeys::SpaceBar);Advance();}break;
        case 12:
            if(Ch->Transit.IsClimb())bObserved=true;
            if(Elapsed>1.8f&&bObserved&&!Ch->Transit.IsBusy())
            {
                Up(EKeys::W);Up(EKeys::SpaceBar);Advance();
            }
            else if(Elapsed>4){Require(false,TEXT("climb sequence"));EndBench();}
            break;
        case 13:if(Elapsed>.83f)
        {
            Require((Ch->Record()->LaneBits&2)!=0,TEXT("real climb, lane 02"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStops")))Advance(20);else Advance(50);
        }break;
        case 50:
        {
            FString Folder=FPaths::ProjectSavedDir()/TEXT("RidgeTests"),Group;
            if(FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group))
            {
                for(TCHAR Letter:Group)if(!FChar::IsAlnum(Letter)&&Letter!='-'&&Letter!='_'){Require(false,TEXT("invalid proof group"));EndBench();return;}
                Folder/=Group.Left(48);
            }
            const auto File=Folder/TEXT("stride.csv");
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
            Require(FFileHelper::SaveStringToFile(StrideData,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("saved post-evaluation bone metrics"));
            EndBench();break;
        }
        default:break;
    }
}
#endif
