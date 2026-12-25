#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"

// Test the actual two reservations, including two pieces with the same grade
// but different condition or fittings. This runs in the depot, never on tick.
bool FFogEquipment::OwnsPair(const FFogLedger& Ledger)const
{
    using namespace FogStore;
    if(!Rank[OtherPrimary])return Details[OtherPrimary].Plain();
    if(Rank[OtherPrimary]<1||Rank[OtherPrimary]>Levels(OtherPrimary)||Rank[Primary]<1||Rank[Primary]>Levels(Primary))return false;
    auto Free=Ledger;Free.Unwear();
    return Free.Withdraw(Kind(Primary,Rank[Primary]),Details[Primary])&&
           Free.Withdraw(Kind(Primary,Rank[OtherPrimary]),Details[OtherPrimary]);
}

float FFogRunner::WornMass()const
{
    float Total=Worn.Load();
    // The retainer and the working hand are outside the pocket grid. Count
    // a held item only between the actual removal and insertion callbacks.
    if(MagPass.bStored&&!MagPass.bDrawn&&MagPass.Was>=0&&!MagPass.bInPouch)
        Total+=FogStore::Mass(MagPass.Was);
    if(MagPass.bDrawn&&!MagPass.bSeated)
        Total+=FogStore::Mass(Activity==EFogActivity::PackRounds?Pressing.Mag.Kind:MagPass.Source);
    for(int Slot:{FogStore::Primary,FogStore::OtherPrimary})
    {
        const int K=MountedSupply(Slot);
        if(K>=0)Total+=FogStore::Mass(K);
    }
    return Total;
}

// Stored rifles can carry a particular mag, be explicitly empty, or
// request a ready magazine. A live runner owns the only copy of the load.
bool FFogRunner::AdoptWell(int32 Slot)
{
    using namespace FogStore;
    check(Slot==Primary||Slot==OtherPrimary);
    auto& Gun=Worn.Details[Slot];
    const int Shell=Gun.Seated;
    if(Shell==FFogSpec::UnsetWell)return false;
    check(MountedSupply(Slot)==INDEX_NONE);
    if(Slot==Primary)
    {
        bLoanMagazine=false;
        bMagazine=Shell>=0;
        LoadedType=bMagazine?Family(Shell):0;
        Charge=bMagazine?Rounds(Shell):0;
        ActiveCapacity=ClipSize(Shell);
        LoadedLayers=Gun.SeatedLayers;
        NextSupply=INDEX_NONE;
        CountView.Stop();
    }
    else
    {
        bOtherLoan=false;
        OtherMagazine=Shell;
        OtherLayers=Gun.SeatedLayers;
        OtherCountView.Stop();
    }
    Gun.ClearWell();
    return true;
}

void FFogRunner::LoadOther()
{
    if(!Worn.Rank[FogStore::OtherPrimary]||OtherMagazine!=INDEX_NONE)return;
    const int Pick=ReadyMag(FogStore::OtherPrimary);
    if(Pick==INDEX_NONE)return;
    OtherMagazine=Worn.Pouches[Pick];OtherLayers=Worn.LayersAt(Pick);
    Worn.RemovePocket(Pick);
    bOtherLoan=false;
}

void FFogRunner::SwapPrimaries()
{
    using namespace FogStore;
    check(Worn.Rank[OtherPrimary]!=0);
    const int Payload=MountedSupply(Primary);
    Worn.FlipPrimaries();
    bMagazine=OtherMagazine!=INDEX_NONE;
    LoadedType=bMagazine?Family(OtherMagazine):0;
    Charge=bMagazine?Rounds(OtherMagazine):0;
    ActiveCapacity=ClipSize(OtherMagazine);
    OtherMagazine=Payload;Swap(LoadedLayers,OtherLayers);
    CountView.Stop();OtherCountView.Stop();
    Swap(CountView,OtherCountView);
    Swap(bSemi,bOtherSemi);
    Swap(bLoanMagazine,bOtherLoan);
    bEquipped=true;
    NextSupply=INDEX_NONE;
}

void AFogRun::ExchangePrimaries(FFogRunner& Who)
{
    auto* Ch=Who.Body.Get();
    Who.SwapPrimaries();
    ApplyCargo(Who);
    Ch->DressOutfit(Who.Worn,false,Who.OtherMagazine);
    Ch->RefreshFieldProp();
    Ch->Cue(TEXT("grip"),.25f);
}

bool AFogRun::SelectPrimary(bool FromMenu)
{
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    if(!Ch||!W.IsActive()||!W.bEquipped)return false;
    if(!W.Worn.Rank[FogStore::OtherPrimary])
    {
        Notify(0,TEXT("另一主武器槽为空。"));return false;
    }
    if(W.Activity!=EFogActivity::None||Ch->Transit.IsBusy()||Ch->bReturningMagazine||Ch->Pose.SwitchHands>0)
    {
        Notify(0,TEXT("当前动作结束后才能切换。"));return false;
    }
    if(FromMenu)
    {
        if(!Local||(Local->Page!=EFogPage::Inventory&&Local->Page!=EFogPage::Transfer&&Local->Page!=EFogPage::Loadout))return false;
        ExchangePrimaries(W);
    }
    else
    {
        W.Activity=EFogActivity::SwitchPrimary;
        W.ActivityTime=W.ActivityLeft=.56f;
        Ch->Pose.DrawPhase=0.f;
        Ch->Cue(TEXT("webbing"),.24f);
    }
    return true;
}
