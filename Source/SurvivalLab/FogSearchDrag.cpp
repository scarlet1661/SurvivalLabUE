#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "FogService.h"

int32 ARidgeHUD::SearchCellAt(FVector2D Point)const
{
    if(SearchSide<1||BoardPage!=EFogPage::Transfer)return INDEX_NONE;
    const auto Delta=(Point-SearchAt)/SearchSide;
    if(Delta.X<0||Delta.X>=SearchBoard.Width||Delta.Y<0||Delta.Y>=SearchBoard.Capacity)return INDEX_NONE;
    const int Cell=int(Delta.Y)*SearchBoard.Width+int(Delta.X);
    return Cell<SearchBoard.Capacity?Cell:INDEX_NONE;
}

bool ARidgeHUD::ReleaseSearch(ARidgeController* PC,FVector2D Point)
{
    using namespace FogStore;
    auto* Run=PC->Fog();
    if(BoardPage!=PC->Page||!Run||!Run->bReady||Run->R().bEnded||SearchSerial<0||SearchSerial!=PC->SearchId)return true;
    auto& W=Run->Player();
    auto* Bin=Run->R().Cache(SearchSerial);
    if(!Bin||Run->Near(W)!=SearchSerial||W.Layout!=Board.Tiles||
        Bin->Shelf(Run->MailAt(SearchSerial)).Tiles!=SearchBoard.Tiles)
    {
        PC->Notice(TEXT("物品已移动，请重新选择。"));return true;
    }
    const int Target=SearchCellAt(Point);
    if(Target>=0)
    {
        const int X=Target%SearchBoard.Width-GrabCell.X,Y=Target/SearchBoard.Width-GrabCell.Y;
        if(X<0||Y<0){PC->Notice(TEXT("容器这里放不下。"));return true;}
        const int Cell=Y*SearchBoard.Width+X;
        if(SearchBoard.Tiles.IsValidIndex(DragSearch))
        {
            const auto& From=SearchBoard.Tiles[DragSearch];
            if(PC->SearchPick!=DragSearch||From.Kind!=PC->Choice)return true;
            const FFogTile Next(From.Kind,Cell,bTurnTile,From.State);
            if(Next!=From)Run->Reposition(SearchSerial,From,Next);
            return true;
        }
        if(DragIndex!=PC->BagPick||DragQuick!=PC->ReservePick||DragWear!=PC->WearPick)return true;
        const FFogTile Next(PC->Choice,Cell,bTurnTile,Board.Tiles.IsValidIndex(DragIndex)?Board.Tiles[DragIndex].State:DragSpec);
        if(Run->ReturnTile(SearchSerial,Next,DragIndex,DragQuick,DragWear))PC->PickRow(INDEX_NONE);
        return true;
    }
    if(DragSearch==INDEX_NONE)return false;
    if(!SearchBoard.Tiles.IsValidIndex(DragSearch)||PC->SearchPick!=DragSearch)return true;
    const auto& From=SearchBoard.Tiles[DragSearch];
    if(From.Kind!=PC->Choice)return true;
    const int Mount=WearSlotAt(Point,From.Kind);
    const bool Wear=Mount!=INDEX_NONE;
    const bool Quick=OverQuick(Point);
    const int Cell=DropAt(Point);
    if(!Wear&&!Quick&&Cell<0)return true;
    const FFogTile Drop(From.Kind,Cell,bTurnTile,From.State);
    const int Before=W.Worn.Pouches.Num();
    if(Run->TakeTile(SearchSerial,From,Cell>=0?&Drop:nullptr,Wear,Quick,Mount))
    {
        PC->PickRow(From.Kind);
        if(Quick&&W.Worn.Pouches.Num()==Before+1)
        {
            int At=Before;
            for(const auto& B:Buttons)if(B.Key==EKeys::F7&&Point.X<B.P.X+B.Size.X+2)
            {if(Run->ReorderReserve(Before,B.Index))At=B.Index;break;}
            PC->ReservePick=At;
        }
        else if(Cell>=0)PC->BagPick=W.Layout.IndexOfByKey(Drop);
        else if(Wear)PC->WearPick=Mount==OtherPrimary&&!W.Worn.Rank[OtherPrimary]?Primary:Mount;
    }
    return true;
}

// The cursor stays on the same material cell when the two grids have
// different densities. Their capacities are independent, as are their scales.
void ARidgeHUD::DrawSearchDrag(ARidgeController* PC)
{
    using namespace FogStyle;
    if(!Dragging()||BoardPage!=EFogPage::Transfer)return;
    auto* Run=PC->Fog();if(!Run||!Run->bReady)return;
    const auto& W=Run->Player();
    const bool FromBox=SearchBoard.Tiles.IsValidIndex(DragSearch);
    FFogTile Piece=FromBox?SearchBoard.Tiles[DragSearch]:
        Board.Tiles.IsValidIndex(DragIndex)?Board.Tiles[DragIndex]:FFogTile(DragKind,0,false,DragSpec);
    if(Piece.Kind<0)return;
    Piece.bTurned=bTurnTile;
    const bool ToBox=SearchCellAt(CursorPos)!=INDEX_NONE;
    const bool ToBag=CellSide>0&&Over(BoardAt.X,BoardAt.Y,CellSide*Board.Width,
        CellSide*FMath::DivideAndRoundUp(Board.Capacity,Board.Width));
    const auto Dim=FogStore::Shape(Piece.Kind,bTurnTile);
    if(!ToBox&&!ToBag)
    {
        const float D=AtWearSlot(CursorPos,Piece.Kind)||OverQuick(CursorPos)?46.f:62.f;
        Model(FogService::CurrentModel(Piece.Kind,Piece.State),CursorPos.X-D*.5f,CursorPos.Y-D*.5f,D);
        return;
    }
    const FFogGrid& Grid=ToBox?SearchBoard:Board;
    const auto Base=ToBox?SearchAt:BoardAt;
    const float Side=ToBox?SearchSide:CellSide;
    const auto Local=(CursorPos-Base)/Side;
    const int X=FMath::FloorToInt(Local.X)-GrabCell.X,Y=FMath::FloorToInt(Local.Y)-GrabCell.Y;
    const float A=Base.X+X*Side,B=Base.Y+Y*Side;
    Piece.Cell=Y*Grid.Width+X;
    int Skip=ToBox?DragSearch:DragIndex;
    if(!ToBox&&DragWear==FogStore::Primary)
        Skip=Grid.Tiles.IndexOfByPredicate([](const auto& T){return T.Kind==FogStore::Belt;});
    bool Fits=X>=0&&Y>=0&&Grid.Fits(Piece,Skip)&&DragWear!=FogStore::Safe;
    if(ToBox&&!FromBox)
        Fits&=Piece.Kind!=FogStore::Belt&&Piece.Kind!=FogStore::Echo;
    else if(!ToBox&&FromBox)
    {
        const auto* Bag=W.Body->Pack();
        Fits&=Bag->Kg()+FogStore::Mass(Piece.Kind)+Piece.State.MassDelta()<=Bag->MaxKg+.0001f;
    }
    else if(!ToBox&&DragWear==FogStore::Pack)Fits=false;
    const auto Hue=Fits?Moss:Alert;
    Piece.Cell=0;
    DrawTile(Piece,Grid.Width,A,B,Side,false,false,true);
    Panel(A+1,B+1,Side*Dim.X-2,Side*Dim.Y-2,Opacity(Hue,Fits?.19f:.43f));
    Panel(A,B,Dim.X*Side,3,Hue);
}
