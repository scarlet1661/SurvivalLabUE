#include "FogRoom.h"
#include "FogLabStock.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

bool FFogCache::HasExtra(int32 Kind,const FFogSpec& Spec)const
{
    int32 Plain=0;
    for(int32 K:Extras)Plain+=K==Kind;
    if(!Plain)return false;
    for(const auto& Tile:ExtraDetails)if(Tile.Kind==Kind)
    {
        if(Tile.State==Spec)return true;
        --Plain;
    }
    return Spec.Plain()&&Plain>0;
}

FFogEquipment FFogCache::FallenCarrier()const
{
    // The original pocket layout remains searchable after taking or exchanging the rig.
    auto Carrier=Rating;
    if(FallenRig>=0)Carrier.Rank[FogStore::Rig]=FallenRig;
    return Carrier;
}

TArray<FFogTile> FFogCache::SearchList(const FFogGrid& Loose)const
{
    auto Items=Loose.Tiles;
    if(FallenId<0)return Items;
    for(int I=0;I<FogStore::Safe;++I)
        if(Rank(I))Items.Emplace(FogStore::Kind(I,Rank(I)),INDEX_NONE,false,Rating.Details[I]);
    for(int I=0;I<Rating.Pouches.Num();++I)Items.Emplace(Rating.Pouches[I],FirstPocket-I,false,FFogSpec::Magazine(Rating.LayersAt(I)));
    if(!bSearched&&!PendingFinds.IsEmpty())Items.RemoveAll([&](const FFogTile& T){return Conceals(T);});
    return Items;
}

// Reserve the reveal order separately from the stock itself. A partial search
// has no second inventory: equipment, individual pockets and loose cells remain
// in the original cache, including when the player closes it between two finds.
bool FFogCache::Conceals(const FFogTile& Unit)const
{
    return !bSearched&&PendingFinds.ContainsByPredicate([&](const FFind& Pending){return Pending.Tile==Unit;});
}

bool FFogCache::ChartedFor(const FFogRunner& W)const
{
    // Searched is shared. Only a personal interaction reveals a fallen site.
    return FallenId<0||W.Visited.Contains(Serial);
}

bool FFogCache::Readable(const FFogRunner& W)const
{
    if(bSearched)return ClaimedBy<0&&W.Activity==EFogActivity::None;
    return W.Id==0&&ClaimedBy==W.Id&&W.Activity==EFogActivity::Search&&W.ActivityNode==Serial;
}

bool FFogCache::CanTakeKind(const FFogRunner& W,int32 K)const
{
    if(!Readable(W))return false;
    return bSearched||Placement.ContainsByPredicate([&](const FFogTile& T){return T.Kind==K&&!Conceals(T);});
}

float FFogCache::BeginSearch(bool WithMail,bool Fast)
{
    if(bSearched)return 0.f;
    if(PendingFinds.IsEmpty())
    {
        const auto All=SearchList(Shelf(WithMail));
        for(const auto& Piece:All)PendingFinds.Add({Piece,0.f});
        // Inspect worn items first, then quick pockets. Sweep the loose grid
        // from top left to bottom right. Keep repeated items in distinct cells.
        auto Order=[](const FFogTile& T)
        {
            if(T.Cell>=0)return 100+T.Cell;
            if(T.Cell==INDEX_NONE)return FogStore::SlotOf(T.Kind);
            return 20+FirstPocket-T.Cell;
        };
        PendingFinds.StableSort([&](const auto& A,const auto& B){return Order(A.Tile)<Order(B.Tile);});
    }
    int32 Total=0;
    for(auto& Find:PendingFinds)
    {
        Total+=3+FogStore::Area(Find.Tile.Kind);
        Find.End=float(Total);
    }
    for(auto& Find:PendingFinds)Find.End/=Total;
    return SearchSeconds(WithMail,Fast);
}

int32 FFogCache::Discover(float Progress)
{
    int32 Count=0;
    while(Count<PendingFinds.Num()&&Progress>=PendingFinds[Count].End)++Count;
    if(Count)
    {
        LastFind=PendingFinds[Count-1].Tile;
        PendingFinds.RemoveAt(0,Count,EAllowShrinking::No);
    }
    return Count;
}

FFogGrid FFogCache::SeenShelf(bool WithMail)
{
    auto All=Shelf(WithMail);
    if(bSearched)return All;
    FFogGrid Visible(All.Width,All.Capacity);
    for(const auto& Tile:All.Tiles)if(!Conceals(Tile))Visible.Place(Tile);
    return Visible;
}

void FFogCache::TakePocket(int32 At)
{
    Rating.RemovePocket(At);
    for(auto& Pending:PendingFinds)
        if(Pending.Tile.Cell<FirstPocket-At)++Pending.Tile.Cell;
}

