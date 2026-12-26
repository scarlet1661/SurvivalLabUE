#include "FogRun.h"
#include "FogRoom.h"
#include "FogRivalKit.h"
#include "FogWatch.h"
#include "FogBasin.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"

bool AFogRun::FitBasinDrains()
{
    // A route from North Ridge or school loads the basin at a different datum.
    // Attach it to the same round that owns the two canal skins, exactly once.
    if(EbbTrace.IsValid())return true;
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_EbbWorks.SM_EbbWorks"));
    if(!Mesh)return false;
    auto* Part=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetStaticMesh(Mesh);
    Part->SetWorldLocation(BayOrigin());
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    const int32 Slot=Part->GetMaterialIndex(TEXT("EbbTrace"));
    if(Slot==INDEX_NONE)return false;
    EbbTrace=Part->CreateDynamicMaterialInstance(Slot);
    if(!EbbTrace.IsValid())return false;
    Part->RegisterComponent();
    BasinDrains=Part;
    return true;
}

void AFogRun::TickTide()
{
    const auto& S=R();
    float Level[3]={};
    const FVector Origin=BayOrigin();
    for(int I=0;I<2;++I)
    {
        Level[I+1]=Fog::Basin::Flow(I,S.Elapsed);
        // Drive both the advected ripples and the height with the round clock.
        // A menu, suspension or map preview cannot start a second tide timer.
        if(auto* Surface=WaterSkin[I].Get())
            Surface->SetVectorParameterValue(TEXT("Canal"),FLinearColor(Level[I+1],S.Elapsed,I==0?1.f:-1.f));
        if(auto* Actor=Water[I].Get())
        {
            auto P=Actor->GetActorLocation();
            const float Z=float(Origin.Z)+Fog::Basin::Height(Level[I+1]);
            if(!FMath::IsNearlyEqual(float(P.Z),Z,.001f))
            {
                P.Z=Z;
                Actor->SetActorLocation(P);
            }
        }
    }
    if(auto* Trace=EbbTrace.Get())
        Trace->SetVectorParameterValue(TEXT("BasinDepth"),FLinearColor(
            float(Origin.Z)+Fog::Basin::Height(Level[1]),float(Origin.Z)+Fog::Basin::Height(Level[2]),float(Origin.X)));
    if(auto* Canal=LeveeCanal.Get())
    {
        if(auto* Skin=CanalSkin.Get())
            Skin->SetVectorParameterValue(TEXT("Canal"),FLinearColor(Level[1],S.Elapsed,1.f));
        auto P=Canal->GetActorLocation();
        P.Z=Origin.Z-342.+Fog::Basin::Height(Level[1]);
        Canal->SetActorLocation(P);
    }
    if(S.MapId==1)Path.SetWater(Fog::Basin::Drag(Level[1]),Fog::Basin::Drag(Level[2]));
    LastFootfall.SetNumZeroed(S.Runners.Num());
    for(int32 I=0;I<S.Runners.Num();++I)
    {
        const auto& Who=S.Runners[I];
        auto* Ch=Who.Body.Get();
        if(!Ch)continue;
        const auto Foot=Ch->FootPoint()-Origin;
        const int32 Side=Fog::Basin::Channel(Foot);
        const float Flow=Level[Side];
        const bool Wet=Side&&Who.IsActive()&&!Ch->Transit.IsBusy()&&Ch->GetCharacterMovement()->IsMovingOnGround()
            &&Foot.Z<Fog::Basin::Height(Flow);
        Ch->WadeDrag=Wet?Fog::Basin::Drag(Flow):0.f;
        // Compare every step, including dry ones. Crossing the bank mid-stride
        // must not manufacture an impact. Use the planted ankle, not the root.
        if(LastFootfall[I]==Ch->Sole)continue;
        LastFootfall[I]=Ch->Sole;
        if(!Wet||Flow<=.025f||Ch->Stance==ERidgeStance::Prone)continue;
        const auto& Ankle=Ch->Contact[1-Ch->NextSupport];
        if(!Ankle.bPlanted||Fog::Basin::Channel(Ankle.World-Origin)!=Side)continue;
        if(auto* Surface=WaterSkin[Side-1].Get())
        {
            static const FName Waves[]={TEXT("Wake0"),TEXT("Wake1"),TEXT("Wake2"),TEXT("Wake3")};
            auto& Cursor=WakeCursor[Side-1];
            Surface->SetVectorParameterValue(Waves[Cursor],
                FLinearColor(float(Ankle.World.X),float(Ankle.World.Y),S.Elapsed));
            Cursor=(Cursor+1)%UE_ARRAY_COUNT(Waves);
        }
    }
}
FVector AFogRun::SupplyLocation()const
{
    return FogWatch::Current(R()).Drop;
}
void AFogRun::TickSupply()
{
    auto& S=R();
    if(S.SupplyWave>=3)return;
    const FVector Ground=SupplyLocation();
    const float Seconds=S.SupplyAt-S.Elapsed;
    if(Seconds<24&&!S.bAnnounced)
    {
        S.bAnnounced=true;NextHint=0;
        S.News(FString(FogWatch::Current(S).Title)+TEXT("    /    补给预计 24 秒后到达"));
        Notify(0,FString::Printf(TEXT("补给将抵达%s   /   注意进场对手    M 追踪"),FogWatch::Current(S).Title));
        Player().Body->Cue(TEXT("tick"),.21f,.73f);
    }
    if(Seconds<=13.f&&!Parcel)
    {
        Parcel=GetWorld()->SpawnActor<AFogPoint>(AFogPoint::StaticClass(),Ground+FVector(0,0,1400),FRotator::ZeroRotator);
        if(Parcel)
        {
            Parcel->CopyCase(*Node(0));
        }
    }
    if(Parcel)
    {
        // Approach and descent share the same position as the aircraft and its cable.
        const float T=FMath::SmoothStep(0.f,6.f,Seconds);
        const float In=FMath::SmoothStep(6.f,13.f,Seconds);
        Parcel->SetActorLocation(Ground+FVector(-7300*In,64*T*(1-T),1140*T+740*In));
    }
    if(Seconds>0)return;
    S.bSupply=true;S.NextFocus=S.NextSerial++;
    MakeCache(S.NextFocus,Ground);
    auto& Cache=S.Caches.Last();
    Cache.bSupply=true;
    if(Parcel)
    {
        Parcel->NodeId=Cache.Serial;
        Points.Add(Cache.Serial,Parcel);
        Parcel=nullptr;
    }
    else PlaceDrop(Cache);
    S.News(FString(FogWatch::Current(S).Title)+TEXT("    /    补给已到达"));
    Notify(0,TEXT("补给已抵达    /    M 查看地点"));
    if(FVector::Dist2D(Player().Body->FootPoint(),Ground)<1800)Player().Body->Cue(TEXT("thud"),.34f,.84f);
    ++S.SupplyWave;
    S.SupplyAt=S.SupplyWave==1?172.f:282.f;S.bAnnounced=false;
    NextHint=0;
}

