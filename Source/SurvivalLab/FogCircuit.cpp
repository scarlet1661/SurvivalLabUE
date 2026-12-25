#include "FogCircuit.h"
#include "FogRun.h"
#include "FogDistrict.h"
#include "FogHallDeck.h"
#include "FogPoint.h"
#include "FogEdge.h"
#include "FogFreightSpan.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Misc/PackageName.h"

FVector FFogCircuit::Origin(int District)
{
    const FVector Tiger(AFogFreightSpan::TigerX,0,0);
    const FVector Hall=Tiger+Fog::FStreet::QuayDelta(Fog::Hall);
    switch(District)
    {
        case 1:return AFogRun::BayAt();
        case Fog::Tiger:return Tiger;
        case Fog::Hall:return Hall;
        case Fog::Campus:return AFogRun::CampusAt();
        case Fog::Lab:return Hall+FVector(15600,0,-416);
        default:return FVector::ZeroVector;
    }
}

int FFogCircuit::Region(FVector World)
{
    // Inside a connector there is no automatic destination or evacuation.
    for(int K=0;K<6;++K)
    {
        FVector P=World-Origin(K);
        if(K==0&&P.X>=-5370&&P.X<=12270&&FMath::Abs(P.Y)<=3925)return K;
        if(K==1&&FMath::Abs(P.X)<=5370&&FMath::Abs(P.Y)<=3925)return K;
        if(K==Fog::Lab&&P.X>=-5030&&P.X<=9580&&FMath::Abs(P.Y)<=2700&&P.Z<384)return K;
        if(K>=2&&K!=Fog::Lab&&P.X>=-5100&&P.X<=10100&&FMath::Abs(P.Y)<=3680)
        {
            if(K==Fog::Hall&&P.Z<-210&&P.X>5170&&FMath::Abs(P.Y)<250)return INDEX_NONE;
            return K;
        }
    }
    return INDEX_NONE;
}

bool FFogCircuit::Needs(int Home,FVector P)const
{
    if(Requested)return true;
    switch(Home)
    {
        case 0:return P.X< -5420||P.Y>3990||(P.X>15370&&P.Y>2510);
        case 1:return FMath::Abs(P.X)>5200||FMath::Abs(P.Y)>3950;
        case Fog::Tiger:return P.Y>3500||P.X< -17400;
        case Fog::Hall:return FMath::Abs(P.Y)>3600;
        case Fog::Lab:return P.X< -8200;
        case Fog::Campus:return P.X< -5000||P.Y< -3600;
        default:return false;
    }
}

