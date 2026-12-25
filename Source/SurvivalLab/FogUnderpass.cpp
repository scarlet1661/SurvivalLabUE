#include "FogRun.h"
#include "FogEdge.h"
#include "Algo/Reverse.h"
#include "FogHallDeck.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/PackageName.h"
#include "Misc/CommandLine.h"

bool AFogRun::OpenUnderpass()
{
    const bool Lab=R().EntryMap()==Fog::Lab;
    if(bWalkOpen||bWalkFault)return bWalkOpen;
    // The upper facade in the hall variant has both surface crossings cut into it.
    if(!Lab&&!OpenCourt())
    {
        if(bCourtFailed)bWalkFault=true;
        return false;
    }
    if(!PassageSince)
    {
        PassageSince=FPlatformTime::Seconds();
        const TCHAR* Name=Lab?TEXT("/Game/Ridge/Field/Underpass/WalkFromLab"):TEXT("/Game/Ridge/Field/Underpass/WalkFromHall");
        if(FPackageName::DoesPackageExist(Name))
        {
            ULevelStreamingDynamic::FLoadLevelInstanceParams Args(GetWorld(),Name,FTransform(R().StreetBase(Fog::Hall)));
            Args.bInitiallyVisible=true;
            bool Ok=false;
            Underpass=ULevelStreamingDynamic::LoadLevelInstance(Args,Ok);
            if(Ok&&Underpass.IsValid()){Underpass->bShouldBlockOnLoad=false;return false;}
        }
    }
    auto* Link=Underpass.Get();
    if(Link&&Link->IsLevelVisible())
    {
        if(CheckUnderpass(Link->GetLoadedLevel()))
        {
            bWalkOpen=true;
            UE_LOG(LogTemp,Display,TEXT("B1_WALK_READY home=%d active=%d"),R().EntryMap(),R().MapId);
            return true;
        }
    }
    else if(Link&&Link->GetLevelStreamingState()!=ELevelStreamingState::FailedToLoad&&
            FPlatformTime::Seconds()-PassageSince<35.)return false;
    if(Link)Link->SetIsRequestingUnloadAndRemoval(true);
    bWalkFault=true;
    UE_LOG(LogTemp,Warning,TEXT("B1_WALK_CLOSED barrier kept on missing assembly"));
    return false;
}

bool AFogRun::CheckUnderpass(ULevel* Link)
{
    if(!Link)return false;
    auto& S=R();
    const bool Lab=S.EntryMap()==Fog::Lab;
    TMap<int32,TWeakObjectPtr<AFogPoint>> Remote;
    TArray<ARidgeBarrier*> Cut;
    int Floor=0,Side=0,Frame=0,Cover=0,Span=0;
    for(const auto& Handle:Link->Actors)
    {
        AActor* A=Handle;
        if(!IsValid(A))continue;
        if(auto* N=Cast<AFogPoint>(A))
        {
            const auto Id=N->NodeId;
            if(!Node(Id)||Remote.Contains(Id)||!A->ActorHasTag(TEXT("PassagePoint"))||
               (Id<Fog::Relay&&(!N->Frame->GetStaticMesh()||!N->Lid->GetStaticMesh()||!N->BundleAsset)))return false;
            Remote.Add(Id,N);
        }
        if(auto* B=Cast<ARidgeBarrier>(A))
        {
            if(!B->GetActorEnableCollision()||!B->Shape->IsCollisionEnabled())return false;
            Floor+=B->ActorHasTag(TEXT("PassageFloor"));
            Frame+=B->ActorHasTag(TEXT("PassageEdge"));
            Side+=B->ActorHasTag(TEXT("PassageWall"));
        }
        if(auto* M=Cast<AStaticMeshActor>(A))
        {
            if(!M->GetStaticMeshComponent()->GetStaticMesh())return false;
            Cover+=M->ActorHasTag(TEXT("PassageShell"));
            Span+=M->ActorHasTag(TEXT("PassageSpan"));
        }
    }
    const int Peer=Lab?Fog::Hall:Fog::Lab;
    if(Remote.Num()!=Fog::Relay+2||Floor!=8||Side!=15||Frame!=(Lab?3:1)||Span!=1||Cover!=2||
        !Remote.FindRef(0).IsValid()||!Remote.FindRef(0)->GetActorLocation().Equals(S.StreetBase(Peer)+FVector(-4310,0,0),1.))return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("B1MissingFloor")))return false;
