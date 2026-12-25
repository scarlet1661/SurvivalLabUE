#include "FogRun.h"
#include "FogFitNote.h"
#include "RidgeController.h"
#include "Algo/Count.h"
#include "FogPoint.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

int32 FFogCache::StockCount(int32 K)const
{
    using namespace FogStore;
    if(K<0||K>=Owned)return 0;
    int32 N=IsGear(K)&&Rank(SlotOf(K))==GradeOf(K);
    for(int32 T:Contents)N+=T==K;
    for(int32 T:Extras)N+=T==K;
    if(FallenId>=0)for(int32 T:Rating.Pouches)N+=T==K;
    return N;
}
TArray<int32> FFogCache::Picks()const
{
    TArray<int32> All;
    for(int K:Contents)All.AddUnique(K);
    for(int I=0;I<FogStore::Slots;++I)if(Rank(I))All.AddUnique(FogStore::Kind(I,Rank(I)));
    for(int K:Extras)All.AddUnique(K);
    if(FallenId>=0)for(int K:Rating.Pouches)All.AddUnique(K);
    return All;
}

int32 FFogRunner::BagPieces(int32 K)const
{
    if(K==FogStore::Water||K==FogStore::Patch)
    {
        const auto* Bag=Body.IsValid()?Body->Pack():nullptr;
        return Bag?Bag->Pieces(K==FogStore::Water?ERidgeItem::Canteen:ERidgeItem::Patch):0;
    }
    return Algo::Count(Spares,K);
}
bool FFogRunner::ChangeBagPiece(int32 K,int32 Amount)
{
    if(K<FogStore::Gear||K>=FogStore::Owned||(Amount!=1&&Amount!=-1))return false;
    if(K==FogStore::Water||K==FogStore::Patch)
    {
        auto* Bag=Body.IsValid()?Body->Pack():nullptr;
        return Bag&&Bag->Change(K==FogStore::Water?ERidgeItem::Canteen:ERidgeItem::Patch,Amount);
    }
    if(Amount<0)return Spares.RemoveSingle(K)>0;
    Spares.Add(K);
    return true;
}

bool AFogRun::MoveReserve(int32 K,int32 Index,int32 BagTile,const FFogTile* Drop,int32 Pocket)
{
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& W=Player();
    if(!W.IsActive()||!W.Body.IsValid())return false;
    if(W.Activity!=EFogActivity::None){Notify(0,TEXT("请先完成当前动作。"));return false;}
    if(Index!=INDEX_NONE)
    {
        if(!W.Worn.Pouches.IsValidIndex(Index))return false;
        K=W.Worn.Pouches[Index];
        if(!W.bHasPack){Notify(0,TEXT("未装备背包。可选中后按 Del 放下或放回。"));return false;}
        if(!Drop&&FogStore::IsBox(K))
        {
            const auto Ready=W.Worn.PocketGrid();
            return Ready.Tiles.IsValidIndex(Index)&&StackPacket(INDEX_NONE,EFogItemPlace::Pocket,Ready.Tiles[Index],EFogItemPlace::Pack);
        }
        if(!FitsExtra(W,K)){Notify(0,TEXT("背包空间或负重不足，物品仍在快取区。"));return false;}
        FFogGrid Grid(FogStore::BagWidth,W.Body->Pack()->Capacity);
        const auto State=FFogSpec::Magazine(W.Worn.LayersAt(Index));
        if(!Grid.Restore(W.Layout)||(Drop?(Drop->Kind!=K||Drop->State!=State||!Grid.Place(*Drop)):!Grid.Insert(K)))
        {Notify(0,TEXT("这里放不下，物品仍在快取区。"));return false;}
        if(!W.ChangeBagPiece(K,1))return false;
        W.Worn.RemovePocket(Index);
        Grid.Tiles.Last().State=State;
        W.Layout=MoveTemp(Grid.Tiles);
        Notify(0,TEXT("已移至背包。"));
    }
    else
    {
        if(!FogStore::PocketItem(K)||!W.BagPieces(K))
        {Notify(0,TEXT("请选中弹匣、弹药、投掷物或补给。"));return false;}
        if(BagTile==INDEX_NONE)BagTile=W.Layout.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
        if(!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=K)return false;
        if(Pocket<0&&FogStore::IsBox(K))
            return StackPacket(INDEX_NONE,EFogItemPlace::Pack,W.Layout[BagTile],EFogItemPlace::Pocket);
        auto Trial=W.Worn;
        if(!Trial.PutPocket(K,Pocket,W.Layout[BagTile].State.Layers)){Notify(0,TEXT("此袋放不下，物品仍在背包。"));return false;}
        if(!W.ChangeBagPiece(K,-1))return false;
        // Keep the other copies in place when more than one tile has the same kind.
        if(BagTile!=INDEX_NONE)W.Layout.RemoveAt(BagTile);
        W.Worn=MoveTemp(Trial);
        Notify(0,TEXT("已移至快取区。"));
    }
    ApplyCargo(W);W.Body->ItemCue(K,true);return true;
}

