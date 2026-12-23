#include "FogService.h"
#include "RidgeController.h"
#include "FogCareer.h"
#include "FogWorkshop.h"
#include "FogCabinStores.h"

bool ARidgeHUD::ScrollShelf(ARidgeController* PC,FKey K)
{
    const bool Leaf=K==EKeys::PageUp||K==EKeys::PageDown;
    if(!Leaf&&K!=EKeys::MouseScrollUp&&K!=EKeys::MouseScrollDown)return false;
    if(!Leaf&&!Over(ShelfAt.X,ShelfAt.Y,ShelfSpan,ShelfPage*ShelfCell))return false;
    const int Sign=K==EKeys::PageUp||K==EKeys::MouseScrollUp?-1:1;
    const int Lines=PC->Voyage()->Ledger.Capacity()/FogStore::DepotWidth;
    PC->ShelfTop=FMath::Clamp(PC->ShelfTop+Sign*(Leaf?ShelfPage:3),0,Lines-ShelfPage);
    LastRifleClick=-10.;
    return true;
}

// The viewport moves over the real grid. Keep all cells for collision,
// drag offsets, exact mixed magazines and multi-row pieces across an edge.
void ARidgeHUD::DrawShelf(ARidgeController* PC,const FFogGrid& Grid,float X,float Y,int Row,bool Interactive)
{
    using namespace FogStyle;
    const auto& L=PC->Voyage()->Ledger;
    const int Lines=Grid.Capacity/Grid.Width;
    const int First=PC->ShelfTop=FMath::Clamp(PC->ShelfTop,0,Lines-ShelfPage);
    ShelfAt=FVector2D(X,Y);
    const float Tall=ShelfPage*ShelfCell;
    DrawGrid(PC,Grid,X,Y,ShelfCell,Row,Steel,Interactive,INDEX_NONE,First,ShelfPage);
    Panel(X+ShelfSpan+4,Y,3,Tall,Rule);
    Panel(X+ShelfSpan+4,Y+Tall*First/Lines,3,Tall*ShelfPage/Lines,Brass);
    const int Safe=L.ReadyRows()-First;
    if(Safe>0&&Safe<=ShelfPage)Panel(X,Y+Safe*ShelfCell-1,ShelfSpan,1.5f,Moss);
    if(Interactive&&!PC->Voyage()->DeskPack.Goal)for(int I=0;I<Grid.Tiles.Num();++I)
    {
        const auto& T=Grid.Tiles[I];
        if(I==DragIndex||!CabinStock::AtRisk(L,T))continue;
        const int FirstTileRow=T.Cell/Grid.Width-First;
        const int Bottom=FMath::Min(ShelfPage,FirstTileRow+FogStore::Shape(T.Kind,T.bTurned).Y);
        const int RowStart=FMath::Max(0,FirstTileRow);
        if(Bottom>RowStart)Panel(X+(T.Cell%Grid.Width)*ShelfCell+1,Y+RowStart*ShelfCell+1,3,(Bottom-RowStart)*ShelfCell-2,Alert);
    }
    Type(FString::Printf(TEXT("%02d – %02d / %d 行"),First+1,First+ShelfPage,Lines),X,Y+Tall+15,120,14,Paper,Heavy);
    Type(FString::Printf(TEXT("前 %d 行免检"),L.ReadyRows()),X+121,Y+Tall+15,104,14,Moss,Body,.5f);
    Type(TEXT("滚轮  /  PgUp  PgDn"),X+225,Y+Tall+15,135,14,Ash,Body,1);
}

