#include "FogRecord.h"

int32 FFogEquipment::PlannedMagazine(int32 Mount)const
{
    using namespace FogStore;
    if(Mount!=Primary&&Mount!=OtherPrimary)return INDEX_NONE;
    if(!Rank[Mount])return INDEX_NONE;
    if(Borrowed())return Mount==Primary?Supply(0,6):INDEX_NONE;
    const int Explicit=Mount==Primary?MainShell:ReserveShell;
    if(Explicit!=AutoLoad)return Explicit;
    // Match LoadMag (first prepared mag) then LoadOther (fullest remaining).
    int Skip=INDEX_NONE;
    if(MainShell==AutoLoad)
        Skip=Pouches.IndexOfByPredicate([](int K){return IsMag(K)&&Rounds(K)>0;});
    if(Mount==Primary)return Skip>=0?Pouches[Skip]:INDEX_NONE;
    int Best=INDEX_NONE;
    for(int I=0;I<Pouches.Num();++I)
        if(I!=Skip&&IsMag(Pouches[I])&&Rounds(Pouches[I])>Rounds(Best))Best=Pouches[I];
    return Best;
}

// Empty mount, an intentionally absent magazine, and an empty magazine are
// distinct. Only a newly equipped primary may load from the prepared pockets.
int32 FFogLoadout::Count(int32 K)const
{
    if(K<0)return 0;
    int32 N=int32(Hand==K)+int32(Back==K);
    for(const auto& T:Gear)N+=T.Kind==K;
    for(const auto& T:Pockets)N+=T.Kind==K;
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
    for(const auto& T:Gear)Add(T);
    Result+=TEXT("|quick");
    for(const auto& T:Pockets)Add(T);
    return Result;
}

bool FFogLoadout::Restore(FFogEquipment& Out)const
{
    using namespace FogStore;
    if(Gear.Num()>WearSlots||Pockets.Num()>RigCells(3))return false;
    FFogEquipment Loaded;
    for(const auto& T:Gear)
    {
        const int I=T.Cell;
        if(I<0||I>=WearSlots||Loaded.Rank[I]||T.bTurned||!IsGear(T.Kind)||
           SlotOf(T.Kind)!=FamilySlot(I)||!T.State.Valid(T.Kind))return false;
        Loaded.Rank[I]=GradeOf(T.Kind);
        Loaded.Details[I]=T.State;
    }
    auto ValidMagazine=[](int Rank,int K)
    {
        return K==FFogEquipment::AutoLoad||(Rank>0&&(K==INDEX_NONE||IsMag(K)));
    };
    if(!ValidMagazine(Loaded.Rank[Primary],Hand)||!ValidMagazine(Loaded.Rank[OtherPrimary],Back)||
       (!Loaded.Rank[Primary]&&(Loaded.Rank[OtherPrimary]||bSecondActive)))return false;
    Loaded.MainShell=Hand;
    Loaded.ReserveShell=Back;
    Loaded.bSecondActive=bSecondActive;
    for(const auto& T:Pockets)
    {
        if(!PocketItem(T.Kind)||!T.State.Plain()||T.Cell<0||T.Cell>=RigCells(Loaded.Rank[Rig]))return false;
        Loaded.Pouches.Add(T.Kind);
        Loaded.PocketCells.Add(T.Cell);
    }
    if(!Loaded.CanWearRig(Loaded.Rank[Rig])||Loaded.PocketGrid().Tiles!=Pockets)return false;
    Out=MoveTemp(Loaded);
    return true;
}

int32 FFogEquipment::Assigned(int32 K)const
{
    int32 Total=int32(MainShell==K)+int32(ReserveShell==K);
    for(const int Id:Pouches)Total+=Id==K;
    return Total;
}

void FFogLedger::Unwear()
{
    // The count already includes worn equipment. Restore only the state
    // records so a damaged item cannot silently become a pristine spare.
    for(const auto& T:Wearing.Gear)if(!T.State.Plain())
        WaitingDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    Wearing=FFogLoadout{};
}