int32 AFogRun::ReorderReserve(int32 From,int32 Cell)
{
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return INDEX_NONE;
    auto& W=Player();
    if(!W.IsActive()||W.Activity!=EFogActivity::None||!W.Worn.Pouches.IsValidIndex(From))return INDEX_NONE;
    const int At=W.Worn.ShiftPocket(From,Cell);
    if(At==INDEX_NONE)Notify(0,TEXT("这个袋位放不下。"));
    else if(W.Body.IsValid())W.Body->ItemCue(W.Worn.Pouches[At],true);
    return At;
}

int32 FFogRunner::ProtectedCount(int32 K)const
{
    int N=Protected==K&&Count(K)>0;
    for(const auto& T:Vault)N+=T.Kind==K;
    return N;
}
int32 FFogRunner::SafeCount()const
{
    return Vault.Num()+int(Protected>=0&&Count(Protected)>0);
}
int32 FFogRunner::SavedValue()const
{
    int Total=0;
    for(int I=0;I<Fog::Slots;++I)Total+=ProtectedCount(I)*Fog::Goods(I).Value;
    return Total;
}
int32 FFogRunner::Bullets()const
{
    int N=0;
    for(int K:Worn.Pouches)N+=FogStore::Rounds(K);
    return N;
}
int32 FFogRunner::ReadyMag(int32 Mount)const
{
    const int Gun=Worn.GunAt(Mount);
    if(Mount==FogStore::Primary&&NextSupply>=0)
    {
        const int Chosen=Worn.Pouches.IndexOfByKey(NextSupply);
        if(Chosen>=0&&FogStore::FitsWell(Gun,NextSupply)&&FogStore::Rounds(NextSupply))return Chosen;
    }
    int Best=-1;
    for(int I=0;I<Worn.Pouches.Num();++I)
    {
        const int K=Worn.Pouches[I];
        if(FogStore::FitsWell(Gun,K)&&FogStore::Rounds(K)&&(Best<0||FogStore::Rounds(K)>FogStore::Rounds(Worn.Pouches[Best])))Best=I;
    }
    return Best;
}
bool AFogRun::LoadMag(FFogRunner& W)
{
    using namespace FogStore;
    if(!W.bEquipped)return false;
    const int Index=W.ReadyMag();
    const bool Requested=W.NextSupply>=0;
    const int Desired=W.NextSupply;
    W.NextSupply=INDEX_NONE;
    if(Requested&&(Index<0||W.bLoanMagazine||W.Worn.Pouches[Index]!=Desired))return false;
    if(Index<0)return false;
    const int New=Rounds(W.Worn.Pouches[Index]);
    if(Requested||!W.bMagazine||New>W.Charge)
    {
        const int Type=Family(W.Worn.Pouches[Index]),NewSize=ClipSize(W.Worn.Pouches[Index]);
        const int64 RoundOrder=W.Worn.LayersAt(Index);
        if(W.bMagazine&&!W.bLoanMagazine)
        {
            W.Worn.Pouches[Index]=W.MountedSupply(Primary);
            W.Worn.SetLayers(Index,W.LoadedLayers);
        }
        else W.Worn.RemovePocket(Index);
        W.CountView={};W.bMagazine=true;W.bLoanMagazine=false;W.Charge=New;W.LoadedType=Type;W.LoadedLayers=RoundOrder;W.ActiveCapacity=NewSize;
        return true;
    }
    return false;
}
bool AFogRun::ReadyAmmo(FFogRunner& W,int32 K,int32 Pocket)
{
    return W.Worn.PutPocket(K,Pocket);
}

static bool ReadBagCounts(const FFogRunner& W,TArray<int32>& Counts)
{
    using namespace FogStore;
    const auto* Bag=W.Body.IsValid()?W.Body->Pack():nullptr;
    if(!Bag)return false;
    Counts.Init(0,Kinds);
    for(int K:W.Cargo)++Counts[K];
    for(int K:W.Spares)++Counts[K];
    for(const auto& T:W.Vault)if(--Counts[T.Kind]<0)return false;
    Counts[FogStore::Water]=Bag->Pieces(ERidgeItem::Canteen);
    Counts[Patch]=Bag->Pieces(ERidgeItem::Patch);
    Counts[Echo]=W.bEcho;Counts[Mail]=W.bMail;
    return true;
}

