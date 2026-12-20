#include "RidgeCharacter.h"
#include "RidgeShortHold.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"

namespace
{
    FTransform RefJoint(USkeletalMeshComponent& Body,FName Key)
    {
        const auto& Ref=Body.GetSkinnedAsset()->GetRefSkeleton();
        FTransform Bind;
        for(int32 I=Ref.FindBoneIndex(Key);I>=0;I=Ref.GetParentIndex(I))Bind*=Ref.GetRefBonePose()[I];
        return Bind;
    }

    template<typename T>
    T* WearableMesh(ARidgeCharacter& Owner,T* Mesh,USceneComponent* Parent,FName Joint=NAME_None)
    {
        if(!Mesh)
        {
            Mesh=NewObject<T>(&Owner);
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetupAttachment(Parent,Joint);
            Mesh->RegisterComponent();
        }
        Mesh->SetVisibility(true);
        return Mesh;
    }
}

void ARidgeCharacter::HolsterSidearm()
{
    bSideOut=false;
    Pose.SideDraw=0.f;Pose.PistolReload=-1.f;Pose.PistolLeft=0.f;
    PlaceSidearm();
}

void ARidgeCharacter::FitSidearm(int32 Tier,bool HasMagazine)
{
    auto* Body=GetMesh();
    if(bMannequin||GetNetMode()==NM_DedicatedServer||!Body||!Body->GetSkinnedAsset())return;
    bSideMag=HasMagazine;
    if(Tier==Pose.Pistol&&(!Tier||(SideFrame&&SideFrame->GetStaticMesh())))
    {
        PlaceSidearm();
        return;
    }
    if(Tier<=0||Tier>2)
    {
        Pose.Pistol=0;
        HolsterSidearm();
        if(HipShell)HipShell->SetVisibility(false);
        if(HipBelt)HipBelt->SetVisibility(false);
        if(SideFrame)SideFrame->SetVisibility(false,true);
        return;
    }
    const FString Model=Tier==1?TEXT("BellShort32"):TEXT("PierShort32");
    auto Part=[&](const TCHAR* Slot)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Holster32/SM_%s_%s"),*Model,Slot));
    };
    auto* Frame=Part(TEXT("Frame"));
    auto* Slide=Part(TEXT("Slide"));
    auto* Base=Part(TEXT("Base"));
    auto* Belt=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Belt38/SK_BeltHanger38"));
    auto* Shell=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Holster32/SK_BeltHolster"));
    if(!Frame||!Slide||!Base||!Belt||!Shell)
    {
        UE_LOG(LogTemp,Error,TEXT("Missing wearable pistol parts for %s"),*Model);
        FitSidearm(0,false);
        return;
    }
    Pose.Pistol=Tier;
    HipBelt=WearableMesh(*this,HipBelt.Get(),Body);
    HipBelt->SetSkeletalMesh(Belt);
    HipBelt->SetLeaderPoseComponent(Body);
    // The shell is rigid in ref space. Offset it exactly once at the pelvis.
    HipShell=WearableMesh(*this,HipShell.Get(),Body,TEXT("Pelvis"));
    HipShell->SetSkeletalMesh(Shell);
    const FTransform ShellPose(FRotator(-34.621,27.692,20.505),FVector(-36.644,-49.354,12.145));
    HipShell->SetRelativeTransform(ShellPose.GetRelativeTransform(RefJoint(*Body,TEXT("Pelvis"))));
    SideFrame=WearableMesh(*this,SideFrame.Get(),Body);
    SideFrame->SetStaticMesh(Frame);
    SideSlide=WearableMesh(*this,SideSlide.Get(),SideFrame);
    SideSlide->SetStaticMesh(Slide);
    SideBase=WearableMesh(*this,SideBase.Get(),SideFrame);
    SideBase->SetStaticMesh(Base);
    SideFrame->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    HolsterSidearm();
}

void ARidgeCharacter::PlaceSidearm(bool Moved)
{
    if(!Pose.Pistol||!SideFrame)return;
    auto* Body=GetMesh();
    const bool Hand=Pose.SideDraw>.18f;
    const FName Joint=Hand?(Pose.HandSide>0?TEXT("Hand_R"):TEXT("Hand_L")):TEXT("Pelvis");
    const bool Changed=SideFrame->GetAttachParent()!=Body||SideFrame->GetAttachSocketName()!=Joint;
    if(Changed)
    {
        SideFrame->AttachToComponent(Body,FAttachmentTransformRules::KeepRelativeTransform,Joint);
        if(!Hand)SideFrame->SetRelativeTransform(FRidgePose::HipSeat().GetRelativeTransform(RefJoint(*Body,Joint)));
    }
    if(Hand&&(Changed||Moved))
    {
        const auto Offset=RidgeShortHold::WristOffset(Pose.HandSide,Pose.PistolLeft);
        const auto Desired=Offset.Inverse()*FRidgePose::SideGrip(Pose.HandSide);
        SideFrame->SetRelativeTransform(Desired.GetRelativeTransform(RefJoint(*Body,Joint)));
    }
    const float Fire=FMath::Clamp(float(Clock()-LastFieldSend)/.107f,0.f,1.f);
    const float Load=Pose.PistolReload;
    const float Action=Hand?FMath::Max(FMath::Sin(PI*Fire),FMath::Clamp(1.f-FMath::Abs(Load-.82f)*11.f,0.f,1.f)):0.f;
    SideSlide->SetRelativeLocation(FVector(-(Pose.Pistol==2?2.6:2.4)*Action,0,0));
    const bool Seated=bSideMag&&!(Hand&&Load>=RidgeShortHold::Release&&Load<RidgeShortHold::Seat);
    if(SideBase->IsVisible()!=Seated)SideBase->SetVisibility(Seated);
}
