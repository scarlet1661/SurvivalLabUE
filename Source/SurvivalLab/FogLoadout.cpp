#include "FogRecord.h"
#include "FogFitNote.h"

int32 FFogEquipment::PlannedMagazine(int32 Mount)const
{
    using namespace FogStore;
    if(Mount!=Primary&&Mount!=OtherPrimary)return INDEX_NONE;
    if(!Rank[Mount])return INDEX_NONE;
    if(Borrowed())return Mount==Primary?Supply(0,6):INDEX_NONE;
    const int Explicit=Attached(Mount);
    if(Explicit!=AutoLoad)return Explicit;
    // Match LoadMag (first prepared mag) then LoadOther (fullest remaining).
    int Skip=INDEX_NONE;
    if(Attached(Primary)==AutoLoad)
        Skip=Pouches.IndexOfByPredicate([this](int K){return FitsWell(GunAt(Primary),K)&&Rounds(K)>0;});
    if(Mount==Primary)return Skip>=0?Pouches[Skip]:INDEX_NONE;
    int Best=INDEX_NONE;
    for(int I=0;I<Pouches.Num();++I)
        if(I!=Skip&&FitsWell(GunAt(Mount),Pouches[I])&&Rounds(Pouches[I])>Rounds(Best))Best=Pouches[I];
    return Best;
}

// Empty mount, an intentionally absent magazine, and an empty magazine are
// distinct. Only a newly equipped primary may load from the prepared pockets.
// Called on the departing copy, only after the stored gun (including its
// exact contents) was withdrawn. Gameplay then owns one magazine per mount.
void FFogEquipment::PrepareMagazines()
{
    MainShell=Attached(FogStore::Primary);
    ReserveShell=Attached(FogStore::OtherPrimary);
    MainLayers=AttachedOrder(FogStore::Primary);
    ReserveLayers=AttachedOrder(FogStore::OtherPrimary);
    Details[FogStore::Primary].ClearWell();
    Details[FogStore::OtherPrimary].ClearWell();
}

int32 FFogLoadout::Count(int32 K)const
{
    if(K<0)return 0;
    int32 N=int32(Hand==K)+int32(Back==K);
    for(const auto& T:Gear)N+=T.Kind==K;
    for(const auto& T:Pockets)N+=T.Kind==K;
    for(const auto& T:Packed)N+=T.Kind==K;
    return N;
}

FFogTile* FFogLoadout::At(int32 Mount)
{
    return Gear.FindByPredicate([Mount](const FFogTile& T){return T.Cell==Mount;});
}

FString FFogLoadout::Digest()const
{
    FString Result=FString::Printf(TEXT("|worn:%d:%d:%d"),Hand,Back,int32(bSecondActive));
    auto Add=[&](const FFogTile& T)
    {
        Result+=FString::Printf(TEXT("|%d,%d,%d"),T.Kind,T.Cell,int32(T.bTurned))+T.State.Digest();
    };
    if(HandLayers||BackLayers)Result+=FString::Printf(TEXT("|mix:%lld:%lld"),HandLayers,BackLayers);
    for(const auto& T:Gear)Add(T);
    Result+=TEXT("|quick");
    for(const auto& T:Pockets)Add(T);
    if(!Packed.IsEmpty())
    {
        Result+=TEXT("|bag");
        for(const auto& T:Packed)Add(T);
    }
    return Result;
}

