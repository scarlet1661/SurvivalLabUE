#include "FogCamp.h"
#include "FogRecord.h"

bool FFogTransfer::Valid(const FFogLedger& L)const
{
    using namespace FogCamp;
    const auto& D=L.Duty;
    const auto& C=L.Camp;
    if(ReturnCells.Num()!=Freight.Num())return false;
    if(!Issued())return !Fund&&!Delivered&&!Due&&!Flying();
    if(Member!=D.Member||!D.Met()||L.Returns<1||Delivered<0||Delivered>100000000||
        ((Flying()||Delivered)&&!C.Pitched()))return false;
    if(D.Way==FogDuty::Buried)
        return Delivered<=1&&!Due&&!Flying()&&Fund==(C.Pitched()?0:Offer(Order::Pitch).Fee);
    if(D.Way!=FogDuty::Declared||Fund)return false;
    if(!Flying())return !Due;
    if(Due<=0||Due>253402300799LL||Freight.Num()>C.Capacity()||L.Tier<0||L.Tier>3)return false;
    FFogGrid Slots(Columns,C.Capacity());
    if(!Slots.Restore(C.Cargo))return false;
    FFogGrid Ship(FogStore::DepotWidth,L.Capacity());
    for(int I=0;I<Freight.Num();++I)
    {
        const auto& T=Freight[I];
        const auto Place=ReturnCells[I];
        if(T.Kind<0||T.Kind>=FogStore::Owned||!T.State.Valid(T.Kind)||!Slots.Place(T)||
            (Place.Y!=0&&Place.Y!=1)||!Ship.Place({T.Kind,Place.X,Place.Y!=0}))return false;
    }
    return true;
}

FString FFogTransfer::Digest()const
{
    FString Text=FString::Printf(TEXT("|transfer/%s/%d/%d/%lld"),*Member.ToString(),Fund,Delivered,Due);
    for(const auto& T:Freight)
        Text+=FString::Printf(TEXT("|item/%d/%d/%d/"),T.Kind,T.Cell,int(T.bTurned))+T.State.Digest();
    for(const auto& Cell:ReturnCells)Text+=FString::Printf(TEXT("|back/%d/%d"),Cell.X,Cell.Y);
    return Text;
}

bool FFogTransfer::Issue(FFogLedger& L,FString& Why)
{
    auto& Ticket=L.Transfer;
    const auto& D=L.Duty;
    const bool Self=D.Way==FogDuty::Buried;
    if(!D.Met()||(!Self&&!D.CanShip())||Ticket.Issued()||!L.Crossing.IsEmpty()||L.Returns<1)
    {Why=TEXT("请先核对离舰条件，已办的手续无需重复。");return false;}
    const int Reserve=Self&&!L.Camp.Pitched()?FogCamp::Offer(FogCamp::Order::Pitch).Fee:0;
    if(L.Credits<Reserve){Why=FString::Printf(TEXT("还差 %d CR · 未扣款"),Reserve-L.Credits);return false;}
    Ticket.Member=D.Member;
    Ticket.Fund=Reserve;
    L.Credits-=Reserve;
    Why=Self?Reserve?FString::Printf(TEXT("已封存 %d CR · 荒地扎营不再扣款"),Reserve):FString(TEXT("已核对 · 到营地主箱按 P 确认")):
        FString(TEXT("已领转运牌 · 到营地主箱按 P 查看货单"));
    return true;
}

// Pack only loose pieces from the shared ship shelves, in their visible order.
// A worn item, stock awaiting room, or an active market listing must stay put.
static TArray<int32> PlanTransfer(const FFogLedger& L,TArray<FFogTile>* Load)
{
    TArray<int32> Indices;
    const auto& C=L.Camp;
    if(!L.Transfer.Issued()||!L.Duty.CanShip()||L.Transfer.Flying()||
        !C.Pitched()||C.Member!=L.Transfer.Member)return Indices;
    FFogGrid Box(FogCamp::Columns,C.Capacity());
    if(!Box.Restore(C.Cargo))return Indices;
    int Free=C.Capacity();
    for(const auto& T:C.Cargo)Free-=FogStore::Area(T.Kind);
    for(int I=0;I<L.Shelves.Num()&&Free>0;++I)
    {
        const auto& T=L.Shelves[I];
        if(!Box.Insert(T.Kind))continue;
        Indices.Add(I);
        Free-=FogStore::Area(T.Kind);
        if(Load)
        {
            auto P=Box.Tiles.Last();P.State=T.State;
            Load->Add(P);
        }
    }
    return Indices;
}