FString FogFitNote::FieldSpace(const FFogRunner& W,int32 Capacity)
{
    if(!W.bHasPack)return TEXT("需先装备背包");
    TArray<int32> Counts;
    if(!ReadBagCounts(W,Counts))return TEXT("背包格位已变");
    int32 Need=0;
    for(int32 K=0;K<Counts.Num();++K)if(Counts[K])Need+=Counts[K]*FogStore::Area(K);
    return Need>Capacity?FString::Printf(TEXT("背包缺 %d 格"),Need-Capacity):TEXT("背包缺连续空格");
}

bool AFogRun::FitBag(const FFogRunner& W,FFogGrid& Grid,bool Sort)const
{
    using namespace FogStore;
    if(!W.bHasPack)return W.Cargo.IsEmpty()&&W.Spares.IsEmpty()&&!W.bMail&&!W.bEcho;
    TArray<int32> Counts;
    if(!ReadBagCounts(W,Counts))return false;
    if((Sort?Grid.Arrange(Counts,{}):Grid.Arrange(Counts,W.Layout))!=0)return false;
    return RestoreSpecs(W.Layout,Grid.Tiles);
}
bool AFogRun::SortBag(FFogRunner& W)
{
    if(!W.bHasPack||!W.Body.IsValid()||!W.Body->Pack())return false;
    FFogGrid Grid(FogStore::BagWidth,W.Body->Pack()->Capacity);
    if(!FitBag(W,Grid,true)){Notify(W.Id,TEXT("保留原来的排布。"));return false;}
    W.Layout=MoveTemp(Grid.Tiles);
    Notify(W.Id,TEXT("背包已整理。"));return true;
}
bool AFogRun::FitsExtra(const FFogRunner& W,int32 Kind)const
{
    using namespace FogStore;
    if(!W.bHasPack||!W.Body.IsValid()||!W.Body->Pack()||Kind<0||Kind>=Kinds)return false;
    const auto* Bag=W.Body->Pack();
    if(Bag->Occupied()+Area(Kind)>Bag->Capacity||Bag->Kg()+Mass(Kind)>Bag->MaxKg+.0001f)return false;
    FFogGrid Grid(BagWidth,Bag->Capacity);
    return FitBag(W,Grid)&&Grid.Insert(Kind);
}

