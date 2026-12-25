#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "FogService.h"
#include "FogDropNote.h"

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
    if(!Bin||!Bin->Readable(W)||Run->Near(W)!=SearchSerial)
    {
        PC->Notice(TEXT("已离开容器，靠近重开。物品未转移"));return true;
    }
    if(W.Layout!=Board.Tiles){PC->Notice(TEXT("背包格位已变，请重新拖动"));return true;}
    const auto Live=Bin->SearchList(Bin->SeenShelf(Run->MailAt(SearchSerial)));
    if(DragSearch>=0&&(!SearchItems.IsValidIndex(DragSearch)||!Live.Contains(SearchItems[DragSearch])))
    {PC->Notice(TEXT("物品已移动，请重新选择。未转移"));return true;}
    const int ToRig=FallenPocketAt(Point);
    if(!Bin->bSearched&&(ToRig>=0||SearchCellAt(Point)>=0))
    {
        if(SearchItems.IsValidIndex(DragSearch))
        {
            const auto& Item=SearchItems[DragSearch];
            if((Item.Cell>=0&&SearchBoard.At(SearchCellAt(Point))==DragSearch)||
                (ToRig>=0&&Item.Cell<=FFogCache::FirstPocket&&
                 Bin->FallenCarrier().PocketGrid().At(ToRig)==FFogCache::FirstPocket-Item.Cell))return true;
        }
        PC->Notice(TEXT("搜索中可先取出，搜完可以放回。"));return true;
    }
    if(ToRig>=0)
    {
        if(DragWear>=0)return true;
        const bool Search=SearchItems.IsValidIndex(DragSearch);
        const FFogTile Unit=Search?SearchItems[DragSearch]:Board.Tiles.IsValidIndex(DragIndex)?
            Board.Tiles[DragIndex]:FFogTile(DragKind,INDEX_NONE,false,DragSpec);
        if(PC->Choice!=Unit.Kind||(Search?PC->SearchPick!=DragSearch:PC->BagPick!=DragIndex||PC->ReservePick!=DragQuick))return true;
        if(Search&&Unit.Cell<=FFogCache::FirstPocket)
        {
            const auto Pockets=Bin->FallenCarrier().PocketGrid();
            if(Pockets.At(ToRig)==FFogCache::FirstPocket-Unit.Cell)return true;
        }
        if(Run->ToFallenPocket(SearchSerial,ToRig,Unit,Search?Live.IndexOfByKey(Unit):INDEX_NONE,DragIndex,DragQuick))PC->PickRow(INDEX_NONE);
        else PC->Notice(TEXT("这个袋位放不下。"));
        return true;
    }
    const int Target=SearchCellAt(Point);
    if(Target>=0)
    {
        const int X=Target%SearchBoard.Width-GrabCell.X,Y=Target/SearchBoard.Width-GrabCell.Y;
        if(X<0||Y<0){PC->Notice(TEXT("容器这里放不下。"));return true;}
        const int Cell=Y*SearchBoard.Width+X;
        if(SearchItems.IsValidIndex(DragSearch))
        {
            const auto& From=SearchItems[DragSearch];
            if(PC->SearchPick!=DragSearch||From.Kind!=PC->Choice)return true;
            const FFogTile Next(From.Kind,Cell,bTurnTile,From.State);
            if(Next!=From&&Run->Reposition(SearchSerial,From,Next))PC->PickRow(INDEX_NONE);
            return true;
        }
        if(DragIndex!=PC->BagPick||DragQuick!=PC->ReservePick||DragWear!=PC->WearPick)return true;
        const FFogTile Next(PC->Choice,Cell,bTurnTile,Board.Tiles.IsValidIndex(DragIndex)?Board.Tiles[DragIndex].State:DragSpec);
        if(Run->ReturnTile(SearchSerial,Next,DragIndex,DragQuick,DragWear))PC->PickRow(INDEX_NONE);
        return true;
    }
    if(DragSearch==INDEX_NONE)return false;
    if(!SearchItems.IsValidIndex(DragSearch)||PC->SearchPick!=DragSearch)return true;
    const auto& From=SearchItems[DragSearch];
    if(From.Kind!=PC->Choice)return true;
    const int Mount=WearSlotAt(Point,From.Kind);
    const bool Wear=Mount!=INDEX_NONE;
    const bool Quick=OverQuick(Point);
    const int Pocket=Quick?W.Worn.PocketAnchor(From.Kind,PocketCellAt(Point)):INDEX_NONE;
    const int Cell=DropAt(Point);
    if(!Wear&&!Quick&&Cell<0)return true;
    const FFogTile Drop(From.Kind,Cell,bTurnTile,From.State);
    const int Before=W.Worn.Pouches.Num();
    if(Run->TakeTile(SearchSerial,From,Cell>=0?&Drop:nullptr,Wear,Quick,Mount,Pocket))
    {
        PC->PickRow(From.Kind);
        if(Quick&&W.Worn.Pouches.Num()==Before+1)
        {
            PC->ReservePick=Before;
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
    const bool FromBox=SearchItems.IsValidIndex(DragSearch);
    FFogTile Piece=FromBox?SearchItems[DragSearch]:
        Board.Tiles.IsValidIndex(DragIndex)?Board.Tiles[DragIndex]:FFogTile(DragKind,0,false,DragSpec);
    if(Piece.Kind<0)return;
    Piece.bTurned=bTurnTile;
    if(RefitDrag(PC,CursorPos,true)||OverQuick(CursorPos)||PackDrag(PC,CursorPos,true))return;
    const bool ToBox=SearchCellAt(CursorPos)!=INDEX_NONE;
    const bool ToBag=CellSide>0&&Over(BoardAt.X,BoardAt.Y,CellSide*Board.Width,
        CellSide*FMath::DivideAndRoundUp(Board.Capacity,Board.Width));
    const auto Dim=FogStore::Shape(Piece.Kind,bTurnTile);
    if(!ToBox&&!ToBag)
    {
        const float D=AtWearSlot(CursorPos,Piece.Kind)||OverQuick(CursorPos)?46.f:62.f;
        Model(FogService::CurrentModel(Piece.Kind,Piece.State),CursorPos.X-D*.5f,CursorPos.Y-D*.5f,D,Piece.State.Seated);
        return;
    }
    const FFogGrid& Grid=ToBox?SearchBoard:Board;
    const auto Base=ToBox?SearchAt:BoardAt;
    const float Side=ToBox?SearchSide:CellSide;
    const auto Local=(CursorPos-Base)/Side;
    const int X=FMath::FloorToInt(Local.X)-GrabCell.X,Y=FMath::FloorToInt(Local.Y)-GrabCell.Y;
    const float A=Base.X+X*Side,B=Base.Y+Y*Side;
    Piece.Cell=X<0||Y<0||X>=Grid.Width?INDEX_NONE:Y*Grid.Width+X;
    const int Skip=ToBox?DragSearch:DragIndex;
    FString Problem;
    if(DragWear==FogStore::Safe||(!ToBox&&DragWear==FogStore::Pack))Problem=TEXT("此处无法放下该装备");
    else if(ToBox&&!FromBox&&Piece.Kind==FogStore::Echo)Problem=TEXT("此物品不能存入容器");
    else if(!ToBox&&FromBox)
    {
        const auto* Bag=W.Body->Pack();
        if(!Bag||!W.bHasPack)Problem=TEXT("需要背包");
        else
        {
            const float Extra=Bag->Kg()+FogStore::Mass(Piece.Kind)+Piece.State.MassDelta()-Bag->MaxKg;
            if(Extra>.0001f)Problem=FogFitNote::Weight(Extra);
        }
    }
    const bool Fits=Problem.IsEmpty()&&Piece.Cell>=0&&Grid.Fits(Piece,Skip);
    const auto Location=Piece;
    const auto Hue=Fits?Moss:Alert;
    Piece.Cell=0;
    DrawTile(Piece,Grid.Width,A,B,Side,false,false,true);
    Panel(A+1,B+1,Side*Dim.X-2,Side*Dim.Y-2,Opacity(Hue,Fits?.19f:.43f));
    Panel(A,B,Dim.X*Side,3,Hue);
    FogDrop::Tile(*this,CursorPos,Grid,Location,Skip,Fits,ToBox?TEXT("容器"):TEXT("背包"),Problem);
}