// The same case inventory is shared. A more valuable replacement leaves the old item
// in the opened case, so another runner can actually recover it.
bool AFogRun::SwapItem(FFogRunner& Who,FFogCache& Bin,int32 Index)
{
    const auto* Pack=Who.Body->Pack();
    const int32 Item=Bin.Contents[Index];
    const auto& New=Fog::Goods(Item);
    int32 Cheap=-1,Limit=New.Value;
    for(int I=0;I<Who.Cargo.Num();++I)
    {
        const int32 Id=Who.Cargo[I];
        if(Who.Count(Id)<=Who.ProtectedCount(Id)||Id==7)continue;
        if(Bin.RoomSlot>=0&&!FogRoom::Fit(Bin.RoomSlot,Id,{}))continue;
        const auto& Old=Fog::Goods(Id);
        if(Old.Value>=Limit||Pack->Occupied()-Old.Cells+New.Cells>Pack->Capacity||
            Pack->Kg()-Old.Kg+New.Kg>Pack->MaxKg+.001f)continue;
        auto Candidate=Who;Candidate.Cargo[I]=Item;
        FFogGrid Grid(FogStore::BagWidth,Pack->Capacity);
        if(!FitBag(Candidate,Grid))continue;
        Cheap=I;Limit=Old.Value;
    }
    if(Cheap<0)return false;
    Swap(Who.Cargo[Cheap],Bin.Contents[Index]);
    ApplyCargo(Who);++Who.Repacked;return true;
}

