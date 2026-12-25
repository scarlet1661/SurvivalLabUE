#include "FogRun.h"
#include "FogEdge.h"
#include "FogBasin.h"
#include "FogHallDeck.h"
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

bool AFogRun::OpenFootway(bool School)
{
    auto& Part=School?Court:Wharf;
    auto& Ready=School?bCourtOpen:bWharfOpen;
    auto& Failed=School?bCourtFailed:bWharfFailed;
    auto& Since=School?CourtStarted:WharfStarted;
    if(Ready||Failed)return Ready;
    if(!Since)
    {
        Since=FPlatformTime::Seconds();
        const bool Hall=R().EntryMap()==Fog::Hall;
        const TCHAR* Target=School?
            (Hall?TEXT("/Game/Ridge/Field/Court/CourtFromHall"):TEXT("/Game/Ridge/Field/Court/CourtFromCampus")):
            Hall?TEXT("/Game/Ridge/Field/Wharf/WharfFromHall"):
            TEXT("/Game/Ridge/Field/Wharf/WharfFromTiger");
        bool Ok=false;
        if(FPackageName::DoesPackageExist(Target))
        {
            ULevelStreamingDynamic::FLoadLevelInstanceParams Args(GetWorld(),Target,
                FTransform(School?-Fog::FStreet::CourtDelta(R().EntryMap()):-Fog::FStreet::QuayDelta(R().EntryMap())));
            Args.bInitiallyVisible=true;
            Part=ULevelStreamingDynamic::LoadLevelInstance(Args,Ok);
            if(Ok&&Part.IsValid()){Part->bShouldBlockOnLoad=false;return false;}
        }
    }
    auto* Link=Part.Get();
    if(Link&&Link->IsLevelVisible())
    {
        if(School?AdmitCourt(Link->GetLoadedLevel()):AdmitWharf(Link->GetLoadedLevel()))
        {
            // New shore shells arrive after the sky pass. They must inherit its solar angle.
            for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
            {
                if(It->GetLevel()==GetWorld()->PersistentLevel||It->IsHidden())continue;
                auto* C=It->GetStaticMeshComponent();
                if(!C||!C->IsRegistered()||!C->GetStaticMesh())continue;
                const int32 Peak=C->GetMaterialIndex(TEXT("Peak"));
                if(FarLand&&Peak!=INDEX_NONE&&C->GetMaterial(Peak)!=FarLand)C->SetMaterial(Peak,FarLand);
                const int32 Glass=C->GetMaterialIndex(TEXT("Glass"));
                if(FieldGlazing&&Glass!=INDEX_NONE&&C->GetMaterial(Glass)&&C->GetMaterial(Glass)->GetFName()==TEXT("M_SaltGlass"))
                    C->SetMaterial(Glass,FieldGlazing);
            }
            Ready=true;
            UE_LOG(LogTemp,Display,TEXT("%s_OPEN origin=%d"),School?TEXT("COURT"):TEXT("WHARF"),R().MapId);
            return true;
        }
    }
    else if(Link&&Link->GetLevelStreamingState()!=ELevelStreamingState::FailedToLoad&&
            FPlatformTime::Seconds()-Since<35.)return false;
    if(Link)Link->SetIsRequestingUnloadAndRemoval(true);
    Failed=true;
    UE_LOG(LogTemp,Warning,TEXT("%s_CLOSED Missing or incomplete route, original gates retained"),School?TEXT("COURT"):TEXT("WHARF"));
    return false;
}

bool AFogRun::OpenCourt()
{
    // A single apron carries the new opening AND the prior waterfront or freight road.
    const bool Hall=R().EntryMap()==Fog::Hall;
    if(!(Hall?OpenWharf():OpenLevee()))
    {
        if(Hall?bWharfFailed:bLeveeFailed)bCourtFailed=true;
        return false;
    }
    return OpenFootway(true);
}

bool AFogRun::AdmitCourt(ULevel* Level)
{
    if(!Level)return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("CourtNoFloor")))return false;
