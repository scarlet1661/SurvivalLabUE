#include "FogCareer.h"
#include "Misc/SecureHash.h"
#include "Algo/Count.h"

int32 FFogLedger::Count(int32 K)const
{
    if(K<0||K>=FogStore::Owned)return 0;
    if(K>=FogStore::Plates)return Supplies[K-FogStore::Plates];
    if(FogStore::IsPart(K))return Parts[K-FogStore::Parts];
    return K<FogStore::Device?Stock[K]:K<FogStore::Gear?Modules[K-FogStore::Device]:Equipment[K-FogStore::Gear];
}
int32 FFogLedger::Total()const
{
    int32 N=0;for(int K=0;K<FogStore::Owned;++K)N+=Count(K);return N;
}
TArray<int32> FFogLedger::Contents()const
{
    TArray<int32> All=Stock;All.Append(Modules);All.Append(Equipment);All.Append(Parts);All.Append(Supplies);
    for(const auto& Item:Wearing.Gear)if(All.IsValidIndex(Item.Kind))--All[Item.Kind];
    for(const auto& Item:Wearing.Pockets)if(All.IsValidIndex(Item.Kind))--All[Item.Kind];
    for(const auto& Item:Wearing.Packed)if(All.IsValidIndex(Item.Kind))--All[Item.Kind];
    for(const int K:{Wearing.Hand,Wearing.Back})if(All.IsValidIndex(K))--All[K];
    return All;
}
int32 FFogLedger::OverflowKind()const
{
    auto Left=Contents();
    for(const auto& T:Shelves)--Left[T.Kind];
    return Left.IndexOfByPredicate([](int32 V){return V>0;});
}
FFogSpec FFogLedger::OverflowPiece(int32 K)const
{
    const auto* Item=WaitingDetails.FindByPredicate([K](const auto& T){return T.Kind==K;});
    return Item?Item->State:FFogSpec{};
}
bool FFogLedger::Placed(bool Legacy)const
{
    if(!Valid()||(!Legacy&&!Cabin.Locker.IsEmpty()))return false;
    FFogGrid Grid(Legacy?FogStore::LegacyDepotWidth:FogStore::DepotWidth,Legacy?LegacyCapacity():Capacity());
    if(!Grid.Restore(Shelves))return false;
    auto Left=Contents();
    for(const auto& T:Shelves)if(!Left.IsValidIndex(T.Kind)||--Left[T.Kind]<0)return false;
    auto Unassigned=Left;
    for(const auto& T:WaitingDetails)if(--Unassigned[T.Kind]<0)return false;
    // Unplaced counts are a recovery queue, never an extra invisible stash.
    for(int K=0;K<Left.Num();++K)if(Left[K]&&Grid.Insert(K))return false;
    return true;
}
void FFogLedger::Arrange(bool Sort,bool Legacy)
{
    FFogGrid Grid(Legacy?FogStore::LegacyDepotWidth:FogStore::DepotWidth,Legacy?LegacyCapacity():Capacity());
    const auto Counts=Contents();
    const auto WaitingNow=Grid.Arrange(Counts,Shelves);
    if(Sort)
    {
        FFogGrid Sorted(Legacy?FogStore::LegacyDepotWidth:FogStore::DepotWidth,Legacy?LegacyCapacity():Capacity());
        if(Sorted.Arrange(Counts,{})<=WaitingNow)Grid=MoveTemp(Sorted);
    }
    TArray<FFogTile> Previous=MoveTemp(Shelves);
    Previous.Append(WaitingDetails);WaitingDetails.Reset();
    FogStore::RestoreSpecs(Previous,Grid.Tiles,&WaitingDetails);
    Shelves=MoveTemp(Grid.Tiles);
}
void FFogLedger::GrantStock()
{
    using namespace FogStore;
    for(int I:{Primary,Pack,Vest,Rig,Safe})++Equipment[Kind(I,1)-Gear];
    Units(RifleFull)=3;Equipment[Box-Gear]=2;
    Arrange();
}
FString FFogLedger::V5Key()const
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
    if((I>=0&&I<FogStore::Slots)||I==FogStore::SideSlot)
        for(int R=FogStore::Levels(I);R>0;--R)if(Ledger.Count(FogStore::Kind(I,R)))return R;
    return 0;
}
bool UFogVoyage::CanBorrow()const
{
    using namespace FogStore;
    int Need=(BestRank(Primary)?0:Price(Primary))+(BestRank(Pack)?0:Price(Pack));
    const auto SupplyCost=[&](ECalibre C)
    {
        bool Magazine=false,Supply=false;
        for(int K=Mag;K<Owned;++K)if((IsMag(K)||IsBox(K))&&Calibre(K)==C&&Ledger.Count(K)){Magazine|=IsMag(K);Supply|=Rounds(K)>0;}
        const bool H=C==ECalibre::Heavy;
        return !Magazine?(Supply?ShopCost(H?HeavyEmpty:RifleMag):ShopCost(H?BattleMag(0):RifleFull)):!Supply?ShopCost(H?LooseRoundsFor(0,12,C):Box):0;
    };
    int Cost=SupplyCost(ECalibre::Light);
    if(Ledger.Count(GaleH))
    {
        bool Light=false;
        for(int R=1;R<=Levels(Primary);++R)Light|=Calibre(Kind(Primary,R))==ECalibre::Light&&Ledger.Count(Kind(Primary,R))>0;
        Cost=FMath::Min(Cost+(Light?0:Price(Primary)),SupplyCost(ECalibre::Heavy));
    }
    Need+=Cost;
    return Ledger.Credits<Need;
}
bool UFogVoyage::Borrow()
{
    Load();
    if(Suspended()||!CanBorrow()){Report=TEXT("现有库存和余额足以配齐基础装备。");return false;}
    FFogEquipment Loan;
    Loan.Rank[FogStore::Primary]=Loan.Rank[FogStore::Pack]=-1;
    if(!SetFit(Loan))return false;
    Kit=0;Module=-1;
    Report=bPractice?TEXT("演练结束不保留战利品"):TEXT("撤离时归还装备，保留战利品");
    return true;
}
bool UFogVoyage::Choose(int32 I,int32 Rank,int32 Tile)
{
    Load();
    using namespace FogStore;
    if(Suspended()||I<0||I>=WearSlots||Rank<0||Rank>Levels(I))return false;
    if(Rank&&!Ledger.Count(Kind(I,Rank))){Report=TEXT("储物柜没有这档装备");return false;}
    if(Rank&&Tile!=INDEX_NONE&&(!Ledger.Shelves.IsValidIndex(Tile)||Ledger.Shelves[Tile].Kind!=Kind(I,Rank)))return false;
    auto Next=Selected.Borrowed()?FFogEquipment{}:Selected;
    if(I==Rig&&!Next.CanWearRig(Rank))
    {Report=TEXT("快取空间不足，请先取下备用弹匣或弹药。");return false;}
    // Replacing a physical rifle returns its magazine to the locker.
    if(Next.Rank[I]!=Rank||Tile!=INDEX_NONE)
    {
        if(I==Primary){Next.MainShell=FFogEquipment::AutoLoad;Next.MainLayers=0;}
        if(I==OtherPrimary){Next.ReserveShell=FFogEquipment::AutoLoad;Next.ReserveLayers=0;}
    }
    if(I==Rig&&Next.Rank[I]!=Rank)Next.PocketCells.Reset();
    Next.Rank[I]=Rank;
    if(!Rank)Next.Details[I]={};
    else if(Tile>=0)Next.Details[I]=Ledger.Shelves[Tile].State;
    else if(Rank!=Selected.Rank[I])Next.Details[I]=Ledger.PreferredPiece(Kind(I,Rank));
    if(!Next.Rank[Primary]&&Next.Rank[OtherPrimary])Next.FlipPrimaries();
    if(!Next.Rank[Primary])Next.bSecondActive=false;
    if(!Next.OwnsPair(Ledger))
    {
        if(Tile!=INDEX_NONE||!Rank||FamilySlot(I)!=Primary)
        {Report=TEXT("这件实物已选入另一槽。");return false;}
        auto Free=Ledger;Free.Unwear();
        const int Other=I==Primary?OtherPrimary:Primary;
        if(!Free.Withdraw(Kind(Primary,Next.Rank[Other]),Next.Details[Other])||!Free.Count(Kind(Primary,Rank)))
        {Report=TEXT("储物柜没有第二件同档装备");return false;}
        Next.Details[I]=Free.PreferredPiece(Kind(Primary,Rank));
        if(!Next.OwnsPair(Ledger))return false;
    }
    if(!SetFit(Next,Tile))return false;
    Report.Reset();
    return true;
}
bool UFogVoyage::AddSupply(int32 K,int32 Tile,int32 Cell)
{
    using namespace FogStore;
    Load();
    if(Suspended()||Selected.Borrowed()||!PocketItem(K))return false;
    if(Tile>=0&&(!Ledger.Shelves.IsValidIndex(Tile)||Ledger.Shelves[Tile].Kind!=K||
        !LockerItems().Contains(Ledger.Shelves[Tile])))return false;
    if(Ledger.Count(K)<=Selected.Assigned(K)){Report=TEXT("这一规格的库存已全部选中。");return false;}
    if(Tile<0)
    {
        const auto Available=LockerItems();
        if(const auto* T=Available.FindByPredicate([K](const FFogTile& Piece){return Piece.Kind==K;}))
            Tile=Ledger.Shelves.IndexOfByKey(*T);
        else if(!Ledger.Returns)return false;
    }
    auto Next=Selected;
    const auto State=Tile>=0?Ledger.Shelves[Tile].State:Ledger.PreferredPiece(K);
    if(!Next.PutPocket(K,Cell,State.Layers))
    {Report=TEXT("快取空间不足，先装备更大的胸挂。");return false;}
    if(!SetFit(Next,Tile))return false;
    Report.Reset();return true;
}
bool UFogVoyage::ChooseSet()
{
    using namespace FogStore;
    Load();if(Suspended())return false;
    FFogEquipment Chosen;
    for(int I=0;I<Slots;++I)
    {
        Chosen.Rank[I]=BestRank(I);
        if(Chosen.Rank[I])Chosen.Details[I]=Ledger.PreferredPiece(Kind(I,Chosen.Rank[I]));
    }
    const int Limit=RigCells(Chosen.Rank[Rig]);
    TArray<FFogTile> Available=Ledger.Shelves;
    Available.Append(Ledger.Wearing.Pockets);
    Available.Append(Ledger.Wearing.Packed);
    if(IsMag(Ledger.Wearing.Hand))Available.Emplace(Ledger.Wearing.Hand,INDEX_NONE,false,FFogSpec::Magazine(Ledger.Wearing.HandLayers));
    if(IsMag(Ledger.Wearing.Back))Available.Emplace(Ledger.Wearing.Back,INDEX_NONE,false,FFogSpec::Magazine(Ledger.Wearing.BackLayers));
    Available.Append(Ledger.WaitingDetails);
    const auto Gauge=Chosen.GunAt(Primary)==GaleH?ECalibre::Heavy:ECalibre::Light;
    for(int Count=RifleSize;Count>0;--Count)for(const int Capacity:{RifleSize,WideSize,12})for(int Type=0;Type<Families;++Type)
    {
        if(Count>Capacity)continue;
        const int K=Supply(Type,Count,false,Capacity,Gauge);
        if(K<0)continue;
        for(int N=Ledger.Count(K);N>0&&Chosen.Used()+2<=Limit&&Chosen.Pouches.Num()<FMath::Min(2,DeepPockets(Chosen.Rank[Rig]));--N)
        {
            const int Index=Available.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
            const int64 Layers=Index<0?0:Available[Index].State.Layers;
            if(!Chosen.PutPocket(K,INDEX_NONE,Layers))break;
            if(Index>=0)Available.RemoveAt(Index);
        }
    }
    const int Wanted=Chosen.Pouches.IsEmpty()?0:Family(Chosen.Pouches[0]);
    bool Added=false;
    for(int J=0;J<Families&&!Added;++J)for(int N=LooseMax;N>0;--N)
    {
        const int K=LooseRoundsFor((Wanted+J)%Families,N,Gauge);
        if(Ledger.Count(K)&&Chosen.Used()+1<=Limit)
        {Added=Chosen.PutPocket(K);if(Added)break;}
    }
    if(!SetFit(Chosen))return false;
    if(Chosen.Empty()){Report=TEXT("储物柜没有可用装备");return false;}
    Report.Reset();
    return true;
}
bool UFogVoyage::FitReady()const
{
    using namespace FogStore;
    if(Selected.Borrowed())
    {
        if(!CanBorrow()||Selected.Rank[Primary]!=-1||Selected.Rank[Pack]!=-1||!Selected.Pouches.IsEmpty()||
            !Selected.Packed.IsEmpty()||Kit||Module>=0)return false;
        for(int I=2;I<WearSlots;++I)if(Selected.Rank[I])return false;
        return true;
    }
    auto Snapshot=Ledger;
    if(!Snapshot.Dress(Selected))return false;
    for(int I=0;I<WearSlots;++I)
    {
        const int N=Selected.Rank[I];
        if(N<0||N>Levels(I)||(N?!Ledger.HasPiece(Kind(I,N),Selected.Details[I]):!Selected.Details[I].Plain()))return false;
    }
    if(!Selected.CanWearRig(Selected.Rank[Rig]))return false;
    for(int K:Selected.Pouches)if(!PocketItem(K)||Selected.Assigned(K)>Ledger.Count(K))return false;
    return true;
}
static bool StoreShipment(UFogVoyage& Voyage,FFogLedger& Next,int32 K,int32 Cost)
{
    using namespace FogStore;
    int Incoming=K;
    if(IsBox(K))
    {
        // Do not fill a pile the player has reserved for deployment.
        for(auto& T:Next.Shelves)
        {
            if(!T.State.Plain()||Voyage.FitClaims.Contains(T))continue;
            const int Old=T.Kind;
            if(StackRounds(T.Kind,Incoming)){--Next.Units(Old);++Next.Units(T.Kind);}
            if(Incoming<0)break;
        }
    }
    if(Incoming>=0&&!Next.Deposit(Incoming)){Voyage.Report=TEXT("库存已满，未入库");return false;}
    Next.Credits-=Cost;Next.Arrange();
    if(Next.Waiting())Next.Arrange(true);
    if(Next.Waiting()){Voyage.Report=TEXT("储物柜已满，请先整理或扩容");return false;}
    return Voyage.Commit(Next);
}