// A dispatch runner wants the train, a surveyor wants the archive, and a
// collector wants a scheduled delivery. A hurt or late runner can abandon a job.
int32 AFogRun::RivalContract(FFogRunner& W,float Reserve)
{
    auto& S=R();
    if(Reserve<32||W.Link+W.SafetyMargin()<35||W.Switches>=5||W.Decision==0)return -1;
    const auto DutyType=FogRivalKit::Job(W.Id);
    const bool Courier=DutyType==FogRivalKit::Duty::Courier;
    const bool Survey=DutyType==FogRivalKit::Duty::Survey;
    const bool Collector=DutyType==FogRivalKit::Duty::Collector||W.Id==S.Visitor;
    if(Collector)
    {
        const int TargetWave=W.Id==7?1:0;
        if(!W.bSpecial&&S.Elapsed<(TargetWave==0?109.f:202.f))
        {
            if(S.SupplyWave>TargetWave)
            {
                const auto* C=S.Cache(S.NextFocus);
                if(C&&C->Contents.Num()&&!W.Visited.Contains(C->Serial))return C->Serial;
                return -1;
            }
            if(W.Collected>=4||S.SupplyAt-S.Elapsed<22)
            {
                // Visit different public stations while awaiting the announced arrival.
                if(!W.bRelayRead&&W.Collected>=2)return Fog::Relay;
                if(W.Order==0)return Fog::Dispatch;
                if(W.Order==1)return Fog::Receipt;
                const FVector Here=W.Body->FootPoint();
                const FVector Toward=S.bAnnounced?SupplyLocation():Spot((W.Decision+W.Id)%2?Fog::Relay:Fog::Echo);
                double Best=DBL_MAX;int32 Goal=-1;
                for(const auto& C:S.Caches)
                {
                    if(C.Serial>=Fog::FirstDrop||W.Visited.Contains(C.Serial))continue;
                    const double Cost=FVector::Dist2D(Toward,C.Position)+.29*FVector::Dist2D(Here,C.Position);
                    if(Cost<Best){Goal=C.Serial;Best=Cost;}
                }
                if(Goal>=0)return Goal;
            }
        }
    }
    else if(Courier&&W.Collected>0&&(S.TrainAt<0||S.TrainAt+56>S.Elapsed))
    {
        if(W.Order<2)return W.Order==0?Fog::Dispatch:Fog::Receipt;
        return Fog::Train;
    }
    else if(Survey&&W.Collected>0)
    {
        if(W.bEcho&&(S.AirAt<0||S.AirAt+34>S.Elapsed))return Fog::Air;
        if(S.EchoBy<0&&S.Elapsed<88&&CanTake(W,-1))return Fog::Echo;
    }
    return -1;
}
bool AFogRun::AttendGoal(FFogRunner& W)
{
    auto& S=R();
    auto* AI=W.Pilot.Get();
    if(!AI||!W.Body.IsValid()||W.Target<0)return false;
    const int32 Id=W.Target;
    if(Id!=Fog::Echo&&Id!=Fog::Air&&Id!=Fog::Train)return false;
    if(Near(W)!=Id)return false;
    // TickPilot already attempted a reload. No supplies must not lock a gate.
    bool Wait=false;
    if(Id==Fog::Echo&&!W.bEcho&&S.EchoBy<0&&W.Link>33&&CanTake(W,-1))
    {
        if(S.Decoder<0||S.Decode>=12)Use(W.Id);
        Wait=S.EchoBy<0;
    }
    if(Id==Fog::Air&&W.bEcho)
    {
        if(S.AirAt<0)Use(W.Id);
        Wait=S.AirAt>S.Elapsed;
    }
    if(Id==Fog::Train&&W.Order==2)Wait=S.TrainAt>S.Elapsed;
    if(Wait)
    {
        AI->Watch();W.LastMoved=S.Elapsed;W.NextPlan=S.Elapsed+.2f;
        return true;
    }
    return false;
}
