#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace Berth06
{
    constexpr float Asleep=2.05f;
    constexpr float Up=2.38f;
    constexpr float End=Asleep+Up;
}

void AFogCabin::BeginRest(bool Wake)
{
    auto* Ch=PC?PC->Runner():nullptr;
    if(!Ch||!Inside()||DeckShift>=0||Resting())return;
    Show(ECabinPage::Berth);
    PC->bShowMouseCursor=false;
    bAfterLoss=Wake;
    RestTime=0.f;
    CloseLook=0;
    Ch->SetPosture(ERidgeStance::Standing,false);
    // Keep the actual capsule at a proven walkable point in the aisle.
    // Only the bones enter the berth, including the shadow caster.
    const auto Mark=GetActorLocation()+Cabin06::Interact[1].Stand+
        FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.);
    Ch->SetActorLocationAndRotation(Mark,FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
    PC->SetControlRotation(FRotator(0,90,0));
    Ch->ResetCamera();
    RestStep(0.f);
}

void AFogCabin::RestStep(float Dt)
{
    const float Previous=RestTime;
    RestTime+=Dt;
    const float T=RestTime+(bAfterLoss?Berth06::Asleep:0.f);
    if(T>=Berth06::End){LeaveBerth();return;}
    auto* Ch=PC->Runner();
    auto& Anim=Ch->Pose;
    Anim.BunkSpace=GetActorTransform().GetRelativeTransform(Ch->GetMesh()->GetComponentTransform());
    const float Rising=FMath::Clamp((T-Berth06::Asleep-.44f)/1.65f,0.f,1.f);
    Anim.Recline=FMath::Clamp((T-.17f)/1.57f,0.f,1.f)-Rising;
    Anim.ShutEyes=FMath::SmoothStep(1.51f,1.83f,T)*(1.f-FMath::SmoothStep(2.18f,2.43f,T));
    if(!bAfterLoss&&Previous<.58f&&RestTime>=.58f)Ch->Cue(TEXT("fold1"),.16f,.82f);
    if(T-Dt<3.92f&&T>=3.92f)Ch->Cue(TEXT("fold2"),.17f,.97f);
}

void AFogCabin::LeaveBerth()
{
    if(!Resting())return;
    RestTime=-1.f;
    if(auto* Ch=PC->Runner())
    {
        Ch->Pose.Recline=-1.f;
        Ch->Pose.ShutEyes=0.f;
        Ch->ResetCamera();
        PC->SetControlRotation(FRotator(-5,45,0));
    }
    Show(ECabinPage::Room);
    if(!bAfterLoss)Tell(TEXT("已休息"));
    bAfterLoss=false;
}

float AFogCabin::BerthFade()const
{
    const float T=RestTime+(bAfterLoss?Berth06::Asleep:0.f);
    const float In=1.f-FMath::SmoothStep(.025f,bAfterLoss?.33f:.18f,RestTime);
    const float Sleep=FMath::SmoothStep(1.77f,2.04f,T)*(1.f-FMath::SmoothStep(2.12f,2.41f,T));
    return FMath::Max3(In,Sleep,FMath::SmoothStep(4.18f,Berth06::End,T));
}

void AFogCabin::BerthCamera(FMinimalViewInfo& Out)const
{
    const float T=FMath::SmoothStep(.02f,.93f,PC->Runner()->Pose.Recline);
    const auto Eye=FMath::Lerp(FVector(-18,112,122),FVector(-38,38,113),T);
    const auto Aim=FMath::Lerp(FVector(-90,-78,86),FVector(-101,-148,85),T);
    Out.Location=GetActorLocation()+Eye;
    Out.Rotation=(Aim-Eye).Rotation();
    Out.FOV=FMath::Lerp(83.f,65.f,T);
}