float FFogCache::SearchSeconds(bool WithMail,bool Fast)const
{
    if(bSearched)return 0.f;
    // One inspection per transferable piece. Placement, state, charge and
    // ammunition inside a tile are not separate physical items.
    const bool Body=FallenId>=0;
    int32 Pieces=Contents.Num()+Extras.Num()+int32(WithMail)+(Body?Rating.Pouches.Num():0);
    for(int32 Slot=0;Slot<(Body?FogStore::Safe:FogStore::Slots);++Slot)
        Pieces+=int32(Rank(Slot)>0);
    const int32 Left=PendingFinds.IsEmpty()?Pieces:PendingFinds.Num();
    return float(.35*Left*(Fast?.65:1.));
}

TArray<FFogTile> FFogCache::StockPieces(bool WithMail)const
{
    using namespace FogStore;
    TArray<FFogTile> Loose;
    for(int K:Contents)Loose.Emplace(K,INDEX_NONE);
    if(FallenId<0)for(int I=0;I<FogStore::Slots;++I)
        if(Rank(I)>0)Loose.Emplace(Kind(I,Rank(I)),INDEX_NONE,false,Rating.Details[I]);
    auto Others=Extras;
    for(const auto& T:ExtraDetails)
        if(Others.RemoveSingle(T.Kind))Loose.Emplace(T.Kind,INDEX_NONE,false,T.State);
    for(int K:Others)Loose.Emplace(K,INDEX_NONE);
    if(WithMail)Loose.Emplace(Mail,INDEX_NONE);
    return Loose;
}

FFogGrid FFogCache::Shelf(bool WithMail)
{
    using namespace FogStore;
    const int32 Width=RoomSlot>=0?FogRoom::Width(RoomSlot):FallenId>=0?FogStore::BagWidth:7;
    auto Loose=StockPieces(WithMail);
    // A drop may contain an entire outfit. Allocate enough rows when it spawns.
    // Player deposits always have to fit the existing cells, including rotation.
    if(RoomSlot>=0)ShelfLimit=Width*2;
    if(!ShelfLimit)ShelfLimit=FallenId>=0?FMath::Max(Width*2,PackSize(Rank(Pack))):
        Width*(bSupply||Serial>=Fog::FirstDrop?6:5);
    FFogGrid Grid(Width,ShelfLimit);
    for(const auto& Saved:Placement)
    {
        const int At=Loose.IndexOfByPredicate([&](const FFogTile& Item)
        {return Item.Kind==Saved.Kind&&Item.State==Saved.State;});
        if(At>=0&&Grid.Place(Saved))Loose.RemoveAt(At);
    }
    Loose.StableSort([](const auto& A,const auto& B){return Area(A.Kind)>Area(B.Kind);});
    for(const auto& T:Loose)
    {
        if(!Grid.Insert(T.Kind))
        {
            const auto Dim=Shape(T.Kind);
            checkf(Dim.X>0&&Dim.X<=Width&&Dim.Y>0,TEXT("invalid world tile %d"),T.Kind);
            ShelfLimit+=Width*Dim.Y;
            FFogGrid Larger(Width,ShelfLimit);
            const bool Fits=Larger.Restore(Grid.Tiles)&&Larger.Insert(T.Kind);
            checkf(Fits,TEXT("cannot present world tile %d"),T.Kind);
            if(!Fits)return FFogGrid(Width,0);
            Grid=MoveTemp(Larger);
        }
        Grid.Tiles.Last().State=T.State;
    }
    Placement=Grid.Tiles;
    return Grid;
}

bool FFogCache::CanReceive(const FFogTile& Unit,bool WithMail,FFogGrid& Trial)
{
    Trial=Shelf(WithMail);
    if(bLabDisplay&&Trial.Tiles.Num()>=LabStock::MaxItems)return false;
    if(RoomSlot>=0&&(!Trial.Tiles.IsEmpty()||!FogRoom::Fit(RoomSlot,Unit.Kind,Unit.State)))return false;
    if(Unit.Cell!=INDEX_NONE)return Trial.Place(Unit);
    if(!Trial.Insert(Unit.Kind))return false;
    Trial.Tiles.Last().State=Unit.State;
    return true;
}

