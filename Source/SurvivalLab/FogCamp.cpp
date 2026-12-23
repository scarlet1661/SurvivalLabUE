#include "FogCamp.h"
#include "FogRecord.h"
#include "FogReach.h"

bool FFogCamp::Valid()const
{
    using namespace FogCamp;
    if(!Pitched())return Lot==INDEX_NONE&&!Built&&Cargo.IsEmpty()&&!Pending&&!Power&&!LastRelay;
    if(Lot<0||Lot>=FogReach::Plots||(Built&~(Lookout|Rack|Tools|Mast))||Cargo.Num()>Capacity())return false;
    if(Has(Mast))
    {
        if(LastRelay<=0||LastRelay>253402300799LL||Power<0||Power>PowerMax||Pending<0||
            Pending>Buffer()||Power+Pending>PowerMax)return false;
    }
    else if(LastRelay||Pending||Power)return false;
    for(const auto& T:Cargo)
        if(T.Kind<0||T.Kind>=FogStore::Owned||!T.State.Valid(T.Kind))return false;
    return FFogGrid(Columns,Capacity()).Restore(Cargo);
}

FString FFogCamp::Digest()const
{
    FString Result=FString::Printf(TEXT("|camp:%s,%d,%d,%lld,%d,%d"),*Member.ToString(),Lot,int(Built),LastRelay,Pending,Power);
    for(const auto& T:Cargo)
        Result+=FString::Printf(TEXT("|c%d,%d,%d:"),T.Kind,T.Cell,int(T.bTurned))+T.State.Digest();
    return Result;
}

bool FFogCamp::Stow(int Kind,const FFogSpec& State)
{
    if(!Pitched()||Kind<0||Kind>=FogStore::Owned||!State.Valid(Kind))return false;
    FFogGrid Box(FogCamp::Columns,Capacity());
    if(!Box.Restore(Cargo)||!Box.Insert(Kind))return false;
    auto& T=Cargo.Add_GetRef(Box.Tiles.Last());T.State=State;
    return true;
}

void FFogCamp::Receive(int64 Now)
{
    if(!Has(FogCamp::Mast)||Now<=LastRelay)return;
    const int64 Elapsed=Now-LastRelay;
    const int Count=int(FMath::Min<int64>(Elapsed/FogCamp::Interval,FMath::Min(Power,Buffer()-Pending)));
    Pending+=Count;
    Power-=Count;
    // Do not bank missed traffic across a full buffer, power failure or upgrade.
    LastRelay=Power==0||Pending>=Buffer()?Now:LastRelay+Count*FogCamp::Interval;
}

namespace FogCamp
{
    const FOffer& Offer(Order Action)
    {
        using namespace FogStore;
        static const FOffer List[]={
            {TEXT("扎营"),200,0,TEXT("帐篷和一只带锁的主箱，共 15 格。"),0},
            {TEXT("值守哨"),360,Lookout,TEXT("补装监听值守，保护 6 份报文，原为 3 份。")},
            {TEXT("加固扩仓"),480,Rack,TEXT("在棚内加放一只箱子，主箱共 30 格。")},
            {TEXT("加工台"),680,Tools,TEXT("用主箱里的原料加工急救用品或补给。")},
            {TEXT("修复潮标"),620,Mast,TEXT("替过路船转递报文，每份 35 CR。")},
            {TEXT("分装纱布"),30,0,TEXT("成品直接收入主箱。"),0,CareGauze,3},
            {TEXT("换领标准弹"),95,0,TEXT("用旧式电芯换一包 30 发的标准弹。"),2,Supply(0,30,true)},
            {TEXT("收取栈票"),0,0,TEXT("每份报文折入余额 35 CR。")},
            {TEXT("检修潮标"),80,0,TEXT("结清全部报文后，恢复 8 次转递。")},
        };
        static_assert(UE_ARRAY_COUNT(List)==int(Order::Service)+1);
        check(int(Action)<UE_ARRAY_COUNT(List));
        return List[int(Action)];
    }

    FString Price(Order Action)
    {
        const auto& Job=Offer(Action);
        FString Value;
        if(Job.Input>=0)Value=FogStore::Label(Job.Input)+TEXT(" ×1  ·  ");
        return Value+FString::Printf(TEXT("%d CR"),Job.Fee);
    }

