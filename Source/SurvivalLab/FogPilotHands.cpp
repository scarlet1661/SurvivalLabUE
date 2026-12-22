#include "FogRun.h"
#include "FogService.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

bool AFogRun::FitFind(FFogRunner& W,FFogCache& C)
{
    using namespace FogStore;
    auto* Ch=W.Body.Get();
    auto* AI=W.Pilot.Get();
    if(!Ch||!AI||!C.bSearched||C.ClaimedBy>=0||!C.Extras.ContainsByPredicate(IsInsert)||
        AI->HasContact()||Ch->HandlingKnife()||Ch->UsingSidearm()||Ch->bHauling||
        !W.Condition.Sim.S.Abilities().bReload||R().Elapsed-W.LastHit<1.f)return false;
    // Only what the runner could actually take here. No remote shopping list
    // and no speculative replacement of a part with a different trade-off.
    const auto Stock=C.Shelf(MailAt(C.Serial));
    for(const auto& Item:Stock.Tiles)
    {
        const int K=Item.Kind;
        if(!IsInsert(K))continue;
        const int Slot=IsPlate(K)?Vest:Primary;
        if(W.Worn.Rank[Slot]<=0)continue;
        const auto& Spec=W.Worn.Details[Slot];
        const int At=FogService::FieldSocket(K,Spec);
        if(IsPlate(K)?(Spec.Front.Rank&&Spec.Back.Rank):IsLens(K)?Spec.Sight:Spec.Part(At))continue;
        FString Result;
        if(FogService::Refit(*this,Slot,At,&Item,Result,C.Serial,false,W.Id))return true;
    }
    return false;
}

bool AFogRun::PilotHands(FFogRunner& W,float Dt)
{
    auto* AI=W.Pilot.Get();
    auto* Ch=W.Body.Get();
    if(!AI||!Ch)return false;
    const float Now=R().Elapsed;
    const float Gap=AI->SeenRange(GetWorld()->GetTimeSeconds());
    const auto Can=W.Condition.Sim.S.Abilities();
    const bool Blind=W.Condition.Sim.S.Dazzle>.28;
    const bool Free=Can.bWeapon&&!Blind&&W.RushUntil<=Now&&W.Exit<0&&W.Activity==EFogActivity::None;
    const bool Short=W.Worn.Rank[FogStore::SideSlot]>0;
    const bool Loaded=Short&&FogStore::Rounds(W.Worn.Details[FogStore::SideSlot].Seated)>0;
    const bool Close=Gap>0&&Gap<=117.f;
    const bool Attacked=Now-W.LastHit<.35f;
    // Lose the current action to injury or movement before considering a new one.
    if(!Free||Attacked)
    {
        if(Ch->HandlingKnife())Ch->StowKnife();
        if(Ch->bSideOut)Ch->HolsterSidearm();
    }
    if(W.Activity==EFogActivity::PackRounds&&!Blind&&Gap>0&&Gap<850.f&&
        (Loaded||Close||W.Pressing.Done>0))
    {
        // Stop at the last committed round, including the return and rack if mounted.
        StopPacking(W);
        return true;
    }
    if(PilotGrip(W,Dt,Free&&Can.bReload&&!Attacked&&!AI->HasContact()))return true;
    if(!Free||Attacked||Ch->Transit.IsBusy())return false;
    if(!Ch->UsingSidearm()&&!Ch->HandlingKnife()&&Ch->Pose.Sling>.05f&&!Ch->bReturningMagazine)return true;

    const bool DrawBlade=Close&&!W.Charge&&!Loaded;
    if(Ch->HandlingKnife())
    {
        if(!DrawBlade&&Ch->bKnifeOut&&Ch->Pose.BladeSwing<0.f)ToggleKnife(W.Id);
        return true;
    }
    if(DrawBlade)
    {
        ToggleKnife(W.Id);
        if(Ch->HandlingKnife())return true;
    }
    const bool Reserve=Short&&Can.bReload&&W.Worn.Pouches.ContainsByPredicate([](int K){
        return FogStore::IsMag(K)&&!FogStore::LongShell(K)&&FogStore::Rounds(K)>0;});
    const bool Backup=Gap>0&&!W.Charge&&(Gap<850.f||!W.Bullets())&&(Loaded||Reserve);
    if(Ch->UsingSidearm())
    {
        if(!Ch->bSideOut)return true;
        if(!Backup)ToggleSidearm(W.Id);
        else if(!Loaded&&Ch->Pose.PistolReload<0.f)ExchangeSideMag(INDEX_NONE,false,W.Id);
        return true;
    }
    if(Backup)
    {
        ToggleSidearm(W.Id);
        if(Ch->bSideOut)return true;
    }
    // Don't immediately restart a loose-round job under renewed pressure.
    if(Gap>0&&!W.Charge&&W.ReadyMag()<0&&W.Bullets()&&Now-W.LastHit<1.f)return true;
    return false;
}
