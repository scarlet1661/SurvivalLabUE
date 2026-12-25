#include "FogCareer.h"
#include "Engine/World.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

int32 FFogRound::MailCarrier()const
{
    for(const auto& W:Runners)if(W.bMail)return W.Id;
    return INDEX_NONE;
}

namespace Fog
{
    const FLineJob& LineJob(int32 Leg)
    {
        static const FLineJob Route[]={
            {TEXT("北岭来电"),TEXT("领取中转箱，到北线中继台接通电源。"),TEXT("背包永久增加 2 格"),0,Relay,1060,480,68.f},
            {TEXT("跨渠联运"),TEXT("领取中转箱，在南线 A 登记，再到 B 站签收。"),TEXT("扫描冷却永久缩短 25%"),1,Receipt,1580,660,92.f},
            {TEXT("回声归档"),TEXT("领取中转箱，在回声舱解码并同步记录。"),TEXT("每次出发多一个急救包"),-1,Echo,2070,880,78.f}
        };
        return Route[FMath::Clamp(Leg,0,2)];
    }
    int32 LineLeg(const FFogLedger& L,int32 Map)
    {
        const int Stage=L.LineRuns%3;
        return Stage==2?Stage:Map==1?1:0;
    }
    int32 LineNode(const FFogRound& S)
    {
        // The opening delivery is just beyond the first district, on the
        // ordinary commission route. Later runs visit different clear pads.
        if(S.Line.Leg==0)return 1;
        if(S.Line.Leg==1)return 10;
        return S.MapId==0?2:12;
    }
    int32 NextDesk(const FFogRound& S,const FFogRunner& W)
    {
        if(S.Line.Leg==1&&W.Order==0)return Dispatch;
        return LineJob(S.Line.Leg).Desk;
    }
    int32 LinePay(const FFogRound& S)
    {
        return LineJob(S.Line.Leg).Price+S.Level*320;
    }
    FString LineHint(const FFogRound& S,const FFogRunner& W)
    {
        const auto& L=S.Line;
        if(!W.bMail&&Quiet(S))return TEXT("浓雾静默");
        if(L.bGone)return L.bVerified?TEXT("对手已交付中转箱"):TEXT("对手带箱撤离，未核验");
        if(W.bMail)
        {
            if(L.bVerified)return TEXT("已核验，带箱撤离");
            if(L.bCheckIn)return L.Leg==2&&S.Decode<12.f?TEXT("解码中，留在 14 米内"):TEXT("留在站点 4 米内");
            if(L.Leg==1&&W.Order==0)return TEXT("到南线 A 登记");
            if(L.Leg==1)return TEXT("到回执 B 签收");
            return L.Leg==2?TEXT("在回声舱按 F 同步"):TEXT("在中继台按 F 接电");
        }
        const auto* C=S.Cache(L.CacheId);
        if(!C||!C->ChartedFor(W))return TEXT("追踪橙箱");
        return C->bSearched?TEXT("靠近橙箱按 8 接单"):TEXT("先按 F 搜索橙箱");
    }
    FString LineDetail(const FFogRound& S,const FFogRunner& W)
    {
        const auto& L=S.Line;
        if(!W.bMail&&Quiet(S))return TEXT("广播恢复后查看中转记录");
        if(L.bGone)return TEXT("改走委托或带货撤离");
        if(W.bMail)
        {
            if(L.bVerified&&S.bPractice)return TEXT("可带箱撤离，演练不结算");
            if(L.bVerified&&L.bScheduled)return TEXT("任一开放出口均可交件");
            if(L.bVerified)return TEXT("本区加单，仅结算酬金");
            if(L.Leg==2&&L.bCheckIn&&S.Decode<12.f)return TEXT("解码完成后回到 4 米内核验");
            if(L.bCheckIn)return TEXT("离开会中断，本次进度重置");
            return S.bPractice?TEXT("核验后带箱撤离，演练不结算"):TEXT("未核验直接撤离仅得 280 CR");
        }
        const auto* C=S.Cache(L.CacheId);
        if(!C||!C->ChartedFor(W))return TEXT("标记为上次广播位置");
        return TEXT("占 2 格和 1.4 kg，途中广播位置");
    }
    void PayLine(FFogRound& S,const FFogRunner& W)
    {
        auto& L=S.Line;
        if(!W.bMail||L.bGone||L.bDelivered||S.bPractice||W.Outcome!=EFogOutcome::Evacuated)return;
        L.bDelivered=true;
        L.Credit=L.bVerified?LinePay(S):280;
        if(L.bVerified&&L.Deadline>=S.Elapsed)L.SpeedPay=LineJob(L.Leg).Express;
        if(L.bVerified&&L.bScheduled&&S.Pending.LineRuns%3==L.Leg)++S.Pending.LineRuns;
        S.Bonus+=L.Credit+L.SpeedPay;
    }
}