bool AFogRun::CollectExtra(int32 NodeId,int32 K,bool Wear,const FFogTile* Selected,int32 Pocket)
{
    using namespace FogStore;
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||K<Gear||K>=Owned)return false;
    auto& W=Player();auto* C=R().Cache(NodeId);
    if(!C||!C->Readable(W)||!W.IsActive()||!W.Body.IsValid()||
        W.Body->Transit.IsBusy()||Near(W)!=NodeId)return false;
    if(!C->bSearched&&(!Selected||!C->SearchList(C->SeenShelf(MailAt(NodeId))).Contains(*Selected)))return false;
    const int Index=IsGear(K)?SlotOf(K):-1;
    if(Selected&&Selected->Kind!=K)return false;
    const bool OnBody=C->FallenId>=0&&Selected;
    const bool InPocket=OnBody&&Selected->Cell<=FFogCache::FirstPocket;
    const int Source=InPocket?FFogCache::FirstPocket-Selected->Cell:INDEX_NONE;
    if(InPocket&&(!C->Rating.Pouches.IsValidIndex(Source)||C->Rating.Pouches[Source]!=K||
        Selected->State!=FFogSpec::Magazine(C->Rating.LayersAt(Source))||!PocketItem(K)))return false;
    const bool Mounted=Index>=0&&(!OnBody||Selected->Cell==INDEX_NONE)&&C->Rank(Index)==GradeOf(K)&&
        (!Selected||C->Rating.Details[Index]==Selected->State);
    const auto Spec=Selected?Selected->State:Mounted?C->Rating.Details[Index]:C->PeekExtra(K);
    if(!InPocket&&!Mounted&&!C->HasExtra(K,Spec))return false;
    if(Wear&&Index>=0&&((Index==Primary&&!W.Worn.Rank[OtherPrimary])||W.Worn.Rank[Index]!=GradeOf(K)||W.Worn.Details[Index]!=Spec)&&!(Index==Safe&&W.Worn.Rank[Safe]))
        return ChangeWear(K,NodeId,false,INDEX_NONE,nullptr,false,Selected);
    const bool Quick=Wear&&W.Worn.PutPocket(K,Pocket,Spec.Layers);
    if(Pocket>=0&&!Quick)return false;
    if(!Quick)
    {
        const auto* Bag=W.Body->Pack();
        if(!W.bHasPack||!Bag||Bag->Kg()+Mass(K)+Spec.MassDelta()>Bag->MaxKg+.0001f)
        {Notify(0,TEXT("需要背包和剩余负重。"));return false;}
        FFogGrid Trial(BagWidth,Bag->Capacity);
        if(!FitBag(W,Trial)||!Trial.Insert(K)){Notify(0,TEXT("背包里没有足够的连续空格。"));return false;}
        Trial.Tiles.Last().State=Spec;
        if(!W.ChangeBagPiece(K,1))return false;
        W.Layout=MoveTemp(Trial.Tiles);
    }
    if(InPocket)C->TakePocket(Source);
    else if(Mounted){C->Equipment&=~(1<<Index);C->Rating.Details[Index]={};}
    else C->RemoveExtra(K,&Spec);
    if(Quick&&W.bEquipped&&!W.bMagazine)LoadMag(W);
    ApplyCargo(W);
    if(auto* P=Node(NodeId))P->ShowStock(*C,NodeId>=Fog::FirstDrop&&!C->bSupply);
    if(Sighting())Notify(0,FString(Quick?TEXT("已放进快取区    "):TEXT("已放进背包    "))+Label(K));
    else if(IsBox(K))FieldFeed.Collect(R().Elapsed,PacketLike(K,1),FString(Series(Family(K)).Name)+TEXT("弹"),Rounds(K),0,TEXT("发"));
    else FieldFeed.Collect(R().Elapsed,K,Label(K),1,0,TEXT("件"),Quick?TEXT("快取"):TEXT("背包"));
    W.Body->ItemCue(K,true);return true;
}
bool AFogRun::ReleaseExtra(int32 K,int32 Container,int32 QuickSlot,int32 BagTile,const FFogTile* Place)
{
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& W=Player();
    if(!W.IsActive()||!W.Body.IsValid()||W.Body->Transit.IsBusy()||W.Activity!=EFogActivity::None||
        !W.Body->GetCharacterMovement()->IsMovingOnGround())return false;
    const bool FromQuick=QuickSlot!=INDEX_NONE;
    auto* Bag=W.Body->Pack();
    const bool Supply=K==FogStore::Water||K==FogStore::Patch;
    const auto Item=K==FogStore::Water?ERidgeItem::Canteen:ERidgeItem::Patch;
    if(FromQuick)
    {
        if(!W.Worn.Pouches.IsValidIndex(QuickSlot)||W.Worn.Pouches[QuickSlot]!=K)return false;
    }
    else
    {
        if(Supply?(!Bag||!Bag->Pieces(Item)):!W.Spares.Contains(K))return false;
        if(BagTile!=INDEX_NONE&&(!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=K))return false;
    }
    if(!FromQuick&&BagTile==INDEX_NONE)BagTile=W.Layout.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
    const auto Spec=FromQuick?FFogSpec::Magazine(W.Worn.LayersAt(QuickSlot)):
        W.Layout.IsValidIndex(BagTile)?W.Layout[BagTile].State:FFogSpec{};
    // Only consume the selected item after its destination has accepted it.
    auto Commit=[&]()
    {
        if(FromQuick)W.Worn.RemovePocket(QuickSlot);
        else
        {
            if(BagTile!=INDEX_NONE)W.Layout.RemoveAt(BagTile);
            if(Supply)
            {
                --Bag->Items[int32(Item)];
                Bag->GetOwner()->ForceNetUpdate();
            }
            else W.Spares.RemoveSingle(K);
        }
        ApplyCargo(W);W.Body->ItemCue(K,true);
    };
    auto ReturnNotice=[&](const TCHAR* Where)
    {
        using namespace FogStore;
        if(Sighting()){Notify(0,Where);return;}
        if(IsBox(K))FieldFeed.Collect(R().Elapsed,PacketLike(K,1),FString(Series(Family(K)).Name)+TEXT("弹"),-Rounds(K),0,TEXT("发"),Where);
        else FieldFeed.Collect(R().Elapsed,K,Label(K),-1,0,TEXT("件"),Where);
    };
    if(Container>=0)
    {
        auto* Bin=R().Cache(Container);
        if(!Bin||!Bin->bSearched||Bin->ClaimedBy>=0||Container!=Near(W))return false;
        FFogGrid Trial(1,0);
        if(Place&&(Place->Kind!=K||Place->State!=Spec))return false;
        if(!Bin->CanReceive(Place?*Place:FFogTile(K,INDEX_NONE,false,Spec),MailAt(Container),Trial))
        {Notify(0,TEXT("容器这里放不下。"));return false;}
        Bin->AddExtra(K,Spec);
        Bin->Placement=MoveTemp(Trial.Tiles);
        Commit();
        if(auto* Point=Node(Container))Point->ShowStock(*Bin,Container>=Fog::FirstDrop&&!Bin->bSupply);
        ReturnNotice(TEXT("放回容器"));return true;
    }
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.Position=W.Body->FootPoint();
    C.Serial=R().NextSerial++;C.bSearched=true;C.Opening=1;C.AddExtra(K,Spec);
    if(!PlaceDrop(C))
    {
        R().Caches.Pop();--R().NextSerial;
        Notify(0,TEXT("无法放下，装备已保留。"));return false;
    }
    Commit();
    ReturnNotice(TEXT("放在脚边"));return true;
}

