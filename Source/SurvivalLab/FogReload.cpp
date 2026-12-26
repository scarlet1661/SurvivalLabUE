#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeController.h"
#include "FogPouch.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"

namespace
{
    void Mount(FFogRunner& W,int KindId,bool Loan,int64 RoundOrder=0)
    {
        W.bMagazine=FogStore::IsMag(KindId);
        W.bLoanMagazine=W.bMagazine&&Loan;
        W.Charge=FogStore::Rounds(KindId);
        W.ActiveCapacity=FogStore::ClipSize(KindId);
        W.LoadedType=FogStore::Family(KindId);W.LoadedLayers=RoundOrder;
    }
}

// A carried magazine is identified by its entire tile. Never redeem another
// magazine merely because the leading round and the count happen to match.
bool AFogRun::TradePackMag(FFogRunner& W,const FFogTile& T,int32 Old,int64 Order,FString& Result,bool Preview)
{
    using namespace FogStore;
    auto* Bag=W.Body.IsValid()?W.Body->Pack():nullptr;
    const int At=W.Layout.IndexOfByKey(T);
    if(!Bag||!W.bHasPack||At<0||!IsMag(T.Kind)||!T.State.Valid(T.Kind)||!W.Spares.Contains(T.Kind))
    {Result=TEXT("背包弹匣已移动");return false;}
    FFogRunner Trial=W;
    Trial.Spares.RemoveSingle(T.Kind);
    if(Old<0)Trial.Layout.RemoveAt(At);
    else
    {
        Trial.Spares.Add(Old);
        Trial.Layout[At]={Old,T.Cell,T.bTurned,FFogSpec::Magazine(Order)};
    }
    FFogGrid Space(BagWidth,Bag->Capacity);
    if(!FitBag(Trial,Space)||Space.Tiles!=Trial.Layout)
    {Result=TEXT("无法收回原匣，请整理背包");return false;}
    if(Bag->Kg()-Bag->CargoKg+.1f*Trial.KgTenths()>Bag->MaxKg+.0001f)
    {Result=TEXT("收回原匣会超出背包负重");return false;}
    if(!Preview)
    {
        W.Layout=MoveTemp(Trial.Layout);
        W.Spares=MoveTemp(Trial.Spares);
    }
    return true;
}