bool AFogRun::MailAt(int32 Id)const
{
    return Id>=0&&R().Line.CacheId==Id&&!R().Line.bGone;
}
bool AFogRun::HasLoad(const FFogRunner& W)const
{
    return (W.Id==0&&R().Watch.bCopied)||W.bMail||!W.Cargo.IsEmpty()||!W.Spares.IsEmpty()||W.bEcho||W.Order==2;
}
bool AFogRun::HasCargoSpace(const FFogRunner& W)const
{
    const auto* Pack=W.Body.IsValid()?W.Body->Pack():nullptr;
    return Pack&&FitsExtra(W,FogStore::Mail);
}
int32 AFogRun::LineTarget(const FFogRunner& W)const
{
    const auto& S=R();
    if(S.Line.bGone)return HasLoad(W)?NearestGate(W):Assignment();
    if(W.bMail)return S.Line.bVerified?ParcelGate(W):Fog::NextDesk(S,W);
    if(const auto* C=S.Cache(S.Line.CacheId);C&&C->ChartedFor(W))return C->Serial;
    return Fog::Broadcast;
}
bool AFogRun::TakeMail(FFogRunner& W,int32 Id)
{
    auto& S=R();
    auto* C=S.Cache(Id);
    if(!bReady||S.bEnded||!W.IsActive()||!W.Body.IsValid()||
        W.Body->Transit.IsBusy()||!MailAt(Id)||!C||!C->CanTakeKind(W,FogStore::Mail)||
        S.MailCarrier()>=0||Near(W)!=Id)return false;
    if(!W.bHasPack){Notify(W.Id,TEXT("先从箱内装备背包，再接中转箱。"));return false;}
    if(!HasCargoSpace(W))
    {
        Notify(W.Id,TEXT("中转箱需 2 格和 1.4 kg，按 G 放回物资。"));return false;
    }
    auto& L=S.Line;
    L.CacheId=-1;
    W.bMail=true;
    W.Visited.Add(Id);
    if(Id<Fog::FirstDrop)W.AreaMask|=1<<Fog::Area(C->Position);
    ApplyCargo(W);
    if(L.Deadline<0)L.Deadline=S.Elapsed+Fog::LineJob(L.Leg).Seconds;
    L.Echo=C->Position; L.LastPing=S.Elapsed;L.NextPing=S.Elapsed+12.f;
    W.Body->MulticastCollect();
    W.NextPlan=0;
    L.ReviewAt=S.Elapsed;L.OperatorId=-1;
    UE_LOG(LogTemp,Display,TEXT("FOG_PARCEL owner=%d at=%.2f node=%d deadline=%.1f"),W.Id,S.Elapsed,Id,L.Deadline);
    if(W.Id==0)
    {
        S.News(S.NameOf(W.Id)+TEXT(" 接走了中转箱"));
        Track(7);
        FieldCue(TEXT("accept"),.44f);
        Notify(0,TEXT("中转箱已装好，每 12 秒公开一次位置。"));
    }
    else
    {
        S.StationNews(S.NameOf(W.Id)+TEXT("   接走中转箱"),true);
        NextHint=0;
    }
    return true;
}
void AFogRun::LeaveMail(FFogRunner& W)
{
    if(!bReady||R().bEnded||!W.bMail||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy())return;
    if(!W.Body->GetCharacterMovement()->IsMovingOnGround()){Notify(W.Id,TEXT("请落地后再放下中转箱。"));return;}
    auto& S=R();
    auto& New=S.Caches.AddDefaulted_GetRef();
    New.Position=W.Body->FootPoint();New.Serial=S.NextSerial;New.bSearched=true;New.Opening=1;
    if(!PlaceDrop(New)){S.Caches.Pop();Notify(W.Id,TEXT("当前无法放下中转箱。"));return;}
    S.Line.CacheId=New.Serial; ++S.NextSerial;
    W.bMail=false;ApplyCargo(W);
    S.Line.bCheckIn=false;S.Line.Charge=0;
    if(W.Id==0)
    {
        Track(HasLoad(W)?1:7);
        Notify(0,TEXT("中转箱已放回地面，其他人可以接手。"));
    }
}
void AFogRun::RegisterLine(FFogRunner& W,int32 Desk)
{
    auto& S=R();auto& L=S.Line;
    if(!W.bMail||L.bVerified||L.bCheckIn||Fog::NextDesk(S,W)!=Desk||
        Desk!=Fog::LineJob(L.Leg).Desk||Near(W)!=Desk)return;
    L.bCheckIn=true;
    L.Charge=0;
    L.NextPing=S.Elapsed;
    if(!W.Id)
    {
        Track(7);
        FieldCue(TEXT("accept"),.32f,.81f);
        Notify(0,L.Leg==2&&S.Decode<12?TEXT("14 米内解码，完成后回到舱边 4 米内。"):TEXT("正在核验，请守在终端 4 米内。"));
    }
}
bool AFogRun::AtDesk(const FFogRunner& W)const
{
    const auto& L=R().Line;
    return W.bMail&&L.bCheckIn&&W.Body.IsValid()&&W.IsActive()&&
        FVector::Dist2D(W.Body->FootPoint(),Spot(Fog::LineJob(L.Leg).Desk))<=400;
}
void AFogRun::TickLine(float Dt)
{
    auto& S=R(); auto& L=S.Line;
    if(S.bFork&&!S.bManualTrack&&S.Focus==1&&Player().Body.IsValid()&&
        Player().Body->FootPoint().X>-3780.f)
        Track(S.Contract==0&&S.Chapter==0&&Player().Count(1)&&!L.bGone&&L.CacheId==1?7:6);
    const int Id=S.MailCarrier();
    if(L.bGone)return;
    if(Id<0)
    {
        if(S.Elapsed>=L.NextPing&&!Fog::Quiet(S))
        {
            if(const auto* C=S.Cache(L.CacheId);C&&C->FallenId>=0)
            {
                L.Echo=C->Position;L.LastPing=S.Elapsed;L.NextPing=S.Elapsed+12.f;NextHint=0;
                if(S.Focus==7)FieldCue(TEXT("ping"),.22f);
            }
        }
        return;
    }
    auto& W=S.Runners[Id];
    if(!W.IsActive()||!W.Body.IsValid())return;
    if(L.bCheckIn)
    {
        // Decoding uses the existing archive radius. The final four-second
        // handover is local. Leaving it resets the handover, not the archive.
        const bool Linked=L.Leg==2&&FVector::Dist2D(W.Body->FootPoint(),Spot(Fog::Echo))<=1400;
        if(Linked&&!AtDesk(W))L.Charge=0;
        else if(!AtDesk(W))
        {
            L.bCheckIn=false;L.Charge=0;
            Notify(Id,TEXT("已离开核验区，回到终端按 F 重试。"));
        }
        else if(L.Leg!=2||S.Decode>=12.f)
        {
            L.Charge+=Dt;
            if(L.Charge>=4.f)
            {
                L.bVerified=true;L.bCheckIn=false;L.Charge=4.f;
                if(Id)S.StationNews(S.NameOf(Id)+TEXT("   中转箱核验通过"));
                else S.News(S.NameOf(Id)+TEXT(" 完成核验"));
                W.NextPlan=0; NextHint=0;
                if(!Id)
                {
                    FieldCue(TEXT("award"),.44f);
                    Notify(0,TEXT("已核验，带箱从任一开放出口撤离。"));
                    Track(7);
                }
            }
        }
    }
    if(S.Elapsed>=L.NextPing&&!Fog::Quiet(S))
    {
        L.Echo=W.Body->FootPoint();L.LastPing=S.Elapsed;L.NextPing=S.Elapsed+12.f;NextHint=0;
        if(!Id||S.Focus==7)FieldCue(TEXT("ping"),.22f);
    }
}
int32 AFogRun::CourierBid(FFogRunner& W,float Reserve)const
{
    const auto& S=R();const auto& L=S.Line;
    if(L.bGone)return INDEX_NONE;
    // A carrier never takes a new unrelated errand halfway to a checkpoint.
    if(W.bMail)
    {
        if(L.bVerified||Reserve<31||W.Link<40||W.Switches>4)return NearestGate(W);
        return Fog::NextDesk(S,W);
    }
    if(Reserve<18||W.Link+W.SafetyMargin()<27||W.Switches>4)return INDEX_NONE;
    const int Wanted=RestockKind(W);
    if(Wanted>=0&&W.Count(Wanted)>0)return INDEX_NONE;
    // A public position is a sample, not a live tracking feed. A runner
    // visits it once. Subsequent route choices need a new broadcast.
    if(W.Id!=L.OperatorId||W.Decision==0||S.Elapsed<L.NextBid)return -1;
    if(L.CacheId>=0&&HasCargoSpace(W)&&!W.bMail)return L.CacheId;
    if(L.CacheId<0&&W.HeardAt<L.LastPing&&!Fog::Quiet(S)&&S.Elapsed-L.LastPing<=10.f&&FVector::Dist2D(W.Body->FootPoint(),L.Echo)>350.f)
        return Fog::Broadcast;
    return -1;
}

