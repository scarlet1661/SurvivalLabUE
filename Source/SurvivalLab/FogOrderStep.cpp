#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"

namespace
{
    // Only record milestones. Cash values, item order, distances, timers
    // and another runner's discoveries must never retrigger a notification.
    int32 JobOf(const FFogRound& S)
    {
        return (S.Contract<0||S.Contract>=Fog::Guilds||S.City())?INDEX_NONE:
            S.Contract*4+FMath::Clamp(S.Chapter,0,3);
    }
    int32 StepOf(int32 Job,const FFogRunner& W)
    {
        switch(Job)
        {
            case 0:return FMath::Min(2,W.CountAreas())+4*(W.Count(1)>0);
            case 1:return W.Order;
            case 2:return W.CountAreas()+8*(W.Value()>=3600);
            case 3:return FMath::Min(3,W.CountAreas())+4*FMath::Min(4,W.Variety())+32*W.Order;
            case 4:return int32(W.bRelayRead)+2*(!W.Cargo.IsEmpty());
            case 5:return W.bEcho;
            case 6:return int32(W.bRelayRead)+2*W.bEcho;
            case 7:return (W.Count(4)>0)+2*W.bEcho;
            case 8:return FMath::Min(3,W.Variety())+4*(W.Count(3)>0);
            case 9:return int32(W.bSpecial)+2*(W.Count(7)>0);
            case 10:return FMath::Min(4,W.Variety())+8*W.bRecycled;
            case 11:return FMath::Min(3,W.CountAreas())+4*(W.Count(7)>0);
            default:return 0;
        }
    }
    int32 StopFor(int32 Job)
    {
        if(Job==4)return Fog::North;
        if(Job==1||Job==3)return Fog::Train;
        if(Job==6||Job==7)return Fog::Air;
        return INDEX_NONE;
    }
}

FString AFogRun::OrderBrief()const
{
    const auto& S=R();
    const int32 Job=JobOf(S);
    if(Job==INDEX_NONE||S.Runners.IsEmpty())return {};
    const auto& W=Player();
    const int32 Only=StopFor(Job);
    // Never grant anything here. Settlement checks the same requirements
    // again, with the exit actually used, after boarding has succeeded.
    if(Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,Only))
    {
        if(Only==Fog::Train)
        {
            if(S.TrainAt<0)return TEXT("等待列车排班 · 仅 04 可交付");
            if(S.Elapsed>=S.TrainAt+60.f)return TEXT("列车已离站 · 其他出口不计委托");
            return S.Elapsed<S.TrainAt?TEXT("回执已登记 · 去 04 候车"):TEXT("去 04 搭乘南线列车");
        }
        if(Only==Fog::Air)
        {
            if(S.AirAt<0)return TEXT("带回声匣去 05 呼叫空运");
            if(S.Elapsed>=S.AirAt+38.f)return TEXT("空运已离开 · 其他出口不计委托");
            return S.Elapsed<S.AirAt?TEXT("空运已呼叫 · 去 05 候机"):TEXT("去 05 登机撤离");
        }
        if(Only==Fog::North)return Open(Only,W)?TEXT("带货从北线应急口 03 撤离"):TEXT("03 未开 · 去中继台确认");
        if(!W.Body.IsValid())return TEXT("条件已满足 · 携货撤离");
        const int32 Gate=S.MarkNode>=Fog::West&&S.MarkNode<=Fog::Air&&Open(S.MarkNode,W)?
            S.MarkNode:NearestGate(W);
        return FString(Job==0?TEXT("两区已取货，邮戳在包 · "):TEXT("条件已满足 · "))+PlaceName(Gate)+TEXT("撤离");
    }
    if(Job==0)
    {
        if(!W.bHasPack&&W.Cargo.IsEmpty())return TEXT("先穿背包 · 找邮戳 ×1");
        if(W.Count(1))return W.CountAreas()?TEXT("已取邮戳 · 换区再取 1 件"):TEXT("已取邮戳 · 再取货 2 区");
        return W.CountAreas()>=2?TEXT("还缺车站邮戳 ×1"):
            W.CountAreas()?TEXT("取货 1/2 区 · 换区找邮戳 ×1"):TEXT("取货 2 区 · 找邮戳 ×1");
    }
    if(Job==4)
    {
        if(W.bRelayRead)return TEXT("中继已确认 · 再取 1 件物资");
        return W.Cargo.IsEmpty()?TEXT("确认中继 · 取一件物资"):TEXT("已带货 · 去中继台确认");
    }
    if(Job==3&&W.CountAreas()>=3&&W.Variety()>=4)
        return W.Order==0?TEXT("物资已齐 · 去南线 A 登记"):TEXT("物资已齐 · 去 B 站取回执");
    if((Job==5||(Job==6&&W.bRelayRead)||(Job==7&&W.Count(4)))&&!W.bEcho&&S.EchoReportedTaken())return TEXT("回声匣暂不可取 · 等待站台更新");
    return Fog::Status(S,W);
}