// R chooses a loaded reserve. An explicit drag may also fit an empty shell.
// Held weapons use their usual interruptible reload. Holstered weapons are
// assembled at the inventory screen, with the old shell taking the same cell.
bool AFogRun::RefitMagazine(int32 Slot,const FFogTile* Source,bool Pocket,FString& Result,bool Preview)
{
    using namespace FogStore;
    auto Reject=[&](const TCHAR* Why){Result=Why;return false;};
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return Reject(TEXT("当前无法整备"));
    auto& W=Player();
    auto* Body=W.Body.Get();
    auto& Fit=W.Worn;
    const int Gun=Fit.GunAt(Slot);
    if(Gun<0)return Reject(TEXT("请先装备武器"));
    if(!W.IsActive()||!Body||Body->Transit.IsBusy()||W.Activity!=EFogActivity::None||
        Body->Pose.PistolReload>=0.f||Body->HandlingKnife())return Reject(TEXT("请先结束当前动作"));
    if(!W.Condition.Sim.S.Abilities().bReload)return Reject(TEXT("手臂受限，无法换匣"));
    if((Slot==Primary&&(!W.bEquipped||W.bLoanMagazine))||(Slot==OtherPrimary&&W.bOtherLoan))
        return Reject(TEXT("救济弹匣不能拆换"));
    const bool Side=Slot==SideSlot;
    const bool Held=Side?Body->bSideOut:Slot==Primary&&!Body->bSideOut;
    auto& Well=Fit.Details[Slot];
    const int Old=Side?Well.Seated:W.MountedSupply(Slot);
    const int64 Order=Side?Well.SeatedLayers:Slot==Primary?W.LoadedLayers:W.OtherLayers;
    const int New=Source?Source->Kind:INDEX_NONE;
    const int64 IncomingLayers=Source?Source->State.Layers:0;
    const auto Grid=Fit.PocketGrid();
    if(Grid.Tiles.Num()!=Fit.Pouches.Num())return Reject(TEXT("快取格位已变化"));
    int At=INDEX_NONE;
    if(Source)
    {
        if(const TCHAR* Why=WellIssue(Gun,New))return Reject(Why);
        if(!Source->State.Valid(New))return Reject(TEXT("弹匣状态异常"));
        if(Pocket)
        {
            At=Grid.Tiles.IndexOfByKey(*Source);
            if(At<0)return Reject(TEXT("快取弹匣已移动"));
        }
        else if(!TradePackMag(W,*Source,Old,Order,Result,Preview||Held))return false;
        Result=Old>=0?TEXT("替换弹匣"):TEXT("装入弹匣");
        if(Preview)return true;
        if(Held)
        {
            const FFogTile* Bag=Pocket?nullptr:Source;
            if(Side?ExchangeSideMag(At,false,W.Id,Bag):StartMagazine(W,At,Bag))return true;
            return Reject(TEXT("请在持枪稳定后换匣"));
        }
        if(Pocket)
        {
            if(Old<0)Fit.RemovePocket(At);
            else {Fit.Pouches[At]=Old;Fit.SetLayers(At,Order);}
        }
    }
    else
    {
        if(Old<0)return Reject(TEXT("未装弹匣"));
        auto Trial=Fit;
        if(!Trial.PutPocket(Old,INDEX_NONE,Order))return Reject(TEXT("快取区需要一个空的弹匣位"));
        Result=TEXT("弹匣已卸入快取");
        if(Preview)return true;
        Fit=MoveTemp(Trial);
    }
    if(Side)
    {
        if(New<0)Well.ClearWell();
        else {Well.Seated=New;Well.SeatedLayers=IncomingLayers;}
        Body->bSideMag=New>=0;
        Body->PlaceSidearm();
    }
    else if(Slot==Primary){Mount(W,New,false,IncomingLayers);W.CountView={};}
    else {W.OtherMagazine=New;W.OtherLayers=IncomingLayers;W.OtherCountView={};}
    if(W.NextSupply>=0&&!Fit.Pouches.Contains(W.NextSupply))W.NextSupply=INDEX_NONE;
    ApplyCargo(W);
    if(!Side)
    {
        Body->DressOutfit(Fit,false,W.OtherMagazine,W.MountedSupply(Primary));
        Body->RefreshFieldProp();
    }
    Body->ItemCue(New<0?Old:New,true);
    return true;
}

bool AFogRun::StartMagazine(FFogRunner& W,int32 Pocket,const FFogTile* PackSource)
{
    if(!PrepareSwap(W,Pocket,PackSource))return false;
    if(W.Id==0)
    {
        FieldFeed.StopUntil=-1.;
        if(Local)Local->MessageEnd=0;
    }
    W.ActivityLeft=W.ActivityTime=(W.Module==Fog::Coupler?1.20f:1.55f)*(W.bMagazine?1.f:.55f)+W.MagPass.RackTime();
    W.Body->Cue(TEXT("links"),.32f);
    W.Activity=EFogActivity::Charge;
    return true;
}