bool FFogCircuit::Advance(AFogRun& Run)
{
    if(Ready||Failed)return Ready;
    const int Home=Run.R().EntryMap();
    auto Fail=[&]()
    {
        // Leave the original routes intact if any of the new levels fail.
        for(auto& Part:Parts)if(Part.IsValid())
        {
            Part->SetShouldBeVisible(false);
            Part->SetIsRequestingUnloadAndRemoval(true);
        }
        Failed=true;
        UE_LOG(LogTemp,Warning,TEXT("CIRCUIT_UNAVAILABLE origin=%d links=%d"),Home,Parts.Num());
        return false;
    };
    Requested=true;
    bool Native=false;
    if(Home==Fog::Hall||Home==Fog::Lab)Native=Run.OpenUnderpass();
    else if(Home==Fog::Campus)Native=Run.OpenCourt();
    else if(Home==Fog::Tiger)Native=Run.OpenWharf();
    else Native=Run.OpenLevee();
    if(!Native)return Run.bWalkFault||Run.bCourtFailed||Run.bWharfFailed||Run.bLeveeFailed?Fail():false;
    if(Home==0||Home==Fog::Tiger)
    {
        TActorIterator<AFogFreightSpan> It(Run.GetWorld());
        if(!It||It->IsFailed())return Fail();
        if(!It->IsOpen())return false;
    }
    if(!Started)
    {
        Started=FPlatformTime::Seconds();
        auto Link=[&](const TCHAR* Name,int Datum)
        {
            const FString Map=FString(TEXT("/Game/Ridge/Field/"))+Name;
            if(!FPackageName::DoesPackageExist(Map))return false;
            bool Ok=false;
            ULevelStreamingDynamic::FLoadLevelInstanceParams Args(Run.GetWorld(),Map,FTransform(Origin(Datum)-Origin(Home)));
            Args.bInitiallyVisible=false;
            auto* Stream=ULevelStreamingDynamic::LoadLevelInstance(Args,Ok);
            if(!Ok||!Stream)return false;
            Stream->bShouldBlockOnLoad=false;
            Parts.Add(Stream);
            return true;
        };
        if((Home==Fog::Hall||Home==Fog::Lab||Home==Fog::Tiger)&&
           !Link(Home==Fog::Tiger?TEXT("Levee/LeveeFromNorth"):TEXT("Levee/LeveeFromCampus"),0))return Fail();
        if(Home!=Fog::Tiger&&Home!=Fog::Hall&&
           !Link(!Home?TEXT("Wharf/WharfFromTiger"):TEXT("Wharf/WharfFromHall"),Fog::Tiger))return Fail();
        if((Home==1||Home==Fog::Lab)&&
           !Link(Home==1?TEXT("Court/CourtFromCampus"):TEXT("Court/CourtFromHall"),Fog::Hall))return Fail();
        if(Home!=Fog::Lab&&Home!=Fog::Hall&&!Link(TEXT("Underpass/WalkFromHall"),Fog::Hall))return Fail();
        return false;
    }
    if(FPlatformTime::Seconds()-Started>75.)return Fail();
    for(auto& Part:Parts)
    {
        if(!Part.IsValid()||Part->GetLevelStreamingState()==ELevelStreamingState::FailedToLoad)return Fail();
        if(!Part->IsLevelLoaded())return false;
    }
    bool Visible=true;
    for(auto& Part:Parts)
    {
        Part->SetShouldBeVisible(true);
        Visible&=Part->IsLevelVisible();
    }
    if(!Visible)return false;
    if(!Join(Run))return Fail();
    Ready=true;
    UE_LOG(LogTemp,Display,TEXT("CIRCUIT_OPEN origin=%d links=%d"),Home,Parts.Num());
    return true;
}

namespace FogCircuit
{
    // Only the two sources on the freight road already own both district
    // shells, so they need just the short connecting pavement and handrails.
    bool CourtLink(AFogRun& Run,FVector Delta)
    {
        auto* Floor=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/Court/SM_CourtWalk.SM_CourtWalk"));
        if(!Floor)return false;
        auto* Deck=NewObject<UStaticMeshComponent>(&Run);
        Deck->SetWorldLocation(Delta);
        Deck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(!Deck->SetStaticMesh(Floor))return false;
        Deck->RegisterComponent();
        auto Solid=[&](FVector P,FVector Half)
        {
            auto* Box=NewObject<UBoxComponent>(&Run);
            Box->InitBoxExtent(Half);
            Box->SetWorldLocation(Delta+P);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->RegisterComponent();
        };
        Solid({6800,5150,-23},{260,1480,23});
        Solid({6540,5150,129.5},{16,1487,129.5});
        Solid({6767,5150,55.5},{8,1487,55.5});
        Solid({7060,5150,129.5},{16,1487,129.5});
        for(double Y:{3680.,6620.})
        {
            const double X=Y==3680?-5100.:-7700.;
            Solid({(X+6540.)*.5,Y,183},{(6540.-X)*.5,20,183});
            Solid({(X+22260.)*.5,Y,183},{(X+8140.)*.5,20,183});
        }
        for(int Y:{3520,3840,5258,6460,6780})
        {
            auto* Lamp=NewObject<UPointLightComponent>(&Run);
            Lamp->SetWorldLocation(Delta+FVector(6652,Y,Y==5258?452:319));
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetAttenuationRadius(765.f);Lamp->SetCastShadows(false);
            Lamp->SetIntensity(Y==5258?48.f:7.5f);
            Lamp->SetLightColor(FLinearColor(1,.82f,.57f));Lamp->RegisterComponent();
        }
        return true;
    }