bool AFogRun::Reposition(int32 Id,const FFogTile& From,const FFogTile& To)
{
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||!Player().IsActive()||
        Id!=Near(Player())||From.Kind!=To.Kind||From.State!=To.State)return false;
    auto* Bin=R().Cache(Id);
    if(!Bin||!Bin->bSearched||Bin->ClaimedBy>=0)return false;
    auto Grid=Bin->Shelf(MailAt(Id));
    if(From.Cell<0)
    {
        if(!HasAuthority()||Bin->FallenId<0||!Bin->SearchList(Grid).Contains(From)||
            Player().Activity!=EFogActivity::None||!Player().Body.IsValid())return false;
        if(!Grid.Place(To)){Notify(0,TEXT("这里放不下，已保留原位。"));return false;}
        if(From.Cell==INDEX_NONE)
        {
            const int Slot=FogStore::SlotOf(From.Kind);
            Bin->Equipment&=~(1<<Slot);
            Bin->Rating.Details[Slot]={};
        }
        else Bin->Rating.RemovePocket(FFogCache::FirstPocket-From.Cell);
        Bin->AddExtra(From.Kind,From.State);
        Bin->Placement=MoveTemp(Grid.Tiles);
        if(auto* Point=Node(Id))Point->ShowStock(*Bin,true);
        Player().Body->ItemCue(To.Kind,true);
        return true;
    }
    const int Index=Grid.Tiles.IndexOfByKey(From);
    if(!Grid.Move(Index,To.Cell,To.bTurned))
    {Notify(0,TEXT("这里放不下，已保留原位。"));return false;}
    Bin->Placement=MoveTemp(Grid.Tiles);
    Player().Body->ItemCue(To.Kind,true);
    return true;
}

// One transfer per release. World and bag locations are validated before
// invoking the same search, equipment, capacity and reward rules as the keys.
bool AFogRun::TakeTile(int32 Id,const FFogTile& From,const FFogTile* Destination,bool Wear,bool Quick,int32 Mount,int32 Pocket)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& W=Player();
    auto* Bin=R().Cache(Id);
    if(!Bin||!Bin->Readable(W)||Bin->Conceals(From)||!W.IsActive()||
        !W.Body.IsValid()||W.Body->Transit.IsBusy()||Near(W)!=Id||!W.Body->Pack())return false;
    const auto View=Bin->SeenShelf(MailAt(Id));
    const int K=From.Kind;
    if(!Bin->SearchList(View).Contains(From)){Notify(0,TEXT("物品已移动，请重新选择。"));return false;}
    if(int(Destination!=nullptr)+int(Wear)+int(Quick)!=1)return false;
    FFogGrid Next(BagWidth,W.Body->Pack()->Capacity);
    if(Destination)
    {
        if(!W.bHasPack){Notify(0,TEXT("先将背包拖到穿戴栏。"));return false;}
        if(Destination->Kind!=K||Destination->State!=From.State||!Next.Restore(W.Layout)||!Next.Place(*Destination))
        {Notify(0,TEXT("此处放不下，请换空格。物品未移动"));return false;}
        if(W.Body->Pack()->Kg()+Mass(K)+From.State.MassDelta()>W.Body->Pack()->MaxKg+.0001f)
        {Notify(0,TEXT("超过背包负重，请先减重。物品在原地"));return false;}
    }
    else if(Wear&&!IsWearable(K)){Notify(0,TEXT("栏位不匹配，请拖到对应装备栏"));return false;}
    else if(Quick&&(!PocketItem(K)||(Pocket>=0?!W.Worn.PocketFits(K,Pocket):!FFogEquipment(W.Worn).PutPocket(K))))
    {Notify(0,TEXT("快取区放不下，物品仍在原位。"));return false;}
    bool Taken=false;
    if(K<Fog::Slots)Taken=Destination&&TakeOne(W,K);
    else if(K==Mail)Taken=Destination&&TakeMail(W,Id);
    else if(Wear)Taken=ChangeWear(K,Id,false,INDEX_NONE,nullptr,false,&From,Mount);
    else Taken=CollectExtra(Id,K,Quick,&From,Pocket);
    if(!Taken)return false;
    if(Destination)W.Layout=MoveTemp(Next.Tiles);
    // StockPack may append a drop and invalidate every pointer into Caches.
    if(auto* Fresh=R().Cache(Id))
    {
        Fresh->Placement.RemoveSingle(From);
        Fresh->Shelf(MailAt(Id));
    }
    return true;
}