bool AFogRun::PrepareSwap(FFogRunner& W,int Index,const FFogTile* PackSource)
{
    using namespace FogStore;
    auto& Clothes=W.Worn;
    const auto Grid=Clothes.PocketGrid();
    if(!W.Body.IsValid()||Grid.Tiles.Num()!=Clothes.Pouches.Num())return false;
    const int Old=W.MountedSupply(Primary);
    const bool Reuse=Index==INDEX_NONE&&!PackSource;
    if(Reuse&&W.bLoanMagazine)return false;
    if(!PackSource&&!Reuse&&!Grid.Tiles.IsValidIndex(Index))return false;
    const int Chosen=PackSource?PackSource->Kind:Reuse?Old:Grid.Tiles[Index].Kind;
    if(!FitsWell(Clothes.GunAt(Primary),Chosen))return false;
    auto& Pass=W.MagPass;
    Pass={};
    Pass.Was=Old;Pass.OldLayers=W.LoadedLayers;
    Pass.bFromEmpty=W.Charge<=0||!W.bMagazine;
    Pass.bLoan=W.bLoanMagazine;
    Pass.Take=Index;
    Pass.FromCell=Index<0?INDEX_NONE:Grid.Tiles[Index].Cell;
    Pass.Source=Chosen;
    if(PackSource)Pass.PackSource=*PackSource;
    Pass.Stock=Clothes.Pouches;Pass.Layers=Clothes.PocketLayers;
    Pass.NewLayers=PackSource?PackSource->State.Layers:Reuse?W.LoadedLayers:Clothes.LayersAt(Index);
    for(const auto& Tile:Grid.Tiles)Pass.Cells.Add(Tile.Cell);
    const int Rank=Clothes.Rank[Rig];
    if(!PackSource&&IsMag(Old)&&!Pass.bLoan)
        for(int Cell=0;Cell<DeepPockets(Rank);++Cell)
            if(Grid.Fits({Old,Cell})){Pass.SpareCell=Cell;break;}
    auto& P=W.Body->Pose;
    const bool Holding=Pass.SpareCell<0;
    P.ExchangeOld=MagazineStyle(Old);
    P.ExchangeNew=MagazineStyle(Pass.Source);
    P.KeepPoint=Pouch(Rank,Pass.SpareCell,Holding,P.HandSide);
    P.TakePoint=Index<0?P.KeepPoint:Pouch(Rank,Pass.Cells[Index],false,P.HandSide);
    P.BoltPhase=-1.f;
    P.ReloadPhase=Old>=0?0.f:.49f;
    W.Body->bReturningMagazine=false;
    W.Body->WornMagazine=P.ExchangeOld;
    W.Body->IncomingMagazine=P.ExchangeNew;
    W.NextSupply=INDEX_NONE;
    return true;
}

void AFogRun::RestoreSwap(FFogRunner& W)
{
    auto& Pass=W.MagPass;
    if(!Pass.bStored||Pass.bSeated)return;
    // Roll back only slots reserved by this action. Progress in the ammo
    // packets is independent and is never restored from a pre-action copy.
    if(Pass.bDrawn)
    {
        if(Pass.Take>=0)
        {
            const int Held=W.Activity==EFogActivity::PackRounds?W.Pressing.Mag.Kind:Pass.Source;
            const int64 RoundOrder=W.Activity==EFogActivity::PackRounds?W.Pressing.Mag.State.Layers:Pass.NewLayers;
            if(Pass.KeepsOld())
            {
                W.Worn.Pouches[Pass.Take]=Held;W.Worn.SetLayers(Pass.Take,RoundOrder);
                W.Worn.PocketCells[Pass.Take]=Pass.FromCell;
            }
            else
            {
                W.Worn.PocketLayers.SetNumZeroed(W.Worn.Pouches.Num());
                W.Worn.PocketLayers.Insert(RoundOrder,Pass.Take);
                W.Worn.Pouches.Insert(Held,Pass.Take);
                W.Worn.PocketCells.Insert(Pass.FromCell,Pass.Take);
            }
        }
    }
    else if(Pass.bInPouch)W.Worn.RemovePocket(W.Worn.Pouches.Num()-1);
    Mount(W,Pass.Take<0?W.Pressing.Mag.Kind:Pass.Was,Pass.bLoan,
        Pass.Take<0?W.Pressing.Mag.State.Layers:Pass.OldLayers);
    if(Pass.Take<0&&W.Charge)W.CountView={};
    ApplyCargo(W);
}