TArray<int32> FFogTransfer::Manifest(const FFogLedger& L){return PlanTransfer(L,nullptr);}

bool FFogTransfer::Act(FFogLedger& L,FogCamp::Order Job,int64 Now,FString& Why)
{
    using namespace FogCamp;
    auto& Ticket=L.Transfer;
    auto Deny=[&](const TCHAR* Reason){Why=Reason;return false;};
    if(!Ticket.Issued()||!Ticket.Valid(L)||!L.Camp.Pitched()||Ticket.Member!=L.Camp.Member||
        !L.Crossing.IsEmpty()||Now<=0||Now>253402300799LL-12)
        return Deny(TEXT("请先在值班角办理本人的搬家手续"));
    if(L.Duty.Way==FogDuty::Buried)
    {
        if(Job!=Order::Settle||Ticket.Delivered)return Deny(TEXT("除名后只能自行安家，不能使用转运牌"));
        Ticket.Delivered=1;
        return true;
    }
    if(Job!=Order::Recall&&!L.Duty.CanShip())return Deny(TEXT("没有空运资格，可以退回在途货物"));
    if(Job==Order::Fly)
    {
        if(Ticket.Flying())return Deny(TEXT("请先签收或退回上一批"));
        TArray<FFogTile> Pieces;
        const auto Indices=PlanTransfer(L,&Pieces);
        if(Indices.IsEmpty())return Deny(TEXT("没有可转运的货物或主箱余量不足"));
        for(const int Index:Indices)
        {
            const auto& T=L.Shelves[Index];
            Ticket.ReturnCells.Emplace(T.Cell,int(T.bTurned));
        }
        for(int I=Indices.Num()-1;I>=0;--I)
        {
            const int Index=Indices[I];
            --L.Units(L.Shelves[Index].Kind);
            L.Shelves.RemoveAt(Index);
        }
        Ticket.Freight=MoveTemp(Pieces);
        Ticket.Due=Now+12;
        return true;
    }
    if(!Ticket.Flying())return Deny(TEXT("当前没有在途货物"));
    if(Job==Order::Recall)
    {
        // Other loot can occupy the original cells while this batch is away.
        // Reserve all free originals first. Resolve conflicts through normal intake.
        FFogGrid Ship(FogStore::DepotWidth,L.Capacity());
        if(!Ship.Restore(L.Shelves))return Deny(TEXT("舰上格位异常，本批仍封存"));
        TArray<FFogTile> Returned;
        TArray<FFogTile> Waiting;
        TMap<int32,int32> Counts;
        for(int I=0;I<Ticket.Freight.Num();++I)
        {
            auto T=Ticket.Freight[I];
            if(++Counts.FindOrAdd(T.Kind)+L.Count(T.Kind)>100000)
                return Deny(TEXT("舰上物资已达上限，本批仍封存"));
            T.Cell=Ticket.ReturnCells[I].X;
            T.bTurned=Ticket.ReturnCells[I].Y!=0;
            if(Ship.Place(T))Returned.Add(T);
            else Waiting.Add(T);
        }
        for(const auto& T:Returned)++L.Units(T.Kind);
        L.Shelves.Insert(Returned,0);
        for(const auto& T:Waiting)if(!L.Deposit(T.Kind,T.State))
            return Deny(TEXT("舰上物资已达上限，本批仍封存"));
    }
    else if(Job==Order::Sign)
    {
        if(Now<Ticket.Due)return Deny(TEXT("空运艇尚未抵达"));
        L.Camp.Cargo.Append(Ticket.Freight);
        Ticket.Delivered+=Ticket.Freight.Num();
    }
    else return Deny(TEXT("请核对搬家路线"));
    Ticket.Due=0;Ticket.Freight.Reset();Ticket.ReturnCells.Reset();
    return true;
}