    void FreightLink(AFogRun& Run,FVector Start)
    {
        auto Solid=[&](FVector P,FVector Half)
        {
            auto* Box=NewObject<UBoxComponent>(&Run);
            Box->InitBoxExtent(Half);Box->SetWorldLocation(Start+P);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->RegisterComponent();
        };
        Solid({13825,0,-20},{1555,320,20});
        for(double S:{-1.,1.})
        {
            Solid({12270,S*1680,285},{28,1360,285});
            Solid({13835,S*338,210},{1565,36,210});
            Solid({15400,S*2000,184.5},{20,1680,184.5});
        }
        Solid({13835,0,424},{1565,320,22});
    }
}

bool FFogCircuit::Join(AFogRun& Run)
{
    const int Home=Run.R().EntryMap();
    const auto Base=Origin(Home);
    const bool Span=Home==0||Home==Fog::Tiger;
    auto* World=Run.GetWorld();
    // Admit only complete decks. Do not remove an existing screen in front
    // of an unavailable connection. One world retains the original actors.
    int Quay=0,South=0,Levee=0,Walk=0,Court=0;
    for(const auto& Stream:Parts)
    {
        auto* L=Stream->GetLoadedLevel();
        if(!L)return false;
        bool HasTiger=false,HasCampus=false,HasHall=false;
        for(auto& Entry:L->Actors)
        {
            AActor* A=Entry.Get();
            if(!A)continue;
            if(auto* B=Cast<ARidgeBarrier>(A))
            {
                if(!B->Shape->IsRegistered()||!B->GetActorEnableCollision())return false;
                if(B->ActorHasTag(TEXT("QuayFloor"))||B->ActorHasTag(TEXT("SouthFloor"))||
                   B->ActorHasTag(TEXT("LeveeFloor"))||B->ActorHasTag(TEXT("CourtFloor"))||
                   B->ActorHasTag(TEXT("PassageFloor")))
                {
                    const FVector P=B->Shape->Bounds.Origin;
                    const FVector D(0,0,B->Shape->Bounds.BoxExtent.Z+35.);
                    FHitResult Hit;
                    if(B->Shape->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block||
                       !B->Shape->LineTraceComponent(Hit,P+D,P-D,FCollisionQueryParams())||Hit.Normal.Z<.71)return false;
                }
                Quay+=B->ActorHasTag(TEXT("QuayFloor"));South+=B->ActorHasTag(TEXT("SouthFloor"));
                Levee+=B->ActorHasTag(TEXT("LeveeFloor"));Court+=B->ActorHasTag(TEXT("CourtFloor"));
                Walk+=B->ActorHasTag(TEXT("PassageFloor"));
                if(B->HalfSize.Equals({396,440.5,560},.5))
                {
                    const int Area=Region(B->GetActorLocation()+Base-FVector(0,0,560));
                    HasTiger|=Area==Fog::Tiger;HasHall|=Area==Fog::Hall;HasCampus|=Area==Fog::Campus;
                }
            }
            // Remote case proxies must not mint extra stock with local IDs.
            if(auto* N=Cast<AFogPoint>(A))
            {
                N->SetActorHiddenInGame(true);
                N->SetActorEnableCollision(false);
            }
        }
        if(HasTiger&&!Run.FitTiger(*L,Origin(Fog::Tiger)-Base))return false;
        if(HasHall&&!FogHall::Fit(*L,Origin(Fog::Hall)-Base))return false;
        if(HasCampus&&!Run.FitSchool(*L,Origin(Fog::Campus)-Base))return false;
        if(!FogEdge::Fit(*L))return false;
    }
    if((!Run.bWharfOpen&&Quay!=4)||(!Run.bLeveeOpen&&(South!=3||Levee!=32))||
        (!Run.bWalkOpen&&Walk!=8)||(!Run.bCourtOpen&&!Span&&Court!=1))return false;
    TArray<ARidgeBarrier*> Cut;
    for(TActorIterator<ARidgeBarrier> It(World);It;++It)
    {
        if(!It->GetActorEnableCollision())continue;
        const FVector P=It->GetActorLocation()+Base,H=It->HalfSize;
        auto Is=[&](FVector At,FVector Half){return P.Equals(At,.9)&&H.Equals(Half,.9);};
        if(Is({-5370,0,207},{9,3950,207})||Is({12800,21100,184.5},{20,3680,184.5})||
           Is({23000,3680,183},{7600,20,183})||Is({23000,7120,183},{7600,20,183})||
           Is({23000,14480,183},{7600,20,183})||Is({20400,17420,183},{7600,20,183})||
           Is({12270,0,285},{28,3040,285})||Is({15400,0,184.5},{20,3680,184.5})||
           Is({25700,10800,-179},{13,233,158})||Is({25678,10675.5,26},{13,137.5,366})||
           Is({25678,10924.5,26},{13,137.5,366}))Cut.Add(*It);
    }
    TArray<AStaticMeshActor*> Obsolete;
    TMap<FName,UStaticMeshComponent*> Chosen;
    TMap<FName,UStaticMesh*> Final;
    // Each junction has a version cut at both ends. Prefer it to a blind
    // silhouette, even when arriving from the end that used to be closed.
    for(TActorIterator<AStaticMeshActor> It(World);It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        UStaticMesh* Asset=C->GetStaticMesh();
        if(!C->IsRegistered()||!Asset||It->IsHidden())continue;
        const auto Key=Asset->GetFName();
        FVector P=It->GetActorLocation()+Base;
        if(Key==TEXT("SM_StreetRow"))
        {
            const auto T=P-Origin(Fog::Tiger),H=P-Origin(Fog::Hall),S=P-Origin(Fog::Campus);
            if(P.Equals(FVector(11670,20940,0),1.)||P.Equals(FVector(14270,-160,0),1.)||
               (T.X< -1100&&T.X> -7600&&T.Y>3680&&T.Y<7170)||
               (H.Y>3680&&H.Y<6620&&S.X> -7600&&S.X<13200))Obsolete.Add(*It);
            continue;
        }
        if(Key==TEXT("SM_FreightShutter")){Obsolete.Add(*It);continue;}
        const TCHAR* Want=nullptr;
        if(Key==TEXT("SM_TigerMouth"))Want=TEXT("Wharf");
        if(Key==TEXT("SM_MainHall"))Want=TEXT("Underpass");
        if(Key==TEXT("SM_Campus"))Want=TEXT("Court");
        if(Key==TEXT("SM_EastStreet"))Want=TEXT("Freight");
        if(Key==TEXT("SM_NorthRail")||Key==TEXT("SM_TransferGround")||Key==TEXT("SM_EastForest"))Want=TEXT("Levee");
        if(!Want)continue;
        if(Chosen.Contains(Key)){Obsolete.Add(*It);continue;}
        const FString Path=FString::Printf(TEXT("/Game/Ridge/Field/%s/%s.%s"),Want,*Key.ToString(),*Key.ToString());
        auto* Correct=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Correct)return false;
        Chosen.Add(Key,C);Final.Add(Key,Correct);
    }
    for(const auto Key:{TEXT("SM_TigerMouth"),TEXT("SM_MainHall"),TEXT("SM_Campus"),TEXT("SM_TransferGround")})
        if(!Chosen.Contains(FName(Key)))return false;
    if(!Span&&!Chosen.Contains(TEXT("SM_EastStreet")))return false;
    if(Span&&!FogCircuit::CourtLink(Run,Origin(Fog::Hall)-Base))return false;
    if(!Span)FogCircuit::FreightLink(Run,-Base);
    if(!Run.LabDoors[0])
    {
        Run.BuildLab();
        if(!Run.LabDoors[0]||!Run.LabDoors[1]||Run.bMapFault)return false;
    }
    for(auto& Pair:Chosen)
    {
        UStaticMeshComponent* C=Pair.Value;
        if(C->GetStaticMesh()==Final[Pair.Key])continue;
        C->UnregisterComponent();
        const bool Ok=C->SetStaticMesh(Final[Pair.Key]);
        C->RegisterComponent();if(!Ok)return false;
    }
    for(auto* Hide:Obsolete)
    {
        Hide->SetActorHiddenInGame(true);
        Hide->GetStaticMeshComponent()->UnregisterComponent();
    }
    for(auto* Old:Cut)Old->SetActorEnableCollision(false);
    UE_LOG(LogTemp,Display,TEXT("CIRCUIT_LINK guides=%d cut=%d replaced=%d"),Chosen.Num(),Cut.Num(),Obsolete.Num());
    return true;
}
