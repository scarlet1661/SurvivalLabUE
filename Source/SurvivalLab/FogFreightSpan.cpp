#include "FogFreightSpan.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "RidgeController.h"

namespace
{
    constexpr double OffsetX=20500.;
    constexpr auto WestPackage=TEXT("/Game/Developers/FoglineFreight/TigerWest");
    bool Probe(const TCHAR* Option)
    {
        const auto* Args=FCommandLine::Get();
        return FParse::Param(Args,TEXT("RidgeFreightProbe"))&&FParse::Param(Args,Option);
    }
}

AFogFreightSpan::AFogFreightSpan()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FreightRoad")));
}

void AFogFreightSpan::BeginPlay()
{
    Super::BeginPlay();
    SetActorTickEnabled(false);
    AStaticMeshActor* Street=nullptr;
    AStaticMeshActor* TreeLine=nullptr;
    ARidgeBarrier* EndWall=nullptr;
    for(TActorIterator<AStaticMeshActor> A(GetWorld());A;++A)
    {
        UStaticMesh* Asset=A->GetStaticMeshComponent()->GetStaticMesh();
        if(Asset&&Asset->GetPathName()==TEXT("/Game/Ridge/Field/SM_EastStreet.SM_EastStreet"))Street=*A;
        if(Asset&&Asset->GetPathName()==TEXT("/Game/Ridge/Field/SM_EastForest.SM_EastForest"))TreeLine=*A;
    }
    for(TActorIterator<ARidgeBarrier> A(GetWorld());A;++A)
        if(A->GetActorLocation().Equals(FVector(12270,0,285),1.)&&A->HalfSize.Equals(FVector(28,3040,285),1.))EndWall=*A;
    // No opening in the normal maps if the isolated kit has not been prepared.
    UStaticMesh* Road=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Developers/FoglineFreight/SM_EastStreet.SM_EastStreet"));
    UStaticMesh* Slats=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Developers/FoglineFreight/SM_FreightShutter.SM_FreightShutter"));
    auto* Valley=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Developers/FoglineFreight/SM_EastForest.SM_EastForest"));
    if(!Street||!TreeLine||!EndWall||!Road||!Slats||!Valley)
    {
        UE_LOG(LogTemp,Warning,TEXT("FREIGHT_CLOSED missing pilot assets or architecture"));return;
    }
    // The deck permanently overlaps the lips of BOTH street beds. Never
    // depend on a streamed component to hold the player up near the lock.
    auto Solid=[&](FVector At,FVector Half)
    {
        auto* Box=NewObject<UBoxComponent>(this);
        Box->InitBoxExtent(Half);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetGenerateOverlapEvents(false);
        Box->SetupAttachment(GetRootComponent());
        Box->SetRelativeLocation(At);
        Box->RegisterComponent();
        return Box;
    };
    Solid({13825,0,-20},{1555,320,20});
    for(double S:{-1.,1.})
    {
        Solid({12270,S*1680,285},{28,1360,285});
        Solid({13835,S*338,210},{1565,36,210});
    }
    Solid({13835,0,424},{1565,320,22});
    Block=Solid({GateX,0,170},{18,320,170});
    Door=NewObject<UStaticMeshComponent>(this);
    Door->SetupAttachment(GetRootComponent());
    Door->SetStaticMesh(Slats);
    Door->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Door->SetRelativeLocation({GateX,0,0});
    Door->RegisterComponent();
    auto Replace=[](AStaticMeshActor* A,UStaticMesh* M)
    {
        auto* Existing=A->GetStaticMeshComponent();
        Existing->UnregisterComponent();
        const bool Swapped=Existing->SetStaticMesh(M);
        Existing->RegisterComponent();
        return Swapped;
    };
    if(!Replace(TreeLine,Valley)||!Replace(Street,Road))return;
    EndWall->SetActorEnableCollision(false);
    SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("FREIGHT_PILOT persistent deck=12270..15380 lock=14900"));
}

void AFogFreightSpan::StartStream()
{
    ++Requests;
    LoadMs=ReadyMs=0.;
    StartSeconds=FPlatformTime::Seconds();
    Pending=true;
    if(Probe(TEXT("FreightNoPackage"))||!FPackageName::DoesPackageExist(WestPackage))
    {
        Failed=true;Pending=false;return;
    }
    // In the editor, registering an in-world component with a still-compiling
    // mesh forces a blocking FinishCompilation. Prepare the mesh without a
    // world owner and keep it alive until the level takes over.
    Preload=UAssetManager::GetStreamableManager().RequestAsyncLoad(
        FSoftObjectPath(TEXT("/Game/Developers/FoglineFreight/SM_TigerMouth.SM_TigerMouth")));
    if(!Preload){Failed=true;Pending=false;}
}

void AFogFreightSpan::AdmitLevel()
{
    if(!Preload||!Preload->HasLoadCompleted())return;
    UStaticMesh* Mesh=Cast<UStaticMesh>(Preload->GetLoadedAsset());
    if(!Mesh){Failed=true;Pending=false;Preload.Reset();return;}
    if(Mesh->IsCompiling())return;
    bool Ok=false;
    ULevelStreamingDynamic::FLoadLevelInstanceParams Params(GetWorld(),WestPackage,FTransform(FVector(OffsetX,0,0)));
    Params.bInitiallyVisible=false;
    West=ULevelStreamingDynamic::LoadLevelInstance(Params,Ok);
    if(!Ok||!West.IsValid()){Failed=true;Pending=false;return;}
    West->bShouldBlockOnLoad=false;
}