// Follow only the first walkable leg. The map may show the whole route,
// but a marker in the world may not jump a turn or pierce another floor.
static TOptional<FVector> WalkCue(const AFogRun& Run,const FVector& Feet,int Map)
{
    auto* World=Run.GetWorld();
    const auto* Body=Run.Player().Body.Get();
    if(!World||!Body||Run.Hint.IsEmpty())return {};
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogNextTurn),false,Body);
    for(const FVector& Way:Run.Hint)
    {
        const double Size=FVector::Dist2D(Feet,Way);
        if(Size<36.)continue;
        double Span=FMath::Min(Size,650.);
        const auto Delta=(Way-Feet).GetSafeNormal2D();
        // A long simplified segment can run all the way down the stair.
        // Stop at its lip before directing the next step through the well.
        if(Map==Fog::Hall&&FMath::Abs(Delta.X)>.01)
        {
            for(double Edge:{2500.,3260.})
            {
                const double Reach=(Edge+Run.R().StreetBase().X-Feet.X)/Delta.X;
                if(Reach>70.&&Reach<Span&&FMath::Abs(Feet.Y+Reach*Delta.Y)<235.)Span=Reach;
            }
        }
        for(;Span>=36.;Span-=75.)
        {
            FVector Ground=Feet+Delta*Span;
            if(Map==Fog::Hall)Ground.Z=Fog::FStreet::Floor(Ground-Run.R().StreetBase())+Run.R().StreetBase().Z;
            FHitResult Support;
            if(!World->LineTraceSingleByChannel(Support,Ground+FVector(0,0,62),Ground-FVector(0,0,88),
                ECC_Pawn,Query)||Support.ImpactNormal.Z<.68)continue;
            Ground.Z=Support.ImpactPoint.Z;
            const FVector Lift(0,0,76);
            if(World->SweepTestByChannel(Feet+Lift,Ground+Lift,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeSphere(29.f),Query))continue;
            return Ground;
        }
        // The next segment is around an unverified corner. Never skip to it.
        break;
    }
    return {};
}