bool UFogVoyage::MakePacket(int32 Key,int32 Revision)
{
    using namespace FogStore;
    Load();
    const int Fee=RepackFee(Key);
    if(!Fee||Ledger.Revision!=Revision||!CanEditWatch()||Suspended())return false;
    auto Next=Ledger;
    if(Next.Credits<Fee){Report=TEXT("制弹费用不足");return false;}
    const auto Required=Calibre(KeyPacket(Key,1));
    int Left=12;
    for(auto& Cell:Next.Shelves)
    {
        if(!Left)break;
        const auto K=Cell.Kind;
        if(!IsBox(K)||Family(K)||Calibre(K)!=Required||!Cell.State.Plain()||FitClaims.Contains(Cell))continue;
        const int Count=FMath::Min(Left,Rounds(K));
        Cell.Kind=PacketLike(K,Rounds(K)-Count);
        --Next.Units(K);
        if(Cell.Kind>=0)++Next.Units(Cell.Kind);
        Left-=Count;
    }
    if(Left){Report=FString::Printf(TEXT("还缺 %d 发 %s 标准弹"),Left,GaugeName(Required));return false;}
    Next.Shelves.RemoveAll([](const auto& T){return T.Kind==INDEX_NONE;});
    const int Output=KeyPacket(Key,12);
    if(!StoreShipment(*this,Next,Output,Fee))return false;
    Report=FString::Printf(TEXT("已制成 12 发 %s %s弹"),GaugeName(Output),Series(Family(Output)).Name);
    return true;
}
bool UFogVoyage::Buy(int32 K)
{
    using namespace FogStore;
    Load();
    const int Cost=ShopCost(K);
    if(Suspended())return false;
    if(Cost<=0||IsWide(K)){Report=TEXT("此物品暂不出售");return false;}
    if(Ledger.Credits<Cost){Report=FString::Printf(TEXT("余额不足，还缺 %d CR"),Cost-Ledger.Credits);return false;}
    auto Next=Ledger;
    if(!StoreShipment(*this,Next,K,Cost))return false;
    Report=FString::Printf(TEXT("已买入 %s ×1 入柜   −%d CR   余额 %d CR"),*Label(K),Cost,Ledger.Credits);
    return true;
}
bool UFogVoyage::Forge(int32 SlotId,int32 To)
{
    using namespace FogStore;
    Load();
    if(Suspended()||SlotId<0||SlotId>=Slots||To<2||To>3)return false;
    if(SlotId==Primary){Report=TEXT("主武器按型号选购。前往枪匠更换部件。");return false;}
    const int Before=Kind(SlotId,To-1),After=Before+1;
    if(!Ledger.Count(Before)){Report=TEXT("缺少基础装备  ")+Label(Before);return false;}
    auto& P=Pattern(SlotId,To);
    if(Ledger.Stock[P.A]<P.Need||Ledger.Stock[P.B]<1||Ledger.Credits<P.Cost)
    {Report=TEXT("升级所需材料或余额不足。");return false;}
    auto Next=Ledger;
    if(Next.Recipe==After)Next.Recipe=-1;
    Next.Stock[P.A]-=P.Need;--Next.Stock[P.B];Next.Credits-=P.Cost;
    const int Mount=SlotId;
    const bool Wear=Selected.Rank[Mount]==To-1;
    const FFogSpec Spec=Wear?Selected.Details[Mount]:Ledger.PreferredPiece(Before);
    const int At=FindPiece(Next.Shelves,Before,Spec);
    auto* BodyPiece=Wear?Next.Wearing.At(Mount):nullptr;
    if(BodyPiece)
    {
        if(BodyPiece->Kind!=Before||BodyPiece->State!=Spec)return false;
        BodyPiece->Kind=After;--Next.Units(Before);++Next.Units(After);
        if(SlotId==Rig)
        {
            auto Changed=Selected;Changed.Rank[Rig]=To;Changed.PocketCells.Reset();
            Next.Wearing.Pockets=Changed.PocketGrid().Tiles;
        }
    }
    else if(At>=0){Next.Shelves[At].Kind=After;--Next.Units(Before);++Next.Units(After);}
    else if(!Next.Withdraw(Before,Spec)||!Next.Deposit(After,Spec))return false;
    if(!Commit(Next))return false;
    if(BodyPiece)Selected=Ledger.Outfit();
    else if(Wear){Selected.Rank[Mount]=To;Selected.Details[Mount]=Spec;}
    Report=TEXT("升级成功    ")+Label(After);return true;
}
int32 FFogLedger::SettleListings()
{
    int32 Payout=0;
    for(const auto& T:Listings)Payout+=FogStore::ConsignValue(T.Kind,T.State);
    Credits+=Payout;
    Listings.Reset();
    return Payout;
}
bool UFogVoyage::RecallListing(int32 Index,int32 Revision)
{
    Load();
    if(Suspended())return false;
    if(Revision!=Ledger.Revision||!Ledger.Listings.IsValidIndex(Index))
    {Report=TEXT("寄售单已变，请重新选择");return false;}
    auto Next=Ledger;
    const auto Item=Next.Listings[Index];
    Next.Listings.RemoveAt(Index);
    if(!Next.Deposit(Item.Kind,Item.State)){Report=TEXT("库存已满，物品仍在寄售");return false;}
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting())Next.Arrange(true);
    if(Next.Waiting()>Ledger.Waiting())
    {Report=TEXT("储物柜已满，物品仍在寄售");return false;}
    if(!Commit(Next))return false;
    Report=FString::Printf(TEXT("已撤回 %s ×1   已入库   余额 %d CR"),*FogStore::Label(Item.Kind),Ledger.Credits);
    return true;
}
bool UFogVoyage::PrepareTrade(FFogLedger& Next,int32 K,int32 Index,bool bList)
{
    using namespace FogStore;
    if(Suspended())return false;
    if(K<0||K>=Owned||!Next.Count(K)||(Index>=0&&(!Next.Shelves.IsValidIndex(Index)||Next.Shelves[Index].Kind!=K)))
    {Report=TEXT("库存已变，请重新选择");return false;}
    FFogSpec Spec;
    if(Index>=0)Spec=Next.Shelves[Index].State;
    else if(IsGear(K)||IsPlate(K)||IsMag(K))
    {
        if(Next.OverflowKind()==K)Spec=Next.OverflowPiece(K);
        else if(Next.Count(K)==Next.Wearing.Count(K))Spec=Next.PreferredPiece(K);
        else Spec=BestPiece(LockerItems(),K);
    }
    if(Spec.Sight){Report=TEXT("请先由枪匠取下瞄具。");return false;}
    if(Spec.HasFittings()){Report=TEXT("请先由枪匠取下改件，再出售。");return false;}
    if(Spec.Seated>=0){Report=TEXT("请先卸下枪上的弹匣。");return false;}
    if(Spec.Loaded()){Report=TEXT("请先取下防弹衣中的插板。");return false;}
    if(Next.Count(K)==Next.Wearing.Count(K))
    {Report=TEXT("请先卸回储物柜");return false;}
    if(PocketItem(K)&&(Selected.Assigned(K)>=Next.Count(K)||(Index>=0&&FitClaims.Contains(Next.Shelves[Index]))))
    {Report=TEXT("弹药已选入配装，请先卸下。");return false;}
    if(Index>=0&&!Next.Returns&&!Selected.Borrowed()&&FitClaims.Contains(Next.Shelves[Index]))
    {Report=TEXT("已选入配装，请先卸下。");return false;}
    if(K>=Device&&K<Gear&&Module==K-Device&&Next.Count(K)<=1)
    {Report=TEXT("最后一件正在使用，请在预设卸下");return false;}
    if(Index>=0){Next.Shelves.RemoveAt(Index);--Next.Units(K);}
    else if(!Next.Withdraw(K,Spec)){Report=TEXT("库存已变，请重新选择");return false;}
    if(IsGear(K)&&((Selected.Rank[SlotOf(K)]==GradeOf(K)&&!Next.HasPiece(K,Selected.Details[SlotOf(K)]))||
        (SlotOf(K)==Primary&&!Selected.OwnsPair(Next))))
    {Report=TEXT("这件装备已选入配装，请先卸下。");return false;}
    if(Selected.Assigned(K)>0&&!Next.Returns&&!Selected.Borrowed())
    {
        auto Available=Next;
        if(!Available.Dress(Selected)){Report=TEXT("此物品已配装，请先卸下。");return false;}
    }
    if(Resale(K,Spec)<=0){Report=TEXT("此物品暂不收购。");return false;}
    if(bList)
    {
        if(Next.Listings.Num()>=FFogLedger::ListingLimit){Report=TEXT("寄售位已满。");return false;}
        Next.Listings.Emplace(K,INDEX_NONE,false,Spec);
    }
    else Next.Credits+=Resale(K,Spec);
    return true;
}