#endif
    for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
    {
        if(It->GetLevel()!=GetWorld()->PersistentLevel)continue;
        const auto P=It->GetActorLocation(),H=It->HalfSize;
        if(Lab?(P.Equals(FVector(-5030,0,196),1.)&&H.Equals(FVector(13,2713,196),1.)):
            ((P.Equals(FVector(5200,0,-179),1.)&&H.Equals(FVector(13,233,158),1.))||
             (FVector(P.X,FMath::Abs(P.Y),P.Z).Equals(FVector(5178,124.5,26),1.)&&H.Equals(FVector(13,137.5,366),1.))))
            Cut.Add(*It);
    }
    ULevel* Shell=Lab?GetWorld()->PersistentLevel.Get():Court->GetLoadedLevel();
    AStaticMeshActor* Old=nullptr;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        const UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();
        if(It->GetLevel()==Shell&&Mesh&&Mesh->GetFName()==(Lab?TEXT("SM_CoreLab"):TEXT("SM_MainHall"))&&!It->IsHidden())
        {
            if(Old)return false;
            Old=*It;
        }
    }
    if(!Old||Cut.Num()!=(Lab?1:3))return false;
    if(Lab&&!FogHall::Fit(*Link,S.StreetBase(Fog::Hall)))return false;
    if(!FogEdge::Fit(*Link))return false;
    // Restore the opposite district's actual opened and hauled cases before making it accessible.
    if(S.bAway||S.bFromHall)
    {
        const int Parked=S.MapId==Fog::Hall?Fog::Lab:Fog::Hall;
        if(auto* Visit=S.Districts.Find(Parked))
        {
            for(auto& C:Visit->Away)
            {
                auto* N=Parked==Peer?Remote.FindRef(C.Serial).Get():Node(C.Serial);
                if(!N||!N->FitHousing(C,Parked,INDEX_NONE)||(C.bRelocated&&!N->MoveCase(C,C.Position,C.CaseRotation)))return false;
                if(C.bLabDisplay&&!N->DisplayLab(C,S.StreetBase(Parked),false))return false;
                N->SetOpening(C.Opening);
                N->ShowStock(C,false,C.bSearched);
            }
        }
    }
    if(!Lab&&!LabDoors[0])
    {
        BuildLab();
        if(!LabDoors[0]||!LabDoors[1])return false;
    }
    S.PassageHome=S.EntryMap();
    OtherWing=MoveTemp(Remote);
    if(S.MapId!=S.EntryMap())BindWing(S.MapId);
    Old->SetActorHiddenInGame(true);
    for(auto* Stop:Cut)Stop->SetActorEnableCollision(false);
    return true;
}

void AFogRun::BindWing(int32 Area)
{
    // Only district-owned cases and exits share local numbers. Loose gear and remains
    // keep globally unique serials in the running round and never change owners here.
    for(auto& Pair:OtherWing)
    {
        auto& Current=Points.FindChecked(Pair.Key);
        auto* Next=Pair.Value.Get();
        Pair.Value=Current.Get();
        Current=Next;
    }
    R().MapId=Area;
    Path.Datum=R().StreetBase();
    Path.Gather(GetWorld(),false);
}

