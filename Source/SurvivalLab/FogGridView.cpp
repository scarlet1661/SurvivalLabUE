#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"

int32 ARidgeHUD::DropAt(FVector2D Point)const
{
    if(CellSide<1)return INDEX_NONE;
    const auto GridPoint=(Point-BoardAt)/CellSide;
    const int Col=FMath::FloorToInt(GridPoint.X)-GrabCell.X;
    const int Row=FMath::FloorToInt(GridPoint.Y)-GrabCell.Y;
    return Col<0||Col>=Board.Width||Row<0||Row*Board.Width+Col>=Board.Capacity?INDEX_NONE:Row*Board.Width+Col;
}
bool ARidgeHUD::BeginDrag(ARidgeController* PC,FVector2D Point)
{
    if(CellSide<1||PC->Page!=BoardPage)return false;
    GrabCell=FIntPoint::ZeroValue;
    const int Cell=DropAt(Point);
    const int Item=Board.At(Cell);
    if(!Board.Tiles.IsValidIndex(Item))return false;
    const auto& T=Board.Tiles[Item];
    if(PC->Page==EFogPage::Warehouse)PC->PickRow(Item);
    else
    {
        PC->BagPick=Item;PC->ReservePick=INDEX_NONE;
        PC->Choice=T.Kind;
    }
    DragIndex=Item;bTurnTile=T.bTurned;
    GrabCell=FIntPoint(Cell%Board.Width-T.Cell%Board.Width,Cell/Board.Width-T.Cell/Board.Width);
    return true;
}
bool ARidgeHUD::AtWearSlot(FVector2D Point,int32 Kind)const
{
    if((BoardPage!=EFogPage::Inventory&&BoardPage!=EFogPage::Transfer)||!FogStore::IsGear(Kind))return false;
    for(const auto& B:Buttons)
    {
        if(B.Key!=EKeys::BackSpace||B.Index!=FogStore::SlotOf(Kind))continue;
        const auto D=Point-B.P;
        return D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y;
    }
    return false;
}
void ARidgeHUD::ReleaseDrag(ARidgeController* PC,FVector2D Point)
{
    const int Item=DragIndex;
    CancelDrag();
    if(!PC||BoardPage!=PC->Page||!Board.Tiles.IsValidIndex(Item))return;
    const int What=Board.Tiles[Item].Kind;
    if(AtWearSlot(Point,What))
    {
        auto* Run=PC->Fog();
        if(Run&&Run->bReady&&!Run->R().bEnded&&Run->Player().Layout==Board.Tiles&&Run->ChangeWear(What))
            PC->PickRow(0);
        return;
    }
    int At=DropAt(Point);
    if(Board.Tiles[Item].Cell==At&&Board.Tiles[Item].bTurned==bTurnTile)return;
    auto Candidate=Board;
    if(!Candidate.Move(Item,At,bTurnTile))
    {
        if(BoardPage==EFogPage::Warehouse)PC->Voyage()->Report=TEXT("放不下，已保留原位。");
        else PC->Notice(TEXT("放不下，已保留原位。"));
        return;
    }
    if(BoardPage==EFogPage::Warehouse)
    {
        auto* V=PC->Voyage();
        if(!V||V->Suspended()||V->Ledger.Shelves!=Board.Tiles)return;
        auto Next=V->Ledger;Next.Shelves=Candidate.Tiles;
        if(!V->Commit(Next))return;
        V->Report=TEXT("位置已保存。");
    }
    else
    {
        auto* Run=PC->Fog();
        if(!Run||!Run->bReady||Run->R().bEnded||Run->Player().Layout!=Board.Tiles)return;
        Run->Player().Layout=Candidate.Tiles;
    }
    Board=MoveTemp(Candidate);
    if(PC->Runner())PC->Runner()->Cue(TEXT("place"),.19f);
}