void ARidgeHUD::Stockroom(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const bool Stock=PC->Page==EFogPage::Warehouse;
    const float X=Width*.5f-648+936,Y=(Height-768)*.5f;
    constexpr float Span=ShelfSpan;
    FFogGrid Grid(FogStore::DepotWidth,L.Capacity());
    if(!ensure(Grid.Restore(V->LockerItems())))return;
    const int Used=Grid.Used();
    const int Row=Stock&&L.Shelves.IsValidIndex(PC->Choice)?Grid.Tiles.IndexOfByKey(L.Shelves[PC->Choice]):INDEX_NONE;
    const bool Waiting=L.Waiting()>0;
    const bool Overflow=Stock&&Waiting&&PC->Choice==L.Shelves.Num();
    Wash(X,Y+86,Span,36,Opacity(Stock?SelectedInk:ChannelBlue,.5f),Ghost);
    Glyph(Icon::Crate,X,Y+93,22,Stock?Brass:Ash);
    Type(TEXT("储物柜"),X+32,Y+104,112,21,Ivory,Heavy);
    if(Waiting)
    {
        Box(X+143,Y+87,110,35,FString::Printf(TEXT("待入库 %d"),L.Waiting()),EKeys::F9,true);
        Buttons.Last().Index=L.Shelves.Num();
    }
    else Type(FString::Printf(TEXT("等级 %d"),L.Tier+1),X+147,Y+105,91,15,Ash);
    Type(FString::Printf(TEXT("%d / %d 格"),Used,Grid.Capacity),X+249,Y+105,Span-249,18,Used==Grid.Capacity?Warm:Ivory,Heavy,1);
    Meter(X,Y+126,Span,4,float(Used)/Grid.Capacity,Used==Grid.Capacity?Brass:SeaGlass);
    DrawShelf(PC,Grid,X,Y+136,Row,true);

    const auto* Tile=Grid.Tiles.IsValidIndex(Row)?&Grid.Tiles[Row]:nullptr;
    const int Slot=PC->Choice==FogStore::SideSlot?FogStore::SideSlot:FMath::Clamp(PC->Choice,0,FogStore::Slots-1);
    const int Mount=PC->bEditOther&&Slot==0?FogStore::OtherPrimary:Slot;
    const int Tier=V->Selected.Rank[Mount];
    const int Id=Tile?Tile->Kind:Overflow?L.OverflowKind():!Stock&&Tier>0?FogStore::Kind(Mount,Tier):INDEX_NONE;
    const float Start=Y+167+ShelfPage*ShelfCell;
    const float End=Y+697;
    const float Room=End-Start;
    if(V->DeskPack.Goal)
    {
        const float High=FMath::Min(110.f,Y+741-Start);
        PackingBar(V->DeskPack,V->DeskElapsed/V->DeskPack.Duration(),X,Start,Span,High);
        return;
    }
    const bool Large=Room>=94;
    const float CaptionY=Start+FMath::Min(17.f,Room*.23f);
    if(Id>=0)
    {
        const auto State=Tile?Tile->State:Overflow?L.OverflowPiece(Id):V->Selected.Details[Mount];
        const bool Rifle=FogStore::IsGear(Id)&&FogStore::SlotOf(Id)==FogStore::Primary&&!Overflow;
        const bool Short=FogStore::IsSidearm(Id)&&!Overflow;
        const int Fitted=Rifle||Short?(Tile?State.Seated:V->Selected.Attached(Mount)):INDEX_NONE;
        const auto Dim=FogStore::Shape(Id,Tile&&Tile->bTurned);
        const bool InMenu=Tile&&ItemMenu.Place==EFogItemPlace::Locker&&ItemMenu.Expanded&&*Tile==ItemMenu.Tile;
        const bool Section=FogStore::IsMag(Id)&&Room>48&&!InMenu;
        const float Pad=Section?FMath::Min(Span*.38f,Room*1.54f):Large?86:0;
        if(Section)AmmoTrack(Id,State,X,Start+5,Pad-8,FMath::Min(Room-9,65.f));
        else if(Large&&FogStore::IsBox(Id))RoundDetail(FogStore::Family(Id),X,Start,80,68);
        else if(Large)Model(FogService::CurrentModel(Id,State),X,Start,80);
        Type(FogStore::Label(Id),X+Pad,CaptionY,Span-Pad-116,Section?15:17,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Dim.X,Dim.Y,FogStore::Mass(Id)+State.MassDelta()+(Fitted>=0&&State.Seated<0?FogStore::Mass(Fitted):0.f)),
            X+Span-122,CaptionY,122,15,Paper,Body,1);
        FString Effect=FogStore::Status(Id,State);
        if(Rifle||Short)
        {
            const FString Load=Fitted>=0?FString::Printf(TEXT("弹匣  %d / %d"),FogStore::Rounds(Fitted),FogStore::ClipSize(Fitted)):FString(TEXT("未装弹匣"));
            Effect=Short?Load+TEXT("    /    单发"):Load+TEXT("    /    ")+FogStore::SightName(State.Sight);
        }
        if(Effect.IsEmpty()&&FogStore::IsGear(Id))Effect=FogStore::Effect(FogStore::SlotOf(Id),FogStore::GradeOf(Id));
        if(Effect.IsEmpty())Effect=FogWorks::Uses(Id);
        if(Section)
        {
            const FString Round=FogStore::Rounds(Id)?FString(TEXT("下一发   "))+FogStore::Series(FogStore::Family(Id)).Name:TEXT("拖入散弹");
            Type(Round,X+Pad,CaptionY+25,Span-Pad,15,Paper);
        }
        else if(Room>48)Type(Effect,X+Pad,CaptionY+25,Span-Pad,15,Ash);
        if(Large)
        {
            const auto Note=Rifle?FString(TEXT("双击改装    /    拖入弹匣或配件")):Short?FString(TEXT("右键卸匣    /    拖入短弹匣")):State.Loaded()?FogStore::Inserts(State):FogWorks::ShortGoal(L,nullptr,Id);
            Type(Note.IsEmpty()?Stock?TEXT("右键操作    /    拖动时 R 旋转"):TEXT("已穿戴    /    右键卸回仓库"):Note,X+Pad,CaptionY+51,Span-Pad,14,Moss);
        }
    }
    else if(Room>=40)Type(Waiting?TEXT("仓库已满，物资排队入库"):TEXT("双击枪械改装    /    右键操作"),X,CaptionY,Span,16,Ash);
    const int Risk=CabinStock::Contraband(L,Grid.Tiles);
    FString RuleText=Risk?TEXT("出击抽查 25%    ")+CabinStock::RiskText(Risk,L.Credits):FString(TEXT("弹药整件在免检线内可寄存，含枪内弹匣"));
    auto RuleColor=Risk?Warm:Ash;
    if(Grid.Tiles.IsValidIndex(DragIndex)||DragQuick>=0||DragWear>=0||DragPacked>=0)
    {
        const auto& Held=Grid.Tiles.IsValidIndex(DragIndex)?Grid.Tiles[DragIndex]:FFogTile(DragKind,INDEX_NONE,false,DragSpec);
        const FFogTile To(Held.Kind,DropAt(CursorPos),bTurnTile,Held.State);
        if(To.Cell>=0&&(FogStore::Rounds(To.Kind)||FogStore::Rounds(To.State.Seated))&&Grid.Fits(To,DragIndex))
        {
            const bool Outside=CabinStock::AtRisk(L,To)>0;
            RuleText=Outside?FString::Printf(TEXT("此处会被抽查，整件移到前 %d 行可免检"),L.ReadyRows()):FString(TEXT("可在这里寄存弹药，整件免检"));
            RuleColor=Outside?Warm:Moss;
        }
    }
    Type(RuleText,X,End-11,Span,14,RuleColor,Heavy);
    if(Room>=149)
    {
        Panel(X,Start+92,Span,1,Rule);
        Type(TEXT("整理与收纳"),X,Start+119,160,16,Paper,Heavy);
        Type(TEXT("拖至胸挂或装备位穿戴"),X+148,Start+119,Span-148,14,Ash,Body,1);
    }
    Box(X,Y+703,83,38,TEXT("整理"),EKeys::O);
    Box(X+89,Y+703,129,38,L.Tier==3?FString(TEXT("已满级")):TEXT("U 扩建 ")+Credit(1600+1100*L.Tier),EKeys::U,L.Tier<3);
    Box(X+224,Y+703,136,38,L.Locker?TEXT("已开保险仓"):TEXT("I 保险仓 2500"),EKeys::I,!L.Locker);
}
