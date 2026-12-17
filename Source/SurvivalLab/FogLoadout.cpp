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

bool UFogVoyage::SetFit(FFogEquipment Next)
{
    if(Suspended())return false;
    // A new profile still has a reversible, unsaved first fitting. Once an
    // extraction has produced a carried outfit, manual changes persist too.
    if(Ledger.Returns>0)
    {
        auto Candidate=Ledger;
        const auto Personal=Next.Borrowed()?FFogEquipment{}:Next;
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
    return true;
}

FFogEquipment FFogLedger::Outfit()const
{
    FFogEquipment Fit;
    verify(Wearing.Restore(Fit));
    return Fit;
}