bool FFogLoadout::Restore(FFogEquipment& Out,const FFogLedger& Ledger)const
{
    using namespace FogStore;
    if(Gear.Num()>WearSlots||Pockets.Num()>RigCells(3))return false;
    FFogEquipment Loaded;
    for(const auto& T:Gear)
    {
        const int I=T.Cell;
        if(I<0||I>=WearSlots||Loaded.Rank[I]||T.bTurned||!IsWearable(T.Kind)||
           SlotOf(T.Kind)!=FamilySlot(I)||!T.State.Valid(T.Kind))return false;
        Loaded.Rank[I]=GradeOf(T.Kind);
        Loaded.Details[I]=T.State;
    }
    auto ValidMagazine=[](int Rank,int K)
    {
        return K==FFogEquipment::AutoLoad||(Rank>0&&(K==INDEX_NONE||FitsWell(Kind(Primary,Rank),K)));
    };
    if(!ValidMagazine(Loaded.Rank[Primary],Hand)||!ValidMagazine(Loaded.Rank[OtherPrimary],Back)||
       (!Loaded.Rank[Primary]&&(Loaded.Rank[OtherPrimary]||bSecondActive)))return false;
    if(!ValidLayers(Hand,HandLayers)||!ValidLayers(Back,BackLayers))return false;
    if((Loaded.Details[Primary].Seated!=FFogEquipment::AutoLoad&&Hand!=FFogEquipment::AutoLoad)||
        (Loaded.Details[OtherPrimary].Seated!=FFogEquipment::AutoLoad&&Back!=FFogEquipment::AutoLoad))return false;
    Loaded.MainLayers=HandLayers;Loaded.ReserveLayers=BackLayers;
    Loaded.MainShell=Hand;
    Loaded.ReserveShell=Back;
    Loaded.bSecondActive=bSecondActive;
    for(const auto& T:Pockets)
    {
        if(!PocketItem(T.Kind)||!T.State.Valid(T.Kind)||T.Cell<0||T.Cell>=RigCells(Loaded.Rank[Rig]))return false;
        Loaded.Pouches.Add(T.Kind);Loaded.PocketLayers.Add(T.State.Layers);
        Loaded.PocketCells.Add(T.Cell);
    }
    if(!Loaded.CanWearRig(Loaded.Rank[Rig])||Loaded.PocketGrid().Tiles!=Pockets)return false;
    Loaded.Packed=Packed;
    if(!Loaded.CanPack(Ledger))return false;
    Out=MoveTemp(Loaded);
    return true;
}

int32 FFogEquipment::Assigned(int32 K)const
{
    int32 Total=int32(MainShell==K)+int32(ReserveShell==K);
    for(const int Id:Pouches)Total+=Id==K;
    for(const auto& T:Packed)Total+=T.Kind==K;
    return Total;
}

void FFogLedger::Unwear()
{
    // The count already includes worn equipment. Restore only the state
    // records so a damaged item cannot silently become a pristine spare.
    for(const auto& T:Wearing.Gear)if(!T.State.Plain())
        WaitingDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    for(const auto& T:Wearing.Pockets)if(!T.State.Plain())
        WaitingDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    for(const auto& T:Wearing.Packed)if(!T.State.Plain())
        WaitingDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    if(Wearing.HandLayers)WaitingDetails.Emplace(Wearing.Hand,INDEX_NONE,false,FFogSpec::Magazine(Wearing.HandLayers));
    if(Wearing.BackLayers)WaitingDetails.Emplace(Wearing.Back,INDEX_NONE,false,FFogSpec::Magazine(Wearing.BackLayers));
    Wearing=FFogLoadout{};
}