void AFogRun::TickUnderpass()
{
    auto& S=R();
    auto* Ch=Player().Body.Get();
    if(!Ch||S.bEnded||!Player().IsActive())return;
    const bool Below=S.MapId==Fog::Lab;
    const FVector Feet=Ch->FootPoint();
    const FVector H=Feet-S.StreetBase(Fog::Hall);
    // Surface traffic over the corridor never changes districts.
    const bool Tunnel=H.X>5170.&&H.X<10580.&&FMath::Abs(H.Y)<248.&&H.Z<-209.;
    const bool Lost=H.Z<-549.&&H.X>4900&&H.X<10700&&FMath::Abs(H.Y)<300;
    if(!Tunnel&&!Lost)return;
    if(Lost||!Underpass.IsValid()||!Underpass->IsLevelVisible())
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        const FVector Pad=Below?FVector(10950,0,-416):FVector(4820,0,-320);
        Ch->SetActorLocation(S.StreetBase(Fog::Hall)+Pad+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        S.Previous=Player().LastSafe=Ch->FootPoint();
        Notify(0,TEXT("通道异常 · 已退回入口"));
        return;
    }
    if(Below?H.X>7620.:H.X<8100.)return;
    if(Hauling())EndHaul();
    if(Player().Activity==EFogActivity::Search)Abort(Player());
    for(auto& Pair:OtherWing)if(!Pair.Value.IsValid()||!Node(Pair.Key))return;
    for(auto& W:S.Runners)
    {
        if(W.Id&&W.IsActive())
        {
            if(Hauling(W.Id))EndHaul(W.Id);
            if(W.Activity==EFogActivity::Search)Abort(W);
            W.Target=INDEX_NONE;
            W.NextPlan=S.Elapsed;
        }
        Swap(W.Visited,W.OtherLevelVisited);
    }
    const int Target=Below?Fog::Hall:Fog::Lab;
    auto& Parked=S.Districts.FindOrAdd(S.MapId).Away;
    for(int i=S.Caches.Num()-1;i>=0;--i)
        if(S.Caches[i].Serial<Fog::Relay)
        {
            Parked.Add(MoveTemp(S.Caches[i]));
            S.Caches.RemoveAt(i,1,EAllowShrinking::No);
        }
    BindWing(Target);
    auto& Stored=S.Districts.FindOrAdd(Target).Away;
    if(Stored.IsEmpty())
    {
        for(int i=0;i<Fog::Relay;++i)
        {
            if(S.bFromHall&&Target==Fog::Hall)
            {
                // A legacy cold-start receipt never included the original floor stock.
                // Do not mint a fresh load of loot by walking back after a crash.
                auto& Empty=S.Caches.AddDefaulted_GetRef();
                Empty.Serial=i;Empty.Position=Spot(i);Empty.bSearched=true;Empty.Opening=1.f;
                if(!Node(i)->FitHousing(Empty,Target,INDEX_NONE)){bMapFault=true;return;}
                Node(i)->SetOpening(1.f);
                Node(i)->ShowStock(Empty,false,true);
            }
            else
            {
                MakeCache(i,Spot(i));
                if(!Node(i)||!Node(i)->FitHousing(S.Caches.Last(),Target,INDEX_NONE)){bMapFault=true;return;}
                if(Target==Fog::Lab&&(!Node(i)||!Node(i)->DisplayLab(S.Caches.Last(),S.StreetBase(),true)))
                {bMapFault=true;UE_LOG(LogTemp,Error,TEXT("Invalid B1 arrival %d"),i);return;}
            }
        }
        Path.Gather(GetWorld(),false);
    }
    else
    {
        Algo::Reverse(Stored);
        S.Caches.Append(MoveTemp(Stored));
    }
    bLabChoice=false;
    S.Trail.Reset();S.Trail.Add(Feet);
    S.LastCache=S.MarkNode=S.BeyondLabGate=INDEX_NONE;
    S.bManualTrack=false;
    S.Focus=0;
    if(!S.bRouteMuted)
    {
        if(!Below&&!S.bLabAdmit)Track(0,Fog::AccessDesk,true);
        else if(Below)Track(1,NearestGate(Player()),true);
    }
    RefreshRoute();
    UE_LOG(LogTemp,Display,TEXT("B1_WALK_SWITCH active=%d elapsed=%.3f cases=%d door=%.2f box=%d"),Target,S.Elapsed,S.Caches.Num(),S.LabTravel,Player().Count(7));
}
