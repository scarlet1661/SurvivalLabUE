#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"

bool AFogRun::CanLeaveHome(const FFogRunner& Who)const
{
    const auto& S=R();
    if(S.bIntroduction||TimeLeft()<=90.f)return true;
    if(S.Freight==0)return Who.CountAreas()>=2;
    if(S.Freight==1)return Who.Order==2;
    return Who.bRelayRead&&Who.KgTenths()<=80;
}
void AFogRun::Stamp(FFogRunner& Who,const FFogCache& C)
{
    if(C.Serial>=Fog::FirstDrop&&!C.bSupply)return;
    Who.AreaMask|=1<<Fog::Area(C.Position);
    Who.bSpecial|=C.bSupply;
}
bool AFogRun::TakeOne(FFogRunner& Who,int32 Item)
{
    if(!bReady||R().bEnded||!Who.IsActive()||!Who.Body.IsValid()||
        Who.Body->Transit.IsBusy()||Item<0||Item>=Fog::Slots)return false;
    auto* C=R().Cache(Near(Who));
    if(!C||!C->CanTakeKind(Who,Item)||!C->Contents.Contains(Item))return false;
    const int Old=Who.Cargo.Num();
    FinishSearch(Who,Item);
    return Who.Cargo.Num()==Old+1;
}
bool AFogRun::Stow(int32 Item,int32 BagTile,const FFogTile* Place)
{
    if(!bReady||R().bEnded||Item<0||Item>=Fog::Slots)return false;
    auto& W=Player();
    if(!W.IsActive()||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy())return false;
    auto* Bin=R().Cache(Near(W));
    if(!Bin||!Bin->bSearched||Bin->ClaimedBy>=0)return false;
    if(W.Count(Item)<=W.ProtectedCount(Item))
    {
        Notify(0,W.Count(Item)?TEXT("请先取消保险仓保护。"):TEXT("背包中没有此物资。"));return false;
    }
    FFogGrid Slot(1,0);
    if(Place&&(Place->Kind!=Item||!Place->State.Plain()))return false;
    if(!Bin->CanReceive(Place?*Place:FFogTile(Item,INDEX_NONE),MailAt(Bin->Serial),Slot))
    {Notify(0,TEXT("容器这里放不下。"));return false;}
    if(BagTile!=INDEX_NONE)
    {
        if(!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=Item)return false;
        W.Layout.RemoveAt(BagTile);
    }
    W.Cargo.RemoveSingle(Item);
    Bin->Contents.Add(Item);Bin->Returned.Add(Item);Bin->Placement=MoveTemp(Slot.Tiles);
    if(auto* P=Node(Bin->Serial))P->ShowStock(*Bin,Bin->Serial>=Fog::FirstDrop&&!Bin->bSupply);
    ApplyCargo(W);
    if(!HasLoad(W)&&R().Focus==1)Track(0);
    W.Body->ItemCue(Item,true);
    NextHint=0;
    FieldFeed.Collect(R().Elapsed,Item,Fog::Goods(Item).Title,-1,-Fog::Goods(Item).Value,TEXT("件"),TEXT("放回箱内"));
    return true;
}
void AFogRun::Recycle(int32 Id)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& W=R().Runners[Id];
    if(!W.IsActive()||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy())return;
    for(int I:{0,2})
    {
        if(W.Count(I)<=W.ProtectedCount(I))
        {
            Notify(Id,TEXT("需要未受保护的线轴与电芯各一件。"));return;
        }
    }
    auto* Pack=W.Body->Pack();
    if(!Pack)return;
    W.Cargo.RemoveSingle(0);W.Cargo.RemoveSingle(2);ApplyCargo(W);
    if(!Pack->Change(ERidgeItem::Patch,1))
    {
        W.Cargo.Add(0);W.Cargo.Add(2);ApplyCargo(W);
        Notify(Id,TEXT("没有足够的携行空间。"));return;
    }
    ApplyCargo(W);W.bRecycled=true;
    W.Body->Cue(TEXT("zip"),.23f);
    if(!Id)for(const int32 K:{0,2})
        FieldFeed.Collect(R().Elapsed,K,Fog::Goods(K).Title,-1,-Fog::Goods(K).Value,TEXT("件"),TEXT("已消耗"));
    Notify(Id,TEXT("急救包 +1"));
}
int32 AFogRun::Assignment()const
{
    auto& S=R();
    const auto& W=Player();
    const auto Here=W.Body->FootPoint();
    const int32 Job=S.Contract*4+FMath::Min(S.Chapter,3);
    auto NearestSupply=[&]()
    {
        int32 Found=-1;
        double Best=DBL_MAX;
        for(const auto& C:S.Caches)
        {
            if(!C.bSupply||C.Contents.IsEmpty())continue;
            const double D=FVector::DistSquared2D(Here,C.Position);
            if(D<Best){Best=D;Found=C.Serial;}
        }
        return Found;
    };
    auto Available=[&](int32 Id)
    {
        const auto* C=S.Cache(Id);
        return C&&!C->Contents.IsEmpty()&&C->ClaimedBy<=0;
    };
    auto TrainGoal=[&]()
    {
        if(W.Order<2)return W.Order==0?Fog::Dispatch:Fog::Receipt;
        if(S.TrainAt>=0&&S.Elapsed>=S.TrainAt+60)return NearestGate(W);
        return Fog::Train;
    };
    auto EchoGoal=[&]()
    {
        if(!W.bEcho)return S.EchoReportedTaken()?NearestGate(W):Fog::Echo;
        if(S.AirAt>=0&&S.Elapsed>=S.AirAt+38)return NearestGate(W);
        return Fog::Air;
    };
    if(Job==1)return TrainGoal();
    if(Job==4&&(!W.bRelayRead||!W.Cargo.IsEmpty()))return W.bRelayRead?Fog::North:Fog::Relay;
    if(Job==5)return W.bEcho?NearestGate(W):EchoGoal();
    if(Job==6)return !W.bRelayRead?Fog::Relay:EchoGoal();
    if(Job==7&&W.Count(4))return EchoGoal();
    if(Job==3&&W.CountAreas()>=3&&W.Variety()>=4)return TrainGoal();
    if(Job==9&&(!W.bSpecial||W.Count(7)==0))
    {
        if(const int Id=NearestSupply();Id>=0)return Id;
        if(S.bAnnounced&&S.SupplyWave<3)return Fog::Forecast;
    }
    if(!W.Cargo.IsEmpty()||W.bEcho||W.Order>=2)
    {
        for(int Gate=Fog::West;Gate<=Fog::Air;++Gate)
            if(Open(Gate,W)&&Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,Gate))return NearestGate(W);
        if(S.Contract<0)return NearestGate(W);
    }

    // Direct players to regions with known specialties, never disclose randomized contents.
    const bool Areas=(Job==0&&W.CountAreas()<2)||Job==2||Job==3||Job==11;
    int32 BestNode=-1;double Score=DBL_MAX;
    for(const auto& C:S.Caches)
    {
        if(!Available(C.Serial)||C.Serial>=Fog::FirstDrop)continue;
        const int Id=C.Serial;
        const int32 Region=Fog::Area(C.Position);
        double Cost=FVector::Dist2D(Here,C.Position);
        if(Areas&&(W.AreaMask&(1<<Region)))Cost+=11500.;
        const bool NeedStamp=Job==0&&!W.Count(1)&&(Id==0||Id==24||Id==25);
        const bool NeedGlass=Job==8&&!W.Count(3)&&(Id==2||Id==5||Id==14||Id==27);
        const bool NeedWeather=Job==7&&!W.Count(4)&&(Id==20||Id==17||Id==30);
        const bool NeedParts=Job==10&&!W.bRecycled&&((!W.Count(0)&&(Id==1||Id==6||Id==10||Id==13))||
            (!W.Count(2)&&(Id==8||Id==11||Id==18||Id==21)));
        if(NeedStamp||NeedGlass||NeedWeather||NeedParts)Cost-=24000.;
        if(Cost<Score){Score=Cost;BestNode=C.Serial;}
    }
    return BestNode>=0?BestNode:NearestGate(W);
}
