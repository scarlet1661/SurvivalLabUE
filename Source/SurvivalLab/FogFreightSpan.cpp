#include "FogFreightSpan.h"
#include "FogEdge.h"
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
    constexpr auto WestPackage=TEXT("/Game/Ridge/Field/Freight/TigerWest");
    constexpr auto EastPackage=TEXT("/Game/Ridge/Field/Freight/NorthEast");
    bool Probe(const TCHAR* Option)
    {
#if WITH_EDITOR
        const auto* Args=FCommandLine::Get();
        return FParse::Param(Args,TEXT("RidgeFreightProbe"))&&FParse::Param(Args,Option);
#else
        return false;
#endif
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
    // Keep the original whole-map deployment available to the editor benchmark.
    if(Probe(TEXT("FreightWhole")))return;
    AStaticMeshActor* Street=nullptr;
    AStaticMeshActor* TreeLine=nullptr;
    ARidgeBarrier* EndWall=nullptr;
    const bool Back=FromTiger();
    AStaticMeshActor* FalseFront=nullptr;
    for(TActorIterator<AStaticMeshActor> A(GetWorld());A;++A)
    {
        UStaticMesh* Asset=A->GetStaticMeshComponent()->GetStaticMesh();
        if(!Asset)continue;
        const FString Path=Asset->GetPathName();
        if(Path==(Back?TEXT("/Game/Ridge/Field/SM_TigerMouth.SM_TigerMouth"):TEXT("/Game/Ridge/Field/SM_EastStreet.SM_EastStreet")))Street=*A;
        if(Path==(Back?TEXT("/Game/Ridge/Field/SM_Forest.SM_Forest"):TEXT("/Game/Ridge/Field/SM_EastForest.SM_EastForest")))TreeLine=*A;
        if(Back&&Path==TEXT("/Game/Ridge/Field/SM_StreetRow.SM_StreetRow")&&
            A->GetActorLocation().Equals(FVector(-6230,-160,0),1.))FalseFront=*A;
    }
    const FVector WallAt=Back?FVector(-5100,0,184.5):FVector(12270,0,285);
    const FVector WallSize=Back?FVector(20,3680,184.5):FVector(28,3040,285);
    for(TActorIterator<ARidgeBarrier> A(GetWorld());A;++A)
        if(A->GetActorLocation().Equals(WallAt,1.)&&A->HalfSize.Equals(WallSize,1.))EndWall=*A;
    // Fail closed if the road kit or the expected original end wall is missing.
    UStaticMesh* Road=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/Freight/SM_EastStreet.SM_EastStreet"));
    UStaticMesh* Slats=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/Freight/SM_FreightShutter.SM_FreightShutter"));
    auto* Valley=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/Freight/SM_EastForest.SM_EastForest"));
    auto* Opening=Back?LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/Freight/SM_TigerMouth.SM_TigerMouth")):Road;
    if(!Street||!TreeLine||!EndWall||!Road||!Slats||!Valley||!Opening||(Back&&!FalseFront))
    {
        UE_LOG(LogTemp,Warning,TEXT("FREIGHT_CLOSED missing freight assets or architecture"));return;
    }
    auto Replace=[](AStaticMeshActor* A,UStaticMesh* M,FVector Location)
    {
        auto* Existing=A->GetStaticMeshComponent();
        Existing->UnregisterComponent();
        const bool Swapped=Existing->SetStaticMesh(M);
        Existing->SetWorldLocation(Location);
        Existing->RegisterComponent();
        return Swapped;
    };
    if(!Replace(TreeLine,Valley,GetActorLocation())||!Replace(Street,Opening,Street->GetActorLocation()))return;
    if(Back)
    {
        FalseFront->SetActorHiddenInGame(true);
        auto* RoadView=NewObject<UStaticMeshComponent>(this);
        RoadView->SetupAttachment(GetRootComponent());
        RoadView->SetStaticMesh(Road);
        RoadView->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RoadView->RegisterComponent();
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
        if(Back)Solid({15400,S*2000,184.5},{20,1680,184.5});
    }
    Solid({13835,0,424},{1565,320,22});
    Block=Solid({GateX,0,170},{18,320,170});
    Door=NewObject<UStaticMeshComponent>(this);
    Door->SetupAttachment(GetRootComponent());
    Door->SetStaticMesh(Slats);
    Door->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Door->SetRelativeLocation({GateX,0,0});
    if(Back)Door->SetRelativeRotation(FRotator(0.,180.,0.));
    Door->RegisterComponent();
    EndWall->SetActorEnableCollision(false);
    SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("FREIGHT_ROAD persistent deck=12270..15380 lock=14900 source=%s"),Back?TEXT("Tiger"):TEXT("North"));
}