bool FFogLedger::Dress(const FFogEquipment& Clothes)
{
    using namespace FogStore;
    FFogLoadout NewWear;
    NewWear.Hand=Clothes.MainShell;
    NewWear.Back=Clothes.ReserveShell;
    NewWear.HandLayers=Clothes.MainLayers;
    NewWear.BackLayers=Clothes.ReserveLayers;
    NewWear.bSecondActive=Clothes.bSecondActive;
    for(int I=0;I<WearSlots;++I)
    {
        if(Clothes.Rank[I]<0||Clothes.Rank[I]>Levels(I))return false;
        if(Clothes.Rank[I])NewWear.Gear.Emplace(Kind(I,Clothes.Rank[I]),I,false,Clothes.Details[I]);
        else if(!Clothes.Details[I].Plain())return false;
    }
    if(!Clothes.CanWearRig(Clothes.Rank[Rig]))return false;
    NewWear.Pockets=Clothes.PocketGrid().Tiles;
    NewWear.Packed=Clothes.Packed;
    FFogEquipment Check;
    if(!NewWear.Restore(Check,*this)||Check.Pouches!=Clothes.Pouches)return false;

    // Work on a copy so even an invalid duplicate or missing plate leaves the
    // entire previous set intact, including anchors and the two mounted mags.
    auto Trial=*this;
    Trial.Unwear();
    for(const auto& T:NewWear.Gear)if(!Trial.Withdraw(T.Kind,T.State))return false;
    for(const auto& T:NewWear.Pockets)if(!Trial.Withdraw(T.Kind,T.State))return false;
    for(const auto& T:NewWear.Packed)if(!Trial.Withdraw(T.Kind,T.State))return false;
    if(NewWear.Hand>=0&&!Trial.Withdraw(NewWear.Hand,FFogSpec::Magazine(NewWear.HandLayers)))return false;
    if(NewWear.Back>=0&&!Trial.Withdraw(NewWear.Back,FFogSpec::Magazine(NewWear.BackLayers)))return false;
    for(const auto& T:NewWear.Gear)++Trial.Units(T.Kind);
    for(int K:Clothes.Pouches)++Trial.Units(K);
    for(const auto& T:NewWear.Packed)++Trial.Units(T.Kind);
    for(int K:{NewWear.Hand,NewWear.Back})if(K>=0)++Trial.Units(K);
    Trial.Wearing=MoveTemp(NewWear);
    *this=MoveTemp(Trial);
    return true;
}

bool UFogVoyage::PlanFit(const FFogEquipment& Next,FFogLedger& Candidate,FString& Failure,int32 Preferred)const
{
    if(Suspended())return false;
    if(Preferred>=0&&(!Ledger.Shelves.IsValidIndex(Preferred)||
        !LockerItems().Contains(Ledger.Shelves[Preferred])))return false;
    // A new profile still has a reversible, unsaved first fitting. Once an
    // extraction has produced a carried outfit, manual changes persist too.
    if(const FString Issue=FogFitNote::PackProblem(Next,Ledger);!Issue.IsEmpty()){Failure=Issue;return false;}
    if(!Ledger.Returns&&!Next.Packed.IsEmpty())
    {
        auto Trial=Ledger;
        if(!Trial.Dress(Next)){Failure=TEXT("物品已在其他位置，请重新选择。");return false;}
    }
    if(Ledger.Returns>0)
    {
        Candidate=Ledger;
        const auto Personal=Next.Borrowed()?FFogEquipment{}:Next;
        // Hand the chosen instance to Dress first, even when a twin of the
        // same grade, condition and load is earlier in the shelf array.
        if(Preferred>=0)
        {
            auto T=Candidate.Shelves[Preferred];
            Candidate.Shelves.RemoveAt(Preferred);
            if(!T.State.Plain())
            {
                T.Cell=INDEX_NONE;T.bTurned=false;
                Candidate.WaitingDetails.Insert(T,0);
            }
        }
        if(!Candidate.Dress(Personal))
        {Failure=TEXT("实物数量或状态已变化，请重新配装。");return false;}
        if(Candidate.Wearing.Digest()!=Ledger.Wearing.Digest())
        {
            Candidate.Arrange();
            if(Candidate.Waiting()>Ledger.Waiting())Candidate.Arrange(true);
            if(Candidate.Waiting()>Ledger.Waiting())
            {Failure=FogFitNote::LockerSpace(Candidate)+TEXT("，配装未变");return false;}
        }
    }
    return true;
}

bool UFogVoyage::SetFit(FFogEquipment Next,int32 Preferred)
{
    FFogLedger Candidate;
    if(!PlanFit(Next,Candidate,Report,Preferred))return false;
    if(Ledger.Returns>0)
    {
        if(Candidate.Wearing.Digest()!=Ledger.Wearing.Digest()&&!Commit(Candidate))return false;
        if(!Next.Borrowed())Next=Ledger.Outfit();
    }
    Selected=MoveTemp(Next);
    RefreshClaims(Preferred);
    return true;
}

FFogEquipment FFogLedger::Outfit()const
{
    FFogEquipment Fit;
    verify(Wearing.Restore(Fit,*this));
    return Fit;
}

