#include "RidgeShortHold.h"
#include "RidgeCharacter.h"
#include "ClinicBody.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "FogStorage.h"
#include "FogRecord.h"

#include "FogStockModels.h"
#include "Sound/SoundWave.h"

UMaterialInterface* Dispatch::StockMask()
{
    static TWeakObjectPtr<UMaterialInterface> Cached;
    if(!Cached.IsValid())
    {
        Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_StockHidden.M_StockHidden"));
#if WITH_EDITOR
        // On-demand compilation can cache a solid gray stock in the first still.
        if(Cached.IsValid())Cached->EnsureIsComplete();
#endif
    }
    return Cached.Get();
}

// The original rear stays on the unmodified mesh, including stock thumbnails.
// Override only that section on a fitted instance. A reused prop may have a
// different set of material slots after swapping a sight or switching hands.
static void ShowStockReplacement(UStaticMeshComponent* Parent,bool bMounted)
{
    if(!Parent||(!bMounted&&!Parent->GetNumOverrideMaterials()))return;
    static const FName SlotName(TEXT("FactoryStock"));
    auto* Hidden=Dispatch::StockMask();
    if(!ensure(Hidden))return;
    const int Slot=bMounted?Parent->GetMaterialIndex(SlotName):INDEX_NONE;
    for(int I=Parent->GetNumOverrideMaterials()-1;I>=0;--I)
        if(I!=Slot&&Parent->GetMaterial(I)==Hidden)Parent->SetMaterial(I,nullptr);
    if(!bMounted||!ensure(Slot!=INDEX_NONE))return;
    if(Parent->GetMaterial(Slot)!=Hidden)Parent->SetMaterial(Slot,Hidden);
}

// The root and every overlay share authored coordinates. Keep the base mesh
// stable when a single slot changes. Code is four two-bit cosmetic indices.
void Dispatch::StyleLayers(UStaticMeshComponent* Parent,int Code,
    TArray<TObjectPtr<UStaticMeshComponent>>& Layers,bool Exhibit)
{
    if(!Parent||!Code)
    {
        ShowStockReplacement(Parent,false);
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
    const auto* Tail=Layers[FogStore::Tail].Get();
    ShowStockReplacement(Parent,IsValid(Tail)&&Tail->GetAttachParent()==Parent&&Tail->GetStaticMesh());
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
    if(IsCast(Id))return Id==Wake?TEXT("hardcase"):TEXT("loose");
    if(IsBox(Id))return TEXT("loose");
    if(Id==Water||Id==CareSpirit||Id==CareFlush)return TEXT("slosh");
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

// The field and inventory actors share the same sling socket and transform.

// Reuse the hemmed strip from haul.py. Only the spare has these two keepers.
// Transforms are in its local frame so the same bands follow either socket,
// including the backpack's independent motion when going prone.
static void DressKeepers(UStaticMeshComponent* Spare,TArray<TObjectPtr<UStaticMeshComponent>>& Strips)
{
    if(Spare&&Strips.Num()==8&&IsValid(Strips[0])&&Strips[0]->GetAttachParent()==Spare)return;
    for(auto& Part:Strips)if(IsValid(Part))Part->DestroyComponent();
    Strips.Reset();
    if(!Spare)return;
    auto* Web=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_HaulWeb.SM_HaulWeb"));
    if(!ensure(Web))return;
    Strips.Reserve(8);
    auto Join=[&](const FVector& A,const FVector& B)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Spare->GetOwner());
        Part->SetupAttachment(Spare);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetVisibility(Spare->IsVisible());
        Part->SetCullDistance(1520.f);
        Part->SetStaticMesh(Web);
        const FVector Delta=B-A;
        const FQuat R=FRotationMatrix::MakeFromXY(Delta,FVector::ForwardVector).ToQuat();
        Part->SetRelativeTransform(FTransform(R,A,FVector(Delta.Size()*.01,.83,.88)));
        Part->RegisterComponent();
        Strips.Add(Part);
    };
    // The upper end of the rear keeper angles inboard around the curved
    // side pocket. Keep both ends within the original soft surface.
    Join({-8.85,2.63,4.13},{-8.85,2.63,11.00});
    Join({-8.85,2.74,10.88},{-5.75,-17.5,10.88});
    Join({-8.85,2.74,4.25},{-8.85,-15.5,4.25});
    Join({15.34,2.99,4.11},{15.34,2.99,11.88});
    Join({15.34,3.10,11.76},{15.34,-3.42,11.76});
    Join({15.34,3.10, 4.23},{15.34,-3.42, 4.23});
    // Return from the inside of the forward wrap to the two web rows.
    // Continuing straight down here would miss the sloping top of the pack.
    Join({15.34,-3.23,11.76},{-2.2,-17.5,4.7});
    Join({15.34,-3.23, 4.23},{ 5.2,-17.5,-.8});
}