bool FFogLedger::Dress(const FFogEquipment& Clothes)
{
    using namespace FogStore;
    FFogLoadout NewWear;
    NewWear.Hand=Clothes.MainShell;
    NewWear.Back=Clothes.ReserveShell;
    NewWear.bSecondActive=Clothes.bSecondActive;
    for(int I=0;I<WearSlots;++I)
    {
        if(Clothes.Rank[I]<0||Clothes.Rank[I]>3)return false;
        if(Clothes.Rank[I])NewWear.Gear.Emplace(Kind(I,Clothes.Rank[I]),I,false,Clothes.Details[I]);
        else if(!Clothes.Details[I].Plain())return false;
    }
    if(!Clothes.CanWearRig(Clothes.Rank[Rig]))return false;
    NewWear.Pockets=Clothes.PocketGrid().Tiles;
    FFogEquipment Check;
    if(!NewWear.Restore(Check)||Check.Pouches!=Clothes.Pouches)return false;

    // Work on a copy so even an invalid duplicate or missing plate leaves the
    // entire previous set intact, including anchors and the two mounted mags.
    auto Trial=*this;
    Trial.Unwear();
    for(const auto& T:NewWear.Gear)if(!Trial.Withdraw(T.Kind,T.State))return false;
    for(int K:Clothes.Pouches)if(!Trial.Withdraw(K))return false;
    for(int K:{NewWear.Hand,NewWear.Back})if(K>=0&&!Trial.Withdraw(K))return false;
    for(const auto& T:NewWear.Gear)++Trial.Units(T.Kind);
    for(int K:Clothes.Pouches)++Trial.Units(K);
    for(int K:{NewWear.Hand,NewWear.Back})if(K>=0)++Trial.Units(K);
    Trial.Wearing=MoveTemp(NewWear);
    *this=MoveTemp(Trial);
    return true;
}

bool UFogVoyage::SetFit(FFogEquipment Next,int32 Preferred)
{
    if(Suspended())return false;
    if(Preferred>=0&&(!Ledger.Shelves.IsValidIndex(Preferred)||
        !LockerItems().Contains(Ledger.Shelves[Preferred])))return false;
    // A new profile still has a reversible, unsaved first fitting. Once an
    // extraction has produced a carried outfit, manual changes persist too.
    if(Ledger.Returns>0)
    {
        auto Candidate=Ledger;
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
        {Report=TEXT("实物数量或状态已变化，请重新配装。");return false;}
        if(Candidate.Wearing.Digest()!=Ledger.Wearing.Digest())
        {
            Candidate.Arrange();
            if(Candidate.Waiting()>Ledger.Waiting())Candidate.Arrange(true);
            if(Candidate.Waiting()>Ledger.Waiting())
            {Report=TEXT("仓库放不下卸下的装备，请先腾出空间。");return false;}
            if(!Commit(Candidate))return false;
        }
        if(!Next.Borrowed())Next=Ledger.Outfit();
    }
    Selected=MoveTemp(Next);
    RefreshClaims(Preferred);
    return true;
}

FFogEquipment FFogLedger::Outfit()const
{
    FFogEquipment Fit;
    verify(Wearing.Restore(Fit));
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
    for(int K:Selected.Pouches)Claim(K);
    Claim(Selected.MainShell);Claim(Selected.ReserveShell);
}