bool UFogVoyage::Trade(int32 K,int32 Index,bool bList)
{
    using namespace FogStore;
    Load();
    auto Next=Ledger;
    if(!PrepareTrade(Next,K,Index,bList))return false;
    const int Price=bList?ConsignValue(K,Next.Listings.Last().State):Next.Credits-Ledger.Credits;
    if(!Commit(Next))return false;
    Report=bList?FString::Printf(TEXT("已寄售 %s ×1   待收 %d CR   余额 %d CR"),*Label(K),Price,Ledger.Credits):
        FString::Printf(TEXT("已回收 %s ×1   +%d CR   余额 %d CR"),*Label(K),Price,Ledger.Credits);
    return true;
}
bool UFogVoyage::Sort()
{
    using namespace FogStore;
    Load();
    if(Suspended()||bWriteBlocked||DeskPack.Goal){Report=TEXT("库存暂不可改动");return false;}
    auto Next=Ledger;
    if(Next.Waiting())Next.Arrange(true);
    if(Next.Waiting()){Report=TEXT("空间不足，保留原位");return false;}
    // Move whole pieces, including fittings, layer order and wear, as a unit.
    Next.Shelves.StableSort([](const FFogTile& A,const FFogTile& B)
    {
        const int M=Area(A.Kind),N=Area(B.Kind);
        return M!=N?M>N:A.Kind<B.Kind;
    });
    FFogGrid Sorted(DepotWidth,Next.Capacity());
    for(const auto& Piece:Next.Shelves)
    {
        if(!Sorted.Insert(Piece.Kind,Piece.bTurned)){Report=TEXT("空间不足，保留原位");return false;}
        Sorted.Tiles.Last().State=Piece.State;
    }
    Next.Shelves=MoveTemp(Sorted.Tiles);
    const bool Moved=Next.Shelves!=Ledger.Shelves;
    if(Moved&&!Commit(MoveTemp(Next)))return false;
    Report=Ledger.Shelves.IsEmpty()?TEXT("储物柜为空"):Moved?TEXT("已整理全柜"):TEXT("全柜已整齐");
    return true;
}
bool UFogVoyage::Refill(int32 Preferred)
{
    using namespace FogStore;
    Load();if(Suspended()||Selected.Borrowed())return false;
    return TransferRounds(nullptr,false,false,Preferred);
}
