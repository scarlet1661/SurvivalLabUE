#include "FogRun.h"
#include "FogFreightSpan.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

// Tiger's field case 01 is at (-3720,-1200) in the source layout.
// Its short side faces the approach lane.
// Only the view belongs to the sublevel. The round owns every serial.
namespace FogYard
{
    constexpr double Lip=15380.;
    constexpr int Site=1;
    bool Inside(const FVector& P){return P.X>=Lip;}
    void RemoveView(AFogPoint* Point)
    {
        if(!Point)return;
        if(auto* Wall=Point->CaseWall.Get())Wall->Destroy();
        Point->Destroy();
    }
}

bool AFogRun::EnterFreightYard(ULevel& Chunk)
{
    auto& S=R();
    if((!bReady&&!S.bAway)||S.bEnded||S.MapId!=0||Chunk.GetWorld()!=GetWorld())return false;
    if(FreightRoom.IsValid())return FreightRoom->GetLevel()==&Chunk;
    if(!FitTiger(Chunk,FVector(AFogFreightSpan::TigerX,0,0)))return false;
    auto& Visit=S.Districts.FindOrAdd(Fog::Tiger);
    // Refuse a different owner for a parked serial rather than overwrite it.
    for(const auto& C:Visit.Away)if(S.Cache(C.Serial)||Node(C.Serial))return false;
    const bool New=!Visit.Cases.Contains(FogYard::Site);
    if(New&&(S.Cache(S.NextSerial)||Node(S.NextSerial)))return false;
    auto Asset=[](const TCHAR* Name)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
    };
    auto* Shell=Asset(TEXT("FreightShell"));
    auto* Table=Asset(TEXT("WatchRack"));
    auto* Radio=Asset(TEXT("WatchSet"));
    auto* Dial=Asset(TEXT("WatchIllum"));
    if(!Shell||!Table||!Radio||!Dial)return false;
    const FTransform Frame(FVector(16600,-1200,0));
    FActorSpawnParameters Params;
    Params.OverrideLevel=&Chunk;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Room=GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),Frame,Params);
    if(!Room)return false;
    Room->Tags.Add(TEXT("TigerTransfer"));
    auto* Root=Room->GetStaticMeshComponent();
    Root->SetMobility(EComponentMobility::Movable);
    Root->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Root->SetCanEverAffectNavigation(false);
    Root->SetStaticMesh(Shell);
    auto Panel=[&](FVector At,FVector Size)
    {
        auto* Box=NewObject<UBoxComponent>(Room,NAME_None,RF_Transient);
        Box->SetupAttachment(Root);
        Box->SetRelativeLocation(At);
        Box->InitBoxExtent(Size);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCanEverAffectNavigation(false);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->RegisterComponent();
        return Box;
    };
    // Same inside clearances as the freight shell, without the workbench.
    Panel({0,0,7.5},{303,122,7.5});
    Panel({0,0,253},{303,122,6});
    Panel({298,0,131},{5,113,116});
    for(double Sign:{-1.,1.})
    {
        Panel({0,Sign*117,131},{303,5,116});
        Panel({-297,Sign*108,131},{6,4,116});
    }
    auto Part=[&](UStaticMesh* Mesh,FVector At,double Yaw)
    {
        auto* View=NewObject<UStaticMeshComponent>(Room,NAME_None,RF_Transient);
        View->SetupAttachment(Root);
        View->SetStaticMesh(Mesh);
        View->SetRelativeLocationAndRotation(At,FRotator(0,Yaw,0));
        View->SetCanEverAffectNavigation(false);
        View->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        View->RegisterComponent();
        return View;
    };
    const FVector Bench(-80,146,0),SetAt=Bench+FVector(0,0,68.4);
    Part(Table,Bench,90);
    Panel(Bench+FVector(0,0,34),{34,18,34});
    Part(Radio,SetAt,-90);
    auto* Scale=Part(Dial,SetAt,-90);
    Scale->SetCastShadow(false);
    Scale->SetVisibility(Visit.bReceiverOn&&!Visit.bReceiverBroken);
    const auto Bound=Radio->GetBoundingBox().TransformBy(FTransform(FRotator(0,-90,0),SetAt));
    auto* Target=Panel(Bound.GetCenter(),Bound.GetExtent());
    if(!MakeFreightDoors(*Room,Frame,Fog::Tiger,2)){Room->Destroy();return false;}
    if(New)
    {
        auto& Case=Visit.Away.AddDefaulted_GetRef();
        Case.Serial=S.NextSerial++;
        Case.Position=Frame.TransformPosition({180,0,15});
        Case.bSupply=true;
        Case.Contents={0,1,2,3};
        Visit.Cases.Add(FogYard::Site,Case.Serial);
    }
    // Mount atomically. On any failure the off-map records stay untouched.
    TArray<int32> Mounted;
    for(auto& C:Visit.Away)
    {
        auto* Point=PlaceDrop(C);
        if(Point)Mounted.Add(C.Serial);
        if(!Point||(C.bSupply&&!Point->CaseWall.IsValid())||
           (C.bRelocated&&!Point->MoveCase(C,C.Position,C.CaseRotation)))
        {
            for(int Serial:Mounted)
            {
                FogYard::RemoveView(Node(Serial));
                Points.Remove(Serial);
            }
            Room->Destroy();return false;
        }
    }
    S.Caches.Append(MoveTemp(Visit.Away));
    FreightRoom=Room;ReceiverHit=Target;ReceiverDial=Scale;
    UE_LOG(LogTemp,Display,TEXT("VISIT_IN level=%s site=01 serial=%d restored=%d receiver=%d/%d"),
        *Chunk.GetOutermost()->GetName(),Visit.Cases.FindChecked(FogYard::Site),Mounted.Num(),
        Visit.bReceiverOn,Visit.bReceiverBroken);
    return true;
}