bool AFogRun::Protect(int32 Item,bool RemoveOnly,int32 BagTile,const FFogTile* Place,int32 VaultTile)
{
    using namespace FogStore;
    if(!bReady||R().bEnded||R().bAway||Item<0||Item>=Fog::Slots)return false;
    auto& W=Player();
    if(BagTile!=INDEX_NONE&&(!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=Item))return false;
    if(!W.Count(Item)){Notify(0,TEXT("未携带这件物资。"));return false;}
    const int Rank=W.Worn.Rank[Safe];
    if(Place&&(!Rank||RemoveOnly||BagTile==INDEX_NONE||Place->Kind!=Item||W.ProtectedCount(Item)>=W.Count(Item)))return false;
    if(VaultTile!=INDEX_NONE&&(!Rank||!RemoveOnly||!W.Vault.IsValidIndex(VaultTile)||W.Vault[VaultTile].Kind!=Item))return false;
    const bool Checkpoint=R().bFromHall&&!R().bPractice&&!SharedRound;
    const auto PriorProtected=W.Protected;
    const auto PriorVault=Checkpoint?W.Vault:TArray<FFogTile>{};
    const auto PriorLayout=Checkpoint?W.Layout:TArray<FFogTile>{};
    if(!Rank)
    {
        if(!Voyage->Ledger.Locker&&!R().bPractice){Notify(0,TEXT("需要保险箱或解锁基地保险仓。"));return false;}
        if(RemoveOnly&&W.Protected!=Item)return false;
        W.Protected=Item==W.Protected?-1:Item;
    }
    else
    {
        FFogGrid BoxGrid(SafeWidth(Rank),SafeCells(Rank));
        if(RemoveOnly||W.ProtectedCount(Item)==W.Count(Item))
        {
            if(!W.bHasPack||!W.Body.IsValid()||!W.Body->Pack()){Notify(0,TEXT("请先穿戴背包。"));return false;}
            if(!FitsExtra(W,Item))
            {
                // Moving back into the bag must fit geometrically, but weight is unchanged.
                FFogGrid BagGrid(BagWidth,W.Body->Pack()->Capacity);
                if(!FitBag(W,BagGrid)||!BagGrid.Insert(Item)){Notify(0,TEXT("背包装不下。"));return false;}
            }
            const int I=VaultTile!=INDEX_NONE?VaultTile:W.Vault.IndexOfByPredicate([&](const auto& T){return T.Kind==Item;});
            if(I<0)return false;
            W.Vault.RemoveAt(I);
        }
        else
        {
            if(!BoxGrid.Restore(W.Vault)||!(Place?BoxGrid.Place(*Place):BoxGrid.Insert(Item))){Notify(0,TEXT("保险箱里没有足够的连续空格。"));return false;}
            if(BagTile!=INDEX_NONE)W.Layout.RemoveAt(BagTile);
            W.Vault=MoveTemp(BoxGrid.Tiles);
        }
    }
    if(Checkpoint&&!Voyage->Commit(Voyage->Ledger))
    {
        W.Protected=PriorProtected;W.Vault=PriorVault;W.Layout=PriorLayout;
        Notify(0,Voyage->Report);return false;
    }
    if(Rank)ApplyCargo(W);
    if(W.Body.IsValid())W.Body->ItemCue(Item,true);
    Notify(0,FString::Printf(TEXT("%s    已保护 %d 件"),Fog::Goods(Item).Title,W.ProtectedCount(Item)));
    return true;
}