void ARidgeHUD::DrawTile(const FFogTile& T,int Cols,float X,float Y,float Side,bool Marked,bool Hover,bool Moving)
{
    using namespace FogStyle;
    const auto Size=FogStore::Shape(T.Kind,T.bTurned);
    const float A=X+(T.Cell%Cols)*Side+1.5f,B=Y+(T.Cell/Cols)*Side+1.5f;
    const float W=Side*Size.X-3,H=Side*Size.Y-3;
    const bool Gear=FogStore::IsGear(T.Kind);
    const bool Stock=FogStore::IsMag(T.Kind)||FogStore::IsBox(T.Kind);
    const auto Hue=Marked?Warm:Gear?FogStore::GradeOf(T.Kind)>1?Steel:Ash:
        Stock?Brass:T.Kind>=FogStore::Owned?Moss:T.Kind>=6?Brass:Ash;
    Panel(A,B,W,H,Marked?SelectedInk:Hover||Moving?TabFill:SteelPlate);
    Panel(A,B,W,2,Hue);
    if(Marked||Hover||Moving)
    {
        Panel(A,B,1.5,H,Hue);Panel(A+W-1.5f,B,1.5,H,Hue);Panel(A,B+H-1.5,W,1.5,Hue);
    }
    float D=FMath::Min(W,H)-2;
    const float Shift=H>W*1.25f?6.f:0.f;
    Model(FogStore::Model(T.Kind),A+(W-D)*.5f,B+(H-D)*.5f-Shift,D);
    const int SizePx=Side<41?12:14;
    if(Stock||Gear)
    {
        const auto S=Stock?LexToString(FogStore::Rounds(T.Kind)):FString::ChrN(FogStore::GradeOf(T.Kind),'I');
        const float Bar=FMath::Min(W,Side<41?21.f:29.f);
        Panel(A+W-Bar,B+H-16,Bar,16,Veil);
        Type(S,A+W-Bar+1,B+H-8,Bar-2,SizePx,Stock?Ivory:Warm,Dial,.5f);
    }
    if((W>94&&H>60)||(W>88&&H>=37&&!Stock))
    {
        Type(FogStore::Label(T.Kind),A+5,B+H-11,W-(Gear?36:10),14,Paper,Body);
    }
}
void ARidgeHUD::DrawGrid(ARidgeController* PC,const FFogGrid& Grid,float X,float Y,float Side,int Chosen,
                         FLinearColor Tint,bool Interactive)
{
    using namespace FogStyle;
    if(Interactive)
    {
        if(BoardPage!=PC->Page||Board.Tiles!=Grid.Tiles||Board.Capacity!=Grid.Capacity)CancelDrag();
        Board=Grid;BoardAt=FVector2D(X,Y);CellSide=Side;BoardPage=PC->Page;
    }
    const int Rows=(Grid.Capacity+Grid.Width-1)/Grid.Width;
    Panel(X-1,Y-1,Side*Grid.Width+2,Side*Rows+2,Opacity(Tint,.22f));
    for(int I=0;I<Rows*Grid.Width;++I)
    {
        float U=X+I%Grid.Width*Side,V=Y+I/Grid.Width*Side;
        bool Locked=I>=Grid.Capacity;
        Panel(U,V,Side-1,Side-1,Locked?Carbon:Shade);
        if(Locked)Ink(U+8,V+Side-8,U+Side-8,V+8,Rule);
    }
    int Hot=-1;
    if(Interactive)
    {
        const auto Rel=(CursorPos-BoardAt)/Side;
        if(Rel.X>=0&&Rel.X<Grid.Width&&Rel.Y>=0&&Rel.Y<Rows)
            Hot=Grid.At(int(Rel.X)+Grid.Width*int(Rel.Y));
    }
    for(int I=0;I<Grid.Tiles.Num();++I)
    {
        if(Interactive&&I==DragIndex)continue;
        DrawTile(Grid.Tiles[I],Grid.Width,X,Y,Side,I==Chosen,I==Hot,false);
    }
    if(Interactive&&Grid.Tiles.IsValidIndex(DragIndex))
    {
        auto T=Grid.Tiles[DragIndex];T.Cell=DropAt(CursorPos);T.bTurned=bTurnTile;
        const auto Dim=FogStore::Shape(T.Kind,T.bTurned);
        if(AtWearSlot(CursorPos,T.Kind))
        {
            Model(FogStore::Model(T.Kind),CursorPos.X-26,CursorPos.Y-26,52);
            return;
        }
        const bool Fits=Grid.Fits(T,DragIndex);
        const float U=FMath::GridSnap(float(CursorPos.X-X-.5*Side),Side)+X-GrabCell.X*Side;
        const float V=FMath::GridSnap(float(CursorPos.Y-Y-.5*Side),Side)+Y-GrabCell.Y*Side;
        T.Cell=0;
        DrawTile(T,Grid.Width,U,V,Side,false,false,true);
        Panel(U+1,V+1,Side*Dim.X-2,Side*Dim.Y-2,Opacity(Fits?Moss:Alert,Fits?.19f:.42f));
        Panel(U,V,Dim.X*Side,3,Fits?Moss:Alert);
    }
}
