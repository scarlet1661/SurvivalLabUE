#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeController.h"

int32 FFogRunner::AvailableCare(int32 K)const
{
    using namespace FogStore;
    if(K==Patch||K==FogStore::Water)return Body.IsValid()&&Body->Pack()?
        Body->Pack()->Pieces(K==Patch?ERidgeItem::Patch:ERidgeItem::Canteen):0;
    if(!IsCare(K))return 0;
    int N=0;
    for(int P:Worn.Pouches)N+=P==K;
    for(int P:Spares)N+=P==K;
    return N;
}

bool FFogRunner::CanUseCare(int32 K,int32 Site,bool External)const
{
    using namespace FogStore;
    if(Site<0||Site>=FFogBodyState::Count||!AvailableCare(K))return false;
    if(K==Patch&&!External)
    {
        const auto& A=Condition.Injuries[Site];
        if(A.Bleed>0||A.Swelling>10||A.Pain>10||A.Harm>(A.bDisabled?42:0))return true;
        // Lost vitality without a regional mark is possible on a restored round.
        if(Link>=100)return false;
        for(const auto& Other:Condition.Injuries)if(Other.Harm||Other.Bleed>0)return false;
        return true;
    }
    if(K==FogStore::Water&&!External&&Body.IsValid()&&Body->Vitals)
    {
        const auto& V=Body->Vitals->Status;
        return V.Hydration<99.5f||V.Stamina<99.f;
    }
    return Condition.Accepts(K,Site,External);
}

int32 FFogRunner::SuggestCare(int32 Site)const
{
    using namespace FogStore;
    if(Site<0||Site>=FFogBodyState::Count)return INDEX_NONE;
    const auto& A=Condition.Injuries[Site];
    if(A.Major&&CanUseCare(CareSeal,Site))return CareSeal;
    if(A.Major&&CanUseCare(Patch,Site))return Patch;
    if(A.Small&&CanUseCare(CareGauze,Site))return CareGauze;
    for(int K:{CareSeal,CareBrace,Patch,CareAntibiotic,CareRelief})
        if(CanUseCare(K,Site))return K;
    return INDEX_NONE;
}

int32 FFogRunner::QuickCareSite()const
{
    int Best=FFogBodyState::Thorax,Score=-1;
    for(int I=0;I<FFogBodyState::Count;++I)
    {
        int Rank=Condition.Danger(I);
        if(Rank&&SuggestCare(I)!=INDEX_NONE)Rank+=20000;
        if(Rank>Score&&Rank>0){Score=Rank;Best=I;}
    }
    return Best;
}

// Opening a page can rearrange items. Bind a use to the original pocket or bag
// cell and recheck it on completion, before changing either the stock or state.
bool AFogRun::BeginCare(int32 Id,int32 Site,int32 Item,int32 Index,bool Pocket,bool External)
{
    using namespace FogStore;
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return false;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->Vitals||!W.IsActive())return false;
    if(W.Activity!=EFogActivity::None||Ch->Transit.IsBusy())
    {Notify(Id,TEXT("请先完成当前动作。"));return false;}
    if(Site==INDEX_NONE)
    {
        Site=W.QuickCareSite();
        if(Item>=0&&!W.CanUseCare(Item,Site,External))
        {
            int Score=-1;
            for(int I=0;I<FFogBodyState::Count;++I)
                if(W.CanUseCare(Item,I,External)&&W.Condition.Danger(I)>Score){Site=I;Score=W.Condition.Danger(I);}
        }
    }
    if(Item==INDEX_NONE)Item=W.SuggestCare(Site);
    if(!W.CanUseCare(Item,Site,External))
    {
        Notify(Id,Item==FogStore::Water?W.AvailableCare(FogStore::Water)?TEXT("当前无需补水。"):TEXT("没有水袋。"):
            W.Link>=100&&W.Condition.Danger(Site)<=0?TEXT("当前无需处理。"):TEXT("此处没有适用的随身补给。B 查看伤情。"));
        return false;
    }
    if(Index==INDEX_NONE)
    {
        Index=W.Worn.Pouches.IndexOfByKey(Item);
        Pocket=Index>=0;
        if(!Pocket)Index=W.Layout.IndexOfByPredicate([Item](const auto& T){return T.Kind==Item;});
    }
    const auto& Kit=W.Worn;
    if(Pocket?(!Kit.Pouches.IsValidIndex(Index)||Kit.Pouches[Index]!=Item||!Kit.PocketCells.IsValidIndex(Index)):
        (Index<0?(Item!=Patch&&Item!=FogStore::Water):(!W.Layout.IsValidIndex(Index)||W.Layout[Index].Kind!=Item)))
    {Notify(Id,TEXT("补给已移动，请重新选择。"));return false;}
    W.DressingCell=Pocket?Kit.PocketCells[Index]:Index>=0?W.Layout[Index].Cell:INDEX_NONE;
    W.DressingIndex=Index;W.DressingSite=Site;W.DressingItem=Item;W.bFromPocket=Pocket;W.bExternal=External;
    W.Activity=EFogActivity::Mend;
    W.ActivityTime=W.ActivityLeft=(Item==Patch?1.5f:Item==FogStore::Water?.83f:Product(Item).Time)*(Pocket?.83f:1.f);
    Ch->Cue(TEXT("unzip"),.22f);
    if(!Id&&Local)Local->MessageEnd=0;
    return true;
}

void AFogRun::FinishCare(FFogRunner& W)
{
    using namespace FogStore;
    const int K=W.DressingItem,Site=W.DressingSite,Slot=W.DressingIndex;
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->Vitals||!Ch->Pack())return;
    auto Reject=[&](){Notify(W.Id,TEXT("处理已取消，补给未消耗。"));};
    if(!W.CanUseCare(K,Site,W.bExternal)){Reject();return;}
    if(W.bFromPocket)
    {
        if(!W.Worn.Pouches.IsValidIndex(Slot)||W.Worn.Pouches[Slot]!=K||
           !W.Worn.PocketCells.IsValidIndex(Slot)||W.Worn.PocketCells[Slot]!=W.DressingCell){Reject();return;}
        W.Worn.RemovePocket(Slot);
    }
    else
    {
        if(Slot>=0&&(!W.Layout.IsValidIndex(Slot)||W.Layout[Slot].Kind!=K||W.Layout[Slot].Cell!=W.DressingCell))
        {Reject();return;}
        if(K==Patch||K==FogStore::Water)
        {
            if(!Ch->Pack()->Change(K==Patch?ERidgeItem::Patch:ERidgeItem::Canteen,-1)){Reject();return;}
        }
        else if(Slot<0||W.Spares.RemoveSingle(K)!=1){Reject();return;}
        if(Slot>=0)W.Layout.RemoveAt(Slot);
    }
    W.Condition.Treat(Site,K,W.bExternal,W.Link,Ch->Vitals->Status);
    if(K==Patch||K==CareSeal||K==CareGauze||K==CareBrace)++W.Saves;
    ApplyCargo(W);Ch->Cue(K==FogStore::Water?TEXT("zip"):TEXT("seal"),.29f);
    Notify(W.Id,Label(K)+TEXT("    已使用"));
}
