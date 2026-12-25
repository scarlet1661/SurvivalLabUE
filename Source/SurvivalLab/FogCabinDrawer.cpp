#include "FogCabin.h"
#include "FogAmounts.h"
#include "FogCabinStores.h"
#include "FogService.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"

namespace CabinStock
{
    constexpr int Unit=34,LeftUnit=21,LeftPage=24;
    struct FPlace
    {
        float X,Y,W,H;
        bool Has(FVector2D P)const{return P.X>=X&&P.X<X+W&&P.Y>=Y&&P.Y<Y+H;}
    };
    // Logical coordinates shared by drawing, press, drag preview and drop.
    struct FLayout
    {
        int Site,Top,LeftTop,RowsLeft,BagCells=0;
        float X,Y;
        FLayout(const AFogCabin& C,const ARidgeHUD& H,const FFogLedger& L)
        :Site(C.Site),Top(C.DrawerTop),LeftTop(C.DepotTop),RowsLeft(Rows(CabinStock::Depot,L)),X((H.Width-1272)*.5f),Y((H.Height-714)*.5f)
        {
            const auto& Fit=C.PC->Voyage()->Selected;
            if(!Fit.Borrowed())BagCells=L.BagSpace(Fit.Rank[FogStore::Pack]);
        }
        int BagRows()const{return FMath::DivideAndRoundUp(BagCells,Cols(TravelBag));}
        int Scroll(int Area)const{return Area==TravelBag||IsShelf(Area)?0:Area==Depot?LeftTop:Top;}
        int CountRows(int Area)const{return Area==TravelBag?BagRows():Area==Depot?LeftPage:PageRows;}
        static int CellSize(int Area){return Area==Depot?LeftUnit:Unit;}
        FPlace Rect(int Area,int I,FIntPoint D=FIntPoint(1,1))const
        {
            if(Area==TravelBag)
                return {X+437+(I%Cols(Area))*Unit,Y+134+(I/Cols(Area))*Unit,float(D.X*Unit),float(D.Y*Unit)};
            const float A=X+(Area==CabinStock::Depot?28:677),B=Y+118;
            if(Rack(Area))
            {
                if(I>=5)return {A+(6-I)*276,B+352,268,131};
                return {A+(4-I)*110,B,104,287};
            }
            if(Area==Case)return {A+(1-I%2)*276,B+(2-I/2)*171,268,163};
            const int Col=Cols(Area);
            const int Step=CellSize(Area);
            return {A+(I%Col)*Step,B+(I/Col-Scroll(Area))*Step,float(D.X*Step),float(D.Y*Step)};
        }
        static int Mount(const FFogEquipment& Fit,int Index)
        {
            using namespace FogStore;
            const int Order[]={Fit.PrimaryAt(0),Fit.PrimaryAt(1),SideSlot,Helmet,Headset,Mask,Vest,Rig,Pack,Safe};
            static_assert(UE_ARRAY_COUNT(Order)==WearSlots);
            return Order[Index];
        }
        FPlace SlotBox(int Index)const{return {X+28,Y+118+Index*51,337,47};}
        int MountAt(FVector2D P,const FFogEquipment& Fit)const
        {
            if(Site==Locker)for(int I=0;I<FogStore::WearSlots;++I)
                if(SlotBox(I).Has(P))return Mount(Fit,I);
            return INDEX_NONE;
        }
        int Locate(FVector2D P,int& Area)const
        {
            const auto Bag=Rect(TravelBag,0,{Cols(TravelBag),BagRows()});
            if(Bag.Has(P))
            {
                Area=TravelBag;
                const int I=int(P.Y-Bag.Y)/Unit*Cols(Area)+int(P.X-Bag.X)/Unit;
                return I<BagCells?I:INDEX_NONE;
            }
            for(int A:{CabinStock::Depot,Site})
            {
                if(Site==Locker&&A==Depot)continue;
                if(IsShelf(A))
                {
                    for(int I=0;I<(Rack(A)?7:6);++I)if(Rect(A,I).Has(P)){Area=A;return I;}
                    continue;
                }
                const auto Map=Rect(A,Cols(A)*Scroll(A),FIntPoint(Cols(A),CountRows(A)));
                if(Map.Has(P))
                {
                    Area=A;
                    return (int(P.Y-Map.Y)/CellSize(A)+Scroll(A))*Cols(A)+int(P.X-Map.X)/CellSize(A);
                }
            }
            return INDEX_NONE;
        }
    };