bool AFogRun::StepSwap(FFogRunner& W,float Phase)
{
    using namespace FogStore;
    auto& Pass=W.MagPass;
    auto& P=W.Body->Pose;
    if(Pass.bFromEmpty)
    {
        // The magazine is visually home at .79. Keep its reservation intact
        // until the closing stroke so cancelling the pull cannot skip it.
        const float Old=P.BoltPhase;
        const float T=1.f-W.ActivityLeft/Pass.RackTime();
        P.BoltPhase=T<0.f?-1.f:FMath::Min(1.f,T);
        const bool Alternate=(W.AudioIndex+W.AudioIndex/RifleSize+W.Id)&1;
        if(Old<.28f&&T>=.28f)SignalCue(W,Alternate?TEXT("rackpull1"):TEXT("rackpull0"),.43f);
        if(Old<.55f&&T>=.55f)SignalCue(W,Alternate?TEXT("rackhome1"):TEXT("rackhome0"),.466f);
        Phase=FMath::Min(Phase,.808f+.085f*FMath::SmoothStep(.0f,.42f,T)+.107f*FMath::SmoothStep(.70f,1.f,T));
    }
    P.ReloadPhase=Phase;
    auto& Clothes=W.Worn;
    if(Pass.PackSource.Kind>=0)
    {
        // Keep both items in their original owners until the seat frame.
        // A cancel, reorder or failed weight check cannot lose either one.
        if(Phase<.90f||Pass.bSeated)return true;
        FString Reason;
        if(W.MountedSupply(Primary)!=Pass.Was||W.LoadedLayers!=Pass.OldLayers||
            !FitsWell(Clothes.GunAt(Primary),Pass.Source)||
            !TradePackMag(W,Pass.PackSource,Pass.Was,Pass.OldLayers,Reason,false))return false;
        Mount(W,Pass.Source,false,Pass.NewLayers);
        Pass.bSeated=true;
        W.CountView={};
        W.Body->Cue(TEXT("links"),.3f);
        ApplyCargo(W);
        return true;
    }
    if(!Pass.bStored&&Phase>=.50f)
    {
        if(W.MountedSupply(Primary)!=Pass.Was||Pass.OldLayers!=W.LoadedLayers||
            Pass.Stock!=Clothes.Pouches||Pass.Layers!=Clothes.PocketLayers)return false;
        const auto Grid=Clothes.PocketGrid();
        if(Grid.Tiles.Num()!=Pass.Cells.Num())return false;
        for(int I=0;I<Pass.Cells.Num();++I)if(Grid.Tiles[I].Cell!=Pass.Cells[I])return false;
        Clothes.PocketCells=Pass.Cells;
        // With no free deep pocket a retention loop carries the old shell
        // until the selected pocket is actually vacant. It adds no storage.
        if(Pass.KeepsOld()&&Pass.SpareCell>=0)
        {
            if(!Clothes.PutPocket(Pass.Was,Pass.SpareCell,Pass.OldLayers))return false;
            Pass.bInPouch=true;
        }
        Mount(W,INDEX_NONE,false);
        Pass.bStored=true;
        if(Pass.Was>=0)W.Body->Cue(TEXT("grip"),.23f);
        ApplyCargo(W);
    }
    if(!Pass.bDrawn&&Phase>=.62f)
    {
        if(Pass.Take>=0&&(!Clothes.Pouches.IsValidIndex(Pass.Take)||
           Clothes.Pouches[Pass.Take]!=Pass.Source||Clothes.LayersAt(Pass.Take)!=Pass.NewLayers||
            Clothes.PocketCells[Pass.Take]!=Pass.FromCell))return false;
        // Occupancy is transferred to the hand here. The old shell either
        // stays where it was stowed or enters the newly vacated pocket.
        if(Pass.bInPouch)Clothes.RemovePocket(Clothes.Pouches.Num()-1);
        if(Pass.Take>=0)
        {
            if(Pass.KeepsOld())
            {
                Clothes.Pouches[Pass.Take]=Pass.Was;Clothes.SetLayers(Pass.Take,Pass.OldLayers);
                Clothes.PocketCells[Pass.Take]=Pass.SpareCell<0?Pass.FromCell:Pass.SpareCell;
            }
            else Clothes.RemovePocket(Pass.Take);
        }
        Pass.bDrawn=true;
        W.Body->Cue(TEXT("grip"),.25f);
        ApplyCargo(W);
    }
    if(Phase>=.90f&&!Pass.bSeated)
    {
        const int New=W.Activity==EFogActivity::PackRounds?W.Pressing.Mag.Kind:Pass.Source;
        if(!Pass.bDrawn||!FitsWell(Clothes.GunAt(Primary),New)||
            (W.Activity==EFogActivity::PackRounds&&Rounds(New)<1))return false;
        Mount(W,New,false,W.Activity==EFogActivity::PackRounds?W.Pressing.Mag.State.Layers:Pass.NewLayers);
        W.CountView={};
        Pass.bSeated=true;
        W.Body->Cue(TEXT("links"),.3f);
        ApplyCargo(W);
    }
    return true;
}