void ARidgeCharacter::DressOutfit(const FFogEquipment& Outfit,bool Preview,int32 OtherSupply,int32 HeldSupply)
{
    const auto Scores=FogStore::Balance(Outfit.Rank[0],Outfit.Details[0]);
    FieldMotionScale=Scores.Control?100.f/Scores.Control:1.f;
    FieldRaiseScale=Scores.RaiseTime();
    FieldSteadiness=FMath::Clamp(.01f*Scores.Stability,0.f,1.f);
    // Only the Wheel guard carries a front handle. The rear palm pads
    // and the second, slung primary must have no effect on this hand.
    bFrontGrip=Outfit.Rank[0]>0&&Outfit.Details[0].Guard==2;
    bWideGuard=Outfit.Rank[0]>0&&Outfit.Details[0].Guard==1;
    if(Preview)
    {
        if(OtherSupply==FFogEquipment::AutoLoad)OtherSupply=Outfit.PlannedMagazine(FogStore::OtherPrimary);
        if(HeldSupply==FFogEquipment::AutoLoad)HeldSupply=Outfit.PlannedMagazine(FogStore::Primary);
        WornMagazine=FogStore::MagazineStyle(HeldSupply);
    }
    Dress(Outfit.Appearance(),Preview);
    FitSidearm(Outfit.Rank[FogStore::SideSlot],Outfit.Details[FogStore::SideSlot].Seated>=0);
    if(Preview)RefreshFieldProp();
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
    // The pack settles down the spine relative to the chest when lying down.
    // Mount the receiver across the outer straps, clear of both side pockets.
    // Distances include the thicker shell and the roll on the large pack.
    const auto& Ref=BodyAsset->GetRefSkeleton();
    const int PackRank=FMath::Clamp(int(Outfit.Rank[FogStore::Pack]),0,3);
    const FName Anchor=PackRank&&Ref.FindBoneIndex(TEXT("Pack"))!=INDEX_NONE?TEXT("Pack"):TEXT("Chest");
    if(Slung->GetAttachSocketName()!=Anchor)
        Slung->AttachToComponent(GetMesh(),FAttachmentTransformRules::KeepRelativeTransform,Anchor);
    auto Reference=[&](FName Joint)
    {
        FTransform Result=FTransform::Identity;
        for(int I=Ref.FindBoneIndex(Joint);I>=0;I=Ref.GetParentIndex(I))Result*=Ref.GetRefBonePose()[I];
        return Result;
    };
    const FVector Chest=Reference(TEXT("Chest")).GetTranslation();
    const double Rear=PackRank==3?42.65:PackRank==2?36.0:PackRank==1?30.:Outfit.Rank[Vest]?21.:16.;
    // Follow the tangent between the large pack's bedroll and lower pouch.
    const FQuat Tilt=FQuat(FVector::RightVector,FMath::DegreesToRadians(PackRank==3?-20.5:0.));
    // Without a pack the sling rides lower so a turned helmet can clear it.
    const double Lift=PackRank==3?3.:PackRank?5.:-6.;
    const FTransform Carry(Tilt*FRotator(34.,90.,0.).Quaternion(),Chest+FVector(-Rear,1.,Lift));
    Slung->SetRelativeTransform(Carry.GetRelativeTransform(Reference(Anchor)));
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
    DressKeepers(Slung,CarryBands);
    SlungModel=Model;SlungLoad=Sleeve;
}

void ARidgeCharacter::ClearSlung()
{
    DressKeepers(nullptr,CarryBands);
    Dispatch::StyleLayers(nullptr,0,OtherLayers,false);
    if(SlungMagazine){SlungMagazine->DestroyComponent();SlungMagazine=nullptr;}
    if(Slung){Slung->DestroyComponent();Slung=nullptr;}
    SlungModel=SlungLoad=INDEX_NONE;
}