void AFogFreightSpan::StartStream()
{
    ++Requests;
    LoadMs=ReadyMs=0.;
    StartSeconds=FPlatformTime::Seconds();
    Pending=true;
    if(Probe(TEXT("FreightNoPackage"))||!FPackageName::DoesPackageExist(FromTiger()?EastPackage:WestPackage))
    {
        Failed=true;Pending=false;return;
    }
    // In the editor, registering an in-world component with a still-compiling
    // mesh forces a blocking FinishCompilation. Prepare the mesh without a
    // world owner and keep it alive until the level takes over.
    Preload=UAssetManager::GetStreamableManager().RequestAsyncLoad(
        FSoftObjectPath(FromTiger()?TEXT("/Game/Ridge/Field/SM_NorthTransit.SM_NorthTransit"):
            TEXT("/Game/Ridge/Field/Freight/SM_TigerMouth.SM_TigerMouth")));
    if(!Preload){Failed=true;Pending=false;}
}

void AFogFreightSpan::AdmitLevel()
{
    if(!Preload||!Preload->HasLoadCompleted())return;
    UStaticMesh* Mesh=Cast<UStaticMesh>(Preload->GetLoadedAsset());
    if(!Mesh){Failed=true;Pending=false;Preload.Reset();return;}
    if(Mesh->IsCompiling())return;
    bool Ok=false;
    ULevelStreamingDynamic::FLoadLevelInstanceParams Params(GetWorld(),FromTiger()?EastPackage:WestPackage,
        FTransform(FVector(FromTiger()?-TigerX:TigerX,0,0)));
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
                C->GetComponentLocation().Equals(FromTiger()?FVector(11015.-TigerX,-557,0):FVector(TigerX,0,0),1.);
            break;
        }
    if(!Surface)return false;
    // Beyond the persistent lip, require a flat, walkable hit on this
    // instance's own floor, not background terrain, a crate or the old deck.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogSpanBed),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    for(double Step:{5.,50.,220.,520.})
        for(double Y:{-224.,0.,224.})
        {
            FHitResult Hit;
            const double X=FromTiger()?12270.-TigerX-Step:15380.+Step;
            if(!GetWorld()->LineTraceSingleByChannel(Hit,{X,Y,50},{X,Y,-50},ECC_Pawn,Query)||
                !Hit.GetActor()||Hit.GetActor()->GetLevel()!=Level||!Hit.GetActor()->ActorHasTag(TEXT("FreightBed"))||
                FMath::Abs(Hit.ImpactPoint.Z)>1.||Hit.ImpactNormal.Z<.96)return false;
        }
    return FogEdge::Fit(*Level);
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
    const bool Back=FromTiger();
    const double Along=(Resuming?OwnerRun->R().Runners[0].LastSafe.X:Pawn->GetActorLocation().X)-GetActorLocation().X;
    // Reflect only the approach distance about the shutter. The actual pawn,
    // camera, hit tests and simulation remain in the original world.
    // A runner approaching the lock via the opposite shore still needs
    // the far bank while travelling perpendicular to the original trigger.
    const bool Ring=OwnerRun&&OwnerRun->Circuit.Requested&&!OwnerRun->Circuit.Failed;
    const double X=Ring?GateX+1.:(Back?2.*GateX-Along:Along);
    const double Lead=FMath::Clamp((Back?-1.:1.)*Pawn->GetVelocity().X*8.,2750.,5900.);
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
                    if(!Run||(Back?!Run->MountStore(*West->GetLoadedLevel(),-TigerX):!Run->EnterFreightYard(*West->GetLoadedLevel())))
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
            PC->Notice(Back?TEXT("东街货运道未开放，原路返回虎口。"):TEXT("虎口货运道未开放，原路返回东街。"));
        Warned=true;
    }
    const float Next=FMath::FInterpConstantTo(Lift,Admitted?1.f:0.f,Dt,1.4f);
    if(Next!=Lift)
    {
        Lift=Next;
        // Wind into the overhead housing. No rigid leaf sticking out through the roof.
        Door->SetRelativeScale3D({1.,1.,1.-.96*Lift});
        Door->SetRelativeLocation({GateX,0,333.*Lift});
        if(Lift>=1.f)Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}
