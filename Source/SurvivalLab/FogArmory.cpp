#include "FogCareer.h"
#include "Misc/SecureHash.h"
#include "Algo/Count.h"

int32 FFogLedger::Count(int32 K)const
{
    if(K<0||K>=FogStore::Owned)return 0;
    if(FogStore::IsPart(K))return Parts[K-FogStore::Parts];
    return K<FogStore::Device?Stock[K]:K<FogStore::Gear?Modules[K-FogStore::Device]:Equipment[K-FogStore::Gear];
}
int32 FFogLedger::Total()const
{
    int32 N=0;for(int K=0;K<FogStore::Owned;++K)N+=Count(K);return N;
}
TArray<int32> FFogLedger::Contents()const
{
    TArray<int32> All=Stock;All.Append(Modules);All.Append(Equipment);All.Append(Parts);return All;
}
int32 FFogLedger::OverflowKind()const
{
    auto Left=Contents();
    for(const auto& T:Shelves)--Left[T.Kind];
    return Left.IndexOfByPredicate([](int32 V){return V>0;});
}
bool FFogLedger::Placed()const
{
    if(!Valid())return false;
    FFogGrid Grid(FogStore::DepotWidth,Capacity());
    if(!Grid.Restore(Shelves))return false;
    auto Left=Contents();
    for(const auto& T:Shelves)if(!Left.IsValidIndex(T.Kind)||--Left[T.Kind]<0)return false;
    // Unplaced counts are a recovery queue, never an extra invisible stash.
    for(int K=0;K<Left.Num();++K)if(Left[K]&&Grid.Insert(K))return false;
    return true;
}
void FFogLedger::Arrange(bool Sort)
{
    FFogGrid Grid(FogStore::DepotWidth,Capacity());
    const auto Counts=Contents();
    const auto WaitingNow=Grid.Arrange(Counts,Shelves);
    if(Sort)
    {
        FFogGrid Sorted(FogStore::DepotWidth,Capacity());
        if(Sorted.Arrange(Counts,{})<=WaitingNow)Grid=MoveTemp(Sorted);
    }
    Shelves=MoveTemp(Grid.Tiles);
}
void FFogLedger::GrantStock()
{
    using namespace FogStore;
    for(int I:{Primary,Pack,Vest,Rig,Safe})++Equipment[Kind(I,1)-Gear];
    Equipment[Full-Gear]=3;Equipment[Box-Gear]=2;
    Arrange();
}
FString FFogLedger::Key()const
{
    FString S=FString::Printf(TEXT("Fog5|%s|%d|%d|%d"),*V4Key(),Journal,Recipe,Workshop);
    for(int32 V:Parts)S+=FString::Printf(TEXT("|%d"),V);
    return FMD5::HashAnsiString(*S);
}
FString FFogLedger::V4Key()const
{
    FString S=FString(TEXT("Fog4|"))+LegacyKey();
    for(int V:Equipment)S+=FString::Printf(TEXT("|%d"),V);
    for(const auto& T:Shelves)S+=FString::Printf(TEXT("|%d,%d,%d"),T.Kind,T.Cell,int32(T.bTurned));
    return FMD5::HashAnsiString(*S);
}