// Preserve the exact cells picked by a new player without writing a save when
// they try on or undo an outfit. After extraction Wearing owns the real rows.
void UFogVoyage::RefreshClaims(int32 Preferred)
{
    using namespace FogStore;
    auto Previous=MoveTemp(FitClaims);
    FitClaims.Reset();
    if(Ledger.Returns||Selected.Borrowed()||Selected.Empty())return;
    if(Ledger.Shelves.IsValidIndex(Preferred))Previous.Insert(Ledger.Shelves[Preferred],0);
    auto Claim=[&](int K,const FFogSpec& State=FFogSpec{})
    {
        if(K<0)return;
        auto Matches=[&](const FFogTile& T){return T.Kind==K&&T.State==State&&!FitClaims.Contains(T);};
        for(const auto& T:Previous)if(Matches(T)&&Ledger.Shelves.Contains(T)){FitClaims.Add(T);return;}
        if(const auto* T=Ledger.Shelves.FindByPredicate(Matches))FitClaims.Add(*T);
    };
    for(int I=0;I<WearSlots;++I)
        if(Selected.Rank[I])Claim(Kind(I,Selected.Rank[I]),Selected.Details[I]);
    for(const auto& T:Selected.PocketGrid().Tiles)Claim(T.Kind,T.State);
    for(const auto& T:Selected.Packed)Claim(T.Kind,T.State);
    Claim(Selected.MainShell,FFogSpec::Magazine(Selected.MainLayers));
    Claim(Selected.ReserveShell,FFogSpec::Magazine(Selected.ReserveLayers));
}

TArray<FFogTile> UFogVoyage::LockerItems()const
{
    if(Ledger.Returns||Selected.Borrowed()||Selected.Empty()||FitClaims.IsEmpty())return Ledger.Shelves;
    auto Visible=Ledger.Shelves;
    Visible.RemoveAll([this](const FFogTile& T){return FitClaims.Contains(T);});
    return Visible;
}

bool UFogVoyage::StowQuick(int32 Index,const FFogTile& Drop,bool FromBag)
{
    using namespace FogStore;
    if(Suspended()||Selected.Borrowed())return false;
    if(FromBag)
    {
        if(!Selected.Packed.IsValidIndex(Index)||Selected.Packed[Index].Kind!=Drop.Kind||
            !(Selected.Packed[Index].State==Drop.State))return false;
    }
    else if(!Selected.Pouches.IsValidIndex(Index)||
        Selected.Pouches[Index]!=Drop.Kind||!(FFogSpec::Magazine(Selected.LayersAt(Index))==Drop.State))return false;
    const auto Visible=LockerItems();
    FFogGrid Screen(DepotWidth,Ledger.Capacity());
    if(!Screen.Restore(Visible)||!Screen.Place(Drop))
    {Report=TEXT("放不下，物品仍在原位。");return false;}
    auto Fit=Selected;
    if(FromBag)Fit.Packed.RemoveAt(Index);
    else Fit.RemovePocket(Index);
    auto Next=Ledger;
    if(Ledger.Returns)
    {
        if(!Next.Dress(Fit))return false;
        if(!Drop.State.Plain())
        {
            const int Waiting=FindPiece(Next.WaitingDetails,Drop.Kind,Drop.State);
            if(Waiting<0)return false;
            Next.WaitingDetails.RemoveAt(Waiting);
        }
        Next.Shelves.Add(Drop);
    }
    else
    {
        // Before the first raid the kit is a reservation. Move its physical copy once.
        TArray<FFogTile> Reserved=FitClaims;
        const int Claim=FindPiece(Reserved,Drop.Kind,Drop.State);
        if(Claim<0)return false;
        Reserved.RemoveAt(Claim);
        Next.Shelves=MoveTemp(Screen.Tiles);
        Next.Shelves.Append(Reserved);
    }
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting()||!Next.Shelves.Contains(Drop))
    {Report=TEXT("请留出存放装备的空格。");return false;}
    if(!Commit(Next))return false;
    Selected=Ledger.Returns?Ledger.Outfit():MoveTemp(Fit);
    FitClaims.Remove(Drop);
    RefreshClaims();
    if(FitClaims.Contains(Drop))
        for(const auto& T:Ledger.Shelves)
            if(T.Kind==Drop.Kind&&T.State==Drop.State&&!FitClaims.Contains(T))
            {FitClaims[FitClaims.IndexOfByKey(Drop)]=T;break;}
    Report=TEXT("已收回储物柜");
    return true;
}

