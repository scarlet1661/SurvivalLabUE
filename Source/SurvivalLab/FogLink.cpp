#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "FogStorage.h"

#include "FogStockModels.h"
#include "Sound/SoundWave.h"

FName FogStore::HandlingSound(int32 Id)
{
    if(Id<0||Id>=Kinds)return NAME_None;
    if(IsGear(Id))
    {
        switch(SlotOf(Id))
        {
        case Pack:case Vest:case Rig:case Mask:return TEXT("webbing");
        case Headset:return TEXT("module");
        default:return TEXT("hardcase");
        }
    }
    if(IsMag(Id)||Id==Belt)return TEXT("bundle");
    if(IsBox(Id))return TEXT("loose");
    if(Id==Water)return TEXT("slosh");
    if(Id==Patch)return TEXT("foil");
    if(Id==Mail||Id==7)return TEXT("hardcase");
    if(IsPart(Id))return Id==Cloth?TEXT("webbing"):Id==Clasps?TEXT("loose"):Id==Optics?TEXT("glass"):TEXT("module");
    if(Id==1)return TEXT("paper");
    if(Id==0)return TEXT("webbing");
    if(Id==3||Id==5||Id==6)return TEXT("glass");
    return TEXT("module");
}

void ARidgeCharacter::ItemCue(int32 Kind,bool SetDown)const
{
    const FName Key=FogStore::HandlingSound(Kind);
    if(Key.IsNone())return;
    const float Weight=FMath::Min(FogStore::Mass(Kind)*.035f,.15f);
    const float Gain=Kind==FogStore::Water?.76f:1.f;
    Cue(Key,(SetDown?.242f:.145f)*Gain,(SetDown?.96f:1.08f)-Weight);
}

void ARidgeCharacter::GearCue(int32 PreviousAppearance)const
{
    int Changed=0;
    bool TakingOff=true;
    for(int I=0;I<FogStore::Slots;++I)
    {
        const int Bits=7<<(3*I);
        if(!((PreviousAppearance^WornCode)&Bits))continue;
        Changed|=1<<I;
        if(WornCode&Bits)TakingOff=false;
    }
    // Multiple simultaneous changes play as one handling gesture.
    constexpr int Fabrics=(1<<FogStore::Rig)|(1<<FogStore::Vest)|(1<<FogStore::Pack)|(1<<FogStore::Mask);
    if(!Changed)Cue(TEXT("place"),.20f);
    else if(TakingOff)Cue(TEXT("loosen"),.235f);
    else if(Changed&Fabrics)Cue(TEXT("fasten"),.28f);
    else Cue(TEXT("clasp"),.255f);
}

// Independent skinned pieces share the moving pose of their wearer. The
// training body and the independent medical mannequin keep their own outfits.
void ARidgeCharacter::Dress(int32 Code,bool Preview)
{
    if(bMannequin||GetNetMode()!=NM_Standalone||!BodyAsset||(WornMask!=-2&&WornCode==Code&&Preview==bFitting))return;
    const bool Training=Code<0;
    if(!Training&&!Sounds.Contains(TEXT("fasten")))
        for(const auto* Key:{TEXT("fasten"),TEXT("loosen"),TEXT("clasp"),TEXT("place"),
            TEXT("webbing"),TEXT("hardcase"),TEXT("foil"),TEXT("glass"),TEXT("slosh"),TEXT("bundle"),TEXT("paper"),TEXT("loose"),TEXT("module")})
        {
            auto* Clip=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Line/S_%s.S_%s"),Key,Key));
            if(ensure(Clip))Sounds.Add(Key,Clip);
        }
    const auto Tier=[Code](int I){int Q=Code<0?0:(Code>>(3*I))&7;return Q==4?-1:Q;};
    bFitting=Preview&&!Training;
    bPreviewPrimary=bFitting&&Tier(FogStore::Primary)!=0;
    bWearingPack=Tier(FogStore::Pack)!=0;
    if(!IsSilver())
    {
        if(!Training&&!PatrolMesh)
            PatrolMesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Trail/SK_PatrolBase.SK_PatrolBase"));
        USkeletalMesh* Base=GetClass()->GetDefaultObject<ARidgeCharacter>()->BodyAsset;
        USkeletalMesh* Look=Training?Base:PatrolMesh.Get();
        if(!ensure(Look&&Base&&Look->GetSkeleton()==Base->GetSkeleton()))return;
        if(BodyAsset!=Look){BodyAsset=Look;BindAppearance();}
    }
    if(!Training)BindFieldProp();
    if(LinkProp&&Tier(0))
    {
        const auto* Name=Dispatch::Names[FogStore::OutfitModel(0,Tier(0))];
        auto* WearableAsset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
        if(!ensure(WearableAsset))return;
        LinkProp->SetStaticMesh(WearableAsset);
    }
    WornMask=0;
    if(Tier(0))WornMask=1;
    Wearables.SetNum(FogStore::Slots);
    for(int Slot=1;Slot<FogStore::Slots;++Slot)
    {
        auto& Layer=Wearables[Slot];
        const int Quality=Tier(Slot);
        if(!Quality)
        {
            if(Layer){Layer->DestroyComponent();Layer=nullptr;}
            continue;
        }
        const auto* Name=Dispatch::Names[FogStore::OutfitModel(Slot,Quality)];
        auto* WearableAsset=LoadObject<USkeletalMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Trail/SK_%s.SK_%s"),Name,Name));
        if(!ensure(WearableAsset&&WearableAsset->GetSkeleton()==BodyAsset->GetSkeleton())){WornMask=-2;return;}
        if(!Layer)
        {
            Layer=NewObject<USkeletalMeshComponent>(this);
            Layer->SetupAttachment(GetMesh());
            Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Layer->SetGenerateOverlapEvents(false);
            Layer->SetCanEverAffectNavigation(false);
            Layer->bUseAttachParentBound=true;
            Layer->SetSkeletalMesh(WearableAsset);
            Layer->SetLeaderPoseComponent(GetMesh());
            Layer->RegisterComponent();
        }
        else
        {
            if(Layer->GetSkeletalMeshAsset()!=WearableAsset)Layer->SetSkeletalMesh(WearableAsset);
            Layer->SetLeaderPoseComponent(GetMesh(),true);
        }
        WornMask|=1<<Slot;
    }
    WornCode=Code;
    if(Training)WornMask=-1;
    if(bFitting||Training)
    {
        UpdatePose(.001f);
        if(bFitting)Pose.FittingPose(bPreviewPrimary,bWearingPack);
        else {Pose.Carry=float(Pack()&&Pack()->bScanner);Pose.bPack=GetWorld()->GetMapName().EndsWith(TEXT("Ridge06"));}
        GetMesh()->TickAnimation(0,false);GetMesh()->RefreshBoneTransforms();
    }
    RefreshFieldProp();
}

