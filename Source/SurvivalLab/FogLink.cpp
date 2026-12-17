#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "FogStorage.h"

#include "FogStockModels.h"
#include "Sound/SoundWave.h"

// The root and every overlay share authored coordinates. Keep the base mesh
// stable when a single slot changes. Code is four two-bit cosmetic indices.
void Dispatch::StyleLayers(UStaticMeshComponent* Parent,int Code,
    TArray<TObjectPtr<UStaticMeshComponent>>& Layers,bool Exhibit)
{
    if(!Parent||!Code)
    {
        for(auto& P:Layers)if(IsValid(P))P->DestroyComponent();
        Layers.Reset();
        return;
    }
    Layers.SetNum(FogStore::Mounts);
    for(int I=0;I<Layers.Num();++I)
    {
        auto& Unit=Layers[I];
        const int K=FogStore::Fitting(I,(Code>>(2*I))&3);
        if(K<0)
        {
            if(IsValid(Unit))Unit->DestroyComponent();
            Unit=nullptr;continue;
        }
        const auto* Name=Names[FogStore::Model(K)];
        if(IsValid(Unit)&&Unit->GetAttachParent()==Parent&&Unit->GetStaticMesh()&&
           Unit->GetStaticMesh()->GetFName()==FName(*(FString(TEXT("SM_"))+Name)))continue;
        auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
        if(!ensure(Shape))continue;
        if(IsValid(Unit)&&Unit->GetAttachParent()!=Parent){Unit->DestroyComponent();Unit=nullptr;}
        if(!IsValid(Unit))
        {
            Unit=NewObject<UStaticMeshComponent>(Parent->GetOwner());
            Unit->SetupAttachment(Parent);
            Unit->SetMobility(EComponentMobility::Movable);
            Unit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Unit->SetGenerateOverlapEvents(false);
            Unit->SetCanEverAffectNavigation(false);
            Unit->SetVisibility(Parent->IsVisible());
            if(Exhibit)
            {
                Unit->SetVisibleInSceneCaptureOnly(true);
                Unit->SetLightingChannels(false,true,false);
                Unit->SetCastShadow(false);
            }
            Unit->SetStaticMesh(Shape);
            Unit->RegisterComponent();
        }
        else Unit->SetStaticMesh(Shape);
    }
}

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
    if(IsLens(Id))return TEXT("glass");
    if(IsPlate(Id))return TEXT("hardcase");
    if(IsMag(Id)||Id==Belt)return TEXT("bundle");
    if(IsBox(Id))return TEXT("loose");
    if(Id==Water||Id==CareSpirit)return TEXT("slosh");
    if(Id==CareBrace||Id==CareGauze)return TEXT("webbing");
    if(Id==CareAntibiotic||Id==CareTonic)return TEXT("glass");
    if(Id==CareTobacco)return TEXT("paper");
    if(IsCare(Id))return TEXT("foil");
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