bool UFogVoyage::ShiftStock(const FFogTile& Before,const FFogTile& After)
{
    if(Suspended()||Before.Kind!=After.Kind||!(Before.State==After.State))return false;
    const auto Visible=LockerItems();
    const int Index=Visible.IndexOfByKey(Before);
    FFogGrid Check(FogStore::DepotWidth,Ledger.Capacity());
    if(Index<0||!Check.Restore(Visible)||!Check.Move(Index,After.Cell,After.bTurned))return false;
    if(Before==After)return true;
    auto Next=Ledger;
    if(Visible.Num()==Next.Shelves.Num())Next.Shelves=MoveTemp(Check.Tiles);
    else
    {
        // Restore the visible rows first. A return position for a temporary
        // fitting may move, but a visible neighbour must never be displaced.
        Next.Shelves=MoveTemp(Check.Tiles);
        for(const auto& T:Ledger.Shelves)if(!Visible.Contains(T))Next.Shelves.Add(T);
        Next.Arrange();
        if(Next.Waiting()>Ledger.Waiting())
        {Report=TEXT("请留出卸下配装的空间。");return false;}
    }
    if(!Commit(Next))return false;
    Report=TEXT("位置已保存。");
    return true;
}

// On the boat, a quantity is a preview. No frame or animation can change
// inventory. The normal drag accepts the largest legal transfer immediately.
bool UFogVoyage::BeginDeskPack(const FFogTile& Shell,bool ShelfTarget,const FFogTile& PacketTile,bool ShelfSource)
{
    using namespace FogStore;
    if(DeskPack.Goal||!CanEditWatch()||Suspended()||((!ShelfTarget||!ShelfSource)&&Selected.Borrowed())||
       !Shell.State.Valid(Shell.Kind)||!PacketTile.State.Plain()||!CanTopUp(Shell.Kind,PacketTile.Kind))return false;
    const auto Quick=Selected.PocketGrid().Tiles;
    const auto Stock=LockerItems();
    if(!(ShelfTarget?Stock:Quick).Contains(Shell)||!(ShelfSource?Stock:Quick).Contains(PacketTile))return false;
    DeskTarget=Shell;
    DeskRevision=Ledger.Revision;
    DeskPack={};
    DeskPack.Packets.Add(PacketTile);
    DeskPack.Goal=FMath::Min(Rounds(PacketTile.Kind),ClipSize(Shell.Kind)-Rounds(Shell.Kind));
    DeskPack.bBagTarget=ShelfTarget;
    DeskPack.bBagSource=ShelfSource;
    Report.Reset();
    if(SetDeskRounds(DeskPack.Goal))return true;
    DeskPack={};return false;
}

bool UFogVoyage::BeginDeskStrip(const FFogTile& Shell,bool Shelf)
{
    using namespace FogStore;
    if(DeskPack.Goal||!CanEditWatch()||Suspended()||(!Shelf&&Selected.Borrowed())||!IsMag(Shell.Kind)||
       !Rounds(Shell.Kind)||!Shell.State.Valid(Shell.Kind)||
       !(Shelf?LockerItems():Selected.PocketGrid().Tiles).Contains(Shell))return false;
    DeskTarget=Shell;
    DeskRevision=Ledger.Revision;
    DeskPack={};
    DeskPack.bBagTarget=Shelf;
    DeskPack.bUnload=true;
    DeskPack.Goal=Rounds(Shell.Kind);
    Report.Reset();
    if(SetDeskRounds(DeskPack.Goal))return true;
    DeskPack={};return false;
}

