#include "FogRun.h"
#include "FogEdge.h"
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

FVector AFogRun::BayOrigin()const
{
    if(R().MapId==1)return FVector::ZeroVector;
    return R().MapId==Fog::Campus?BayAt()-CampusAt():BayAt();
}

bool AFogRun::WaterCover(const FVector& At,float& OutHeight)const
{
    if(Sighting()||(!bLeveeOpen&&R().MapId!=1))return false;
    const FVector P=At-BayOrigin();
    const int Side=Fog::Basin::Channel(P);
    if(Side)
        OutHeight=float(BayOrigin().Z)+Fog::Basin::Height(Fog::Basin::Flow(Side-1,R().Elapsed));
    else if(bLeveeOpen&&P.X>-9400.&&P.X<-7840.&&P.Y>-18390.&&P.Y<310.&&LeveeCanal.IsValid())
        OutHeight=float(LeveeCanal->GetActorLocation().Z);
    else return false;
    return At.Z<OutHeight;
}

bool AFogRun::OpenLevee()
{
    if(bLeveeOpen||bLeveeFailed)return bLeveeOpen;
    if(!LeveeStarted)
    {
        LeveeStarted=FPlatformTime::Seconds();
        const bool Bay=R().MapId==1;
        const TCHAR* Target=R().MapId==Fog::Campus?TEXT("/Game/Ridge/Field/Levee/LeveeFromCampus"):
            Bay?TEXT("/Game/Ridge/Field/Levee/LeveeFromBay"):TEXT("/Game/Ridge/Field/Levee/LeveeFromNorth");
        bool Ok=false;
        if(FPackageName::DoesPackageExist(Target))
        {
            ULevelStreamingDynamic::FLoadLevelInstanceParams Args(GetWorld(),Target,
                FTransform(BayOrigin()-BayAt()));
            Args.bInitiallyVisible=true;
            Levee=ULevelStreamingDynamic::LoadLevelInstance(Args,Ok);
            if(Ok&&Levee.IsValid()){Levee->bShouldBlockOnLoad=false;return false;}
        }
    }
    auto* Link=Levee.Get();
    if(Link&&Link->IsLevelVisible())
    {
        if(AdmitLevee(Link->GetLoadedLevel()))
        {
            bLeveeOpen=true;
            TickTide();
            UE_LOG(LogTemp,Display,TEXT("LEVEE_OPEN origin=%d"),R().MapId);
            return true;
        }
    }
    else if(Link&&Link->GetLevelStreamingState()!=ELevelStreamingState::FailedToLoad&&
            FPlatformTime::Seconds()-LeveeStarted<35.)return false;
    if(Link)Link->SetIsRequestingUnloadAndRemoval(true);
    bLeveeFailed=true;
    UE_LOG(LogTemp,Warning,TEXT("LEVEE_CLOSED Missing or incomplete route, original gates retained"));
    return false;
}

bool AFogRun::AdmitLevee(ULevel* Level)
{
    if(!Level)return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("LeveeNoFloor")))return false;
