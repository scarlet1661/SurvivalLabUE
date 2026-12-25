#include "FogRun.h"
#include "FogPoint.h"
#include "FogCabin.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "ClinicBody.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

struct FSightingEntry
{
    FRidgeCondition Fitness;
    FRidgePose Pose;
    FClinicDrive Clinic;
    bool bExhausted=false;
};

// The gunnery deck is part of Fogline. This short-lived session borrows a
// *copy* of the chosen loadout and never owns Voyage->Round or a save slot.
bool AFogRun::EnterSighting(ARidgeController* PC)
{
    if(!PC||!PC->Quarters||!PC->Quarters->Inside()||!PC->Runner()||PC->Fog()||
        PC->GetNetMode()!=NM_Standalone||PC->bChangingWorld)return false;
    auto* V=PC->Voyage();
    if(!V||V->Suspended())return false;
    const bool HasRifle=V->Selected.Rank[FogStore::Primary]!=0;
    const bool HasSidearm=V->Selected.Rank[FogStore::SideSlot]!=0;
    if(!HasRifle&&!HasSidearm)return false;
    auto* Deck=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_SightingDeck06.SM_SightingDeck06"));
    auto* Steel=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_SightingPlate06.SM_SightingPlate06"));
    auto* Dress=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_WatchRange06.SM_WatchRange06"));
    if(!Deck||!Steel||!Dress)return false;
    auto* World=PC->GetWorld();
    const FTransform Site(PC->Quarters->GetActorLocation()+FVector(-2750,-2450,492));
    auto* Run=World->SpawnActorDeferred<AFogRun>(StaticClass(),Site,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(!Run)return false;
    Run->Local=PC;
    Run->SightingRound=MakeUnique<FFogRound>();
    Run->SetRootComponent(NewObject<USceneComponent>(Run));
    Run->GetRootComponent()->RegisterComponent();
    Run->FinishSpawning(Site);
    Run->SetActorTransform(Site);
    auto Mesh=[&](UStaticMesh* Shape,FVector At)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Run);
        Part->SetupAttachment(Run->GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Shape);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetRelativeLocation(At);
        Part->RegisterComponent();
        return Part;
    };
    auto Bound=[&](USceneComponent* Parent,FVector At,FVector Half)
    {
        auto* Solid=NewObject<UBoxComponent>(Run);
        Solid->SetupAttachment(Parent);
        Solid->SetBoxExtent(Half);
        Solid->SetCanEverAffectNavigation(false);
        Solid->SetGenerateOverlapEvents(false);
        Solid->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Solid->SetRelativeLocation(At);
        Solid->RegisterComponent();
        return Solid;
    };
    auto* Floor=Mesh(Deck,FVector::ZeroVector);
    Mesh(Dress,FVector::ZeroVector);
#if WITH_EDITOR
    AFogCabin::FinishEntrySurface(Deck,TEXT("DeckCoat"));
