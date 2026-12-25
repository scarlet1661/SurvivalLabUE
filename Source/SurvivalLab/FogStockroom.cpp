#include "FogService.h"
#include "RidgeController.h"
#include "FogCareer.h"
#include "FogWorkshop.h"
#include "FogCabinStores.h"

// Filters are a visual lens over real cells. They never repack the ledger.
namespace
{
    const TCHAR* const Groups[]={TEXT("全部"),TEXT("武器"),TEXT("穿戴"),TEXT("弹药"),TEXT("配件"),TEXT("补给"),TEXT("其他")};
    int LockerFamily(int Id)
    {
        using namespace FogStore;
        if(RifleGun(Id)||IsSidearm(Id))return 1;
        if(IsWearable(Id))return 2;
        if(IsBox(Id)||IsMag(Id))return 3;
        if(IsInsert(Id))return 4;
        return PocketItem(Id)||Id==Water||Id==Patch?5:6;
    }

    // Simulate each return in pack order so a large piece that won't fit
    // does not block smaller pieces. Persist just once, via the fitting path.
    int UnpackToShelf(UFogVoyage& V,FFogTile& Last)
    {
        auto Fit=V.Selected;
        const auto& L=V.Ledger;
        const int Total=Fit.Packed.Num();
        if(!Total||Fit.Borrowed()){V.Report=TEXT("背包没有可转移的物品");return 0;}
        const auto Before=V.LockerItems();
        int Free=L.Capacity();
        if(L.Returns)for(const auto& T:Before)Free-=FogStore::Area(T.Kind);
        FFogTile Moved;
        for(int I=0;I<Fit.Packed.Num();)
        {
            const int Area=FogStore::Area(Fit.Packed[I].Kind);
            if(L.Returns&&Area>Free){++I;continue;}
            auto Next=Fit;
            Next.Packed.RemoveAt(I);
            if(L.Returns)
            {
                auto Trial=L;
                if(!Trial.Dress(Next)){V.Report=TEXT("库存有变，背包未动");return 0;}
                Trial.Arrange();
                if(Trial.Waiting()>L.Waiting())Trial.Arrange(true);
                if(Trial.Waiting()>L.Waiting()){++I;continue;}
            }
            if(L.Returns)Free-=Area;
            Moved=Fit.Packed[I];
            Fit=MoveTemp(Next);
        }
        const int Left=Fit.Packed.Num(),Done=Total-Left;
        if(Done)
        {
            if(!V.SetFit(MoveTemp(Fit)))return 0;
            const auto After=V.LockerItems();
            for(const auto& T:After)if(T.Kind==Moved.Kind&&T.State==Moved.State)
            {
                Last=T;
                if(!Before.Contains(T))break;
            }
        }
        V.Report=FString::Printf(TEXT("背包 → 储物柜    已移 %d 件    未移 %d 件"),Done,Left);
        if(Left)V.Report+=TEXT("    /    柜内空间不足");
        return Done;
    }
}

FString ARidgeController::ShelfLabel()const
{
    return FString::Printf(TEXT("7  分类 · %s"),Groups[ShelfGroup]);
}
bool ARidgeController::ShelfMatches(int32 Kind)const
{
    return !ShelfGroup||LockerFamily(Kind)==ShelfGroup;
}
void ARidgeController::RestoreShelf(int32& Top,int32 Lines,bool Select)
{
    auto* V=Voyage();
    if(!V)return;
    // A commit alternates between two backup slots for the same player.
    const FString ProfileName=V->SlotName(0);
    if(ShelfProfile!=ProfileName)
    {
        ShelfProfile=ProfileName;ShelfGroup=0;ShelfMark={};
    }
    if(ShelfMark.Kind>=0&&!V->LockerItems().Contains(ShelfMark))ShelfMark={};
    if(Select&&ShelfGroup)Choice=INDEX_NONE;
    if(ShelfMark.Kind>=0)
    {
        const int Start=ShelfMark.Cell/FogStore::DepotWidth;
        Top=FMath::Clamp(Top,Start+FogStore::Shape(ShelfMark.Kind,ShelfMark.bTurned).Y-Lines,Start);
        if(Select)Choice=V->Ledger.Shelves.IndexOfByKey(ShelfMark);
    }
    Top=FMath::Clamp(Top,0,FMath::Max(0,V->Ledger.Capacity()/FogStore::DepotWidth-Lines));
}