bool UFogVoyage::SetDeskRounds(int32 Count)
{
    using namespace FogStore;
    if(Count<1||Count>DeskPack.Goal)return false;
    auto Preview=DeskTarget;
    if(DeskPack.bUnload)
    {
        for(int I=0;I<Count;++I)if(Unseat(Preview.Kind,Preview.State.Layers)==INDEX_NONE)return false;
    }
    else
    {
        int Packet=DeskPack.Packets[0].Kind;
        if(Feed(Preview.Kind,Preview.State.Layers,Packet,Count)!=Count)return false;
    }
    DeskPack.Mag=Preview;
    DeskPack.Done=Count;
    return true;
}

bool UFogVoyage::ConfirmDeskPack()
{
    using namespace FogStore;
    if(!DeskPack.Goal)return false;
    const auto Job=MoveTemp(DeskPack);
    DeskPack={};
    if(DeskRevision!=Ledger.Revision||!CanEditWatch()||Suspended()||Job.Done<1||Job.Done>Job.Goal)
    {Report=TEXT("物品已变化，请重新选择。");return false;}
    if(Job.bUnload)return TransferRounds(&DeskTarget,!Job.bBagTarget,true,INDEX_NONE,nullptr,false,Job.Done);
    const FFogTile& Source=Job.Packets[0];
    if(!TransferRounds(&DeskTarget,!Job.bBagTarget,false,AmmoKey(Source.Kind),&Source,!Job.bBagSource,Job.Done))return false;
    Report=FString::Printf(TEXT("弹匣 %d / %d 发    散弹余 %d 发"),Rounds(Job.Mag.Kind),
        ClipSize(Job.Mag.Kind),Rounds(Source.Kind)-Job.Done);
    return true;
}

FFogTile UFogVoyage::DeskTile(FFogTile Tile,bool Shelf)const
{
    using namespace FogStore;
    if(!DeskPack.Goal||!DeskPack.Done)return Tile;
    if(Shelf==DeskPack.bBagTarget&&Tile==DeskTarget)return DeskPack.Mag;
    if(!DeskPack.bUnload&&Shelf==DeskPack.bBagSource&&Tile==DeskPack.Packets[0])
        Tile.Kind=PacketLike(Tile.Kind,Rounds(Tile.Kind)-DeskPack.Done);
    return Tile;
}

bool UFogVoyage::ChangeAmmo(const FFogTile& Object,bool bFromPocket,bool bStrip,int32 Preferred)
{
    using namespace FogStore;
    Load();
    if(Suspended()||(!IsMag(Object.Kind)&&!IsBox(Object.Kind))||
        (bStrip&&(!IsMag(Object.Kind)||!Rounds(Object.Kind)))||
        (bFromPocket&&Selected.Borrowed()))return false;
    return TransferRounds(&Object,bFromPocket,bStrip,Preferred);
}