#endif
    // Local work lights for the two caged fixtures. Their falloff ends
    // behind the ready line, so the sight picture and targets do not change.
    for(int Side:{-1,1})
    {
        auto* Lamp=NewObject<UPointLightComponent>(Run);
        Lamp->SetupAttachment(Run->GetRootComponent());
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetRelativeLocation(FVector(-452.,118.*Side,234.));
        Lamp->SetIntensityUnits(ELightUnits::Lumens);
        Lamp->SetIntensity(510.f*.005f); // same fixed exposure as the cabin
        Lamp->SetLightColor(FLinearColor(1.f,.83f,.63f));
        Lamp->SetSourceRadius(8.f);
        Lamp->SetCastShadows(false);
        Lamp->SetAttenuationRadius(305.f);
        Lamp->RegisterComponent();
    }
    Bound(Floor,{2400,0,-24},{3000,720,24});
    Bound(Floor,{-486,0,162},{15,706,162});
    Bound(Floor,{-151,0,310},{372,720,13});
    Bound(Floor,{148,0,40},{24,321,40});
    // Movement-only barrier at the lane line. Bullets also sweep ECC_Pawn,
    // so keeping players on the deck is handled separately in TickSighting.
    for(int Side:{-1,1})
    {
        Bound(Floor,{-136.,321.*Side,50.},{276,6,50});
        Bound(Floor,{-136.,321.*Side,202.},{276,6,4});
        for(double X:{-405.,-205.,137.})Bound(Floor,{X,321.*Side,103.},{5,6,103});
        FActorSpawnParameters Args;
        Args.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Post=Site.GetLocation()+FVector(31,487*Side,91);
        auto* Mate=World->SpawnActor<ARidgeCharacter>(PC->Runner()->GetClass(),Post,FRotator(0,-6*Side,0),Args);
        if(!Mate||!Mate->BodyAsset)
        {
            if(Mate)Mate->Destroy();
            for(auto& Other:Run->Gunners)if(Other.IsValid())Other->Destroy();
            Run->Destroy();
            return false;
        }
        Mate->SetActorLocation(Post+FVector(0,0,Mate->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-91));
        Mate->bFieldRunner=true;
        FFogEquipment Outfit;
        Outfit.Rank[FogStore::Headset]=1;
        Outfit.Rank[FogStore::Rig]=1;
        Outfit.Rank[FogStore::Vest]=Side>0?2:1;
        Mate->DressOutfit(Outfit);
        Run->Gunners.Add(Mate);
    }
    for(const auto& At:{FVector(1000,-210,207),FVector(2500,0,207),FVector(5000,210,207)})
    {
        Run->Gongs.Add(Bound(Mesh(Steel,At),{0,0,-57},{2,38,46}));
        Bound(Floor,At+FVector(65,0,-82),{19,81,125});
    }
    Bound(Floor,{5260,0,185},{31,700,185});
    PC->Quarters->Board(false);
    PC->Quarters->SetActorHiddenInGame(false);
    auto* Ch=PC->Runner();
    Run->SightingEntry=MakeShared<FSightingEntry>();
    Run->SightingEntry->Fitness=Ch->Vitals->Status;
    Run->SightingEntry->bExhausted=Ch->Vitals->bExhausted;
    Run->SightingEntry->Clinic=Ch->Clinical->Drive;
    Run->SightingEntry->Pose=Ch->Pose;
    Ch->TrialKit=NewObject<URidgePack>(Run);
    Ch->GetCharacterMovement()->StopMovementImmediately();
    Ch->SetActorLocationAndRotation(Site.GetLocation()+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1),
        FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto& Trial=Run->R();
    Trial.bStarted=Trial.bPractice=true;
    Trial.Seed=199617;
    Trial.Random.Initialize(Trial.Seed);
    Trial.MapId=0;
    Trial.Limit=3600.f;
    Trial.Runners.SetNum(1);
    Trial.Runners[0].Id=0;
    Trial.Fitted=V->Selected;
    Trial.Fitted.PrepareMagazines();
    // The deck lends full-size rifle magazines. Only borrow the first round's
    // family from the real plan, never the player's shell or round order.
    for(int Mount:{FogStore::Primary,FogStore::OtherPrimary})
    {
        if(!Trial.Fitted.Rank[Mount])continue;
        int& Cartridge=Mount==FogStore::Primary?Trial.Fitted.MainShell:Trial.Fitted.ReserveShell;
        const int Plan=V->Selected.PlannedMagazine(Mount);
        Cartridge=Trial.Fitted.GunAt(Mount)==FogStore::GaleH?FogStore::BattleMag(FogStore::Family(Plan)):FogStore::Rifle(FogStore::Family(Plan));
        (Mount==FogStore::Primary?Trial.Fitted.MainLayers:Trial.Fitted.ReserveLayers)=0;
    }
    Trial.Fitted.Pouches.Reset();Trial.Fitted.PocketCells.Reset();Trial.Fitted.PocketLayers.Reset();
    // Without a rig the belt takes a single magazine. Lend the smallest rig
    // only for mixed practice, so an F refill never has to evict a rifle mag.
    if(HasRifle&&HasSidearm&&!Trial.Fitted.Rank[FogStore::Rig])Trial.Fitted.Rank[FogStore::Rig]=1;
    if(HasRifle)
    {
        verify(Trial.Fitted.PutPocket(Trial.Fitted.MainShell));
        verify(Trial.Fitted.PutPocket(FogStore::PacketLike(Trial.Fitted.MainShell,FogStore::ClipSize(Trial.Fitted.MainShell))));
    }
    if(HasSidearm)
    {
        auto& Side=Trial.Fitted.Details[FogStore::SideSlot];
        const int Type=FogStore::Family(Side.Seated);
        Side.Seated=FogStore::Supply(Type,12);
        Side.SeatedLayers=0;
        verify(Trial.Fitted.PutPocket(Side.Seated));
        if(!HasRifle)verify(Trial.Fitted.PutPocket(FogStore::Supply(Type,12,true)));
    }
    // ResetCamera clears the pose, including the pistol tier. Do it before
    // fitting the loan kit so the visible frame and the draw agree.
    PC->SetControlRotation(FRotator(-.3,0,0));
    Ch->ResetCamera();
    Run->SetUp(Run->Player(),Ch,false);
    Ch->bSideOut=!HasRifle&&HasSidearm;
    Run->LoadFieldSounds();
    Run->PrepareShotFX();
    Run->bReady=true;
    PC->SetCapture(true);
    return true;
}