int32 UFogVoyage::BestRank(int32 I)const
{
    if(I>=0&&I<FogStore::Slots)
        for(int R=3;R>0;--R)if(Ledger.Count(FogStore::Kind(I,R)))return R;
    return 0;
}
bool UFogVoyage::CanBorrow()const
{
    using namespace FogStore;
    int Need=(BestRank(Primary)?0:Price(Primary))+(BestRank(Pack)?0:Price(Pack));
    bool Magazine=false,Supply=false;
    for(int K=Mag;K<=Box;++K)if(Ledger.Count(K)){Magazine|=IsMag(K);Supply|=Rounds(K)>0;}
    Need+=!Magazine?ShopCost(Full):!Supply?ShopCost(Box):0;
    return Ledger.Credits<Need;
}
bool UFogVoyage::Borrow()
{
    Load();
    if(Suspended()||!CanBorrow()){Report=TEXT("现有库存和余额足以配齐基础装备。");return false;}
    Selected=FFogEquipment{};
    Selected.Rank[FogStore::Primary]=Selected.Rank[FogStore::Pack]=-1;
    Kit=0;Module=-1;
    Report=TEXT("已借用旧步枪、6 发弹药和小背包。归还时保留战利品。");
    return true;
}
bool UFogVoyage::Choose(int32 I,int32 Rank)
{
    Load();
    using namespace FogStore;
    if(Suspended()||I<0||I>=Slots||Rank<0||Rank>3)return false;
    if(Rank&&!Ledger.Count(Kind(I,Rank))){Report=TEXT("仓库没有这一档装备。");return false;}
    if(Selected.Borrowed())Selected=FFogEquipment{};
    if(I==Rig&&Selected.Used()>RigCells(Rank))
    {Report=TEXT("快取空间不足，请先取下备用弹匣或弹药。");return false;}
    Selected.Rank[I]=Rank;
    Report=FString(Rank?TEXT("已选  "):TEXT("已卸下  "))+Name(I);
    return true;
}
bool UFogVoyage::AddSupply(int32 K)
{
    using namespace FogStore;
    Load();
    if(Suspended()||Selected.Borrowed()||(!IsMag(K)&&!IsBox(K)))return false;
    if(Ledger.Count(K)<=Algo::Count(Selected.Pouches,K)){Report=TEXT("这一规格的库存已全部选中。");return false;}
    if(Selected.Used()+Area(K)>RigCells(Selected.Rank[Rig]))
    {Report=TEXT("快取空间不足，先装备更大的胸挂。");return false;}
    Selected.Pouches.Add(K);Report=TEXT("已选择  ")+Label(K);return true;
}
bool UFogVoyage::ChooseSet()
{
    using namespace FogStore;
    Load();if(Suspended())return false;
    Selected=FFogEquipment{};
    for(int I=0;I<Slots;++I)Selected.Rank[I]=BestRank(I);
    const int Limit=RigCells(Selected.Rank[Rig]);
    for(int K=Full;K>=Mag&&Selected.Used()+2<=Limit;--K)
    {
        for(int N=Ledger.Count(K);N>0&&Selected.Used()+2<=Limit&&Selected.Pouches.Num()<2;--N)
            Selected.Pouches.Add(K);
    }
    for(int K=Box;K>=Ammo;--K)
        if(Ledger.Count(K)&&Selected.Used()+1<=Limit){Selected.Pouches.Add(K);break;}
    Report=Selected.Empty()?TEXT("仓库中没有可用装备。"):TEXT("已选库存中最高档装备，可逐件更换。");
    return !Selected.Empty();
}
bool UFogVoyage::FitReady()const
{
    using namespace FogStore;
    if(Selected.Borrowed())
    {
        if(!CanBorrow()||Selected.Rank[Primary]!=-1||Selected.Rank[Pack]!=-1||!Selected.Pouches.IsEmpty()||Kit||Module>=0)return false;
        for(int I=2;I<Slots;++I)if(Selected.Rank[I])return false;
        return true;
    }
    for(int I=0;I<Slots;++I)
    {
        const int N=Selected.Rank[I];
        if(N<0||N>3||(N&&!Ledger.Count(Kind(I,N))))return false;
    }
    if(Selected.Used()>RigCells(Selected.Rank[Rig]))return false;
    for(int K:Selected.Pouches)if((!IsMag(K)&&!IsBox(K))||Algo::Count(Selected.Pouches,K)>Ledger.Count(K))return false;
    return true;
}
bool UFogVoyage::Buy(int32 K)
{
    using namespace FogStore;
    Load();
    const int Cost=ShopCost(K);
    if(Suspended()||Cost<=0)return false;
    if(Ledger.Credits<Cost){Report=TEXT("余额不足。出售库存或检查救济资格。");return false;}
    auto Next=Ledger;
    ++Next.Equipment[K-Gear];Next.Credits-=Cost;Next.Arrange();
    if(Next.Waiting())Next.Arrange(true);
    if(Next.Waiting()){Report=TEXT("仓库装不下，请先整理或扩容。");return false;}
    if(!Commit(Next))return false;
    Report=FString::Printf(TEXT("%s 已入库    −%d CR"),*Label(K),Cost);
    return true;
}
bool UFogVoyage::Forge(int32 SlotId,int32 To)
{
    using namespace FogStore;
    Load();
    if(Suspended()||SlotId<0||SlotId>=Slots||To<2||To>3)return false;
    const int Before=Kind(SlotId,To-1),After=Before+1;
    if(!Ledger.Count(Before)){Report=TEXT("缺少基础装备  ")+Label(Before);return false;}
    auto& P=Pattern(SlotId,To);
    if(Ledger.Stock[P.A]<P.Need||Ledger.Stock[P.B]<1||Ledger.Credits<P.Cost)
    {Report=TEXT("升级所需材料或余额不足。");return false;}
    auto Next=Ledger;
    if(Next.Recipe==After)Next.Recipe=-1;
    Next.Stock[P.A]-=P.Need;--Next.Stock[P.B];Next.Credits-=P.Cost;
    --Next.Equipment[Before-Gear];++Next.Equipment[After-Gear];
    for(auto& T:Next.Shelves)if(T.Kind==Before){T.Kind=After;break;}
    const bool Wear=Selected.Rank[SlotId]==To-1;
    if(!Commit(Next))return false;
    if(Wear)Selected.Rank[SlotId]=To;
    Report=TEXT("升级成功    ")+Label(After);return true;
}
bool UFogVoyage::Trade(int32 K,int32 Index)
{
    using namespace FogStore;
    Load();if(Suspended()||K<0||K>=Owned||!Ledger.Count(K))return false;
    if(Index>=0&&(!Ledger.Shelves.IsValidIndex(Index)||Ledger.Shelves[Index].Kind!=K))return false;
    if(IsGear(K)&&Selected.Rank[SlotOf(K)]==GradeOf(K)&&Ledger.Count(K)==1)
    {Report=TEXT("此装备已选入配装，请先卸下。");return false;}
    if((IsMag(K)||IsBox(K))&&Algo::Count(Selected.Pouches,K)>=Ledger.Count(K))
    {Report=TEXT("弹药已选入配装，请先卸下。");return false;}
    auto Next=Ledger;
    if(K<Device)--Next.Stock[K];
    else if(K<Gear)--Next.Modules[K-Device];
    else if(IsPart(K))--Next.Parts[K-Parts];
    else --Next.Equipment[K-Gear];
    if(Index>=0)Next.Shelves.RemoveAt(Index);
    Next.Credits+=Resale(K);
    if(!Commit(Next))return false;
    if(K>=Device&&K<Gear&&Module==K-Device&&!Ledger.Count(K))Module=-1;
    Report=FString::Printf(TEXT("已售出  %s    +%d CR"),*Label(K),Resale(K));return true;
}
bool UFogVoyage::Sort()
{
    Load();if(Suspended())return false;
    auto Next=Ledger;Next.Arrange(true);
    if(Next.Shelves!=Ledger.Shelves&&!Commit(Next))return false;
    Report=Ledger.Waiting()?FString::Printf(TEXT("已整理，仍有 %d 件待入库。"),Ledger.Waiting()):FString(TEXT("已整理，全部入库。"));return true;
}
bool UFogVoyage::Refill()
{
    using namespace FogStore;
    Load();if(Suspended()||Selected.Borrowed())return false;
    auto Next=Ledger;
    auto Plan=Selected.Pouches;
    int Changed=0;
    for(int M=Mag;M<Full;++M)
    {
        while(Next.Count(M)>0)
        {
            int B=Box;while(B>=Ammo&&!Next.Count(B))--B;
            if(B<Ammo)break;
            int Used=FMath::Min(Full-M,Rounds(B));
            --Next.Equipment[M-Gear];++Next.Equipment[M+Used-Gear];--Next.Equipment[B-Gear];
            if(Used<Rounds(B))++Next.Equipment[B-Used-Gear];
            for(auto& T:Next.Shelves)if(T.Kind==M){T.Kind=M+Used;break;}
            if(Used<Rounds(B))for(auto& T:Next.Shelves)if(T.Kind==B){T.Kind=B-Used;break;}
            int I=Plan.IndexOfByKey(M);if(I>=0)Plan[I]=M+Used;
            I=Plan.IndexOfByKey(B);
            if(I>=0){if(Used==Rounds(B))Plan.RemoveAt(I);else Plan[I]=B-Used;}
            Changed+=Used;
        }
    }
    if(!Changed){Report=TEXT("需要未满的弹匣和备用弹药。");return false;}
    if(!Commit(Next))return false;
    Selected.Pouches=MoveTemp(Plan);
    Report=FString::Printf(TEXT("仓库弹匣已补入 %d 发。"),Changed);return true;
}