// The second carried object follows the same chest bone as the pack. Both
// real and display actors use this local transform, including while prone.
void ARidgeCharacter::DressOutfit(const FFogEquipment& Outfit,bool Preview,int32 OtherSupply)
{
    const auto Scores=FogStore::Balance(Outfit.Rank[0],Outfit.Details[0]);
    FieldMotionScale=Scores.Control?100.f/Scores.Control:1.f;
    FieldRaiseScale=Scores.Focus?100.f/Scores.Focus:1.f;
    Dress(Outfit.Appearance(),Preview);
    using namespace FogStore;
    LayerStamp=(Outfit.Rank[0]>0?Outfit.Details[0].LayerCode():0)|
        ((Outfit.Rank[OtherPrimary]>0?Outfit.Details[OtherPrimary].LayerCode():0)<<8);
    Dispatch::StyleLayers(LinkProp,LayerStamp&255,HeldLayers,false);
    const int Tier=Outfit.Rank[OtherPrimary];
    const auto& Variant=Outfit.Details[OtherPrimary];
    const int Model=Tier?OutfitModel(Primary,Tier,Variant.Mod,Variant.Sight):INDEX_NONE;
    const int Sleeve=Tier?MagazineStyle(OtherSupply):INDEX_NONE;
    if(bMannequin||!GetMesh()||!BodyAsset||GetNetMode()==NM_DedicatedServer)return;
    if(Model<0)
    {
        ClearSlung();
        return;
    }
    const auto* Asset=Dispatch::Names[Model];
    if(!Slung||SlungModel!=Model)
    {
        auto* Part=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Asset,Asset));
        if(!ensure(Part))return;
        if(!Slung)
        {
            Slung=NewObject<UStaticMeshComponent>(this);
            Slung->SetupAttachment(GetMesh(),TEXT("Chest"));
            Slung->SetMobility(EComponentMobility::Movable);
            Slung->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Slung->SetGenerateOverlapEvents(false);
            Slung->SetCanEverAffectNavigation(false);
            Slung->RegisterComponent();
        }
        Slung->SetStaticMesh(Part);
    }
    const auto& Ref=BodyAsset->GetRefSkeleton();
    FQuat Rest=FQuat::Identity;
    const int Chest=Ref.FindBoneIndex(TEXT("Chest"));
    for(int I=Chest;I>=0;I=Ref.GetParentIndex(I))Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
    const bool HasBackpack=Outfit.Rank[FogStore::Pack]!=0;
    const FVector Offset=HasBackpack?FVector(-22.8,17.3,-5.1):FVector(-15.,10.,-5.);
    Slung->SetRelativeTransform(FTransform(Rest.Inverse()*FRotator(-80.f,HasBackpack?-90.f:90.f,89.f).Quaternion(),Rest.UnrotateVector(Offset)));
    if(MagazineModels.IsValidIndex(Sleeve))
    {
        if(!SlungMagazine)
        {
            SlungMagazine=NewObject<UStaticMeshComponent>(this);
            SlungMagazine->SetupAttachment(Slung);
            SlungMagazine->SetMobility(EComponentMobility::Movable);
            SlungMagazine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            SlungMagazine->SetGenerateOverlapEvents(false);
            SlungMagazine->SetCanEverAffectNavigation(false);
            SlungMagazine->SetRelativeLocation(FRidgePose::MagazineHome());
            SlungMagazine->RegisterComponent();
        }
        SlungMagazine->SetStaticMesh(MagazineModels[Sleeve]);
    }
    else if(SlungMagazine){SlungMagazine->DestroyComponent();SlungMagazine=nullptr;}
    Dispatch::StyleLayers(Slung,LayerStamp>>8,OtherLayers,false);
    SlungModel=Model;SlungLoad=Sleeve;
}

void ARidgeCharacter::ClearSlung()
{
    Dispatch::StyleLayers(nullptr,0,OtherLayers,false);
    if(SlungMagazine){SlungMagazine->DestroyComponent();SlungMagazine=nullptr;}
    if(Slung){Slung->DestroyComponent();Slung=nullptr;}
    SlungModel=SlungLoad=INDEX_NONE;
}

// Independent skinned pieces share the moving pose of their wearer. The
// training body and the independent medical mannequin keep their own outfits.
void ARidgeCharacter::Dress(int32 Code,bool Preview)
{
    if(bMannequin||GetNetMode()!=NM_Standalone||!BodyAsset||(WornMask!=-2&&WornCode==Code&&Preview==bFitting))return;
    const bool Training=Code<0;
    if(Training)
    {
        ClearSlung();LayerStamp=0;
        Dispatch::StyleLayers(nullptr,0,HeldLayers,false);
        FieldMotionScale=FieldRaiseScale=1.f;FieldFatigue=0;
    }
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
        const auto* Name=Dispatch::Names[FogStore::OutfitModel(0,Tier(0),(Code>>24)&3,(Code>>26)&3)];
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
    RefreshShadowPose();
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
    for(const auto* Id:{TEXT("Magazine"),TEXT("MagazineBlue"),TEXT("MagazineRed"),TEXT("LongCase"),TEXT("LongCaseBlue"),TEXT("LongCaseRed")})
    {
        auto* Art=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Id,Id));
        if(!ensureMsgf(Art,TEXT("Missing display model %s"),Id))return;
        MagazineModels.Add(Art);
    }
    MagazineProp=NewObject<UStaticMeshComponent>(this,TEXT("FieldMagazine"));
    MagazineProp->SetupAttachment(GetRootComponent());
    MagazineProp->SetMobility(EComponentMobility::Movable);
    MagazineProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MagazineProp->SetGenerateOverlapEvents(false);
    MagazineProp->SetCanEverAffectNavigation(false);
    MagazineProp->SetStaticMesh(MagazineModels[0]);
    MagazineProp->SetVisibility(false);
    MagazineProp->RegisterComponent();
    GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
        FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ARidgeCharacter::RefreshFieldProp));
}