    static int Anchor(const AFogCabin& C,int Area,int Cell)
    {
        if(Cell<0||IsShelf(Area))return Cell;
        const int W=Cols(Area);
        if(Cell%W<C.Offset.X||Cell/W<C.Offset.Y)return INDEX_NONE;
        return Cell-C.Offset.X-C.Offset.Y*W;
    }
    static bool MoveOne(AFogCabin& C,int Area,int Cell,bool Wear=false,int Mount=INDEX_NONE)
    {
        auto& V=*C.PC->Voyage();
        const int K=C.InHand.Kind;
        const auto Before=C.Site==Locker&&Shared(Area)&&Cell<0?V.LockerItems():TArray<FFogTile>{};
        const bool Done=Transfer(V,{C.CapturedRev,C.CarryFrom,Area,C.InHand,Cell,C.bTurning,Wear,Mount});
        if(Done)
        {
            C.PC->Runner()->ItemCue(K,Wear);
            if(C.Site==Locker)
            {
                const bool Storing=Shared(Area);
                C.PC->ShelfMark={};
                const auto Origin=C.CarryFrom==TravelBag?TEXT("背包"):TEXT("储物柜");
                if(Storing)
                {
                    const auto Items=V.LockerItems();
                    const auto* Placed=Items.FindByPredicate([&](const FFogTile& T)
                    {return T.Kind==K&&T.State==C.InHand.State&&(Cell<0?!Before.Contains(T):T.Cell==Cell);});
                    if(Placed)
                    {
                        C.PC->ShelfMark=*Placed;
                        C.PC->RestoreShelf(C.DrawerTop,PageRows,false);
                        C.Tell(FString::Printf(TEXT("%s → 柜内 %d 行 %d 列    ·    %s"),Origin,
                            Placed->Cell/FogStore::DepotWidth+1,Placed->Cell%FogStore::DepotWidth+1,*FogStore::Label(K)));
                    }
                }
                else C.Tell(FString::Printf(TEXT("%s → %s    ·    %s"),Origin,Wear?TEXT("穿戴"):TEXT("背包"),*FogStore::Label(K)));
            }
        }
        C.CancelCarry();
        return Done;
    }
}

void AFogCabin::CancelCarry()
{
    InHand={};
    bPressed=bTurning=false;
    CapturedRev=GrabCell=CarryFrom=INDEX_NONE;
    Offset=FIntPoint::ZeroValue;
}