#endif
    const bool Hall=R().EntryMap()==Fog::Hall;
    const FVector Anchor=-Fog::FStreet::CourtDelta(R().EntryMap());
    const auto* Previous=Hall?Wharf.Get():Levee.Get();
    if(!Previous||!Previous->GetLoadedLevel())return false;
    ARidgeBarrier* Screen=nullptr;
    for(TActorIterator<ARidgeBarrier> Actor(GetWorld());Actor;++Actor)
        if(Actor->GetLevel()==GetWorld()->PersistentLevel&&Actor->GetActorLocation().Equals(FVector(2500,Hall?3680:-3680,183),1.)&&
           Actor->HalfSize.Equals(FVector(7600,20,183),1.))
        {
            if(Screen)return false;
            Screen=*Actor;
        }
    TArray<AStaticMeshActor*> Hide;
    int Aprons=0;
    for(TActorIterator<AStaticMeshActor> A(GetWorld());A;++A)
    {
        const UStaticMesh* Mesh=A->GetStaticMeshComponent()->GetStaticMesh();
        if(!Mesh)continue;
        const auto Id=Mesh->GetFName();
        const auto P=A->GetActorLocation();
        if(A->GetLevel()==Previous->GetLoadedLevel()&&Id==(Hall?TEXT("SM_MainHall"):TEXT("SM_Campus")))
        {
            ++Aprons;Hide.Add(*A);
        }
        if(A->GetLevel()==GetWorld()->PersistentLevel&&Id==TEXT("SM_StreetRow")&&
            (Hall?P.Y>3680.:P.Y< -3680.))Hide.Add(*A);
    }
    if(Aprons!=1||!Screen)return false;
    int Sides=0,Covers=0,Floors=0;
    bool Span=false;
    for(auto& Entry:Level->Actors)
    {
        auto* A=Entry.Get();
        if(!A)continue;
        Sides+=A->ActorHasTag(TEXT("CourtEdge"));
        Floors+=A->ActorHasTag(TEXT("CourtFloor"));
        auto* Item=Cast<AStaticMeshActor>(A);
        if(!Item)continue;
        auto* C=Item->GetStaticMeshComponent();
        if(!C->IsRegistered()||!C->IsVisible()||!C->GetStaticMesh())return false;
        Covers+=A->ActorHasTag(TEXT("CourtCover"));
        if(A->ActorHasTag(TEXT("CourtSpan")))Span=A->GetActorLocation().Equals(Anchor,1.);
    }
    if(!Span||Covers!=2||Floors!=1||Sides!=7)return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CourtFloor),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    for(double Y:{3840.,5150.,6460.})
    {
        const FVector P=Anchor+FVector(6652,Y,0.);
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,50),P-FVector(0,0,50),ECC_Pawn,Query)||
           !Hit.GetActor()||Hit.GetActor()->GetLevel()!=Level||!Hit.GetActor()->ActorHasTag(TEXT("CourtFloor"))||
           FMath::Abs(Hit.ImpactPoint.Z)>.9||Hit.ImpactNormal.Z<.98)return false;
    }
    if(!Hall&&!FogHall::Fit(*Level,Anchor))return false;
    if(Hall&&!FitSchool(*Level,Anchor+Fog::FStreet::CourtDelta(Fog::Campus)))return false;
    if(!FogEdge::Fit(*Level))return false;
    for(auto* A:Hide)
    {
        A->SetActorHiddenInGame(true);
        A->GetStaticMeshComponent()->UnregisterComponent();
    }
    if(ShotFX)
        for(auto& Entry:Level->Actors)
            if(auto* A=Cast<AStaticMeshActor>(Entry.Get());A&&
               (A->ActorHasTag(TEXT("CourtSpan"))||A->ActorHasTag(TEXT("CourtCover"))))
                ShotFX->RegisterSurface(A->GetStaticMeshComponent());
    Screen->SetActorEnableCollision(false);
    return true;
}

bool AFogRun::AdmitWharf(ULevel* Level)
{
    if(!Level)return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("WharfNoFloor")))return false;
#endif
    const bool Hall=R().EntryMap()==Fog::Hall;
    const FVector Anchor=-Fog::FStreet::QuayDelta(R().EntryMap());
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
    if(Hall&&!FitTiger(*Level,Anchor))return false;
    if(!Hall&&!FogHall::Fit(*Level,Anchor+Fog::FStreet::QuayDelta(Fog::Hall)))return false;
    if(!FogEdge::Fit(*Level))return false;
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