void AFogRun::RefreshRoute()
{
    NextTurn.Reset();
    Hint.Reset();
    if(!bReady||!Player().Body.IsValid())return;
    NextHint=R().Elapsed+.42f;
    if(R().bRouteMuted)return;
    const int Id=Objective();
    if(Id<0)return;
    const auto& Desk=FogWatch::Desk(R().MapId);
    if(Id==Desk.Node)
    {
        // A crate can be opened from over a metre away. Finish this route
        // at the operator's side of the bench, inside hand reach instead.
        Hint=Path.To(Player().Body->FootPoint(),Desk.Approach(),false,false);
        if(!Hint.IsEmpty()&&FVector::Dist2D(Hint.Last(),Desk.Approach())<=48.)Hint.Last()=Desk.Approach();
    }
    else Hint=Path.To(Player().Body->FootPoint(),Spot(Id),Id<Fog::West||Id>=Fog::FirstDrop,false);
    if(R().MapId==Fog::Hall)
        for(auto& P:Hint)P.Z=Fog::FStreet::Floor(P-R().StreetBase())+R().StreetBase().Z;
    NextTurn=WalkCue(*this,Player().Body->FootPoint(),R().MapId);
}
void AFogRun::Track(int32 Mode,int32 Mark,bool Manual)
{
    if(!bReady||R().bEnded||Mode<0||Mode>7||(R().bRouteMuted&&!Manual))return;
    if(R().City()&&Mode>1)return;
    const bool IsWatch=Mark==FogWatch::Desk(R().MapId).Node;
    if(IsWatch&&!FogWatch::CanMark(R(),Voyage->Ledger))return;
    const bool Access=R().MapId==Fog::Hall&&Mark==Fog::LabAccess;
    if(Mark!=-1&&!Access&&!IsWatch&&(!Node(Mark)||Mark==Fog::Shuttle))return;
    auto& S=R();
    if(const auto* C=S.Cache(Mark);C&&!C->ChartedFor(Player())&&(!Local||!Local->DebugField()))return;
    S.BeyondLabGate=INDEX_NONE;
    if(S.MapId==Fog::Lab&&S.LabTravel<1.f&&Node(Mark)&&Spot(Mark).X>S.StreetBase().X+320)
    {
        S.BeyondLabGate=Mark;
        Mark=Fog::AccessDesk;
    }
    S.bRouteMuted=false;
    S.MarkNode=Mark;S.bManualTrack=Manual;S.bFork=false;
    S.Focus=Mode;RefreshRoute();
}