// Independent skinned pieces share the moving pose of their wearer. The
// training body and the independent medical mannequin keep their own outfits.
void ARidgeCharacter::Dress(int32 Code,bool Preview)
{
    if(bMannequin||GetNetMode()==NM_DedicatedServer||(GetNetMode()!=NM_Standalone&&!bFieldRunner)||!BodyAsset||(WornMask!=-2&&WornCode==Code&&Preview==bFitting))return;
    const bool Training=Code<0;
    if(Training)
    {
        ClearSlung();FitSidearm(0,false);LayerStamp=0;bFrontGrip=bWideGuard=false;
        Dispatch::StyleLayers(LinkProp,0,HeldLayers,false);
        FieldSteadiness=FieldMotionScale=FieldRaiseScale=1.f;FieldFatigue=0;Recoil={};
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
    Pose.PackTier=FMath::Abs(Tier(FogStore::Pack));
    bWearingRig=Tier(FogStore::Vest)>0||Tier(FogStore::Rig)>0;
    if(!DepotMeshHome){StandTwist=0;StandYaw=GetActorRotation().Yaw;}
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

// The depot freezes the court and any suspended round. Animate only the
// model on display, without ticking the soldier, inventory or clinic.
void ARidgeCharacter::TickFitting()
{
    if(!bFitting||bMannequin||bFieldRunner||!GetMesh()||!GetMesh()->GetAnimInstance())return;
    PositionDepotFigure();
    PoseFrame=GFrameCounter;
    FRidgePose Show;
    Show.IdleTime=FMath::Fmod(GetWorld()->GetRealTimeSeconds()+IdleOffset,7200.);
    Show.FittingPose(bPreviewPrimary,bWearingPack);
    const auto* V=GetGameInstance()->GetSubsystem<UFogVoyage>();
    const bool Packing=V&&V->DeskPack.Goal;
    if(Packing)
        V->DeskPack.HandPose(Show,V->DeskElapsed,V->Selected.Rank[FogStore::Rig],bPreviewPrimary);
    Show.bRig=bWearingRig;
    Show.PackTier=Pose.PackTier;
    Show.bFrontGrip=bFrontGrip;
    Show.bWideGuard=bWideGuard;
    // The fitted pistol is the same physical piece on the belt or in the
    // hands. Keep its identity across preview ticks, even when holstered.
    Show.Pistol=Pose.Pistol;
    Show.SideDraw=Show.Pistol&&!bPreviewPrimary&&!Packing?1.f:0.f;
    Show.Ready=bPreviewPrimary?1.f-FMath::Max3(Show.Sling,Show.PressHold,Show.PressHand):0.f;
    Show.LinkRotation+=FRotator(-17,-4,5)*Show.Ready;
    Show.Ready=FMath::Max(Show.Ready,Show.SideDraw);
    if(DepotMeshHome)TurnFitting(Show,float(FMath::Clamp(FApp::GetDeltaTime(),0.,.05)));
    Pose=Show;
    PlaceSidearm();
    if(!IsSilver()){Pose.PoseGloves(GetMesh());Pose.PoseFace(GetMesh());}
    GetMesh()->SetMorphTarget(TEXT("Blink"),Pose.BlinkWeight());
    GetMesh()->TickAnimation(0.f,false);
    GetMesh()->RefreshBoneTransforms();
    RefreshFieldProp();
}

// All views sample the same moving cosmetic mesh.
void ARidgeCharacter::BindFieldProp()
{
    if(LinkProp||bMannequin||(!bFieldRunner&&!bFitting&&!(Clinical->Operational()&&Clinical->Drive.Slot>=0))||GetNetMode()==NM_DedicatedServer)return;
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
    PrepareFlame();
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
    if(AidDetail&&GetMesh()&&!IsActorBeingDestroyed())RefreshAidDetail();
    if(!LinkProp||!GetMesh()||IsActorBeingDestroyed())return;
    const auto* Bag=Pack();
    const bool ShowPrimary=!Transit.IsClimb()||Pose.Ledge.Point>.35f;
    const bool Visible=(bPreviewPrimary||(!bFitting&&Clinical->Operational()&&Clinical->Drive.Slot>=0)||(bFieldRunner&&Bag&&Bag->bScanner&&Bag->Pieces(ERidgeItem::Scanner)>0))&&ShowPrimary&&!IsHidden();
    if(Visible!=LinkProp->IsVisible())LinkProp->SetVisibility(Visible,true);
    const float Phase=Pose.ReloadPhase;
    const bool Passing=Phase>=0&&Phase<.90f;
    const bool Stowed=Passing&&Phase>=.50f;
    const int Style=Passing&&!bPreviewPrimary?Pose.ExchangeOld:WornMagazine;
    const bool Show=Visible&&MagazineModels.IsValidIndex(Style)&&(!Stowed||Phase<.62f);
    if(MagazineProp&&Show!=MagazineProp->IsVisible())MagazineProp->SetVisibility(Show);
    // A loose magazine is a different physical object, even with a magazine in the rifle.
    const bool Packing=Phase<0&&Pose.PackStyle>=0&&Pose.PressHold>.15f&&!IsHidden()&&!Transit.IsClimb();
    if(Packing)
    {
        const FQuat Q=GetMesh()->GetComponentQuat()*Pose.PackingFacing();
        const auto Wrist=GetMesh()->GetSocketLocation(Pose.HandSide>0?TEXT("Hand_L"):TEXT("Hand_R"));
        ShowPacking(Pose.PackStyle,FTransform(Q,Wrist-Q.RotateVector(Pose.SupportOffset())));
    }
    const bool ShortTransfer=!Packing&&!IsHidden()&&Pose.Pistol&&Pose.SideDraw>.9f&&RidgeShortHold::InHand(Pose);
    if(ShortTransfer)
    {
        const FName Hand=Pose.HandSide>0?TEXT("Hand_L"):TEXT("Hand_R");
        const auto& Bones=GetMesh()->GetSkinnedAsset()->GetRefSkeleton();
        FTransform Bind;
        for(int I=Bones.FindBoneIndex(Hand);I>=0;I=Bones.GetParentIndex(I))Bind*=Bones.GetRefBonePose()[I];
        const auto Offset=RidgeShortHold::MagazineGrip(-Pose.HandSide).GetRelativeTransform(Bind);
        ShowPacking(0,Offset*GetMesh()->GetSocketTransform(Hand));
    }
    if(!Visible){if(!Packing&&!ShortTransfer)ShowPacking(INDEX_NONE,FTransform::Identity);return;}
    const FTransform Frame=Pose.AccessoryTransform(GetMesh(),DepotMeshHome?GetMesh()->GetComponentQuat():GetActorQuat());
    LinkProp->SetWorldTransform(Frame);
    if(Show&&MagazineProp)
    {
        if(MagazineProp->GetStaticMesh()!=MagazineModels[Style])MagazineProp->SetStaticMesh(MagazineModels[Style]);
        const auto Place=Stowed?Pose.SlotFrame(GetMesh(),.505f):Pose.MagazineTransform(GetMesh(),Frame);
        MagazineProp->SetWorldTransform(Place);
    }
    // Never change the skin of the outgoing magazine in flight. The incoming
    // one is its own mesh, visible in the actual pocket before the hand arrives.
    const bool Take=Passing&&Phase>=.47f&&(!Pose.KeepPoint.Equals(Pose.TakePoint,.1)||Phase>=.62f);
    const auto Feed=Take?(Phase<.62f?Pose.SlotFrame(GetMesh(),.61f):Pose.MagazineTransform(GetMesh(),Frame)):FTransform::Identity;
    if(!Packing&&!ShortTransfer)ShowPacking(Take?Pose.ExchangeNew:INDEX_NONE,Feed);
}

void ARidgeCharacter::ShowPacking(int32 Style,const FTransform& Feed)
{
    if(!MagazineModels.IsValidIndex(Style))
    {
        if(HandMagazine&&HandMagazine->IsVisible())HandMagazine->SetVisibility(false);
        if(LooseUnit&&LooseUnit->IsVisible())LooseUnit->SetVisibility(false);
        for(auto& Part:PalmUnits)Part->SetVisibility(false);
        return;
    }
    if(!HandMagazine)
    {
        auto Create=[&]()
        {
            auto* Part=NewObject<UStaticMeshComponent>(this);
            Part->SetupAttachment(GetRootComponent());
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetVisibility(false);
            Part->RegisterComponent();
            return Part;
        };
        HandMagazine=Create();LooseUnit=Create();
        for(const TCHAR* Key:FogStore::RoundProps)
        {
            auto* Model=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
            ensureMsgf(Model,TEXT("Missing round model %s"),Key);
            RoundModels.Add(Model);
        }
        for(int I=1;I<FFogPacking::ScoopSize;++I)
        {
            auto* Piece=Create();
            PalmUnits.Add(Piece);
        }
    }
    auto* Form=MagazineModels[Style].Get();
    if(HandMagazine->GetStaticMesh()!=Form)HandMagazine->SetStaticMesh(Form);
    HandMagazine->SetWorldTransform(Feed);
    HandMagazine->SetVisibility(true);
    const int Count=Pose.PressHand>.06f?Pose.InPalm:0;
    for(int I=0;I<Count;++I)
    {
        auto* Unit=I==0?LooseUnit.Get():PalmUnits[I-1].Get();
        auto* Model=RoundModels[Pose.PalmFamily[I]].Get();
        if(Unit->GetStaticMesh()!=Model)Unit->SetStaticMesh(Model);
    }
    LooseUnit->SetVisibility(Count>0);
    for(int I=0;I<PalmUnits.Num();++I)PalmUnits[I]->SetVisibility(I+1<Count);
    if(!Count)return;

    const FName Wrist=Pose.HandSide>0?TEXT("Hand_R"):TEXT("Hand_L");
    const auto& Ref=GetMesh()->GetSkinnedAsset()->GetRefSkeleton();
    FQuat Rest=FQuat::Identity;
    for(int I=Ref.FindBoneIndex(Wrist);I>=0;I=Ref.GetParentIndex(I))
        Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
    auto Hand=GetMesh()->GetSocketTransform(Wrist);
    Hand.SetRotation(Hand.GetRotation()*Rest.Inverse());
    const auto Q=Feed.GetRotation();
    const double Side=Pose.HandSide;
    const float Along=Pose.FeedTravel();
    // Stay against the pad through the push. Blending immediately toward
    // the end point let the prop sink out of the glove halfway through.
    const float Stroke=FMath::SmoothStep(.80f,.99f,Pose.PressBeat);
    const FQuat Nest=Hand.GetRotation()*FRotator(-8,Side*172.f,0).Quaternion();
    // Move the same top piece out from the palm and under the thumb.
    // The other pieces shift one place in the glove without duplicating stock.
    auto Cradle=[&](float N)
    {
        return Hand.TransformPosition(FVector(-.2-.36*N,-Side*(3.13+.42*N),-6.88+N*1.28));
    };
    const auto AtPad=Hand.TransformPosition(Pose.ThumbPad())-Q.RotateVector(FVector(1.15,0,1.58-.4*Pose.ThumbDrive()));
    const auto Seated=Feed.TransformPosition(FVector(0,.06*Side,5.82));
    const auto Lead=FMath::Lerp(Cradle(0),AtPad,Along);
    const auto Twist=Q*FRotator(4.5*Pose.ReturnArc(),-Side*4*Pose.ReturnArc(),0.).Quaternion();
    LooseUnit->SetWorldLocationAndRotation(FMath::Lerp(Lead,Seated,Stroke),FQuat::Slerp(Nest,Twist,Along));
    for(int I=1;I<Count;++I)PalmUnits[I-1]->SetWorldLocationAndRotation(Cradle(I-Along),Nest);
}

FTransform FRidgePose::SlotFrame(const USkeletalMeshComponent* Body,float CarryPhase)const
{
    const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
    FQuat Rest=FQuat::Identity;
    for(int I=Ref.FindBoneIndex(TEXT("Chest"));I>=0;I=Ref.GetParentIndex(I))
        Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
    auto Mount=Body->GetSocketTransform(TEXT("Chest"));
    Mount.SetRotation(Mount.GetRotation()*Rest.Inverse());
    return PocketPose(CarryPhase)*Mount;
}

FTransform FRidgePose::MagazineTransform(const USkeletalMeshComponent* Body,const FTransform& Frame)const
{
    FTransform Item=MagazineMotion()*Frame;
    if(ReloadPhase<0)return Item;
    // Both the world and the inventory use the same solved wrist, even mid-action.
    const float CarryReach=PocketReach();
    if(CarryReach>0)
    {
        const auto Slot=SlotFrame(Body,ReloadPhase);
        Item.SetRotation(FQuat::Slerp(Item.GetRotation(),Slot.GetRotation(),CarryReach));
    }
    if(PressHold>0)
        Item.SetRotation(FQuat::Slerp(Item.GetRotation(),Body->GetComponentQuat()*PackingFacing(),PressHold));
    // Keep the root tied to the solved hand during the entire flight.
    // CarryWeight describes motion of the rifle, not ownership of the shell.
    const float Contact=FMath::SmoothStep(.228f,.352f,ReloadPhase)-FMath::SmoothStep(.759f,.797f,ReloadPhase);
    const float Weight=FMath::Max(PressHold,Contact);
    if(Weight>0)
    {
        const auto OffHand=Body->GetSocketLocation(HandSide>0?TEXT("Hand_L"):TEXT("Hand_R"));
        const FVector Held=OffHand-Item.GetRotation().RotateVector(SupportOffset());
        Item.SetLocation(FMath::Lerp(Item.GetLocation(),Held,Weight));
    }
    return Item;
}

FVector FRidgePose::GripTarget(int32 Side)const
{
    const float Weight=MainContact(Side);
    const float PalmArc=4.f*Weight*(1.f-Weight);
    const FVector Main(-HandLead,Side*HandSideGap,HandRise);
    const FVector BraceGrip=bFrontGrip?FVector(13.24,Side*3.58,.02):FVector(15.3,Side*7.41,1.89);
    const FVector Path=FMath::Lerp(BraceGrip,Main,Weight)+FVector(0,Side*PalmArc*5.1,-PalmArc*5.8);
    if(Weight<=0.f||Weight>=.55f)return Path;
    // Keep the web at the contact until the fingers clear the near edge.
    // The other hand follows the same path in reverse as it takes hold.
    const auto Ease=[Weight](float Start,float Finish){return FMath::SmoothStep(Start,Finish,Weight);};
    const float Release=1.f-Ease(.18f,.55f);
    if(bFrontGrip)
    {
        const float Roll=1.04f*Ease(0.f,.038f)*(1.f-Ease(.045f,.13f));
        const float Open=Ease(.002f,.156f)*(1.f-Ease(.098f,.157f));
        return Path+FVector(Roll-1.5f*Ease(.094f,.158f),-Side*3.1f*Open,-2.55f*Ease(.025f,.13f))*Release;
    }
    const float Web=(bWideGuard?.39f:.16f)*Ease(0.f,.032f)*(1.f-Ease(.05f,.082f));
    return Path+FVector(0,-Side*Web,-2.6f*Ease(0.f,.16f))*Release;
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
    FTransform Frame(Q,Origin);
    if(Sling>0.f)
    {
        const auto Chest=Body->GetSocketLocation(TEXT("Chest"));
        const auto Mount=SlingMount();
        const auto Axis=FQuat::Slerp(Q,Orientation*Mount.GetRotation(),Sling);
        // Travel with the actual wrist down to the sling and up from it.
        const auto Held=Body->GetSocketLocation(LeftHand?TEXT("Hand_L"):TEXT("Hand_R"))-Axis.RotateVector(GripTarget(Active));
        const auto At=Chest+Orientation.RotateVector(Mount.GetLocation());
        Frame.SetLocation(FMath::Lerp(Held,At,FMath::SmoothStep(.94f,1.f,Sling)));
        Frame.SetRotation(Axis);
    }
    return Frame;
}
FVector ARidgeCharacter::SignalPoint()const
{
    if(bSideOut&&SideFrame&&SideFrame->IsVisible())
        return SideFrame->GetComponentTransform().TransformPosition(FVector(Pose.Pistol==2?9.95:8.98,0,4.6));
    check(LinkProp);
    // Same local space as the end marker in the authored prop.
    return LinkProp->GetComponentTransform().TransformPosition(FVector(46,0,8));
}
