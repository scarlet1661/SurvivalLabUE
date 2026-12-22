#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

bool ARidgeCharacter::AttachKnife()
{
    auto* Body=GetMesh();
    if(!Body||!Body->GetSkinnedAsset())return false;
    const float Side=Pose.HandSide;
    const FName Hand=Side>0?TEXT("Hand_R"):TEXT("Hand_L");
    const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
    const int32 Joint=Ref.FindBoneIndex(Hand);
    if(Joint<0)return false;
    FTransform Bind=FTransform::Identity;
    for(int32 I=Joint;I>=0;I=Ref.GetParentIndex(I))Bind*=Ref.GetRefBonePose()[I];
    if(!KnifeProp)
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_DockKnife.SM_DockKnife"));
        if(!Shape)return false;
        KnifeProp=NewObject<UStaticMeshComponent>(this);
        KnifeProp->SetMobility(EComponentMobility::Movable);
        KnifeProp->SetStaticMesh(Shape);
        KnifeProp->SetVisibility(false);
        KnifeProp->SetHiddenInSceneCapture(true);
        KnifeProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        KnifeProp->SetGenerateOverlapEvents(false);
        KnifeProp->SetCanEverAffectNavigation(false);
        KnifeProp->SetupAttachment(Body,Hand);
        KnifeProp->RegisterComponent();
    }
    else if(!KnifeProp->AttachToComponent(Body,FAttachmentTransformRules::KeepRelativeTransform,Hand))return false;
    KnifeProp->SetRelativeTransform(FRidgePose::KnifeGrip(Side).GetRelativeTransform(Bind));
    return true;
}

void ARidgeCharacter::StowKnife()
{
    if(!HandlingKnife())return;
    bKnifeOut=bReturnFromKnife=false;
    Pose.Blade=Pose.Sling=0.f;
    Pose.BladeSwing=-1.f;
    if(KnifeProp)KnifeProp->SetVisibility(false);
}

bool AFogRun::KnifeReady(int32 Id)const
{
    if(!R().Runners.IsValidIndex(Id))return false;
    const auto& W=R().Runners[Id];
    const auto* Ch=W.Body.Get();
    return Ch&&W.IsActive()&&W.Activity==EFogActivity::None&&W.RushUntil<=R().Elapsed&&
        !Ch->Transit.IsBusy()&&!Ch->bHauling&&Ch->GetCharacterMovement()->IsMovingOnGround()&&
        W.Condition.Sim.S.Abilities().bWeapon&&Ch->Pose.ReloadPhase<0.f&&Ch->Pose.DrawPhase<0.f&&
        Ch->Pose.PackStyle<0&&Ch->Pose.CastTop<=0.f&&Ch->Pose.SwitchHands<=0.f;
}

void AFogRun::ToggleKnife(int32 Id)
{
    if(!R().Runners.IsValidIndex(Id))return;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    if(!Ch||Ch->Pose.BladeSwing>=0.f)return;
    if(Ch->bKnifeOut)
    {
        Ch->bKnifeOut=false;
        Ch->bReturnFromKnife=true;
        Ch->Cue(TEXT("button"),.11f,.83f);
        return;
    }
    if(!KnifeReady(Id)||Ch->HandlingKnife()||(Ch->Pose.Sling>0.f&&!Ch->UsingSidearm()))return;
    if(!Ch->AttachKnife())
    {
        Notify(Id,TEXT("工具刀模型未就绪"));
        return;
    }
    if(Ch->bSideOut)ToggleSidearm(Id);
    Ch->bKnifeOut=true;
    W.CountView.Stop();
    if(!Id)Local->SyncFieldAim();
    Ch->Cue(TEXT("button"),.13f,1.23f);
}

void AFogRun::SwingKnife(int32 Id)
{
    constexpr float Cost=8.f;
    if(!KnifeReady(Id)||!LaneClear())return;
    auto* Ch=R().Runners[Id].Body.Get();
    if(!Ch->bKnifeOut||Ch->Pose.Blade<1.f||Ch->Pose.BladeSwing>=0.f||
        Ch->bFreeLook||Ch->GetVelocity().Size2D()>400.||Ch->Vitals->Status.Stamina<Cost)return;
    Ch->Vitals->Status.Stamina-=Cost;
    Ch->Vitals->bExhausted=Ch->Vitals->Status.Stamina<.1f;
    Ch->Pose.BladeSwing=0.f;
}

void AFogRun::TickKnife(float Dt,int32 Id)
{
    auto* Ch=R().Runners[Id].Body.Get();
    if(!Ch||!Ch->HandlingKnife())return;
    if(!KnifeReady(Id))
    {
        Ch->StowKnife();
        return;
    }
    if(Ch->bReturnFromKnife&&Ch->Pose.Blade<=0.f&&Ch->Pose.Sling<=0.f)
    {
        Ch->bReturnFromKnife=false;
        if(!Id)Local->SyncFieldAim();
        return;
    }
    float& Phase=Ch->Pose.BladeSwing;
    if(Phase<0.f)return;
    constexpr float Contact=.42f;
    const float Before=Phase;
    Phase+=Dt/.56f;
    if(Before<Contact&&Phase>=Contact&&(Id||Local->Page==EFogPage::Field)&&LaneClear()&&!Ch->bFreeLook)
        KnifeContact(Id);
    if(Phase>=1.f)Phase=-1.f;
}

void AFogRun::KnifeContact(int32 Id)
{
    const auto* Ch=R().Runners[Id].Body.Get();
    const FVector Along=Ch->AimHeading().Vector();
    const FVector Start=Ch->FieldEye()-FVector(0,0,12);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogKnifeContact),false,Ch);
    FHitResult Hit;
    // Resolve only the first solid object. Moving the camera around cover or
    // touching a target behind a solid prop must not bypass the obstruction.
    if(!GetWorld()->SweepSingleByChannel(Hit,Start,Start+82.*Along,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeSphere(7.f),Query)||Hit.bStartPenetrating)return;
    if(Sighting()){StrikePlate(Hit);return;}
    for(const auto& Rival:R().Runners)
    {
        if(Rival.Id==Id||!Rival.IsActive()||Rival.Body.Get()!=Hit.GetActor())continue;
        Query.AddIgnoredActor(Rival.Body.Get());
        if(GetWorld()->LineTraceTestByChannel(Ch->GetActorLocation(),Hit.ImpactPoint,ECC_Visibility,Query))return;
        int32 Site=INDEX_NONE;
        const auto Zone=FogStore::Region(Rival.Body.Get(),Hit.ImpactPoint,Along,&Site);
        SignalCue(Rival,TEXT("impact"),.35f,.84f);
        Tag(Rival.Id,Id,Zone,Fog::KnifeHit,0,INDEX_NONE,Site);
        return;
    }
}
