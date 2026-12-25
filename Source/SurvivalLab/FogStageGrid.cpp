#include "RidgeController.h"
#include "FogAmounts.h"
#include "RidgeCharacter.h"
#include "FogCareer.h"
#include "FogService.h"
#include "FogDropNote.h"

int32 ARidgeHUD::StagedCell(FVector2D P)const
{
    if(StagedSide<=0)return INDEX_NONE;
    const auto Grid=(P-StagedAt)/StagedSide;
    const int Col=FMath::FloorToInt(Grid.X)-GrabCell.X,Row=FMath::FloorToInt(Grid.Y)-GrabCell.Y;
    if(Col<0||Col>=StagedBag.Width||Row<0||Row*StagedBag.Width+Col>=StagedBag.Capacity)return INDEX_NONE;
    return Row*StagedBag.Width+Col;
}

void ARidgeHUD::StageGrid(ARidgeController* PC,float X,float Y,float Span)
{
    using namespace FogStyle;
    using namespace FogStore;
    const auto* V=PC->Voyage();
    const auto& Fit=V->Selected;
    const int Level=Fit.Rank[Pack];
    const int Capacity=V->Ledger.BagSpace(Level);
    if(StagedBag.Tiles!=Fit.Packed||StagedBag.Capacity!=Capacity)
    {
        if(DragPacked>=0)CancelDrag();
        StagedBag=FFogGrid(BagWidth,Capacity);
        if(!ensure(StagedBag.Restore(Fit.Packed)))return;
    }
    StagedSide=ShelfCell;
    StagedAt={X+(Span-BagWidth*StagedSide)*.5f,Y+137};
    Glyph(Icon::Bag,X,Y+95,21,Moss);
    Type(FogStore::Label(Kind(Pack,Level)),X+30,Y+106,111,18,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格"),StagedBag.Used(),Capacity),X+Span-85,Y+106,85,16,Ash,Body,1);
    Meter(X,Y+125,Span,2,float(StagedBag.Used())/Capacity,Moss);
    DrawGrid(PC,StagedBag,StagedAt.X,StagedAt.Y,StagedSide,PC->BagPick,Steel,false,PackSize(Level));
    const float B=StagedAt.Y+StagedSide*((Capacity+BagWidth-1)/BagWidth)+16;
    const int Pick=PC->BagPick;
    const bool InBag=StagedBag.Tiles.IsValidIndex(Pick);
    Type(InBag?FogStore::Label(StagedBag.Tiles[Pick].Kind):TEXT("包内负重"),X,B,117,15,InBag?Warm:Ash);
    Type(FogAmount::Load(Fit.PackedKg(),V->Ledger.BagKg(Level)),X+118,B,Span-118,15,Paper,Body,1);
    if(Capacity<=30)
        Type(InBag?TEXT("右键操作    /    Del  卸回"):TEXT("Ctrl  点击收纳    /    Alt  穿戴"),X,B+25,Span,14,Ash);
}

// The shelves, the ready pockets and the deployment bag share a single item
// ledger. Always compare with the view the player actually grabbed from.
bool ARidgeHUD::StageDrag(ARidgeController* PC,FVector2D Point,bool Preview)
{
    using namespace FogStyle;
    using namespace FogStore;
    if(!PC||!PC->AtFittingDesk()||StagedSide<=0||BoardPage!=PC->Page)return false;
    const int Cell=StagedCell(Point);
    const auto Local=(Point-StagedAt)/StagedSide;
    const bool OverBag=Local.X>=0&&Local.X<StagedBag.Width&&Local.Y>=0&&
        Local.Y<(StagedBag.Capacity+StagedBag.Width-1)/StagedBag.Width;
    if(!OverBag&&DragPacked<0)return false;
    if(!OverBag&&DragPacked>=0&&IsMag(DragKind)&&
        (WearSlotAt(Point,Kind(Primary,1))>=0||WearSlotAt(Point,Sidearms)>=0))return false;
    auto* V=PC->Voyage();
    if(!V||V->Suspended()||V->DeskPack.Goal||V->LockerItems()!=Board.Tiles||V->Selected.Packed!=StagedBag.Tiles)return true;
    const auto& Fit=V->Selected;
    const bool Origin=DragPacked>=0;
    const bool Ready=DragQuick>=0;
    if(Origin&&(!Fit.Packed.IsValidIndex(DragPacked)||PC->BagPick!=DragPacked))return true;
    if(Ready&&(!Fit.Pouches.IsValidIndex(DragQuick)||PC->ReservePick!=DragQuick||Fit.Pouches[DragQuick]!=DragKind||
        !(FFogSpec::Magazine(Fit.LayersAt(DragQuick))==DragSpec)))return true;
    if(!Origin&&!Ready&&!Board.Tiles.IsValidIndex(DragIndex))return false;
    const auto T=Origin?Fit.Packed[DragPacked]:Ready?FFogTile(DragKind,INDEX_NONE,false,DragSpec):Board.Tiles[DragIndex];
    const int Shelf=Origin||Ready?INDEX_NONE:V->Ledger.Shelves.IndexOfByKey(T);
    if(!Origin&&!Ready&&(Shelf<0||PC->Choice!=Shelf))return true;
    const int Target=DropAt(Point),Pocket=PocketCellAt(Point),Mount=WearSlotAt(Point,T.Kind);
    const FFogTile Drop(T.Kind,OverBag?Cell:Target,bTurnTile,T.State);
    if(Preview)
    {
        if(!OverBag&&(Pocket>=0||Mount>=0))return true;
        const auto& Grid=OverBag?StagedBag:Board;
        const auto At=OverBag?StagedAt:BoardAt;
        const float Side=OverBag?StagedSide:CellSide;
        if(Side<=0||Point.X<0)return true;
        const auto Dim=Shape(T.Kind,bTurnTile);
        const float U=At.X+(FMath::FloorToInt((Point.X-At.X)/Side)-GrabCell.X)*Side;
        const float B=At.Y+(FMath::FloorToInt((Point.Y-At.Y)/Side)-GrabCell.Y)*Side;
        FString Problem;
        if(T.Kind<Gear||T.Kind>=Owned)Problem=TEXT("该物品不能随身携带");
        bool Fits=Problem.IsEmpty()&&Drop.Cell>=0&&Grid.Fits(Drop,OverBag?DragPacked:INDEX_NONE);
        if(Fits&&OverBag&&!Origin)
        {
            auto Trial=Fit;Trial.Packed.Add(Drop);
            const float Extra=Trial.PackedKg()-V->Ledger.BagKg(Fit.Rank[Pack]);
            Fits=Extra<=.0001f;
            if(!Fits)Problem=FogFitNote::Weight(Extra);
        }
        DrawTile(FFogTile(T.Kind,0,bTurnTile,T.State),Grid.Width,U,B,Side,false,false,true);
        Panel(U+1,B+1,Side*Dim.X-2,Side*Dim.Y-2,Opacity(Fits?Moss:Alert,Fits?.19f:.42f));
        Panel(U,B,Dim.X*Side,3,Fits?Moss:Alert);
        if(OverBag||Target>=0)FogDrop::Tile(*this,Point,Grid,Drop,OverBag?DragPacked:INDEX_NONE,Fits,
            OverBag?TEXT("背包"):TEXT("储物柜"),Problem);
        return true;
    }
    const int Before=Fit.Appearance();
    if(OverBag)
    {
        if(Cell<0){V->Report=TEXT("物品超出背包边界。");return true;}
        if(Origin)
        {
            if(T==Drop||!V->MovePacked(DragPacked,Cell,bTurnTile))return true;
        }
        else if(!V->PackPiece(Ready?DragQuick:Shelf,Cell,bTurnTile,Ready))return true;
        PC->FocusFitting(false);PC->PickRow(Pack);
        PC->BagPick=Fit.Packed.IndexOfByKey(Drop);
    }
    else if(Pocket>=0)
    {
        const int Anchor=Fit.PocketAnchor(T.Kind,Pocket);
        if(Anchor<0||!V->MovePacked(DragPacked,Anchor,false,true))return true;
        PC->PickRow(Rig);
        PC->ReservePick=Fit.PocketGrid().At(Anchor);
    }
    else if(Mount>=0)
    {
        if(!V->WearPacked(DragPacked,Mount))return true;
        PC->PickRow(Mount);
    }
    else
    {
        if(Target<0||!V->StowQuick(DragPacked,Drop,true))return true;
        PC->FocusFitting(true);PC->PickRow(V->Ledger.Shelves.IndexOfByKey(Drop));
    }
    PC->SyncFitting();
    if(auto* Ch=PC->Runner())
    {
        if(Before!=Fit.Appearance())Ch->GearCue(Before);
        else Ch->ItemCue(T.Kind,true);
    }
    return true;
}