bool AFogCabin::DrawerKey(FKey K)
{
    using namespace CabinStock;
    if(Site==Locker&&(K==EKeys::J||K==EKeys::O))
    {
        if(bPressed||(InHand.Kind>=0&&(CarryFrom!=Locker||bTurning!=InHand.bTurned)))
        {Tell(TEXT("请先放下物品或按 Esc 取消"));return true;}
        const int Revision=PC->Voyage()->Ledger.Revision;
        PC->ShelfKey(K,DrawerTop,PageRows,true);
        if(Revision!=PC->Voyage()->Ledger.Revision)CancelCarry();
        Tell(PC->Voyage()->Report);
        return true;
    }
    if(Site==Locker&&(K==EKeys::Seven||K==EKeys::Eight||K==EKeys::Nine))
    {
        if(bPressed){Tell(TEXT("先放下手中的物品"));return true;}
        CancelCarry();
        PC->ShelfKey(K,DrawerTop,PageRows,true);
        Tell(PC->Voyage()->Report);
        return true;
    }
    const bool Wheel=K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown;
    const bool PageKey=K==EKeys::PageUp||K==EKeys::PageDown;
    if(Wheel||PageKey||K==EKeys::Up||K==EKeys::Down||K==EKeys::Home)
    {
        auto* H=Cast<ARidgeHUD>(PC->GetHUD());
        const bool Left=Site!=Locker&&(IsShelf(Site)||((Wheel||PageKey)&&H&&
            H->Over((H->Width-1272)*.5f+28,(H->Height-714)*.5f+118,LeftUnit*Cols(Depot),LeftUnit*LeftPage)));
        const int PageSize=Left?LeftPage:PageRows;
        const int N=(K==EKeys::Up||K==EKeys::PageUp||K==EKeys::MouseScrollUp?-1:1)*(Wheel?3:PageSize);
        auto& Current=Left?DepotTop:DrawerTop;
        Current=K==EKeys::Home?0:FMath::Clamp(Current+N,0,Rows(Left?Depot:Site,PC->Voyage()->Ledger)-PageSize);
        return true;
    }
    if(InHand.Kind<0)return false;
    if(K==EKeys::Escape||K==EKeys::RightMouseButton||K==EKeys::BackSpace){CancelCarry();return true;}
    if(K==EKeys::R)
    {
        const int A=Offset.X;
        Offset.X=FogStore::Shape(InHand.Kind,bTurning).Y-1-Offset.Y;
        Offset.Y=A;
        bTurning=!bTurning;
        return true;
    }
    if(K==EKeys::Enter)
    {
        const bool FromLocker=Site==Locker&&CarryFrom==Locker;
        const bool Wear=FromLocker&&FogStore::IsWearable(InHand.Kind);
        if(!MoveOne(*this,FromLocker?TravelBag:CarryFrom==CabinStock::Depot?Site:CabinStock::Depot,INDEX_NONE,Wear))Tell(PC->Voyage()->Report);
        return true;
    }
    return false;
}

bool AFogCabin::DrawerPointer(bool Down,FVector2D At)
{
    using namespace CabinStock;
    auto* HUD=Cast<ARidgeHUD>(PC->GetHUD());
    auto* V=PC->Voyage();
    if(!HUD||!V||!IsStore(Site)||Panel!=ECabinPage::Drawer)return false;
    int Area=CabinStock::Depot;
    const FLayout Layout(*this,*HUD,V->Ledger);
    const int Cell=Layout.Locate(At,Area);
    if(InHand.Kind>=0&&Down!=bPressed)
    {
        const int Target=Layout.MountAt(At,V->Selected);
        if(Target!=INDEX_NONE)
        {
            if(!MoveOne(*this,TravelBag,INDEX_NONE,true,Target))Tell(V->Report);
            return true;
        }
    }
    if(Down)
    {
        if(Cell<0)return false;
        const bool Wear=PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt);
        const bool Pack=PC->IsInputKeyDown(EKeys::LeftControl)||PC->IsInputKeyDown(EKeys::RightControl);
        const auto Group=Shared(Area)?V->LockerItems():Area==TravelBag?V->Selected.Packed:Items(V->Ledger,Area);
        const int Index=Find(Group,Area,Cell);
        if(!Wear&&!Pack&&InHand.Kind>=0&&!bPressed&&CapturedRev==V->Ledger.Revision&&
            (Area!=CarryFrom||Find({InHand},Area,Cell)<0))
        {
            // A tap on an empty destination is equivalent to a drop. Tapping
            // another occupied slot selects it instead.
            if(Index<0)
            {
                const int Where=Anchor(*this,Area,Cell);
                if(Where<0)Tell(TEXT("超出柜格"));
                else if(!MoveOne(*this,Area,Where))Tell(V->Report);
                return true;
            }
        }
        CancelCarry();
        Hint.Reset();
        if(Index<0||(Wear&&Pack))return true;
        InHand=Group[Index];
        if(Area==Locker)PC->ShelfMark=InHand;
        CapturedRev=V->Ledger.Revision;
        bTurning=InHand.bTurned;
        CarryFrom=Area;
        GrabCell=Cell;
        if(Wear||Pack)
        {
            if(Pack&&Area==TravelBag)CancelCarry();
            else if(!MoveOne(*this,TravelBag,INDEX_NONE,Wear))Tell(V->Report);
            else if(Wear)Tell(TEXT("已穿戴    /    ")+FogStore::Label(Group[Index].Kind));
            return true;
        }
        bPressed=true;
        if(!IsShelf(Area))
            Offset=FIntPoint((Cell-InHand.Cell)%Cols(Area),(Cell-InHand.Cell)/Cols(Area));
        return true;
    }
    if(!bPressed)return false;
    bPressed=false;
    if(Cell<0){CancelCarry();return true;}
    const int Where=Anchor(*this,Area,Cell);
    if(Area==CarryFrom&&Cell==GrabCell&&bTurning==InHand.bTurned)return true;
    if(Where<0){Tell(TEXT("超出柜格"));CancelCarry();}
    else if(!MoveOne(*this,Area,Where))Tell(V->Report);
    return true;
}

