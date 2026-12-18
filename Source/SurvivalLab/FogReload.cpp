#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"

namespace
{
    // Origin is the chest joint at z=126.4 in Trail/rest.json. Pocket spacing
    // comes from trail_harness.pocket and trail_layers.organizer.
    FVector Pouch(int Rank,int Cell,bool Retainer,float Side)
    {
        if(!Rank)return FVector(12.6,-Side*(Retainer?19.:13.),Retainer?-27.:-23.);
        if(Retainer)return FVector(14.8,-Side*16.4,-6.);
        const float Across=Rank==1?(Cell-1)*8.54f:((Cell-(FogStore::DeepPockets(Rank)-1)*.5f)*6.64f);
        return FVector(19.1-.018*Across*Across,Across,Rank==3?-4.9:-1.6);
    }

    void Mount(FFogRunner& W,int KindId,bool Loan,int64 RoundOrder=0)
    {
        W.bMagazine=FogStore::IsMag(KindId);
        W.bLoanMagazine=W.bMagazine&&Loan;
        W.Charge=FogStore::Rounds(KindId);
        W.ActiveCapacity=FogStore::ClipSize(KindId);
        W.LoadedType=FogStore::Family(KindId);W.LoadedLayers=RoundOrder;
    }
}

bool AFogRun::PrepareSwap(FFogRunner& W,int Index)
{
    using namespace FogStore;
    auto& Clothes=W.Worn;
    const auto Grid=Clothes.PocketGrid();
    if(!W.Body.IsValid()||Grid.Tiles.Num()!=Clothes.Pouches.Num())return false;
    const int Old=W.MountedSupply(Primary);
    const bool Reuse=Index==INDEX_NONE;
    if(Reuse&&(!IsMag(Old)||W.bLoanMagazine))return false;
    if(!Reuse&&(!Grid.Tiles.IsValidIndex(Index)||!IsMag(Grid.Tiles[Index].Kind)))return false;
    auto& Pass=W.MagPass;
    Pass={};
    Pass.Was=Old;Pass.OldLayers=W.LoadedLayers;
    Pass.bFromEmpty=W.Charge<=0||!W.bMagazine;
    Pass.bLoan=W.bLoanMagazine;
    Pass.Take=Index;
    Pass.FromCell=Reuse?INDEX_NONE:Grid.Tiles[Index].Cell;
    Pass.Source=Reuse?Old:Grid.Tiles[Index].Kind;
    Pass.Stock=Clothes.Pouches;Pass.Layers=Clothes.PocketLayers;
    Pass.NewLayers=Reuse?W.LoadedLayers:Clothes.LayersAt(Index);
    for(const auto& Tile:Grid.Tiles)Pass.Cells.Add(Tile.Cell);
    const int Rank=Clothes.Rank[Rig];
    if(IsMag(Old)&&!Pass.bLoan)
        for(int Cell=0;Cell<DeepPockets(Rank);++Cell)
            if(Grid.Fits({Old,Cell})){Pass.SpareCell=Cell;break;}
    auto& P=W.Body->Pose;
    const bool Holding=Pass.SpareCell<0;
    P.ExchangeOld=MagazineStyle(Old);
    P.ExchangeNew=MagazineStyle(Pass.Source);
    P.KeepPoint=Pouch(Rank,Pass.SpareCell,Holding,P.HandSide);
    P.TakePoint=Reuse?P.KeepPoint:Pouch(Rank,Pass.Cells[Index],false,P.HandSide);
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
        if(!Pass.bDrawn||!IsMag(New)||Rounds(New)<1)return false;
        Mount(W,New,false,W.Activity==EFogActivity::PackRounds?W.Pressing.Mag.State.Layers:Pass.NewLayers);
        W.CountView={};
        Pass.bSeated=true;
        W.Body->Cue(TEXT("links"),.3f);
        ApplyCargo(W);
    }
    return true;
}