    bool Prepare(FFogLedger& Draft,FGuid Owner,int Lot,Order Action,int Row,int64 Now,FString& Problem)
    {
        using namespace FogStore;
        auto Deny=[&](const TCHAR* Why){Problem=Why;return false;};
        if(!Owner.IsValid()||Lot<0||Lot>=FogReach::Plots||!Draft.Camp.Valid()||
            (Draft.Duty.Met()&&Draft.Duty.Member!=Owner)||Now<=0||Now>253402300799LL||
            !Draft.Crossing.IsEmpty())return Deny(TEXT("无法核对本人身份或存档"));
        auto& C=Draft.Camp;
        if(Action!=Order::Pitch&&!C.Home(Owner,Lot))return Deny(TEXT("请先在自己的地块扎营"));
        if(Action>=Order::Fly)return FFogTransfer::Act(Draft,Action,Now,Problem);
        if(Draft.Transfer.Flying()&&(Action==Order::Store||Action==Order::Gauze||Action==Order::Shells))
            return Deny(TEXT("主箱已预留货位，请先签收或退回"));
        if(Action==Order::Store)
        {
            if(!Draft.Shelves.IsValidIndex(Row))return Deny(TEXT("待存物品已变化"));
            const auto Item=Draft.Shelves[Row];
            if(!C.Stow(Item.Kind,Item.State))return Deny(TEXT("主箱没有合适的连续空格"));
            // Take the chosen physical item. An identical waiting item is not this shelf.
            Draft.Shelves.RemoveAt(Row);
            --Draft.Units(Item.Kind);
            return true;
        }
        if(Action==Order::Take)
        {
            if(!C.Cargo.IsValidIndex(Row))return Deny(TEXT("箱内物品已变化"));
            auto Item=C.Cargo[Row];
            FFogGrid Target(DepotWidth,Draft.Capacity());
            if(!Target.Restore(Draft.Shelves)||!Target.Insert(Item.Kind)||Draft.Count(Item.Kind)>=100000)
                return Deny(TEXT("储物柜没有合适的连续空格"));
            Item.Cell=Target.Tiles.Last().Cell;
            Item.bTurned=Target.Tiles.Last().bTurned;
            ++Draft.Units(Item.Kind);
            Draft.Shelves.Add(Item);
            C.Cargo.RemoveAt(Row);
            return true;
        }
        if(int(Action)>int(Order::Service))return Deny(TEXT("未知营地操作"));
        const auto& Job=Offer(Action);
        const bool FromFund=Action==Order::Pitch&&Draft.Duty.Way==FogDuty::Buried;
        if(FromFund&&(!Draft.Transfer.Issued()||Draft.Transfer.Fund!=Job.Fee||Draft.Transfer.Member!=Owner))
            return Deny(TEXT("请先回值班角按 G 再按 T 封存自建款"));
        if(!FromFund&&Draft.Credits<Job.Fee)return Deny(TEXT("余额不足"));
        if(Action==Order::Pitch)
        {
            if(C.Pitched())return Deny(TEXT("营地已建好"));
            if(Draft.Returns<1)return Deny(TEXT("至少成功撤离一次再来扎营"));
            if(!Draft.Withdraw(Job.Input))return Deny(TEXT("储物柜还缺一个纤维线轴"));
            C.Member=Owner;C.Lot=Lot;
        }
        else if(Job.Add)
        {
            if(C.Built&Job.Add)return Deny(TEXT("已经建好，无需重复投入"));
            if(Job.Add==Lookout)C.Receive(Now);
            C.Built|=Job.Add;
            if(Job.Add==Mast){C.LastRelay=Now;C.Power=PowerMax;}
        }
        else if(Job.Output>=0)
        {
            if(!C.Has(Tools))return Deny(TEXT("请先安装加工台"));
            const int I=FindPiece(C.Cargo,Job.Input,{});
            if(I<0)return Deny(TEXT("请把所需材料存入主箱"));
            C.Cargo.RemoveAt(I);
            for(int N=0;N<Job.Yield;++N)if(!C.Stow(Job.Output,{}))return Deny(TEXT("主箱放不下全部成品"));
        }
        else
        {
            if(!C.Has(Mast))return Deny(TEXT("请先修好旧潮标"));
            if(Now<C.LastRelay)return Deny(TEXT("时钟早于上次记录，请稍后再试"));
            C.Receive(Now);
            if(Action==Order::Redeem)
            {
                if(C.Pending<=0)return Deny(TEXT("没有待收报文"));
                if(Draft.Credits>1000000000-C.Pending*Rate)return Deny(TEXT("余额已满，报文仍保留"));
                Draft.Credits+=C.Pending*Rate;
                C.Pending=0;
            }
            else
            {
                if(C.Power||C.Pending)return Deny(TEXT("转递次数用完并收完栈票后才能检修"));
                C.Power=PowerMax;
                C.LastRelay=Now;
            }
        }
        if(FromFund){Draft.Transfer.Fund=0;Draft.Transfer.Delivered=1;}
        else Draft.Credits-=Job.Fee;
        return true;
    }
}