void ARidgeCharacter::RefreshFieldProp()
{
    if(!LinkProp||!GetMesh()||IsActorBeingDestroyed())return;
    const auto* Bag=Pack();
    const bool Visible=(bPreviewPrimary||(bFieldRunner&&Bag&&Bag->bScanner&&Bag->Pieces(ERidgeItem::Scanner)>0))&&!Transit.IsClimb()&&!IsHidden();
    if(Visible!=LinkProp->IsVisible())LinkProp->SetVisibility(Visible,true);
    const int Style=bPreviewPrimary?0:Pose.ReloadPhase>=.50f?IncomingMagazine:WornMagazine;
    const bool Show=Visible&&MagazineModels.IsValidIndex(Style);
    if(MagazineProp&&Show!=MagazineProp->IsVisible())MagazineProp->SetVisibility(Show);
    if(!Visible)return;
    const FTransform Frame=Pose.AccessoryTransform(GetMesh(),GetActorQuat());
    LinkProp->SetWorldTransform(Frame);
    if(Show&&MagazineProp)
    {
        if(MagazineProp->GetStaticMesh()!=MagazineModels[Style])MagazineProp->SetStaticMesh(MagazineModels[Style]);
        MagazineProp->SetWorldTransform(Pose.MagazineTransform(GetMesh(),Frame));
    }
}

FTransform FRidgePose::MagazineTransform(const USkeletalMeshComponent* Body,const FTransform& Frame)const
{
    FTransform Item=MagazineMotion()*Frame;
    // Both the world and the inventory use the same solved wrist, even mid-action.
    const float Weight=CarryWeight();
    if(Weight>0)
    {
        const auto OffHand=Body->GetSocketLocation(HandSide>0?TEXT("Hand_L"):TEXT("Hand_R"));
        const FVector Held=OffHand-Item.GetRotation().RotateVector(MagazinePalm());
        Item.SetLocation(FMath::Lerp(Item.GetLocation(),Held,Weight));
    }
    return Item;
}

FTransform FRidgePose::MagazineMotion()const
{
    if(ReloadPhase<=.22f||ReloadPhase>=.79f)return FTransform(MagazineHome());
    const float Drop=FMath::SmoothStep(.22f,.36f,ReloadPhase)-FMath::SmoothStep(.665f,.79f,ReloadPhase);
    const float ItemReach=FMath::SmoothStep(.30f,.49f,ReloadPhase)-FMath::SmoothStep(.525f,.711f,ReloadPhase);
    const float ItemArc=FMath::Sin(FMath::Clamp((ReloadPhase-.22f)/.57f,0.f,1.f)*2*PI)*ItemReach;
    const auto ItemTurn=FRotator(-23.f*ItemReach+8.f*ItemArc,HandSide*(16.f*ItemReach-9.f*ItemArc),HandSide*(-18.f*ItemReach));
    const auto Sweep=FVector(-4.8f*ItemReach+2.3f*ItemArc,-HandSide*(7.5f*ItemReach+1.65f*ItemArc),-9.6f*Drop-9.2f*ItemReach);
    return FTransform(ItemTurn,MagazineHome()+Sweep);
}

FTransform FRidgePose::AccessoryTransform(const USkeletalMeshComponent* Body,const FQuat& Orientation)const
{
    const bool LeftHand=HandSide<0;
    const FQuat Q=Orientation*LinkRotation.Quaternion();
    auto FromPalm=[&](int Side)
    {
        const auto Wrist=Body->GetSocketLocation(Side<0?TEXT("Hand_L"):TEXT("Hand_R"));
        return Wrist-Q.RotateVector(GripTarget(Side));
    };
    const int Active=LeftHand?-1:1;
    auto Origin=FromPalm(Active);
    if(SwitchHands>0)
        Origin=FMath::Lerp(Origin,FromPalm(-Active),FMath::SmoothStep(.33f,.67f,SwitchHands));
    return FTransform(Q,Origin);
}
FVector ARidgeCharacter::SignalPoint()const
{
    check(LinkProp);
    // Same local space as the end marker in the authored prop.
    return LinkProp->GetComponentTransform().TransformPosition(FVector(46,0,8));
}