bool ARidgeController::ShelfKey(FKey K,int32& Top,int32 Lines,bool Drawer)
{
    const bool Tidy=K==EKeys::J||(K==EKeys::O&&(Drawer||Page==EFogPage::Warehouse));
    if(!Tidy&&K!=EKeys::Seven&&K!=EKeys::Eight&&K!=EKeys::Nine)return false;
    auto* V=Voyage();
    if(!V||V->DeskPack.Goal||bFitDrag)return true;
    if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&(H->DragIndex>=0||H->DragQuick>=0||H->DragWear>=0||H->DragPacked>=0))return true;
    if(Tidy)
    {
        const auto& Old=V->Ledger.Shelves;
        const FFogTile Kept=!Drawer&&Page==EFogPage::Warehouse&&Old.IsValidIndex(Choice)?Old[Choice]:ShelfMark;
        const auto Before=V->LockerItems();
        const int Seen=Before.IndexOfByKey(Kept);
        if(!V->Sort())return true;
        // The player may own multiple visually identical pieces. Keep the same
        // visible occurrence, even when a pre-raid outfit reserves other copies.
        ShelfMark={};
        if(Seen>=0)
        {
            auto Same=[&](const FFogTile& T){return T.Kind==Kept.Kind&&T.State==Kept.State;};
            int Number=0;
            for(int I=0;I<Seen;++I)if(Same(Before[I]))++Number;
            for(const auto& T:V->LockerItems())if(Same(T)&&Number--==0){ShelfMark=T;break;}
        }
        if(!Drawer){FocusFitting(true);Choice=INDEX_NONE;}
        if(ShelfMark.Kind<0)Top=0;
        RestoreShelf(Top,Lines,!Drawer);
        if(ShelfMark.Kind>=0)V->Report+=FString::Printf(TEXT(" · 第 %d 行"),ShelfMark.Cell/FogStore::DepotWidth+1);
        return true;
    }
    RestoreShelf(Top,Lines,false);
    if(K==EKeys::Nine)
    {
        if(V->Suspended()||V->bWriteBlocked){V->Report=TEXT("暂时无法改动库存，背包未动");return true;}
        FFogTile Item;
        if(!UnpackToShelf(*V,Item))return true;
        ShelfMark=Item;
        SyncFitting();
    }
    else
    {
        const bool Cycle=K==EKeys::Seven;
        if(Cycle)ShelfGroup=(ShelfGroup+1)%UE_ARRAY_COUNT(Groups);
        const auto All=V->LockerItems();
        const int After=Cycle?INDEX_NONE:ShelfMark.Cell;
        ShelfMark={};
        int Count=0;
        for(const auto& T:All)if(ShelfMatches(T.Kind))
        {
            ++Count;
            if(ShelfMark.Kind<0||(T.Cell>After&&ShelfMark.Cell<=After)||
               ((T.Cell>After)==(ShelfMark.Cell>After)&&T.Cell<ShelfMark.Cell))ShelfMark=T;
        }
        V->Report=FString::Printf(TEXT("%s    %d 件"),Groups[ShelfGroup],Count);
        if(Count)V->Report+=FString::Printf(TEXT("    /    %s    第 %d 行"),*FogStore::Label(ShelfMark.Kind),ShelfMark.Cell/FogStore::DepotWidth+1);
    }
    if(!Drawer){FocusFitting(true);Choice=INDEX_NONE;}
    RestoreShelf(Top,Lines,!Drawer);
    return true;
}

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
        if(I==DragIndex)continue;
        const int FirstTileRow=T.Cell/Grid.Width-First;
        const int Bottom=FMath::Min(ShelfPage,FirstTileRow+FogStore::Shape(T.Kind,T.bTurned).Y);
        const int RowStart=FMath::Max(0,FirstTileRow);
        if(Bottom<=RowStart)continue;
        const float A=X+(T.Cell%Grid.Width)*ShelfCell,B=Y+RowStart*ShelfCell;
        const float W=FogStore::Shape(T.Kind,T.bTurned).X*ShelfCell,H=(Bottom-RowStart)*ShelfCell;
        if(!PC->ShelfMatches(T.Kind)&&I!=Row&&!Over(A,B,W,H))Panel(A,B,W-1,H-1,Opacity(Carbon,.75f));
        if(CabinStock::AtRisk(L,T))Panel(A+1,B+1,3,H-2,Alert);
    }
    if(Interactive)
    {
        if(PC->Voyage()->DeskPack.Goal)
        {
            if(!PC->bAway)Type(PC->bPointerHints?TEXT("滚轮调整数量"):TEXT("方向键调整数量"),X,Y+Tall+16,ShelfSpan,15,Paper,Body,.5f);
            return;
        }
        Box(X,Y+Tall+2,121,28,PC->ShelfLabel(),EKeys::Seven,true);
        Box(X+126,Y+Tall+2,92,28,TEXT("8 下一件"),EKeys::Eight,true);
        Box(X+223,Y+Tall+2,137,28,TEXT("9 背包全入柜"),EKeys::Nine,!PC->Voyage()->Selected.Packed.IsEmpty());
        return;
    }
    Type(FString::Printf(TEXT("%02d – %02d / %d 行"),First+1,First+ShelfPage,Lines),X,Y+Tall+15,120,14,Paper,Heavy);
    Type(FString::Printf(TEXT("前 %d 行免检"),L.ReadyRows()),X+121,Y+Tall+15,104,14,Moss,Body,.5f);
    if(!PC->bAway&&Lines>ShelfPage)Type(PC->bPointerHints?TEXT("滚轮翻行"):TEXT("PgUp / PgDn 翻页"),X+225,Y+Tall+15,135,14,Ash,Body,1);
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
    // The header doubles as a fixed magnifier. Never cover a cell or move
    // the selection/overflow action just because the pointer is passing by.
    const FVector2D At=(CursorPos-FVector2D(X,Y+136))/ShelfCell;
    const int Hover=!PC->bAway&&PC->bPointerHints&&!ItemMenu.Open()&&!Dragging()&&!V->DeskPack.Goal&&!Waiting&&At.X>=0&&At.X<Grid.Width&&At.Y>=0&&At.Y<ShelfPage?
        Grid.At(int(At.X)+(PC->ShelfTop+int(At.Y))*Grid.Width):INDEX_NONE;
    if(Grid.Tiles.IsValidIndex(Hover))
    {
        const auto& Peek=Grid.Tiles[Hover];
        // Ammo labels already include remaining rounds and capacity.
        Type(FogStore::Label(Peek.Kind),X+3,Y+104,234,19,Ivory,Heavy);
    }
    else
    {
        Glyph(Icon::Crate,X,Y+93,22,Stock?Brass:Ash);
        Type(TEXT("船舱储物柜"),X+32,Y+104,112,20,Ivory,Heavy);
        if(Waiting)
        {
            Box(X+143,Y+87,110,35,FString::Printf(TEXT("待入库 %d"),L.Waiting()),EKeys::F9,true);
            Buttons.Last().Index=L.Shelves.Num();
        }
        else Type(FString::Printf(TEXT("%d–%d 行"),PC->ShelfTop+1,PC->ShelfTop+ShelfPage),X+147,Y+105,91,15,Ash);
    }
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
        const auto& Job=V->DeskPack;
        const int After=FogStore::Rounds(Job.Mag.Kind);
        const int Before=FogStore::Rounds(V->DeskTarget.Kind);
        Panel(X,Start,Span,129,Shade);
        Type(Job.bUnload?TEXT("卸出子弹"):TEXT("压入子弹"),X+9,Start+18,110,17,Ivory,Heavy);
        Type(FString::Printf(TEXT("弹匣   %d → %d / %d"),Before,After,FogStore::ClipSize(Job.Mag.Kind)),X+123,Start+18,226,16,Moss,Heavy,1);
        auto Press=[&](float Offset,float Top,float W,const FString& T,FKey Key,bool Active=false)
        {
            Box(X+Offset,Start+Top,W,36,T,Key,Active);
            Buttons.Last().Index=-128;
        };
        Press(0,37,64,TEXT("1 发"),EKeys::Home);
        Press(69,37,44,TEXT("−"),EKeys::Left);
        Type(FString::Printf(TEXT("%d 发"),Job.Done),X+114,Start+55,132,21,Ivory,Heavy,.5f);
        Press(247,37,44,TEXT("+"),EKeys::Right);
        Press(296,37,64,TEXT("全部"),EKeys::End);
        Press(0,81,147,PC->KeyName(EKeys::Escape)+TEXT("  取消"),EKeys::Escape);
        Press(153,81,207,TEXT("Enter  确认"),EKeys::Enter,true);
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
        else if(Large)Model(FogService::CurrentModel(Id,State),X,Start,80,State.Seated);
        Type(FogStore::Label(Id),X+Pad,CaptionY,Span-Pad-116,Section?15:17,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Dim.X,Dim.Y,FogStore::Mass(Id)+State.MassDelta()+(Fitted>=0&&State.Seated<0?FogStore::Mass(Fitted):0.f)),
            X+Span-122,CaptionY,122,15,Paper,Body,1);
        FString Effect=FogStore::Status(Id,State);
        if(Rifle||Short)
        {
            const FString Load=Fitted>=0?FString::Printf(TEXT("弹匣  %d/%d 发"),FogStore::Rounds(Fitted),FogStore::ClipSize(Fitted)):FString(TEXT("未装弹匣"));
            Effect=Short?Load+TEXT("    /    单发"):Load+TEXT("    /    ")+FogStore::SightName(State.Sight);
        }
        if(Effect.IsEmpty()&&FogStore::IsGear(Id))Effect=FogStore::Effect(FogStore::SlotOf(Id),FogStore::GradeOf(Id));
        if(Effect.IsEmpty())Effect=FogWorks::Uses(Id);
        if(Section)
        {
            const FString Round=FogStore::Rounds(Id)?FString(TEXT("下一发   "))+FogStore::Series(FogStore::Family(Id)).Name:TEXT("拖入散装弹");
            Type(Round,X+Pad,CaptionY+25,Span-Pad,15,Paper);
        }
        else if(Room>48)Type(Effect,X+Pad,CaptionY+25,Span-Pad,15,Ash);
        if(Large&&!Dragging()&&!ItemMenu.Open()&&!PC->bAway)
        {
            const int Focus=Grid.Tiles.IsValidIndex(Hover)?Grid.Tiles[Hover].Kind:Id;
            const bool InStock=Grid.Tiles.IsValidIndex(Hover)||Tile;
            const bool CanModify=FogStore::RifleGun(Focus)||(FogStore::IsGear(Focus)&&FogStore::SlotOf(Focus)==FogStore::Vest);
            FString Note;
            if(Overflow)Note=TEXT("腾出空间后入库");
            else if(InStock&&CanModify)Note=PC->bPointerHints?TEXT("双击改装    右键操作"):TEXT("双击改装");
            else if(InStock)Note=PC->bPointerHints?TEXT("右键查看操作"):TEXT("F2 查看图鉴");
            else if(State.Loaded())Note=FogStore::Inserts(State);
            else Note=TEXT("右键卸回储物柜");
            Type(Note,X+Pad,CaptionY+51,Span-Pad,14,Moss);
        }
    }
    else if(Room>=40&&!Dragging()&&!PC->bAway&&!ItemMenu.Open())
    {
        if(Grid.Tiles.IsValidIndex(Hover))
        {
            const int Focus=Grid.Tiles[Hover].Kind;
            const bool Modify=FogStore::RifleGun(Focus)||(FogStore::IsGear(Focus)&&FogStore::SlotOf(Focus)==FogStore::Vest);
            Type(FogStore::Label(Focus),X,CaptionY,Span,17,Ivory,Heavy);
            Type(Modify?TEXT("双击改装    右键操作"):TEXT("右键查看操作"),X,CaptionY+32,Span,15,Moss);
        }
        else Type(Waiting?TEXT("清出空间后入库"):Grid.Tiles.IsEmpty()?TEXT("储物柜为空"):TEXT("选中物品查看详情"),X,CaptionY,Span,16,Ash);
    }
    if(Dragging())Type(PC->GridDragHint(),X,CaptionY+51,Span,16,Warm,Heavy,1);
    const int Risk=CabinStock::Contraband(L,Grid.Tiles);
    FString RuleText=Risk?TEXT("出击抽查 25%    ")+CabinStock::RiskText(Risk,L.Credits):FString::Printf(TEXT("前 %d 行免检"),L.ReadyRows());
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
    if(!Risk&&!Dragging()&&!PC->bAway&&!ItemMenu.Open()&&Grid.Tiles.IsValidIndex(Hover))
        Type(TEXT("Alt + 右键看图鉴"),X+150,End-11,Span-150,15,Paper,Body,1);
    Type(RuleText,X,End-11,Span,14,RuleColor,Heavy);
    if(Room>=149)
    {
        Panel(X,Start+92,Span,1,Rule);
        Type(TEXT("整理与收纳"),X,Start+119,160,16,Paper,Heavy);
        Type(TEXT("拖至胸挂或装备位穿戴"),X+148,Start+119,Span-148,14,Ash,Body,1);
    }
    Box(X,Y+703,127,38,PC->KeyName(EKeys::J)+TEXT("  整理全柜"),EKeys::J,true);
    auto Upgrade=[&](float LeftX,float Width,FKey Key,const TCHAR* Action,const TCHAR* Owned,bool CanBuy,int Cost)
    {
        Box(LeftX,Y+703,Width,38,CanBuy?FString():FString(Owned),Key,CanBuy);
        if(!CanBuy)return;
        Type(PC->KeyName(Key)+TEXT("  ")+Action,LeftX+5,Y+713,Width-10,15,Ivory,Heavy,.5f);
        Type(Credit(Cost),LeftX+5,Y+731,Width-10,15,Warm,Dial,.5f);
    };
    Upgrade(X+133,106,EKeys::U,TEXT("扩建"),TEXT("已满级"),L.Tier<3,1600+1100*L.Tier);
    Upgrade(X+245,115,EKeys::I,TEXT("保险仓"),TEXT("已开保险仓"),!L.Locker,2500);
}