// Bulk refill and item actions mutate exactly the same physical stacks. The
// staged order and the ledger are committed together, including pre-raid claims.
bool UFogVoyage::TransferRounds(const FFogTile* Object,bool bFromPocket,bool bStrip,int32 Preferred,
    const FFogTile* ExactPacket,bool FromQuick,int32 Limit,bool Split)
{
    using namespace FogStore;
    const bool Stack=Object&&ExactPacket&&IsBox(Object->Kind);
    if(!CanEditWatch()||Suspended()||DeskPack.Goal||Preferred<INDEX_NONE||Preferred>=RoundKinds||(!Object&&bStrip))return false;
    if(Stack||Split)
    {
        if(bStrip||!Object||!IsBox(Object->Kind)||!Object->State.Plain()||
            ((bFromPocket||FromQuick)&&Selected.Borrowed()))return false;
        if(Split&&(ExactPacket||Rounds(Object->Kind)<2))return false;
    }
    auto Out=Selected;
    auto Next=Ledger;
    const auto Quick=Out.PocketGrid().Tiles;
    const auto Visible=LockerItems();
    const int Source=Object?(bFromPocket?Quick:Visible).IndexOfByKey(*Object):INDEX_NONE;
    if(Object&&Source<0){Report=TEXT("物品已移动，请重新选择。");return false;}

    const int PacketIndex=ExactPacket?(FromQuick?Quick:Visible).IndexOfByKey(*ExactPacket):INDEX_NONE;
    if(Stack&&(PacketIndex<0||!ExactPacket->State.Plain()||!IsBox(ExactPacket->Kind)))return false;
    if(!Stack&&ExactPacket&&(bStrip||!Object||!CanTopUp(Object->Kind,ExactPacket->Kind)||PacketIndex<0||
        Limit<=0||Limit>Rounds(ExactPacket->Kind)||Limit>ClipSize(Object->Kind)-Rounds(Object->Kind)))return false;

    struct FParcel {int K,Shelf,Slot;int64 Layers;int Original;};
    constexpr int HandSlot=-2,BackSlot=-3;
    TArray<FParcel> Items;
    // Before the first return the selected items still have a physical
    // shelf record. Assign each such record to exactly one quick slot.
    auto Temp=FitClaims;
    auto AddPhysical=[&](int K,int Slot,int64 Layers)
    {
        if(!IsMag(K)&&!IsBox(K))return true;
        int Row=INDEX_NONE;
        if(!Ledger.Returns)
        {
            const int J=Temp.IndexOfByPredicate([&](const auto& T){return T.Kind==K&&T.State==FFogSpec::Magazine(Layers);});
            if(J<0)return false;
            Row=Ledger.Shelves.IndexOfByKey(Temp[J]);Temp.RemoveAt(J);
            if(Row<0)return false;
        }
        Items.Add(FParcel{K,Row,Slot,Layers,K});
        return true;
    };
    if(!Out.Borrowed())
    {
        for(int I=0;I<Quick.Num();++I)
            if(!AddPhysical(Quick[I].Kind,I,Quick[I].State.Layers))return false;
        if(!Object&&(!AddPhysical(Out.MainShell,HandSlot,Out.MainLayers)||
            !AddPhysical(Out.ReserveShell,BackSlot,Out.ReserveLayers)))return false;
    }
    for(const auto& T:Visible)if(IsMag(T.Kind)||IsBox(T.Kind))
        Items.Add(FParcel{T.Kind,Ledger.Shelves.IndexOfByKey(T),INDEX_NONE,T.State.Layers,T.Kind});
    auto* Target=Object?Items.FindByPredicate([&](const FParcel& P)
    {
        return bFromPocket?P.Slot==Source:P.Slot==INDEX_NONE&&Ledger.Shelves.IsValidIndex(P.Shelf)&&Ledger.Shelves[P.Shelf]==*Object;
    }):nullptr;
    if(Object&&!Target)return false;
    int Count=0;
    if(Stack)
    {
        auto* Other=Items.FindByPredicate([&](const FParcel& P)
        {
            return FromQuick?P.Slot==PacketIndex:P.Slot==INDEX_NONE&&Ledger.Shelves.IsValidIndex(P.Shelf)&&Ledger.Shelves[P.Shelf]==*ExactPacket;
        });
        if(!Other||!Target||!(Count=StackRounds(Target->K,Other->K)))
        {Report=TEXT("请拖到同种且未满的弹药上。");return false;}
    }
    else if(Split)
    {
        const int N=Rounds(Target->K),Type=AmmoKey(Target->K);
        Count=N/2;
        Target->K=KeyPacket(Type,N-Count);
        ++Next.Units(KeyPacket(Type,Count));
    }
    else if(bStrip)
    {
        if(Limit<=0)return false;
        Count=FMath::Min(Limit,Rounds(Target->K));
        int Remaining[RoundKinds]={};
        const int Offset=HeavyShell(Target->K)?Families:0;
        for(int I=0;I<Count;++I)
        {
            const int Type=Unseat(Target->K,Target->Layers);
            if(Type==INDEX_NONE)return false;
            ++Remaining[Offset+Type];
        }
        for(auto& P:Items)if(IsBox(P.K))
        {
            const int Type=AmmoKey(P.K);
            const int N=FMath::Min(LooseMax-Rounds(P.K),Remaining[Type]);
            P.K=KeyPacket(Type,Rounds(P.K)+N);
            Remaining[Type]-=N;
        }
        for(int Type=0;Type<RoundKinds;++Type)while(Remaining[Type]>0)
        {
            const int N=FMath::Min(LooseMax,Remaining[Type]);
            ++Next.Units(KeyPacket(Type,N));
            Remaining[Type]-=N;
        }
    }
    else
    {
        // Finish a matching stack first unless the player explicitly chose
        // another packet. An empty magazine has no ammunition preference.
        for(int Pass=0;Pass<2;++Pass)
        {
            for(auto& M:Items)
            {
                if(!IsMag(M.K)||(Target&&IsMag(Target->Original)&&Target!=&M))continue;
                for(auto& B:Items)
                {
                    if(ExactPacket&&(Count>=Limit||(FromQuick?B.Slot!=PacketIndex:
                        B.Slot!=INDEX_NONE||!Ledger.Shelves.IsValidIndex(B.Shelf)||!(Ledger.Shelves[B.Shelf]==*ExactPacket))))continue;
                    if(!CanTopUp(M.K,B.K)||(Target&&IsBox(Target->Original)&&Target!=&B))continue;
                    if(Preferred>=0&&AmmoKey(B.K)!=Preferred)continue;
                    if(!Pass&&Preferred<0&&Rounds(M.K)&&Family(B.K)!=Family(M.K))continue;
                    Count+=Feed(M.K,M.Layers,B.K,ExactPacket?Limit-Count:RifleSize);
                    if(Target&&IsBox(Target->Original)&&Count)break;
                }
                if(Target&&IsBox(Target->Original)&&Count)break;
            }
            if(Target&&IsBox(Target->Original)&&Count)break;
        }
        if(ExactPacket&&Count!=Limit)return false;
        if(!Count){Report=TEXT("需要未满的弹匣和可用散装弹。");return false;}
    }
    auto UpdatedClaims=FitClaims;
    for(const auto& P:Items)
    {
        const int Old=P.Original;
        if(P.K==Old)continue;
        --Next.Units(Old);
        if(P.K>=0)++Next.Units(P.K);
        if(P.Shelf>=0)
        {
            auto& Row=Next.Shelves[P.Shelf];
            const int Claim=UpdatedClaims.IndexOfByKey(Row);
            Row.Kind=P.K;Row.State.Layers=P.Layers;
            if(Claim>=0)UpdatedClaims[Claim]=Row;
        }
        if(P.Slot>=0){Out.Pouches[P.Slot]=P.K;Out.SetLayers(P.Slot,P.Layers);}
        else if(P.Slot==HandSlot){Out.MainShell=P.K;Out.MainLayers=P.Layers;}
        else if(P.Slot==BackSlot){Out.ReserveShell=P.K;Out.ReserveLayers=P.Layers;}
    }
    Next.Shelves.RemoveAll([](const auto& T){return T.Kind==INDEX_NONE;});
    for(int I=Out.Pouches.Num()-1;I>=0;--I)if(Out.Pouches[I]==INDEX_NONE)Out.RemovePocket(I);
    if(Ledger.Returns&&!Out.Borrowed())
    {
        Next.Wearing.Pockets=Out.PocketGrid().Tiles;
        Next.Wearing.Hand=Out.MainShell;Next.Wearing.HandLayers=Out.MainLayers;
        Next.Wearing.Back=Out.ReserveShell;Next.Wearing.BackLayers=Out.ReserveLayers;
    }
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting())
    {Report=TEXT("储物柜空间不足，弹药未变");return false;}
    if(!Commit(Next))return false;
    if(!Out.Borrowed())
    {
        Selected=MoveTemp(Out);FitClaims=MoveTemp(UpdatedClaims);
        RefreshClaims();
    }
    if(Stack)Report=FString::Printf(TEXT("已合并 %d 发。"),Count);
    else if(Split)Report=FString::Printf(TEXT("拆出的 %d 发已存入储物柜"),Count);
    else Report=bStrip?FString::Printf(TEXT("已卸出 %d 发。"),Count):FString::Printf(TEXT("已压入 %d 发。"),Count);
    return true;
}
