#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Algo/Count.h"

int32 FFogRunner::AvailableCare(int32 K)const
{
    return FogStore::IsCare(K)?BagPieces(K)+Algo::Count(Worn.Pouches,K):0;
}

bool FFogRunner::CanUseCare(int32 K,int32 Site)const
{
    int Wound=-1;
    return AvailableCare(K)>0&&Condition.Treatment(K,Site,Wound)>=0;
}

int32 FFogRunner::SuggestCare(int32 Site)const
{
    using namespace FogStore;
    if(Site<0||Site>=FFogBodyState::Count)return INDEX_NONE;
    if(Condition.Injuries[Site].Major&&CanUseCare(Patch,Site)&&!CanUseCare(CareSeal,Site))return Patch;
    for(int K:{CareSeal,CareGauze,Patch,CareBrace,CareAntibiotic,CareFlush,CareRelief})
        if(CanUseCare(K,Site))return K;
    return INDEX_NONE;
}

int32 FFogRunner::QuickCareSite(int32 Item)const
{
    // The wheel preview and the final application must choose the same limb.
    if(Item>=0)
    {
        const int Priority=QuickCareSite();
        if(CanUseCare(Item,Priority))return Priority;
        int Match=INDEX_NONE,Highest=-1;
        for(int I=0;I<FFogBodyState::Count;++I)
        {
            const int Rank=Condition.Danger(I);
            if(Rank>Highest&&CanUseCare(Item,I)){Match=I;Highest=Rank;}
        }
        return Match;
    }
    int Best=FFogBodyState::Thorax,Score=-1;
    for(int I=0;I<FFogBodyState::Count;++I)
    {
        int Rank=Condition.Danger(I);
        if(Rank&&SuggestCare(I)!=INDEX_NONE)Rank+=20000;
        if(Rank>Score&&Rank>0){Score=Rank;Best=I;}
    }
    return Best;
}

bool AFogRun::BeginCare(int32 Id,int32 Site,int32 Item,int32 Index,bool Pocket)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||!R().Runners.IsValidIndex(Id))return false;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->Vitals||!W.IsActive())return false;
    if(W.Activity!=EFogActivity::None||Ch->Transit.IsBusy())
    {Notify(Id,TEXT("请先完成当前动作。"));return false;}
    if(Site==INDEX_NONE)Site=W.QuickCareSite(Item);
    if(Item==INDEX_NONE)Item=W.SuggestCare(Site);
    int Wound=INDEX_NONE;
    const int Use=W.Condition.Treatment(Item,Site,Wound);
    if(Use==INDEX_NONE||!W.AvailableCare(Item))
    {
        const auto Where=W.Condition.Obscured()?TEXT("伤情待查"):FFogBodyState::Name(Site);
        FString Reason;
        if(FogStore::IsCare(Item)&&!W.AvailableCare(Item))Reason=TEXT("缺少")+FogStore::Label(Item);
        else if(Item==FogStore::Water)Reason=TEXT("当前无法饮水");
        else if(W.Condition.Obscured())Reason=TEXT("按 B 检查伤势");
        else Reason=FogStore::IsCare(Item)?FogStore::Label(Item)+TEXT("不适用"):FString(TEXT("无适用补给"));
        Notify(Id,FString(TEXT("本人 · "))+Where+TEXT("    ")+Reason);
        return false;
    }
    if(Index==INDEX_NONE)
    {
        Index=W.Worn.Pouches.IndexOfByKey(Item);
        Pocket=Index>=0;
        if(!Pocket)Index=W.Layout.IndexOfByPredicate([Item](const auto& T){return T.Kind==Item;});
    }
    auto& Kit=W.Worn;
    if(Pocket)
    {
        // Changing carriers invalidates stored positions. Resolve the same
        // grid the player clicked, then pin this cell until treatment ends.
        const auto Grid=Kit.PocketGrid();
        if(Grid.Tiles.Num()!=Kit.Pouches.Num()||!Grid.Tiles.IsValidIndex(Index)||Grid.Tiles[Index].Kind!=Item)
        {Notify(Id,TEXT("补给已移动，请重新选择。"));return false;}
        Kit.PocketCells.Reset(Grid.Tiles.Num());
        for(const auto& Tile:Grid.Tiles)Kit.PocketCells.Add(Tile.Cell);
    }
    else if(!W.Layout.IsValidIndex(Index)||W.Layout[Index].Kind!=Item||!W.BagPieces(Item))
    {Notify(Id,TEXT("补给已移动，请重新选择。"));return false;}
    W.DressingCell=Pocket?Kit.PocketCells[Index]:W.Layout[Index].Cell;
    W.DressingIndex=Index;W.DressingSite=Site;W.DressingItem=Item;W.bFromPocket=Pocket;
    W.Activity=EFogActivity::Mend;
    auto& Job=W.Condition.Sim.S.Job;
    Job.Item=Use;Job.Region=Site;Job.WoundId=Wound;
    W.ActivityTime=W.ActivityLeft=Product(Item).Time*(Pocket?.83f:1.f);
    Job.Total=Job.Remaining=W.ActivityTime;
    Ch->BeginFieldAid(Item,Site);
    Ch->Cue(TEXT("unzip"),.22f);
    if(!Id&&Local){Local->MessageEnd=0;FieldFeed.StopUntil=-1.;}
    return true;
}

void AFogRun::FinishCare(FFogRunner& W)
{
    using namespace FogStore;
    const int K=W.DressingItem,Site=W.DressingSite,Slot=W.DressingIndex;
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->Vitals||!Ch->Pack())return;
    auto Receipt=[&](const TCHAR* Result)
    {
        const auto Where=W.Condition.Obscured()?TEXT("伤情待查"):FFogBodyState::Name(Site);
        Notify(W.Id,FString(TEXT("本人 · "))+Where+(W.bFromPocket?TEXT(" · 快取 "):TEXT(" · 背包 "))+Label(K)+Result);
    };
    auto Reject=[&](){Receipt(TEXT("    已取消 · 未消耗"));};
    auto& Sim=W.Condition.Sim;
    auto& S=Sim.S;
    const auto Job=S.Job;
    int Target=Job.Region,Id=Job.WoundId;
    if(!Job.Active()||Job.Remaining>0.||Job.Region!=Site||!S.Alive()||!W.AvailableCare(K)||
       !S.Match(Job.Item,Target,Id,true)||Id!=Job.WoundId){Reject();return;}
    if(W.bFromPocket)
    {
        if(!W.Worn.Pouches.IsValidIndex(Slot)||W.Worn.Pouches[Slot]!=K||
           !W.Worn.PocketCells.IsValidIndex(Slot)||W.Worn.PocketCells[Slot]!=W.DressingCell){Reject();return;}
        W.Worn.RemovePocket(Slot);
    }
    else
    {
        if(!W.Layout.IsValidIndex(Slot)||W.Layout[Slot].Kind!=K||W.Layout[Slot].Cell!=W.DressingCell||
           !W.ChangeBagPiece(K,-1)){Reject();return;}
        W.Layout.RemoveAt(Slot);
    }
    Sim.Complete(nullptr);
    W.Condition.Project();
    Ch->Vitals->Status.Hydration=S.Water;
    if(K==Patch||K==CareSeal||K==CareGauze||K==CareBrace)++W.Saves;
    ApplyCargo(W);Ch->ItemCue(K,true);
    Receipt(TEXT(" −1    已完成"));
}