void ARidgeHUD::DrawerUI(AFogCabin* Space)
{
    using namespace FogStyle;
    using namespace CabinStock;
    const auto& L=Space->PC->Voyage()->Ledger;
    const auto& Fit=Space->PC->Voyage()->Selected;
    const auto& Save=L.Cabin;
    const int Site=Space->Site;
    const FLayout Layout(*Space,*this,L);
    const float X=Layout.X,Y=Layout.Y;
    const bool Cabinet=CabinStock::Rack(Site),Shelf=IsShelf(Site);
    Panel(0,0,Width,Height,Veil);
    Plate(X,Y,1272,714,Carbon,14);
    Panel(X,Y,1272,65,SteelPlate);
    Panel(X,Y,5,65,Brass);
    Type(Space->Title(Site),X+28,Y+33,300,27,Ivory,Heavy);
    if(Site==Locker&&Save.LastFine)
        Type(FString::Printf(TEXT("上次出击罚金   −%d CR"),Save.LastFine),X+344,Y+32,250,15,Warm);
    else Type(TEXT("泊灯号     /     06"),X+344,Y+32,250,15,Paper);
    Type(Format(L.Credits)+TEXT("  CR"),X+618,Y+33,130,17,Ivory,Heavy,1);
    Box(X+762,Y+13,116,39,TEXT("F4  行动台"),EKeys::F4);
    Box(X+885,Y+13,116,39,TEXT("1  物品管理"),EKeys::One);
    Box(X+1008,Y+13,116,39,TEXT("2  配装"),EKeys::Two);
    Box(X+1131,Y+13,116,39,TEXT("Esc  返回"),EKeys::Escape);
    const auto Available=Space->PC->Voyage()->LockerItems();
    const auto Stores=Site==Locker?Available:Items(L,Site);
    Type(Site==Locker?TEXT("出击配装"):TEXT("储物柜"),X+28,Y+93,124,20,Ivory,Heavy);
    const auto Summary=Site==Locker?FString(TEXT("拖入穿戴")):
        FString::Printf(TEXT("%02d – %02d  /  %d 行"),Layout.LeftTop+1,Layout.LeftTop+LeftPage,Layout.RowsLeft);
    Type(Summary,X+153,Y+94,212,15,Paper,Heavy,1);
    if(Site==Locker)
    {
        Type(TEXT("同一储物柜"),X+677,Y+93,124,18,Ivory,Heavy);
        Box(X+798,Y+77,129,33,Space->PC->ShelfLabel(),EKeys::Seven,true);
        Box(X+934,Y+77,99,33,TEXT("8 下一件"),EKeys::Eight,true);
        Box(X+1040,Y+77,181,33,TEXT("9 背包全入柜"),EKeys::Nine,!Fit.Packed.IsEmpty());
    }
    else Type(Cabinet?TEXT("长枪架"):Site==Case?TEXT("陈列位"):Site==Locker?TEXT("储物柜"):TEXT("穿戴装备"),X+677,Y+93,135,20,Ivory,Heavy);
    int Count=0;
    for(const auto& T:Stores)if(!Cabinet||T.Cell<5)++Count;
    const int TotalRows=Rows(Site,L);
    if(Site!=Locker)Type(Shelf?FString::Printf(TEXT("%d   /   %d"),Count,Cabinet?5:6):
        FString::Printf(TEXT("%d 件     /     %d × 16     /     第 %02d – %02d 行"),Count,TotalRows,Layout.Top+1,Layout.Top+PageRows),
        X+859,Y+93,361,16,Paper,Heavy,1);
    int OverArea=CabinStock::Depot;
    const int OverCell=Layout.Locate(CursorPos,OverArea);
    const bool Picked=Space->InHand.Kind>=0;
    const FFogTile* Detail=Picked?&Space->InHand:nullptr;
    auto Draw=[&](int Area,const TArray<FFogTile>& Group)
    {
        const bool Mounted=IsShelf(Area);
        const int Col=Cols(Area);
        const int Start=Layout.Scroll(Area)*Col;
        const int End=Mounted?(Cabinet?7:6):Start+Layout.CountRows(Area)*Col;
        const int Step=FLayout::CellSize(Area);
        if(Mounted&&Cabinet)
            Type(TEXT("短枪抽屉"),X+677,Y+441,230,19,Ivory,Heavy);
        if(!Mounted)
        {
            const auto B=Layout.Rect(Area,Start);
            const float H=float((End-Start)/Col)*Step;
            Panel(B.X,B.Y,Step*Col,H,Shade);
            for(int J=0;J<=Col;++J)Panel(B.X+Step*J,B.Y,1,H,Rule);
            for(int J=0;J<=(End-Start)/Col;++J)Panel(B.X,B.Y+Step*J,Step*Col,1,Rule);
            const int Safe=L.ReadyRows()-Layout.Scroll(Area);
            if(Shared(Area)&&Safe>0&&Safe<=Layout.CountRows(Area))Panel(B.X,B.Y+Safe*Step-1,Step*Col,2,Moss);
            if(Area==TravelBag)for(int J=Layout.BagCells;J<End;++J)
            {
                const auto Locked=Layout.Rect(Area,J);
                Panel(Locked.X+1,Locked.Y+1,Unit-1,Unit-1,Carbon);
                Panel(Locked.X+12,Locked.Y+17,10,1,Rule);
            }
        }
        else for(int J=0;J<End;++J)
        {
            const auto B=Layout.Rect(Area,J);
            Panel(B.X,B.Y,B.W,B.H,SteelPlate);
            if(Find(Group,Area,J)>=0)continue;
            if(Cabinet&&J>=5)Type(FogStore::Label(FogStore::Sidearms+J-5),B.X+12,B.Y+21,B.W-25,15,Paper,Heavy);
            else Type(FString::Printf(TEXT("%02d"),J+1),B.X+10,B.Y+17,60,14,Ash,Heavy);
            Panel(B.X+B.W*.5f-9,B.Y+B.H*.5f,19,1,Ash);
            Panel(B.X+B.W*.5f,B.Y+B.H*.5f-9,1,19,Ash);
        }
        const int Hovered=Area==OverArea?Find(Group,Area,OverCell):INDEX_NONE;
        for(int I=0;I<Group.Num();++I)
        {
            const auto& T=Group[I];
            const auto D=FogStore::Shape(T.Kind,T.bTurned);
            if(!Mounted&&(T.Cell>=End||T.Cell+(D.Y-1)*Col<Start))continue;
            const bool Marked=Area==Locker&&Space->PC->ShelfMark==T;
            const bool Lit=Picked?(Space->CarryFrom==Area&&Space->InHand==T):Hovered==I||Marked;
            if(!Picked&&(Hovered==I||(!Detail&&Marked)))Detail=&T;
            auto B=Layout.Rect(Area,T.Cell,D);
            const float Bottom=FMath::Min(B.Y+B.H,Y+(Area==CabinStock::Depot?622:628));
            B.Y=FMath::Max(B.Y,Y+118);B.H=Bottom-B.Y;
            const bool Short=Mounted&&Cabinet&&T.Cell>=5;
            Panel(B.X+1,B.Y+1,B.W-1,B.H-1,Lit?SelectedInk:TabFill);
            Panel(B.X+1,B.Y,B.W-1,2,Lit?Warm:Moss);
            const int Style=FogService::CurrentModel(T.Kind,T.State);
            TileModel(Style,B.X+2,B.Y+(Mounted?16:2),B.W-4,B.H-(Mounted?46:4),Mounted?(Cabinet&&!Short):T.bTurned,Mounted&&Cabinet&&!Short,T.State.Seated);
            if(Area==Locker&&!Lit&&!Space->PC->ShelfMatches(T.Kind))
                Panel(B.X+1,B.Y,B.W-1,B.H-1,Opacity(Carbon,.73f));
            if(Shared(Area)&&AtRisk(L,T))Panel(B.X+1,B.Y+1,3,B.H-2,Alert);
            if(Mounted)
            {
                if(Cabinet&&!Short)
                    Type(FString::Printf(TEXT("%c%d"),Site==RackA?'A':'B',T.Cell+1),B.X+8,B.Y+14,60,15,Lit?Warm:Paper,Heavy);
                Type(FogStore::Label(T.Kind),B.X+6,B.Y+B.H-18,B.W-12,15,Lit?Warm:Ivory,Heavy,.5f);
                if(Short)Type(FString::Printf(TEXT("× %d"),ShortCount(Save,Area,T.Kind)),B.X+9,B.Y+17,B.W-18,16,Moss,Heavy,1);
            }
            if(FogStore::IsMag(T.Kind)||FogStore::IsBox(T.Kind))
            {
                const float Tag=FMath::Min(B.W-1,22.f);
                Panel(B.X+B.W-Tag,B.Y+B.H-17,Tag,16,Carbon);
                Type(LexToString(FogStore::Rounds(T.Kind)),B.X+B.W-Tag,B.Y+B.H-9,Tag-1,14,Ivory,Heavy,.5f);
            }
        }
    };
    if(Site==Locker)
    {
        using namespace FogStore;
        for(int J=0;J<WearSlots;++J)
        {
            const int Mount=Layout.Mount(Fit,J),Rank=Fit.Rank[Mount];
            const auto SlotRect=Layout.SlotBox(J);
            const float A=SlotRect.X,B=SlotRect.Y;
            const int KindId=Rank?Kind(Mount,FMath::Max(1,Rank)):INDEX_NONE;
            const bool Match=Picked&&IsWearable(Space->InHand.Kind)&&SlotOf(Space->InHand.Kind)==FamilySlot(Mount);
            const bool Hover=Over(A,B,337,47);
            Panel(A,B,337,47,Match&&Hover?SelectedInk:Rank||Hover?SteelPlate:Shade);
            Panel(A,B,2,47,Match?Brass:Rank?Moss:Rule);
            if(Rank)TileModel(FogService::CurrentModel(KindId,Fit.Details[Mount]),A+9,B+3,91,41,false,false,Fit.Attached(Mount));
            else {Panel(A+48,B+23,13,1,Rule);Panel(A+54,B+17,1,13,Rule);}
            const auto Caption=FamilySlot(Mount)==Primary?FString::Printf(TEXT("主武器 0%d"),J+1):Mount==Safe?FString(TEXT("安全箱")):FString(Name(Mount));
            Type(Caption,A+110,B+23,95,16,Mount==Safe?Moss:Rank?Paper:Ash,Mount==Safe?Heavy:Body);
            Type(Rank<0?FString(TEXT("借用")):Rank?FogStore::Label(KindId):FString(TEXT("空位")),
                A+203,B+23,123,16,Rank?Ivory:Ash,Heavy,1);
            Buttons.Add({{A,B},{337,47},EKeys::Two,INDEX_NONE});
        }
    }
    else
    {
        Draw(CabinStock::Depot,Available);
        const float Lines=LeftPage*LeftUnit;
        Panel(X+374,Y+118,3,Lines,Rule);
        Panel(X+374,Y+118+Lines*Layout.LeftTop/Layout.RowsLeft,3,Lines*LeftPage/Layout.RowsLeft,Brass);
    }
    Draw(Site,Stores);
    if(!Shelf)
    {
        Panel(X+1234,Y+118,3,510,Rule);
        Panel(X+1234,Y+118+510.f*Layout.Top/TotalRows,3,510.f*PageRows/TotalRows,Brass);
        Box(X+1002,Y+648,105,38,TEXT("↑  上一页"),EKeys::Up);
        Box(X+1116,Y+648,105,38,TEXT("↓  下一页"),EKeys::Down);
    }
    const float M=X+395;
    const bool Packed=Layout.BagCells>0;
    const int Level=Fit.Rank[FogStore::Pack];
    const float GridEnd=Y+134+Layout.BagRows()*Unit;
    const float NameY=Packed?FMath::Max(Y+415,GridEnd+46):Y+324;
    Panel(M,Y+118,255,510,Shade);
    Panel(M,Y+118,255,2,Picked?Brass:Packed?Moss:Rule);
    if(Packed)
    {
        int Used=0;
        for(const auto& T:Fit.Packed)Used+=FogStore::Area(T.Kind);
        Type(FogStore::Label(FogStore::Kind(FogStore::Pack,Level)),M,Y+93,150,19,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d / %d 格"),Used,Layout.BagCells),M+149,Y+94,106,16,Moss,Heavy,1);
        Draw(TravelBag,Fit.Packed);
        Type(FogAmount::Load(Fit.PackedKg(),L.BagKg(Level)),M+12,GridEnd+19,231,15,Paper,Heavy,.5f);
    }
    else Type(TEXT("未穿戴背包"),M,Y+93,232,17,Ash,Heavy);
    if(Detail)
    {
        const int K=Detail->Kind;
        const auto D=FogStore::Shape(K,Picked?Space->bTurning:Detail->bTurned);
        const float ModelY=Packed?GridEnd+36:Y+140;
        if(NameY-ModelY>65)TileModel(FogService::CurrentModel(K,Detail->State),M+20,ModelY,215,NameY-ModelY-19,false,false,Detail->State.Seated);
        Type(FogStore::Label(K),M+17,NameY,221,20,Ivory,Heavy,.5f);
        const int Max=FogStore::Endurance(K);
        FString Stats=FString::Printf(TEXT("%d × %d"),D.X,D.Y);
        if(Max)Stats+=FString::Printf(TEXT("      耐久 %d / %d"),Max-Detail->State.Wear,Max);
        if(FogStore::IsMag(K)||FogStore::IsBox(K))Stats+=FString::Printf(TEXT("      %d 发"),FogStore::Rounds(K));
        Type(Stats,M+17,NameY+26,221,16,Paper,Heavy,.5f);
        if(Picked)Box(M+14,NameY+43,227,37,Space->CarryFrom==CabinStock::Depot?TEXT("Enter   存入"):
            Space->CarryFrom==TravelBag?TEXT("Enter   放回储物柜"):Site==Locker?
            (FogStore::IsWearable(K)?TEXT("Enter   穿戴"):TEXT("Enter   放入背包")):TEXT("Enter   取回"),EKeys::Enter,true);
    }
    else if(Packed)
    {
        const float Size=FMath::Min(117.f,NameY-GridEnd-50);
        if(Size>=58)Model(FogStore::OutfitModel(FogStore::Pack,Level),M+(255-Size)*.5f,GridEnd+32,Size);
        Type(TEXT("随身带入行动"),M+12,NameY+5,231,18,Ivory,Heavy,.5f);
        Type(TEXT("拖到格子放置"),M+12,NameY+37,231,15,Paper,Heavy,.5f);
    }
    else
    {
        Glyph(Icon::Crate,M+99,Y+226,57,Ash);
        Type(TEXT("Alt + 左键穿戴背包"),M+12,Y+318,231,18,Paper,Heavy,.5f);
        Type(TEXT("拖动物品或点选后按 Enter"),M+12,Y+349,231,15,Ash,Heavy,.5f);
    }
    const float Foot=Packed?Y+571:Y+454;
    Panel(M+15,Foot,225,1,Rule);
    if(Site==Locker)
    {
        const int AmmoCount=Contraband(L,Available);
        Type(FString::Printf(TEXT("前 %d 行整件免检   /   出击抽查 25%%"),L.ReadyRows()),M+10,Foot+15,235,14,Paper);
        Type(RiskText(AmmoCount,L.Credits),M+10,Foot+39,235,15,AmmoCount?Warm:Moss,Heavy);
        if(!Packed)
        {
            Type(TEXT("含枪内弹匣，跨线整件计入"),M+10,Foot+68,235,15,Paper);
            Type(TEXT("查获扣 12 CR + 每发 2 CR"),M+10,Foot+94,235,15,Paper);
            Type(TEXT("不超余额，最多 360 CR"),M+10,Foot+119,235,15,Ash);
        }
    }
    else
    {
        Type(Cabinet?TEXT("长枪每架限放五把"):Shelf?TEXT("三层展示架"):TEXT("仅限穿戴装备"),M+16,Foot+16,223,16,Ivory,Heavy);
        Type(Cabinet?TEXT("短枪按型号叠放"):Shelf?TEXT("陈列物将出现在舱内"):TEXT("长枪请存入武器柜"),M+16,Foot+40,223,15,Paper);
    }
    Type(TEXT("Alt + 左键   穿戴      Ctrl + 左键   入包"),X+28,Y+666,346,16,Paper,Heavy);
    const auto Action=Site==Locker&&Picked?
        (Space->CarryFrom==TravelBag?TEXT("背包 → 储物柜   /   R 旋转"):TEXT("储物柜 → 穿戴或背包   /   R 旋转")):
        TEXT("R 旋转    /    右键取消");
    Type(Space->Hint.IsEmpty()?Action:Space->Hint,M,Y+666,Site==Locker?273:481,16,Space->Hint.IsEmpty()?Paper:Warm,Heavy);
    if(Site==Locker)
    {
        Box(X+677,Y+648,169,38,Space->PC->KeyName(EKeys::J)+TEXT("  整理全柜"),EKeys::J,true);
        Type(FString::Printf(TEXT("%d–%d / %d 行"),Layout.Top+1,Layout.Top+PageRows,TotalRows),X+865,Y+667,128,15,Ash,Body,1);
    }
    else if(!Shelf)Type(TEXT("滚轮  翻行"),X+888,Y+667,105,15,Ash);
    if(Picked&&Space->bPressed&&OverCell>=0)
    {
        const int K=Space->InHand.Kind;
        const int A=Anchor(*Space,OverArea,OverCell);
        const auto D=FogStore::Shape(K,Space->bTurning);
        const auto B=Layout.Rect(OverArea,A>=0?A:OverCell,D);
        bool Good=A>=0&&Accepts(OverArea,K);
        if(Good&&!IsShelf(OverArea))
        {
            FFogGrid Grid(Cols(OverArea),OverArea==TravelBag?Layout.BagCells:Cols(OverArea)*Rows(OverArea,L));
            auto Other=OverArea==TravelBag?Fit.Packed:OverArea==CabinStock::Depot?Available:Stores;
            if(Space->CarryFrom==OverArea)Other.RemoveSingle(Space->InHand);
            if(OverArea==TravelBag)
            {
                auto Preview=Fit;
                FString Reason;
                Preview.Packed=MoveTemp(Other);
                Good=Preview.PackTile(L,{K,A,Space->bTurning,Space->InHand.State},Reason);
            }
            else Good=Grid.Restore(Other)&&Grid.Fits({K,A,Space->bTurning});
        }
        else if(Good)
            Good=Cabinet&&FogStore::IsSidearm(K)?A==5+K-FogStore::Sidearms:
                (A<(Cabinet?5:6)&&(Find(Stores,Site,A)<0||(Space->CarryFrom==Site&&A==Space->InHand.Cell)));
        const bool AmmoDrop=Good&&Shared(OverArea)&&(FogStore::Rounds(K)||FogStore::Rounds(Space->InHand.State.Seated));
        const bool Risk=AmmoDrop&&AtRisk(L,{K,A,Space->bTurning,Space->InHand.State});
        const auto Tone=!Good?Alert:Risk?Warm:Moss;
        if(AmmoDrop)
        {
            Panel(M-3,Y+647,483,38,Carbon);
            Type(Risk?FString::Printf(TEXT("此处会被抽查，整件移到前 %d 行可免检"),L.ReadyRows()):FString(TEXT("可在这里寄存弹药，整件免检")),
                M,Y+666,478,16,Tone,Heavy);
        }
        const float W=FMath::Min(B.W,Layout.X+(OverArea==CabinStock::Depot?364:OverArea==TravelBag?437+Unit*Cols(TravelBag):1221)-B.X);
        const float T=FMath::Max(B.Y,Y+118),H=FMath::Min(B.Y+B.H,OverArea==TravelBag?GridEnd:Y+628)-T;
        if(H>0){Panel(B.X,T,W,H,Opacity(Tone,.31f));Panel(B.X,T,W,2,Tone);}
    }
}