FString AFogRun::ParcelBrief()const
{
    const auto& S=R();
    const auto& W=Player();
    if(!W.bMail||!S.Line.bVerified||!W.Body.IsValid())
    {
        FString Task=Fog::LineHint(S,W);
        if(!W.bMail&&!S.Line.bGone&&!Fog::Quiet(S))
        {
            const auto* Pickup=S.Cache(S.Line.CacheId);
            if(Pickup&&Pickup->ChartedFor(W)&&Pickup->bSearched)
            {
                if(!W.bHasPack)return TEXT("先穿背包，再接橙箱");
                if(!HasCargoSpace(W))return TEXT("先腾出 2 格和 1.4 kg 余量");
            }
        }
        if(Local)
        {
            Task.ReplaceInline(TEXT("按 F "),*FString::Printf(TEXT("按 %s "),*Local->KeyName(EKeys::F)));
            Task.ReplaceInline(TEXT("按 8 "),*FString::Printf(TEXT("按 %s "),*Local->KeyName(EKeys::Eight)));
        }
        return Task;
    }
    return FString(TEXT("已核验 · 经"))+PlaceName(ParcelGate(W))+TEXT("交件");
}

int32 AFogRun::ParcelGate(const FFogRunner& W)const
{
    const auto& S=R();
    const int32 Only=StopFor(JobOf(S));
    return Only>=0&&Open(Only,W)&&Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,Only)?
        Only:NearestGate(W);
}

void AFogRun::SyncOrderStep()
{
    if(SharedRound||!Local||!bReady||Sighting())return;
    const auto& S=R();
    if(S.bEnded||S.Runners.IsEmpty()||!Player().IsActive())return;
    const auto& W=Player();
    const int32 Job=JobOf(S);
    const int32 Current=StepOf(Job,W);
    const int32 Delivery=!W.bMail?0:S.Line.bVerified?4:S.Line.bCheckIn?3:
        S.Line.Leg==1&&W.Order>0?2:1;
    // A newly loaded field (including a restored save) starts with a
    // baseline, never a second pickup receipt.
    const bool SameOrder=LastOrder==Job;
    const bool Changed=SameOrder&&Job>=0&&Current!=LastOrderStep;
    const bool ParcelChanged=SameOrder&&LastParcel>=0&&Delivery!=LastParcel;
    const int32 Kind=Job==0?1:Job==8?3:Job==7?4:(Job==9||Job==11)?7:INDEX_NONE;
    const bool HasItem=Kind>=0&&W.Count(Kind)>0;
    const bool Dropped=HadOrderItem&&!HasItem;
    const bool LeftCargo=Job==4&&W.Cargo.IsEmpty()&&(LastOrderStep&2)!=0;
    HadOrderItem=HasItem;
    LastOrder=Job;
    LastOrderStep=Current;
    LastParcel=Delivery;
    if(!Changed&&!ParcelChanged)return;
    NextHint=0;
    FString Line;
    if(ParcelChanged)Line=Delivery?FString(TEXT("中转箱 · "))+ParcelBrief():FString(TEXT("中转箱已放下 · 可回原地取回"));
    else
    {
        if(LeftCargo)Line=W.bRelayRead?TEXT("物资已放回 · 重新取货后走 03"):TEXT("物资已放回 · 确认中继并带货");
        else if(Dropped&&Kind>=0)Line=FString(TEXT("缺少"))+Fog::Goods(Kind).Title+TEXT(" · 重新取货");
        else Line=FString(Fog::ContractInfo(S.Contract,S.Chapter).Name)+TEXT(" · ")+OrderBrief();
    }
#if !UE_BUILD_SHIPPING
    ++OrderReceipt;
#endif
    FieldFeed.Objective(Line,S.Elapsed,ParcelChanged?!Delivery:LeftCargo||(Dropped&&Kind>=0));
    UE_LOG(LogTemp,Verbose,TEXT("Order step %d stage=%d parcel=%d"),Job,Current,Delivery);
}
