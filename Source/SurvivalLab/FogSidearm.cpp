#include "FogRun.h"
#include "FogPouch.h"
#include "RidgeShortHold.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    bool ShortMag(int K){return FogStore::IsMag(K)&&!FogStore::LongShell(K);}
}

void AFogRun::ToggleSidearm()
{
    if(!HasAuthority()||!bReady||R().bAway||R().bEnded||R().Runners.IsEmpty())return;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    if(!Ch||!W.IsActive())return;
    if(Ch->bSideOut)
    {
        Ch->bSideOut=false;Ch->Pose.PistolReload=-1.f;
        W.CountView.Stop();
        Local->SyncFieldAim();
        Ch->Cue(TEXT("loosen"),.13f,.87f);
        return;
    }
    if(!W.Worn.Rank[FogStore::SideSlot]){Notify(0,TEXT("请先穿戴手枪。"));return;}
    if(!KnifeReady()||Ch->Pose.BladeSwing>=0.f||Ch->bRangeSafe)return;
    if(!Ch->SideFrame||!Ch->Pose.Pistol){Notify(0,TEXT("手枪模型未就绪。"));return;}
    Ch->StowKnife();
    Ch->bSideOut=true;
    W.CountView.Stop();
    Local->SyncFieldAim();
    Ch->Cue(TEXT("fasten"),.16f,1.22f);
}

bool AFogRun::ExchangeSideMag(int32 Pocket,bool Remove)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bAway||R().bEnded||R().Runners.IsEmpty())return false;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    auto& Suit=W.Worn;
    if(!Ch||!W.IsActive()||!Suit.Rank[SideSlot]||W.Activity!=EFogActivity::None||
        Ch->Transit.IsBusy()||Ch->Pose.PistolReload>=0.f||Ch->HandlingKnife())return false;
    auto& Well=Suit.Details[SideSlot];
    if(Remove)
    {
        if(!ShortMag(Well.Seated))return false;
        if(!Suit.PutPocket(Well.Seated,INDEX_NONE,Well.SeatedLayers))
        {Notify(0,TEXT("快取区需要一个空的弹匣位。"));return false;}
        Well.ClearWell();
        Ch->bSideMag=false;Ch->PlaceSidearm();
        Ch->ItemCue(Mag,true);
        return true;
    }
    if(!Ch->bSideOut||Ch->Pose.SideDraw<.99f||Ch->Pose.PassingPistol()||!KnifeReady())return false;
    const auto Grid=Suit.PocketGrid();
    if(Pocket==INDEX_NONE)
    {
        int Best=0;
        for(int I=0;I<Suit.Pouches.Num();++I)
        {
            const int K=Suit.Pouches[I];
            if(ShortMag(K)&&Rounds(K)>Best){Best=Rounds(K);Pocket=I;}
        }
    }
    if(!Grid.Tiles.IsValidIndex(Pocket)||!Suit.Pouches.IsValidIndex(Pocket)||!ShortMag(Suit.Pouches[Pocket])||
        !Rounds(Suit.Pouches[Pocket])||Grid.Tiles[Pocket].Kind!=Suit.Pouches[Pocket])
    {Notify(0,TEXT("快取区没有装弹的 12 发弹匣。"));return false;}
    // Reserve the exact physical slot. Nothing leaves the rig until the seat
    // event. Dragging, damage or a cancelled animation cannot duplicate it.
    W.SidePocket=Pocket;W.SideSupply=Suit.Pouches[Pocket];W.SideOrder=Suit.LayersAt(Pocket);
    W.SideCell=Grid.Tiles[Pocket].Cell;
    auto& Pose=Ch->Pose;
    Pose.ExchangeOld=Well.Seated>=0?0:INDEX_NONE;
    Pose.ExchangeNew=0;
    Pose.TakePoint=Pouch(Suit.Rank[Rig],W.SideCell,false,Pose.HandSide);
    Pose.KeepPoint=Pouch(Suit.Rank[Rig],INDEX_NONE,true,Pose.HandSide);
    Ch->Pose.PistolReload=0.f;Ch->Cue(TEXT("loosen"),.21f);
    return true;
}

void AFogRun::TickSidearm(float Dt)
{
    using namespace FogStore;
    if(R().Runners.IsEmpty())return;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->bSideOut)return;
    auto& Kit=W.Worn;
    auto& P=Ch->Pose;
    if(!Kit.Rank[SideSlot]||!W.IsActive()||W.Activity!=EFogActivity::None||Ch->Transit.IsClimb()||
        Hauling()||Ch->HandlingKnife()||!W.Condition.Sim.S.Abilities().bWeapon)
    {
        Ch->HolsterSidearm();
        return;
    }
    if(P.PistolReload<0.f)return;
    if(Ch->Transit.IsBusy()||Ch->Sprinting()){P.PistolReload=-1.f;return;}
    const float Before=P.PistolReload;
    P.PistolReload+=Dt/1.25f;
    if(Before<RidgeShortHold::Seat&&P.PistolReload>=RidgeShortHold::Seat)
    {
        const int I=W.SidePocket;
        const auto Grid=Kit.PocketGrid();
        if(!Kit.Pouches.IsValidIndex(I)||Kit.Pouches[I]!=W.SideSupply||Kit.LayersAt(I)!=W.SideOrder||
            !Grid.Tiles.IsValidIndex(I)||Grid.Tiles[I].Cell!=W.SideCell||!ShortMag(W.SideSupply))
        {P.PistolReload=-1.f;Notify(0,TEXT("弹匣已移动。"));return;}
        auto& Well=Kit.Details[SideSlot];
        if(ShortMag(Well.Seated))
        {
            Kit.Pouches[I]=Well.Seated;
            Kit.SetLayers(I,Well.SeatedLayers);
        }
        else Kit.RemovePocket(I);
        Well.Seated=W.SideSupply;Well.SeatedLayers=W.SideOrder;
        if(W.NextSupply>=0&&!Kit.Pouches.Contains(W.NextSupply))W.NextSupply=INDEX_NONE;
        Ch->bSideMag=true;
        Ch->Cue(TEXT("clasp"),.23f,1.08f);
    }
    if(P.PistolReload>=1.f)P.PistolReload=-1.f;
}