void AFogRun::LeaveSighting()
{
    // The same cabin, training character and world are still alive. Unwind
    // exactly the temporary run, even in the middle of a reload or a jump.
    auto* Ch=Local?Local->Runner():nullptr;
    if(!ensure(Ch&&SightingEntry&&Local->Quarters&&Voyage&&Voyage->ActiveRun.Get()==this))return;
    if(Player().Activity!=EFogActivity::None)Abort(Player());
    if(Local->Page!=EFogPage::Field)Local->ViewPage(EFogPage::Field);
    Local->ResetHeld();
    bReady=false;
    Voyage->ActiveRun.Reset();
    if(Ch->Transit.IsBusy())Ch->FinishTransit(false);
    Ch->TrialKit=nullptr;
    Ch->StowKnife();
    Ch->HolsterSidearm();
    Ch->bRangeSafe=Ch->bFieldRunner=Ch->bReturningMagazine=false;
    Ch->WornMagazine=Ch->IncomingMagazine=INDEX_NONE;
    Ch->ExertionScale=1.f;
    Ch->FieldMass=Ch->RushRemaining=Ch->ActionDistance=Ch->ActionMix=0.f;
    Ch->ActionOffset=FVector::ZeroVector;
    Ch->LastFieldSend=Ch->LastCast=-10.f;
    Ch->Vitals->Status=SightingEntry->Fitness;
    Ch->Vitals->bExhausted=SightingEntry->bExhausted;
    Ch->Clinical->Drive=SightingEntry->Clinic;
    for(auto& Mate:Gunners)if(Mate.IsValid())Mate->Destroy();
    Gunners.Reset();
    // Spawned drops belong to this lesson only. The cabin world survives it.
    for(const auto& Pair:Points)if(IsValid(Pair.Value.Get()))Pair.Value->Destroy();
    Points.Reset();
    // Board must see the outgoing pistol to detach the practice belt.
    Local->Quarters->Board(true);
    Ch->Pose=SightingEntry->Pose;
    Ch->RefreshFieldProp();
    Destroy();
}

bool AFogRun::LaneClear()const
{
    if(!Sighting()||!bReady||!Local||!Local->Runner())return true;
    const auto* Ch=Local->Runner();
    // Permit looking around. Raise the rifle only in the downrange sector,
    // and keep it lowered when the direct view or firing path nears a crew member.
    const FVector Ray=Local->GetControlRotation().Vector();
    const FVector Eye=Ch->FieldEye();
    if(Ray.X<.66)return false;
    for(const auto& Gunner:Gunners)
    {
        if(!Gunner.IsValid())continue;
        const FVector Delta=Gunner->GetActorLocation()-Eye;
        const double T=FVector::DotProduct(Delta,Ray);
        const FVector Gap=Delta-Ray*T;
        if(T>0&&Gap.Size2D()<76&&FMath::Abs(Gap.Z)<152)return false;
    }
    return true;
}

