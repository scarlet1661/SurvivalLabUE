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
    bool ShortMag(int K){return FogStore::FitsWell(FogStore::Sidearms,K);}
}

void AFogRun::ToggleSidearm(int32 Id)
{
    if(!HasAuthority()||!bReady||R().bAway||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    if(!Ch||!W.IsActive())return;
    if(Ch->bSideOut)
    {
        Ch->bSideOut=false;Ch->Pose.PistolReload=-1.f;
        W.CountView.Stop();
        if(!Id)Local->SyncFieldAim();
        Ch->Cue(TEXT("loosen"),.13f,.87f);
        return;
    }
    if(!W.Worn.Rank[FogStore::SideSlot]){Notify(Id,TEXT("请先穿戴手枪。"));return;}
    if(Ch->bRangeSafe){Notify(Id,TEXT("进入射区再取出手枪。"));return;}
    if(!KnifeReady(Id)||Ch->Pose.BladeSwing>=0.f)
    {Notify(Id,TEXT("当前动作中无法拔枪。"));return;}
    if(!Ch->SideFrame||!Ch->Pose.Pistol){Notify(Id,TEXT("手枪模型未就绪。"));return;}
    Ch->StowKnife();
    Ch->bSideOut=true;
    W.CountView.Stop();
    if(!Id)Local->SyncFieldAim();
    Ch->Cue(TEXT("fasten"),.16f,1.22f);
}

bool AFogRun::ExchangeSideMag(int32 Pocket,bool Remove,int32 Id,const FFogTile* PackSource)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bAway||R().bEnded||!R().Runners.IsValidIndex(Id))return false;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    auto& Suit=W.Worn;
    if(!Ch||!W.IsActive()||!Suit.Rank[SideSlot]||W.Activity!=EFogActivity::None||
        Ch->Transit.IsBusy()||Ch->Pose.PistolReload>=0.f||Ch->HandlingKnife())return false;
    auto& Well=Suit.Details[SideSlot];
    if(Remove)
    {
        if(!ShortMag(Well.Seated))return false;
        if(!Suit.PutPocket(Well.Seated,INDEX_NONE,Well.SeatedLayers))
        {Notify(Id,TEXT("快取区需要一个空的弹匣位。"));return false;}
        Well.ClearWell();
        Ch->bSideMag=false;Ch->PlaceSidearm();
        Ch->ItemCue(Mag,true);
        return true;
    }
    if(!Ch->bSideOut||Ch->Pose.SideDraw<.99f||Ch->Pose.PassingPistol()||!KnifeReady(Id))return false;
    const auto Grid=Suit.PocketGrid();
    if(!PackSource&&Pocket==INDEX_NONE)
    {
        int Best=0;
        for(int I=0;I<Suit.Pouches.Num();++I)
        {
            const int K=Suit.Pouches[I];
            if(FitsWell(Suit.GunAt(SideSlot),K)&&Rounds(K)>Best){Best=Rounds(K);Pocket=I;}
        }
    }
    if(!PackSource&&(!Grid.Tiles.IsValidIndex(Pocket)||!Suit.Pouches.IsValidIndex(Pocket)||
        Grid.Tiles[Pocket].Kind!=Suit.Pouches[Pocket]))
    {Notify(Id,TEXT("快取区没有装弹的 12 发弹匣。"));return false;}
    const auto& Src=PackSource?*PackSource:Grid.Tiles[Pocket];
    if(const TCHAR* Why=WellIssue(Suit.GunAt(SideSlot),Src.Kind)){Notify(Id,Why);return false;}
    W.SidePackSource=PackSource?Src:FFogTile{};
    W.SidePocket=Pocket;W.SideSupply=Src.Kind;W.SideOrder=Src.State.Layers;
    W.SideCell=Src.Cell;
    auto& Pose=Ch->Pose;
    Pose.ExchangeOld=Well.Seated>=0?0:INDEX_NONE;
    Pose.ExchangeNew=0;
    Pose.TakePoint=Pouch(Suit.Rank[Rig],PackSource?INDEX_NONE:W.SideCell,PackSource!=nullptr,Pose.HandSide);
    Pose.KeepPoint=Pouch(Suit.Rank[Rig],INDEX_NONE,true,Pose.HandSide);
    Ch->Pose.PistolReload=0.f;Ch->Cue(TEXT("loosen"),.21f);
    return true;
}

void AFogRun::TickSidearm(float Dt,int32 Id)
{
    using namespace FogStore;
    if(!R().Runners.IsValidIndex(Id))return;
    auto& W=R().Runners[Id];
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->bSideOut)return;
    auto& Kit=W.Worn;
    auto& P=Ch->Pose;
    if(!Kit.Rank[SideSlot]||!W.IsActive()||W.Activity!=EFogActivity::None||Ch->Transit.IsClimb()||
        Ch->bHauling||Ch->HandlingKnife()||!W.Condition.Sim.S.Abilities().bWeapon)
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
        const bool FromBag=W.SidePackSource.Kind>=0;
        if(!FromBag&&(!Kit.Pouches.IsValidIndex(I)||Kit.Pouches[I]!=W.SideSupply||Kit.LayersAt(I)!=W.SideOrder||
            !Grid.Tiles.IsValidIndex(I)||Grid.Tiles[I].Cell!=W.SideCell||!ShortMag(W.SideSupply)))
        {P.PistolReload=-1.f;Notify(Id,TEXT("弹匣已移动。"));return;}
        auto& Well=Kit.Details[SideSlot];
        if(FromBag)
        {
            FString Why;
            if(!TradePackMag(W,W.SidePackSource,Well.Seated,Well.SeatedLayers,Why,false))
            {P.PistolReload=-1.f;Notify(Id,Why);return;}
        }
        else if(ShortMag(Well.Seated))
        {
            Kit.Pouches[I]=Well.Seated;
            Kit.SetLayers(I,Well.SeatedLayers);
        }
        else Kit.RemovePocket(I);
        Well.Seated=W.SideSupply;Well.SeatedLayers=W.SideOrder;
        if(W.NextSupply>=0&&!Kit.Pouches.Contains(W.NextSupply))W.NextSupply=INDEX_NONE;
        ApplyCargo(W);
        Ch->bSideMag=true;
        Ch->Cue(TEXT("clasp"),.23f,1.08f);
    }
    if(P.PistolReload>=1.f)P.PistolReload=-1.f;
}
