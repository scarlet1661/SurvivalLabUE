#include "FogRun.h"
#include "FogBasin.h"
#include "FogDistrict.h"
#include "FogShotFX.h"
#include "RidgeSession.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Misc/CommandLine.h"

bool AFogRun::OpenWharf()
{
    if(bWharfOpen||bWharfFailed)return bWharfOpen;
    if(!WharfStarted)
    {
        WharfStarted=FPlatformTime::Seconds();
        const bool Hall=R().MapId==Fog::Hall;
        const TCHAR* Target=Hall?TEXT("/Game/Ridge/Field/Wharf/WharfFromHall"):
            TEXT("/Game/Ridge/Field/Wharf/WharfFromTiger");
        bool Ok=false;
        if(FPackageName::DoesPackageExist(Target))
        {
            ULevelStreamingDynamic::FLoadLevelInstanceParams Args(GetWorld(),Target,
                FTransform(-Fog::FStreet::QuayDelta(R().MapId)));
            Args.bInitiallyVisible=true;
            Wharf=ULevelStreamingDynamic::LoadLevelInstance(Args,Ok);
            if(Ok&&Wharf.IsValid()){Wharf->bShouldBlockOnLoad=false;return false;}
        }
    }
    auto* Link=Wharf.Get();
    if(Link&&Link->IsLevelVisible())
    {
        if(AdmitWharf(Link->GetLoadedLevel()))
        {
            bWharfOpen=true;
            UE_LOG(LogTemp,Display,TEXT("WHARF_OPEN origin=%d"),R().MapId);
            return true;
        }
    }
    else if(Link&&Link->GetLevelStreamingState()!=ELevelStreamingState::FailedToLoad&&
            FPlatformTime::Seconds()-WharfStarted<35.)return false;
    if(Link)Link->SetIsRequestingUnloadAndRemoval(true);
    bWharfFailed=true;
    UE_LOG(LogTemp,Warning,TEXT("WHARF_CLOSED Missing or incomplete route, original gates retained"));
    return false;
}

bool AFogRun::AdmitWharf(ULevel* Level)
{
    if(!Level)return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("WharfNoFloor")))return false;
#endif
    const bool Hall=R().MapId==Fog::Hall;
    const FVector Anchor=-Fog::FStreet::QuayDelta(R().MapId);
    ARidgeBarrier* Screen=nullptr;
    for(TActorIterator<ARidgeBarrier> A(GetWorld());A;++A)
        if(A->GetLevel()==GetWorld()->PersistentLevel&&A->GetActorLocation().Equals(FVector(2500,Hall?-3680:3680,183),1.)&&
           A->HalfSize.Equals(FVector(7600,20,183),1.))
        {
            if(Screen)return false;
            Screen=*A;
        }
    TArray<AStaticMeshActor*> Old;
    int Skins=0;
    for(TActorIterator<AStaticMeshActor> A(GetWorld());A;++A)
    {
        if(A->GetLevel()!=GetWorld()->PersistentLevel)continue;
        const UStaticMesh* Mesh=A->GetStaticMeshComponent()->GetStaticMesh();
        if(!Mesh)continue;
        const FName Key=Mesh->GetFName();
        const FVector P=A->GetActorLocation();
        const bool Skin=Key==(Hall?TEXT("SM_MainHall"):TEXT("SM_TigerMouth"));
        Skins+=Skin;
        if(Skin||Key==TEXT("SM_Forest")||Key==TEXT("SM_EastForest")||
           (Key==TEXT("SM_StreetRow")&&(P.X< -5500.||(P.X< -1100.&&(Hall?P.Y< -3680.:P.Y>3680.)))))
            Old.Add(*A);
    }
    if(Skins!=1||!Screen)return false;
    int Covers=0,Wings=0,Edges=0,Floors=0;
    bool Road=false;
    for(auto& Entry:Level->Actors)
    {
        auto* A=Entry.Get();
        if(!A)continue;
        Wings+=A->ActorHasTag(TEXT("QuayWing"));
        Edges+=A->ActorHasTag(TEXT("QuayRail"));
        Floors+=A->ActorHasTag(TEXT("QuayFloor"));
        auto* Item=Cast<AStaticMeshActor>(A);
        if(!Item)continue;
        auto* C=Item->GetStaticMeshComponent();
        if(!C->IsRegistered()||!C->IsVisible()||!C->GetStaticMesh())return false;
        Covers+=Item->ActorHasTag(TEXT("QuayCover"));
        if(Item->ActorHasTag(TEXT("QuaySpan")))Road=Item->GetActorLocation().Equals(Anchor,1.);
    }
    if(!Road||Covers!=2||Wings!=4||Edges!=8||Floors!=4)return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(QuayFloor),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    for(FVector Point:{FVector(-4350,3900,0),FVector(-4350,4260,0),FVector(-3855,4885,0),
                       FVector(-3360,5510,0),FVector(-2800,5990,0),FVector(-2240,6470,0),FVector(-2240,6870,0)})
    {
        FHitResult Hit;
        Point+=Anchor;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0,0,50),Point-FVector(0,0,50),ECC_Pawn,Query)||
           !Hit.GetActor()||Hit.GetActor()->GetLevel()!=Level||!Hit.GetActor()->ActorHasTag(TEXT("QuayFloor"))||
           FMath::Abs(Hit.ImpactPoint.Z)>.9||Hit.ImpactNormal.Z<.98)return false;
    }
    // Remove old static proxies from offscreen captures and surface tests too.
    for(auto* A:Old)
    {
        A->SetActorHiddenInGame(true);
        A->GetStaticMeshComponent()->UnregisterComponent();
    }
    if(ShotFX)
        for(auto& Entry:Level->Actors)
            if(auto* A=Cast<AStaticMeshActor>(Entry.Get());A&&
                (A->ActorHasTag(TEXT("QuaySpan"))||A->ActorHasTag(TEXT("QuayCover"))))
                ShotFX->RegisterSurface(A->GetStaticMeshComponent());
    Screen->SetActorEnableCollision(false);
    return true;
}