#endif
    const bool Bay=R().MapId==1;
    const bool Campus=R().MapId==Fog::Campus;
    const FVector Base=BayOrigin()-BayAt();
    TArray<AStaticMeshActor*> Old;
    TArray<ARidgeBarrier*> Walls;
    for(TActorIterator<ARidgeBarrier> A(GetWorld());A;++A)
    {
        if(A->GetLevel()!=GetWorld()->PersistentLevel)continue;
        const FVector P=A->GetActorLocation();
        if(Campus)
        {
            if(P.Equals(FVector(-5100,0,184.5),1.)&&A->HalfSize.Equals(FVector(20,3680,184.5),1.))Walls.Add(*A);
        }
        else if(P.Equals(FVector(Bay&&P.X>0?5370:-5370,0,Bay?151:207),1.)&&
            A->HalfSize.Equals(Bay?FVector(11,3925,151):FVector(9,3950,207),1.))Walls.Add(*A);
    }
    for(TActorIterator<AStaticMeshActor> A(GetWorld());A;++A)
    {
        if(A->GetLevel()!=GetWorld()->PersistentLevel)continue;
        UStaticMesh* Asset=A->GetStaticMeshComponent()->GetStaticMesh();
        if(!Asset)continue;
        const FName Key=Asset->GetFName();
        if(Campus?(Key==TEXT("SM_Campus")||Key==TEXT("SM_Forest")||
                (Key==TEXT("SM_StreetRow")&&A->GetActorLocation().Equals(FVector(-6230,-160,0),1.))):
            Bay?(Key==TEXT("SM_BasinQuay")||Key==TEXT("SM_BasinWorks")||Key==TEXT("SM_Forest")):
                (Key==TEXT("SM_TransferGround")||Key==TEXT("SM_NorthRail")||Key==TEXT("SM_EastForest")))
            Old.Add(*A);
    }
    if(Walls.Num()!=(Bay?2:1)||Old.Num()!=3)return false;
    int Covers=0,Edges=0,Floors=0,SouthEdges=0,SouthFloors=0;
    bool FoundRoad=false,South=false;
    AStaticMeshActor* Sheets[3]={};
    UMaterialInstanceDynamic* Skins[3]={};
    for(auto& Entry:Level->Actors)
    {
        auto* A=Entry.Get();
        if(!A)continue;
        Edges+=A->ActorHasTag(TEXT("LeveeEdge"));
        Floors+=A->ActorHasTag(TEXT("LeveeFloor"));
        SouthEdges+=A->ActorHasTag(TEXT("SouthEdge"));
        SouthFloors+=A->ActorHasTag(TEXT("SouthFloor"));
        auto* Item=Cast<AStaticMeshActor>(A);
        if(!Item)continue;
        auto* Scene=Item->GetStaticMeshComponent();
        if(!Scene->IsRegistered()||!Scene->IsVisible()||!Scene->GetStaticMesh())return false;
        Covers+=Item->ActorHasTag(TEXT("LeveeCover"));
        if(Item->ActorHasTag(TEXT("SouthSpan")))South=Item->GetActorLocation().Equals(Base,1.);
        if(Item->ActorHasTag(TEXT("LeveeSpan")))FoundRoad=Item->GetActorLocation().Equals(Base,1.);
        if(Item->ActorHasTag(TEXT("LeveeWaterCanal")))Sheets[2]=Item;
        if(Item->ActorHasTag(TEXT("LeveeWaterWest")))Sheets[0]=Item;
        if(Item->ActorHasTag(TEXT("LeveeWaterEast")))Sheets[1]=Item;
    }
    if(!FoundRoad||!South||SouthEdges!=19||SouthFloors!=3||Covers!=6||Floors!=32||Edges!=29)return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(LeveeFloor),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    for(auto Sample:{FVector(-5700,2140,0),FVector(-5860,2140,-16),FVector(-6440,2140,-192),
        FVector(-7013,2140,-384),FVector(-7660,4330,-384),FVector(-7660,7200,-256),
        FVector(-7660,8805,-128),FVector(-8050,11130,-128),FVector(-5770,17030,-128),
        FVector(5670,20916,-128),FVector(9600,20916,-64),FVector(12670,20916,0)})
    {
        FHitResult Hit;
        Sample+=Base;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Sample+FVector(0,0,50),Sample-FVector(0,0,50),ECC_Pawn,Query)||
           !Hit.GetActor()||Hit.GetActor()->GetLevel()!=Level||!Hit.GetActor()->ActorHasTag(Sample.X>Base.X?TEXT("SouthFloor"):TEXT("LeveeFloor"))||
           FMath::Abs(Hit.ImpactPoint.Z-Sample.Z)>1.||Hit.ImpactNormal.Z<.96)return false;
    }
    if(!Campus&&!FitSchool(*Level,Base+CampusAt()))return false;
    if(!FogEdge::Fit(*Level))return false;
    for(int I=Bay?2:0;I<3;++I)
    {
        auto* Sheet=Sheets[I]?Sheets[I]->GetStaticMeshComponent():nullptr;
        if(!Sheet||Sheet->Mobility!=EComponentMobility::Movable||Sheet->IsCollisionEnabled())return false;
        const int Slot=Sheet->GetMaterialIndex(TEXT("Water"));
        if(Slot==INDEX_NONE||!(Skins[I]=Sheet->CreateDynamicMaterialInstance(Slot)))return false;
    }
    if(!FitBasinDrains())return false;
    if(!Bay)for(int I=0;I<2;++I){Water[I]=Sheets[I];WaterSkin[I]=Skins[I];}
    LeveeCanal=Sheets[2];CanalSkin=Skins[2];
    // Remove old static proxies from offscreen captures and surface tests too.
    for(auto* A:Old)
    {
        A->SetActorHiddenInGame(true);
        A->GetStaticMeshComponent()->UnregisterComponent();
    }
    if(ShotFX)
        for(auto& Entry:Level->Actors)
            if(auto* A=Cast<AStaticMeshActor>(Entry.Get());A&&
                (A->ActorHasTag(TEXT("LeveeSpan"))||A->ActorHasTag(TEXT("SouthSpan"))||A->ActorHasTag(TEXT("LeveeCover")))&&
                A->GetStaticMeshComponent()->GetStaticMesh()->GetFName()!=TEXT("SM_EastForest"))
                ShotFX->RegisterSurface(A->GetStaticMeshComponent());
    for(auto* Wall:Walls)Wall->SetActorEnableCollision(false);
    return true;
}