void AFogRun::StrikePlate(const FHitResult& Hit)
{
    const int I=Gongs.IndexOfByPredicate([&](const auto& Box){return Box.Get()==Hit.GetComponent();});
    if(I<0||I>=3)return;
    ++R().Hits;
    SwingRate[I]=FMath::Min(SwingRate[I]+137.f,245.f);
    FieldCue(TEXT("steelplate"),.404f-.094f*I,1.04f-.047f*I);
}

void AFogRun::TickSighting(float Dt)
{
    auto* Ch=Player().Body.Get();
    if(!Ch)return;
    auto& Trial=R();
    Trial.Elapsed+=Dt;
    const FVector At=Ch->GetActorLocation()-GetActorLocation();
    const FVector Along(FMath::Clamp(At.X,-422.,78.),FMath::Clamp(At.Y,-274.,274.),At.Z);
    if(!At.Equals(Along,.1))Ch->SetActorLocation(GetActorLocation()+Along,false,nullptr,ETeleportType::TeleportPhysics);
    Ch->bRangeSafe=!LaneClear();
    if(Local->Page==EFogPage::Field)Local->SyncFieldAim();
    TickRunner(Player(),Dt);
    TickPulses(Dt);
    for(int I=0;I<Gongs.Num();++I)
    {
        auto* Hitbox=Gongs[I].Get();
        if(!Hitbox||!Hitbox->GetAttachParent())continue;
        float Step=FMath::Min(.125f,Dt);
        while(Step>0.f)
        {
            const float T=FMath::Min(Step,1.f/120.f);
            SwingRate[I]-=T*(63.f*Swing[I]+3.9f*SwingRate[I]);
            Swing[I]+=SwingRate[I]*T;
            Step-=T;
        }
        Hitbox->GetAttachParent()->SetRelativeRotation(FRotator(Swing[I],0,0));
    }
}

int32 AFogRun::SightingSupply()const
{
    const auto& W=Player();
    if(!W.Body.IsValid())return INDEX_NONE;
    if(W.Body->bSideOut)return W.Worn.Rank[FogStore::SideSlot]?
        FogStore::Supply(FogStore::Family(W.Worn.Details[FogStore::SideSlot].Seated),12):INDEX_NONE;
    if(!W.bEquipped)return INDEX_NONE;
    return W.Worn.GunAt(FogStore::Primary)==FogStore::GaleH?FogStore::BattleMag(W.LoadedType):FogStore::Rifle(W.LoadedType);
}

void AFogRun::SupplySighting()
{
    auto& W=Player();
    if(W.Activity!=EFogActivity::None||!W.Body.IsValid()||W.Body->Pose.PistolReload>=0.f)return;
    const int32 Shell=SightingSupply();
    if(Shell==INDEX_NONE)return;
    const bool Pistol=W.Body->bSideOut;
    if(!W.Worn.PutPocket(Shell))
    {
        const int Empty=W.Worn.Pouches.IndexOfByPredicate([Pistol,Shell](int K)
        {
            return FogStore::IsMag(K)&&FogStore::Rounds(K)==0&&FogStore::LongShell(K)!=Pistol&&FogStore::Calibre(K)==FogStore::Calibre(Shell);
        });
        if(Empty<0){Notify(0,TEXT("快取已满"));return;}
        W.Worn.Pouches[Empty]=Shell;W.Worn.SetLayers(Empty,0);
    }
    UpdateCapacity(W);
    ApplyCargo(W);
    FieldCue(TEXT("accept"),.25f);
    Notify(0,FString::Printf(TEXT("训练匣  %d 发    /    已放入快取"),FogStore::Rounds(Shell)));
}