bool AFogRun::LeaveFreightYard()
{
    if(!FreightRoom.IsValid())return true;
    auto& S=R();
    // Do not remove a floor from under a live runner or a body in flight.
    for(const auto& W:S.Runners)
        if(W.IsActive()&&W.Body.IsValid()&&FogYard::Inside(W.Body->FootPoint()))return false;
    for(const auto& C:S.Caches)
        if(FogYard::Inside(C.Position))
        {
            const auto* Point=Node(C.Serial);
            if(C.ClaimedBy>=0||!Point||Point->Falling)return false;
        }
    SaveFreightDoors(Fog::Tiger,2);
    auto& Visit=S.Districts.FindChecked(Fog::Tiger);
    // Ownership follows final physical location, not the original box.
    // A case hauled out stays with the active street and cannot be rolled again.
    for(int I=S.Caches.Num()-1;I>=0;--I)
    {
        auto& C=S.Caches[I];
        if(!FogYard::Inside(C.Position))continue;
        FogYard::RemoveView(Node(C.Serial));
        Points.Remove(C.Serial);
        Visit.Away.Add(MoveTemp(C));
        S.Caches.RemoveAt(I);
    }
    FreightRoom->Destroy();
    FreightRoom.Reset();ReceiverHit.Reset();ReceiverDial.Reset();
    for(int I:{2,3})FreightDoors[I]=FFreightDoor{};
    UE_LOG(LogTemp,Display,TEXT("VISIT_OUT parked=%d door=%.1f/%.1f"),Visit.Away.Num(),
        Visit.Wings[0].Angle,Visit.Wings[1].Angle);
    return true;
}

bool AFogRun::FacingReceiver()const
{
    const auto* User=Player().Body.Get();
    if(!User||!ReceiverHit.IsValid()||!ReceiverDial.IsValid())return false;
    const auto Eye=User->FieldEye();
    if(FVector::DistSquared(Eye,ReceiverHit->GetComponentLocation())>FMath::Square(230.))return false;
    FHitResult Hit;
    return GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+User->AimHeading().Vector()*180.,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FreightRadio),false,User))&&Hit.GetComponent()==ReceiverHit.Get();
}

void AFogRun::StrikeReceiver(const FHitResult& Hit)
{
    if(!ReceiverHit.IsValid()||Hit.GetComponent()!=ReceiverHit.Get()||!ReceiverDial.IsValid())return;
    auto& Visit=R().Districts.FindChecked(Fog::Tiger);
    if(Visit.bReceiverBroken)return;
    Visit.bReceiverBroken=true;Visit.bReceiverOn=false;
    ReceiverDial->SetVisibility(false);
    UE_LOG(LogTemp,Display,TEXT("VISIT_BROKEN receiver disabled"));
}