bool AFogRun::ReturnTile(int32 Id,const FFogTile& Destination,int32 BagTile,int32 QuickSlot,int32 WearSlot)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& W=Player();
    auto* Bin=R().Cache(Id);
    if(!Bin||!Bin->bSearched||Bin->ClaimedBy>=0||W.Activity!=EFogActivity::None||!W.IsActive()||
        !W.Body.IsValid()||W.Body->Transit.IsBusy()||Near(W)!=Id||Destination.Cell<0)return false;
    if(int(BagTile>=0)+int(QuickSlot>=0)+int(WearSlot>=0)!=1)return false;
    const int K=Destination.Kind;
    if(WearSlot>=0)
    {
        if(!IsWearable(K)||WearSlot>=WearSlots||SlotOf(K)!=FamilySlot(WearSlot)||W.Worn.Rank[WearSlot]!=GradeOf(K)||
            W.Worn.Details[WearSlot]!=Destination.State)return false;
        return ChangeWear(K,Id,true,INDEX_NONE,&Destination,false,nullptr,WearSlot);
    }
    if(QuickSlot>=0)
    {
        if(!W.Worn.Pouches.IsValidIndex(QuickSlot)||W.Worn.Pouches[QuickSlot]!=K||Destination.State!=FFogSpec::Magazine(W.Worn.LayersAt(QuickSlot)))return false;
        return ReleaseExtra(K,Id,QuickSlot,INDEX_NONE,&Destination);
    }
    if(!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=K||W.Layout[BagTile].State!=Destination.State)return false;
    if(K<Fog::Slots)return Stow(K,BagTile,&Destination);
    if(K==Echo)
    {
        Notify(0,TEXT("回声档案在交付前需随身携带。"));
        return false;
    }
    if(K!=Mail)return ReleaseExtra(K,Id,INDEX_NONE,BagTile,&Destination);
    if(!W.bMail||R().Line.bGone||!W.Body->GetCharacterMovement()->IsMovingOnGround())return false;
    FFogGrid Trial(1,0);
    if(!Bin->CanReceive(Destination,false,Trial)){Notify(0,TEXT("容器这里放不下。"));return false;}
    Bin->Placement=MoveTemp(Trial.Tiles);
    auto& Line=R().Line;
    Line.CacheId=Id;Line.bCheckIn=false;Line.Charge=0;Line.Echo=Bin->Position;
    W.bMail=false;W.Layout.RemoveAt(BagTile);ApplyCargo(W);
    Track(HasLoad(W)?1:7);W.Body->ItemCue(K,true);
    Notify(0,TEXT("中转箱已放回，交付时限不变。"));
    return true;
}

// A chest pocket accepts exactly one real source. Validate a temporary copy
// first, including the destination seam, then remove the original once.
bool AFogRun::ToFallenPocket(int32 Id,int32 Cell,const FFogTile& Unit,int32 Search,int32 BagIndex,int32 Ready)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||Cell<0||
        int(Search>=0)+int(BagIndex>=0)+int(Ready>=0)!=1||!PocketItem(Unit.Kind)||!Unit.State.Valid(Unit.Kind))return false;
    auto& W=Player();
    auto* Bin=R().Cache(Id);
    if(!Bin||Bin->FallenId<0||!Bin->bSearched||Bin->ClaimedBy>=0||!W.IsActive()||
        !W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy()||Near(W)!=Id)return false;
    auto Trial=Bin->FallenCarrier();
    const int K=Unit.Kind;
    const int At=Trial.PocketAnchor(K,Cell);
    if(At<0)return false;
    const int From=Search>=0&&Unit.Cell<=FFogCache::FirstPocket?FFogCache::FirstPocket-Unit.Cell:INDEX_NONE;
    if(From>=0?Trial.ShiftPocket(From,At)<0:!Trial.PutPocket(K,At,Unit.State.Layers))
    {Notify(0,TEXT("这个袋位放不下。"));return false;}
    if(Search>=0)
    {
        const auto List=Bin->SearchList(Bin->Shelf(MailAt(Id)));
        if(!List.IsValidIndex(Search)||List[Search]!=Unit)return false;
        if(From==INDEX_NONE)
        {
            if(Unit.Cell<0||!Bin->HasExtra(K,Unit.State))return false;
            Bin->RemoveExtra(K,&Unit.State);
            Bin->Placement.RemoveSingle(Unit);
        }
    }
    else if(BagIndex>=0)
    {
        if(!W.Layout.IsValidIndex(BagIndex)||W.Layout[BagIndex]!=Unit||!W.ChangeBagPiece(K,-1))return false;
        W.Layout.RemoveAt(BagIndex);
    }
    else
    {
        if(!W.Worn.Pouches.IsValidIndex(Ready)||W.Worn.Pouches[Ready]!=K||W.Worn.LayersAt(Ready)!=Unit.State.Layers)return false;
        W.Worn.RemovePocket(Ready);
    }
    Bin->Rating.Pouches=MoveTemp(Trial.Pouches);
    Bin->Rating.PocketCells=MoveTemp(Trial.PocketCells);
    Bin->Rating.PocketLayers=MoveTemp(Trial.PocketLayers);
    if(Search<0)ApplyCargo(W);
    W.Body->ItemCue(K,true);
    return true;
}
