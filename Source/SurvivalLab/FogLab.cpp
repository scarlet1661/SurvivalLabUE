#include "FogRun.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

// Each leaf shares its actor with the blocking volume. The 06 pivot is 304 cm
// behind the face in the original cabin authoring frame. Opening never sweeps
// towards a player and the 28 cm pockets in District/lab.py are closed.
void AFogRun::BuildLab()
{
    auto* Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_CabinDoor06.SM_CabinDoor06"));
    if(!Asset){bMapFault=true;return;}
    for(int I=0;I<2;++I)
    {
        const FTransform Pose(R().StreetBase(Fog::Lab)+Fog::FStreet::Leaf(I,R().LabTravel));
        auto* Door=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,
            nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Door){bMapFault=true;return;}
        Door->HalfSize=FVector(8,62,107);
        Door->Shape->SetMobility(EComponentMobility::Movable);
        Door->FinishSpawning(Pose);
        auto* Panel=NewObject<UStaticMeshComponent>(Door,NAME_None,RF_Transient);
        Panel->SetupAttachment(Door->Shape);
        Panel->SetMobility(EComponentMobility::Movable);
        Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panel->SetGenerateOverlapEvents(false);
        Panel->SetStaticMesh(Asset);
        Panel->SetRelativeLocation(FVector(-304,0,-107));
        Panel->RegisterComponent();
        LabDoors[I]=Door;
    }
}
const TCHAR* AFogRun::LabGateBlocker()const
{
    if(!R().bLabAdmit)return TEXT("先搜索 06 门禁台");
    return R().LabTravel<1.f?TEXT("06 号门开启中"):nullptr;
}

void AFogRun::ReadAccess(int Id,int Serial)
{
    auto& S=R();
    if(S.MapId!=Fog::Lab||Id!=0||S.bLabAdmit||Serial!=Fog::AccessDesk)return;
    const auto* C=S.Cache(Serial);
    if(!C||!C->bSearched||Near(Player())!=Serial)return;
    S.bLabAdmit=true;
    S.News(TEXT("06 门禁已核验"));
    if(auto* Body=Player().Body.Get())Body->Cue(TEXT("box"),.38f,.68f);
}
void AFogRun::TickLab(float Dt)
{
    auto& S=R();
    if(!S.bLabAdmit||S.LabTravel>=1.f)return;
    S.LabTravel=FMath::Min(1.f,S.LabTravel+Dt/1.65f);
    for(int I=0;I<2;++I)LabDoors[I]->SetActorLocation(S.StreetBase(Fog::Lab)+Fog::FStreet::Leaf(I,S.LabTravel));
    if(S.LabTravel>=1.f)
    {
        Notify(0,TEXT("06 号门已开 · 沿档案走廊向东"));
        Path.Gather(GetWorld(),false);
        if(S.MarkNode==Fog::AccessDesk&&!S.bRouteMuted)Track(0,S.BeyondLabGate>=0?S.BeyondLabGate:Fog::RecordsCase,true);
        else RefreshRoute();
    }
}