TArray<FFogTile> UFogVoyage::LockerItems()const
{
    if(Ledger.Returns||Selected.Borrowed()||Selected.Empty()||FitClaims.IsEmpty())return Ledger.Shelves;
    auto Visible=Ledger.Shelves;
    Visible.RemoveAll([this](const FFogTile& T){return FitClaims.Contains(T);});
    return Visible;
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

// Bench actions are atomic. In the field the timed equivalent is handled by
// AFogRun. Here both the selected outfit and ledger must survive a reload.
bool UFogVoyage::ChangeAmmo(const FFogTile& Object,bool bFromPocket,bool bStrip)
{
    using namespace FogStore;
    Load();
    if(Suspended()||(!IsMag(Object.Kind)&&!IsBox(Object.Kind))||
        (bStrip&&(!IsMag(Object.Kind)||!Rounds(Object.Kind)))||
        (bFromPocket&&Selected.Borrowed()))return false;
    auto Out=Selected;
    auto Next=Ledger;
    const auto Quick=Out.PocketGrid().Tiles;
    const auto Visible=LockerItems();
    const int Source=(bFromPocket?Quick:Visible).IndexOfByKey(Object);
    if(Source<0){Report=TEXT("物品已移动，请重新选择。");return false;}

    struct FParcel {int K,Shelf,Slot;};
    TArray<FParcel> Items;
    // Before the first return the selected items still have a physical
    // shelf record. Assign each such record to exactly one quick slot.
    auto Temp=FitClaims;
    if(!Out.Borrowed())for(int I=0;I<Quick.Num();++I)
    {
        const int K=Quick[I].Kind;
        if(!IsMag(K)&&!IsBox(K))continue;
        int Row=INDEX_NONE;
        if(!Ledger.Returns)
        {
            const int J=Temp.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
            if(J<0)return false;
            Row=Ledger.Shelves.IndexOfByKey(Temp[J]);Temp.RemoveAt(J);
            if(Row<0)return false;
        }
        Items.Add(FParcel{K,Row,I});
    }
    for(const auto& T:Visible)if(IsMag(T.Kind)||IsBox(T.Kind))
        Items.Add(FParcel{T.Kind,Ledger.Shelves.IndexOfByKey(T),INDEX_NONE});
    auto* Target=Items.FindByPredicate([&](const FParcel& P)
    {
        return bFromPocket?P.Slot==Source:P.Slot<0&&Ledger.Shelves.IsValidIndex(P.Shelf)&&Ledger.Shelves[P.Shelf]==Object;
    });
    if(!Target)return false;
    int Count=0;
    if(bStrip)
    {
        const int Type=Family(Target->K);
        Count=Rounds(Target->K);
        int Left=Count;
        Target->K=Supply(Type,0,false,ClipSize(Target->K));
        for(auto& P:Items)if(IsBox(P.K)&&Family(P.K)==Type)
        {
            const int N=FMath::Min(12-Rounds(P.K),Left);
            P.K=Supply(Type,Rounds(P.K)+N,true);
            Left-=N;
            if(!Left)break;
        }
        while(Left>0)
        {
            const int N=FMath::Min(12,Left);
            ++Next.Units(Supply(Type,N,true));
            Left-=N;
        }
    }
    else
    {
        const bool MagSelected=IsMag(Object.Kind);
        // Consume a selected packet only. For an empty shell, the first
        // packet sets the family and the usual CanTopUp rule prevents mixing.
        for(auto& Other:Items)if(&Other!=Target)
        {
            int& M=MagSelected?Target->K:Other.K;
            int& B=MagSelected?Other.K:Target->K;
            Count+=Feed(M,B,WideSize);
            if(!MagSelected&&Count)break;
        }
        if(!Count){Report=IsBox(Object.Kind)?TEXT("需要匹配的未满弹匣。"):TEXT("没有匹配的散弹或弹匣已满。");return false;}
    }
    auto UpdatedClaims=FitClaims;
    for(const auto& P:Items)
    {
        const int Old=P.Slot>=0?Quick[P.Slot].Kind:Ledger.Shelves[P.Shelf].Kind;
        if(P.K==Old)continue;
        --Next.Units(Old);
        if(P.K>=0)++Next.Units(P.K);
        if(P.Shelf>=0)
        {
            auto& Row=Next.Shelves[P.Shelf];
            const int Claim=UpdatedClaims.IndexOfByKey(Row);
            Row.Kind=P.K;
            if(Claim>=0)UpdatedClaims[Claim]=Row;
        }
        if(P.Slot>=0)Out.Pouches[P.Slot]=P.K;
    }
    Next.Shelves.RemoveAll([](const auto& T){return T.Kind==INDEX_NONE;});
    for(int I=Out.Pouches.Num()-1;I>=0;--I)if(Out.Pouches[I]==INDEX_NONE)Out.RemovePocket(I);
    if(Ledger.Returns&&!Out.Borrowed())Next.Wearing.Pockets=Out.PocketGrid().Tiles;
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting())
    {Report=TEXT("仓库没有足够的格位，未变更弹药。");return false;}
    if(!Commit(Next))return false;
    if(!Out.Borrowed())
    {
        Selected=MoveTemp(Out);FitClaims=MoveTemp(UpdatedClaims);
        RefreshClaims();
    }
    Report=bStrip?FString::Printf(TEXT("已卸出 %d 发。"),Count):FString::Printf(TEXT("已压入 %d 发。"),Count);
    return true;
}