bool AFogFreightSpan::CanEnter() const
{
    auto* Level=West.IsValid()&&West->IsLevelVisible()?West->GetLoadedLevel():nullptr;
    if(!Level||Probe(TEXT("FreightNoFloor")))return false;
    bool Surface=false;
    for(auto& Actor:Level->Actors)
        if(auto* A=Cast<AStaticMeshActor>(Actor.Get());A&&A->ActorHasTag(TEXT("FreightSurface")))
        {
            auto* C=A->GetStaticMeshComponent();
            Surface=C&&C->IsRegistered()&&C->IsVisible()&&C->GetStaticMesh()&&
                C->GetComponentLocation().Equals(FVector(OffsetX,0,0),1.);
            break;
        }
    if(!Surface)return false;
    // Beyond the persistent lip, require a flat, walkable hit on this
    // instance's own floor, not background terrain, a crate or the old deck.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogSpanBed),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    for(double X:{15385.,15430.,15600.,15900.})
        for(double Y:{-224.,0.,224.})
        {
            FHitResult Hit;
            if(!GetWorld()->LineTraceSingleByChannel(Hit,{X,Y,50},{X,Y,-50},ECC_Pawn,Query)||
                !Hit.GetActor()||Hit.GetActor()->GetLevel()!=Level||!Hit.GetActor()->ActorHasTag(TEXT("FreightBed"))||
                FMath::Abs(Hit.ImpactPoint.Z)>1.||Hit.ImpactNormal.Z<.96)return false;
        }
    return true;
}

bool AFogFreightSpan::IsOpen() const
{
    return Block&&Admitted&&Lift>=1.f&&!Block->IsCollisionEnabled();
}

void AFogFreightSpan::LockBack()
{
    if(auto* Run=Cast<AFogRun>(GetOwner());Run&&!Run->LeaveFreightYard())return;
    Block->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Admitted=Pending=Failed=Warned=false;
    Age=ReadyFor=0.f;
    if(Preload)Preload->CancelHandle();
    Preload.Reset();
    if(West.IsValid())
    {
        West->SetShouldBeVisible(false);
        West->SetShouldBeLoaded(false);
        West->SetIsRequestingUnloadAndRemoval(true);
        West.Reset();
    }
}

void AFogFreightSpan::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if(!Pawn||!Block)return;
    // On a cabin resume the pawn is still at the North start. Preload the
    // saved landing before restoring the pawn, never the unsupported reverse.
    const auto* OwnerRun=Cast<AFogRun>(GetOwner());
    const bool Resuming=OwnerRun&&!OwnerRun->bReady&&OwnerRun->R().bAway&&!OwnerRun->R().Runners.IsEmpty();
    const double X=Resuming?OwnerRun->R().Runners[0].LastSafe.X:Pawn->GetActorLocation().X;
    // Hysteresis keeps one instance alive for U-turns in and near the tunnel.
    const double Lead=FMath::Clamp(Pawn->GetVelocity().X*8.,2750.,5900.);
    if(X<8100.&&(West.IsValid()||Pending||Failed))LockBack();
    if(!West.IsValid()&&!Pending&&!Failed&&X>GateX-Lead-730.)
    {
        Pending=true;
        if(!Probe(TEXT("FreightSlow")))StartStream();
    }
    if(Pending)
    {
        Age+=Dt;
        if(!West.IsValid()&&!Preload&&Probe(TEXT("FreightSlow"))&&Age>=(Probe(TEXT("FreightTurn"))?40.f:21.f))StartStream();
        if(!West.IsValid()&&Pending)AdmitLevel();
        if(West.IsValid())
        {
            if(West->GetLevelStreamingState()==ELevelStreamingState::FailedToLoad)Failed=true;
            if(!LoadMs&&West->IsLevelLoaded())
            {
                LoadMs=(FPlatformTime::Seconds()-StartSeconds)*1000.;
                Preload.Reset();
            }
            if(X>GateX-Lead)West->SetShouldBeVisible(true);
            if(West->IsLevelVisible())
            {
                ReadyFor+=Dt;
                if(CanEnter())
                {
                    auto* Run=Cast<AFogRun>(GetOwner());
                    if(!Run||!Run->EnterFreightYard(*West->GetLoadedLevel()))
                    {
                        Failed=true;Pending=false;return;
                    }
                    ReadyMs=(FPlatformTime::Seconds()-StartSeconds)*1000.;
                    Pending=false;Admitted=true;
                    UE_LOG(LogTemp,Display,TEXT("FREIGHT_READY load_ms=%.2f ready_ms=%.2f x=%.1f samples=12"),LoadMs,ReadyMs,X);
                }
                else if(ReadyFor>2.f)Failed=true;
            }
        }
        if(Age>=45.f&&!Admitted)Failed=true;
        if(Failed)
        {
            if(Preload)Preload->CancelHandle();
            Preload.Reset();
            Pending=false;
        }
    }
    if(!Warned&&X>14100.&&Failed)
    {
        if(auto* PC=Cast<ARidgeController>(Pawn->GetController()))
            PC->Notice(TEXT("虎口货运道未开放，原路返回东街。"));
        Warned=true;
    }
    const float Next=FMath::FInterpConstantTo(Lift,Admitted?1.f:0.f,Dt,1.4f);
    if(Next!=Lift)
    {
        Lift=Next;
        Door->SetRelativeLocation({GateX,0,340.*Lift});
        if(Lift>=1.f)Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}