// All views sample the same moving cosmetic mesh.
void ARidgeCharacter::BindFieldProp()
{
    if(LinkProp||bMannequin||(!bFieldRunner&&!bFitting)||GetNetMode()==NM_DedicatedServer)return;
    auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_LineLink.SM_LineLink"));
    if(!Shape)
    {
        UE_LOG(LogTemp,Error,TEXT("Field prop mesh unavailable"));
        return;
    }
    LinkProp=NewObject<UStaticMeshComponent>(this,TEXT("LineLink"));
    LinkProp->SetupAttachment(GetRootComponent());
    LinkProp->SetMobility(EComponentMobility::Movable);
    LinkProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LinkProp->SetGenerateOverlapEvents(false);
    LinkProp->SetCanEverAffectNavigation(false);
    LinkProp->SetStaticMesh(Shape);
    LinkProp->SetVisibility(false);
    LinkProp->RegisterComponent();
    GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
        FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ARidgeCharacter::RefreshFieldProp));
}

void ARidgeCharacter::RefreshFieldProp()
{
    if(!LinkProp||!GetMesh()||IsActorBeingDestroyed())return;
    const auto* Bag=Pack();
    const bool Visible=(bPreviewPrimary||(bFieldRunner&&Bag&&Bag->bScanner&&Bag->Pieces(ERidgeItem::Scanner)>0))&&!Transit.IsClimb()&&!IsHidden();
    if(Visible!=LinkProp->IsVisible())LinkProp->SetVisibility(Visible);
    if(!Visible)return;
    LinkProp->SetWorldTransform(Pose.AccessoryTransform(GetMesh(),GetActorQuat()));
}

FTransform FRidgePose::AccessoryTransform(const USkeletalMeshComponent* Body,const FQuat& Orientation)const
{
    const bool LeftHand=HandSide<0;
    const auto NearWrist=Body->GetSocketLocation(LeftHand?TEXT("Hand_L"):TEXT("Hand_R"));
    FVector Wrist=NearWrist;
    if(SwitchHands>0)
    {
        const auto OldWrist=Body->GetSocketLocation(LeftHand?TEXT("Hand_R"):TEXT("Hand_L"));
        Wrist=FMath::Lerp(NearWrist,OldWrist,FMath::SmoothStep(0.f,1.f,SwitchHands));
    }
    const FQuat Q=Orientation*LinkRotation.Quaternion();
    return FTransform(Q,Wrist+Q.RotateVector(FVector(5.4,-1.45*GripSide(),-4.4)));
}
FVector ARidgeCharacter::SignalPoint()const
{
    check(LinkProp);
    // Same local space as the end marker in the authored prop.
    return LinkProp->GetComponentTransform().TransformPosition(FVector(32,0,8));
}
