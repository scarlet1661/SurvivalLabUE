#include "FogService.h"
#include "RidgeController.h"
#include "FogGridLayers.h"
#include "FogDropNote.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"

int32 ARidgeHUD::DropAt(FVector2D Point)const
{
    if(CellSide<1||(BoardMaxY>BoardMinY&&(Point.Y<BoardMinY||Point.Y>=BoardMaxY)))return INDEX_NONE;
    const auto GridPoint=(Point-BoardAt)/CellSide;
    const int Col=FMath::FloorToInt(GridPoint.X)-GrabCell.X;
    const int Row=FMath::FloorToInt(GridPoint.Y)-GrabCell.Y;
    return Col<0||Col>=Board.Width||Row<0||Row*Board.Width+Col>=Board.Capacity?INDEX_NONE:Row*Board.Width+Col;
}
int32 ARidgeHUD::SafeCellAt(FVector2D Point)const
{
    if((BoardPage!=EFogPage::Inventory&&BoardPage!=EFogPage::Transfer)||SafeSide<1.f)return INDEX_NONE;
    const auto D=(Point-SafeAt)/SafeSide;
    if(D.X<0||D.Y<0||D.X>=SafeBoard.Width||D.Y>=SafeBoard.Capacity)return INDEX_NONE;
    const int At=int(D.Y)*SafeBoard.Width+int(D.X);
    return At<SafeBoard.Capacity?At:INDEX_NONE;
}
FFogTile ARidgeHUD::SafeDrop(int32 Kind,int32 Hovered)const
{
    const int Col=Hovered%SafeBoard.Width-GrabCell.X;
    const int Row=Hovered/SafeBoard.Width-GrabCell.Y;
    return {Kind,Col<0||Row<0?INDEX_NONE:Row*SafeBoard.Width+Col,bTurnTile};
}
bool ARidgeHUD::OverQuick(FVector2D Point)const
{
    return PocketCellAt(Point)!=INDEX_NONE;
}
bool ARidgeHUD::OverDiscard(FVector2D Point)const
{
    const auto D=Point-DiscardAt;
    return BoardPage==EFogPage::Inventory&&D.X>=0&&D.X<161&&D.Y>=0&&D.Y<43;
}
bool ARidgeHUD::BeginDrag(ARidgeController* PC,FVector2D Point)
{
    if(PC->Page!=BoardPage)return false;
    DragPart={};PartSource=INDEX_NONE;
    GrabCell=FIntPoint::ZeroValue;
    if(PC->AtFittingDesk()&&StagedSide>0)
    {
        const int Hit=StagedCell(Point);
        const int Pick=StagedBag.At(Hit);
        if(StagedBag.Tiles.IsValidIndex(Pick))
        {
            auto* V=PC->Voyage();
            if(!V||V->Suspended()||V->DeskPack.Goal||StagedBag.Tiles!=V->Selected.Packed)return true;
            const auto T=StagedBag.Tiles[Pick];
            PC->FocusFitting(false);PC->PickRow(FogStore::Pack);PC->BagPick=Pick;
            LastRifleClick=-10.;
            DragPart=T;bPartOnSecond=V->Selected.bSecondActive;
            DragPacked=Pick;DragKind=T.Kind;DragSpec=T.State;bTurnTile=T.bTurned;
            GrabCell={Hit%StagedBag.Width-T.Cell%StagedBag.Width,Hit/StagedBag.Width-T.Cell/StagedBag.Width};
            if(auto* Ch=PC->Runner())Ch->ItemCue(T.Kind);
            return true;
        }
    }
    if(PC->Page==EFogPage::Transfer)
    {
        const int Hit=SearchCellAt(Point);
        const int Pick=Hit<0?FallenPickAt(Point):SearchBoard.At(Hit);
        if(SearchItems.IsValidIndex(Pick))
        {
            auto* Run=PC->Fog();
            if(!Run||!Run->bReady||Run->R().bEnded||SearchSerial<0||PC->SearchId!=SearchSerial)return false;
            const auto& T=SearchItems[Pick];
            PC->MessageEnd=0;PC->PickRow(T.Kind);PC->SearchPick=Pick;
            DragSearch=Pick;bTurnTile=T.bTurned;
            if(FogStore::IsInsert(T.Kind)&&!Run->R().Runners.IsEmpty())
            {DragPart=T;PartSource=SearchSerial;bPartOnSecond=Run->Player().Worn.bSecondActive;}
            if(Hit>=0)GrabCell=FIntPoint(Hit%SearchBoard.Width-T.Cell%SearchBoard.Width,Hit/SearchBoard.Width-T.Cell/SearchBoard.Width);
            if(PC->Runner())PC->Runner()->ItemCue(T.Kind);
            return true;
        }
    }
    if(CellSide<1)return false;
    const int Cell=DropAt(Point);
    const int Item=Board.At(Cell);
    if(!Board.Tiles.IsValidIndex(Item))return false;
    const auto& T=Board.Tiles[Item];
    if(PC->AtFittingDesk())
    {
        PC->FocusFitting(true);
        auto* V=PC->Voyage();
        if(!V||V->Suspended()||V->LockerItems()!=Board.Tiles)return false;
        const int StockRow=V->Ledger.Shelves.IndexOfByKey(T);
        PC->PickRow(StockRow);
        if(RifleTap(PC,Point,StockRow))return true;
    }
    else
    {
        auto* Run=PC->Fog();
        if(!Run||!Run->bReady||Run->R().bEnded||Run->Player().Layout!=Board.Tiles)return false;
        PC->MessageEnd=0;PC->PickRow(T.Kind);PC->BagPick=Item;
        if(RifleTap(PC,Point,Item))return true;
        if(FogStore::IsInsert(T.Kind)||FogStore::IsMag(T.Kind)){DragPart=T;bPartOnSecond=Run->Player().Worn.bSecondActive;}
    }
    DragIndex=Item;bTurnTile=T.bTurned;
    if(PC->Runner())PC->Runner()->ItemCue(T.Kind);
    GrabCell=FIntPoint(Cell%Board.Width-T.Cell%Board.Width,Cell/Board.Width-T.Cell/Board.Width);
    return true;
}
int32 ARidgeHUD::WearSlotAt(FVector2D Point,int32 Kind)const
{
    using namespace FogStore;
    const bool Fitting=BoardPage==EFogPage::Warehouse||BoardPage==EFogPage::Loadout;
    if((!Fitting&&BoardPage!=EFogPage::Inventory&&BoardPage!=EFogPage::Transfer)||!IsWearable(Kind))return INDEX_NONE;
    for(const auto& B:Buttons)
    {
        if(B.Key!=(Fitting?EKeys::F9:EKeys::BackSpace)||(Fitting&&B.P.X>=BoardAt.X)||
            !FMath::IsWithin(B.Index,0,WearSlots)||FamilySlot(B.Index)!=SlotOf(Kind))continue;
        const auto D=Point-B.P;
        if(D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y)return B.Index;
    }
    return INDEX_NONE;
}
// A drag survives one or more redraws, including the next search reveal.
// Keep the pressed physical tile, never reinterpret its row as a new find.
bool ARidgeHUD::RefitDrag(ARidgeController* PC,FVector2D Point,bool Preview)
{
    using namespace FogStore;
    using namespace FogStyle;
    if(!PC||BoardPage!=PC->Page||(BoardPage!=EFogPage::Inventory&&BoardPage!=EFogPage::Transfer)||
        (DragSearch<0&&DragIndex<0)||!IsInsert(DragPart.Kind))return false;
    const bool Search=DragSearch>=0;
    auto* Run=PC->Fog();
    if(!Run||!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty())return true;
    const auto& W=Run->Player();
    const auto& GearSet=W.Worn;
    const bool Plate=IsPlate(DragPart.Kind);
    const FHotspot* Hit=nullptr;
    for(const auto& B:Buttons)
    {
        if((B.Key!=EKeys::BackSpace&&!B.bPin)||!FMath::IsWithin(B.Index,0,WearSlots))continue;
        const auto D=Point-B.P;
        const bool OverSlot=D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y;
        if(OverSlot)Hit=&B;
        if(Preview&&!OverSlot&&!B.bPin&&GearSet.Rank[B.Index]>0&&FamilySlot(B.Index)==(Plate?Vest:Primary))
        {
            Panel(B.P.X,B.P.Y,B.Size.X,2,Moss);
            Panel(B.P.X,B.P.Y+B.Size.Y-2,B.Size.X,2,Opacity(Moss,.65f));
        }
    }
    if(!Hit)return false;
    const int Slot=Hit->Index;
    bool Fits=false;
    FString Hint;
    if(PC->Choice!=DragPart.Kind||Board.Tiles!=W.Layout||
        (Search?(SearchSerial!=PC->SearchId||SearchSerial!=PartSource||PC->SearchPick!=DragSearch||
            !SearchItems.IsValidIndex(DragSearch)||SearchItems[DragSearch]!=DragPart):
            (PC->BagPick!=DragIndex||!W.Layout.IsValidIndex(DragIndex)||W.Layout[DragIndex]!=DragPart))||
        (!Plate&&bPartOnSecond!=GearSet.bSecondActive))
        Hint=TEXT("物品已移动，请重新选择");
    else if(FamilySlot(Slot)!=(Plate?Vest:Primary))
        Hint=Plate?TEXT("请拖到防弹衣"):TEXT("请拖到主武器");
    else
    {
        const int Socket=FogService::FieldSocket(DragPart.Kind,GearSet.Details[Slot]);
        Fits=FogService::Refit(*Run,Slot,Socket,&DragPart,Hint,Search?SearchSerial:INDEX_NONE,Preview);
    }
    if(!Preview)
    {
        if(Fits)
        {
            PC->PickRow(Kind(Slot,GearSet.Rank[Slot]));
            PC->WearPick=Slot;
        }
        PC->Notice(Hint);
        return true;
    }
    if(Fits)
    {
        const auto& Spec=GearSet.Details[Slot];
        const int Socket=FogService::FieldSocket(DragPart.Kind,Spec);
        const int Old=Plate?PlateKind((Socket?Spec.Back:Spec.Front).Rank):
            IsLens(DragPart.Kind)?LensKind(Spec.Sight):Fitting(Socket,Spec.Part(Socket));
        if(Old>=0)
        {
            FogDrop::Target(*this,*Hit,true);
            FogDrop::Hint(*this,Point,true,FogDrop::Action(FogFitNote::Target(Slot,Socket,GearSet),DragPart.Kind,Old),
                FogDrop::Route(Old,Search?TEXT("背包"):TEXT("背包原格")));
            return true;
        }
    }
    const auto Hue=Fits?Moss:Alert;
    const auto A=Hit->P,D=Hit->Size;
    Panel(A.X,A.Y,D.X,D.Y,Opacity(Hue,.19f));
    Panel(A.X,A.Y,D.X,2,Hue);
    Panel(A.X,A.Y+D.Y-2,D.X,2,Hue);
    Panel(A.X,A.Y,2,D.Y,Hue);
    Panel(A.X+D.X-2,A.Y,2,D.Y,Hue);
    const float TipW=278.f;
    const float X=FMath::Clamp(float(A.X+.5*D.X)-TipW*.5f,8.f,FMath::Max(8.f,Width-TipW-8.f));
    const float Y=A.Y>110?A.Y-46:A.Y+D.Y+5;
    Panel(X,Y,TipW,41,Carbon);
    Panel(X,Y,3,41,Hue);
    Model(FogService::CurrentModel(DragPart.Kind,DragPart.State),X+7,Y+1,39);
    Type(Hint,X+50,Y+21,TipW-59,16,Hue,Heavy);
    return true;
}

// A loose packet can meet a real magazine in either of the player's two
// containers. Use the raw hit cell (including the bottom half of a long slot).
bool ARidgeHUD::PackDrag(ARidgeController* PC,FVector2D Point,bool Preview)
{
    using namespace FogStore;
    using Place=EFogItemPlace;
    if(!PC||BoardPage!=PC->Page||DragWear>=0||(DragIndex<0&&DragQuick<0&&DragSearch<0&&DragPacked<0))return false;
    const bool Home=PC->AtFittingDesk(),Trade=PC->Page==EFogPage::Transfer;
    const bool Found=DragSearch>=0,FromBag=DragIndex>=0;
    const bool Packed=Home&&DragPacked>=0;
    const int Source=Found?DragSearch:FromBag?DragIndex:Packed?DragPacked:DragQuick;
    if(!Home&&PC->Page!=EFogPage::Inventory&&!Trade)return false;
    auto* Run=Home?nullptr:PC->Fog();
    auto* V=Home?PC->Voyage():nullptr;
    if(Home)
    {
        if(!V||V->DeskPack.Goal||V->Suspended()||V->LockerItems()!=Board.Tiles)return false;
    }
    else if(!Run||!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()||
        Board.Tiles!=Run->Player().Layout||(Trade&&PC->SearchId!=SearchSerial))return false;
    const auto Ready=(Home?V->Selected:Run->Player().Worn).PocketGrid();
    const auto& Sources=Found?SearchItems:FromBag?Board.Tiles:Packed?V->Selected.Packed:Ready.Tiles;
    if(!Sources.IsValidIndex(Source))return false;
    const auto& Part=Sources[Source];
    if(!Home&&FromBag&&(IsInsert(Part.Kind)||IsMag(Part.Kind)))
    {
        const int Over=Board.At(DropAt(Point+FVector2D(GrabCell)*CellSide));
        if(Board.Tiles.IsValidIndex(Over)&&Over!=Source)
        {
            FFogGunTarget Target;
            Target.Piece=Board.Tiles[Over];Target.bInPack=true;
            Target.Shell=Target.Piece.State.Seated;Target.Order=Target.Piece.State.SeatedLayers;
            if(Target.Carrier()||RifleGun(Target.Piece.Kind))
            {
                const int At=IsMag(Part.Kind)?FFogGunTarget::Well:FogService::FieldSocket(Part.Kind,Target.Piece.State);
                FString Note;
                const bool Fits=PC->BagPick==Source&&Part==DragPart&&Target.Carrier()==IsPlate(Part.Kind)&&
                    FogService::RefitPack(*Run,Target,At,&Part,Note,Preview);
                if(Note.IsEmpty())Note=TEXT("配件或位置不匹配");
                if(Preview)FogDrop::Hint(*this,Point,Fits,Fits?FogDrop::Action(FogStore::Label(Target.Piece.Kind),Part.Kind,Target.Installed(At)):Note,
                    Fits?FogDrop::Route(Target.Installed(At),TEXT("背包")):FString(TEXT("松开不更改装配")));
                else
                {
                    if(Fits){PC->PickRow(Target.Piece.Kind);PC->BagPick=Run->Player().Layout.IndexOfByKey(Target.Piece);}
                    PC->Notice(Note);
                }
                return true;
            }
        }
    }
    if(!Found&&IsMag(Part.Kind)&&(!Home||Packed||DragQuick>=0))
    {
        int Slot=WearSlotAt(Point,Kind(Primary,1));
        if(Slot<0)Slot=WearSlotAt(Point,Sidearms);
        if(Slot<0)return false;
        const bool Quick=DragQuick>=0;
        const auto& Fit=Home?V->Selected:Run->Player().Worn;
        FString Hint;
        bool Fits=false;
        if((Quick?PC->ReservePick:PC->BagPick)!=Source||Part!=DragPart||Fit.bSecondActive!=bPartOnSecond)
            Hint=TEXT("物品已移动，请重新选择");
        else if(const TCHAR* Why=WellIssue(Fit.GunAt(Slot),Part.Kind))Hint=Why;
        else if(Home)
        {
            FFogGunTarget Gun;
            if(!V->InspectRifle(INDEX_NONE,Slot,Gun))Hint=TEXT("这把枪暂不能装配");
            else
            {
                Fits=V->RefitRifle(Gun,FFogGunTarget::Well,&Part,Quick?EFogMagOrigin::Pocket:EFogMagOrigin::Bag,
                    Preview?&Hint:nullptr);
                if(!Preview)Hint=V->Report;
            }
        }
        else Fits=Run->RefitMagazine(Slot,&Part,Quick,Hint,Preview);
        if(Preview)
        {
            const int Old=Home?Fit.Attached(Slot):Slot==SideSlot?Fit.Details[Slot].Seated:Run->Player().MountedSupply(Slot);
            const auto Dest=Slot==SideSlot?TEXT("手枪"):Slot==Fit.PrimaryAt(0)?TEXT("主武器 01"):TEXT("主武器 02");
            if(Fits)FogDrop::Hint(*this,Point,true,FogDrop::Action(Dest,Part.Kind,Old),
                FogDrop::Route(Old,Quick?TEXT("快取原位"):TEXT("背包原格")));
            else FogDrop::Hint(*this,Point,false,Hint,TEXT("松开不更改装配"));
        }
        else if(Home)
        {
            V->Report=Hint;
            if(Fits)
            {
                PC->BagPick=PC->ReservePick=INDEX_NONE;
                PC->FocusFitting(false);PC->Choice=FamilySlot(Slot);
                PC->bEditOther=Slot==OtherPrimary;PC->SyncFitting();
                if(auto* Ch=PC->Runner())Ch->ItemCue(DragKind,true);
            }
        }
        else if(!Fits)PC->Notice(Hint);
        else if(Run->Player().Activity==EFogActivity::Charge||(Slot==SideSlot&&PC->Runner()&&PC->Runner()->bSideOut))
        {
            PC->ViewPage(EFogPage::Field);
            if(PC->bWasActive)PC->SetCapture(true);
        }
        else {PC->PickRow(INDEX_NONE);PC->Notice(Hint);}
        return true;
    }
    if(Home&&FromBag&&(IsMag(Part.Kind)||IsInsert(Part.Kind)))
    {
        const int StockRow=V->Ledger.Shelves.IndexOfByKey(Part);
        if(StockRow<0||PC->Choice!=StockRow)return false;
        const bool Plate=IsPlate(Part.Kind);
        const auto& Fit=V->Selected;
        const FHotspot* Card=nullptr;
        for(const auto& B:Buttons)
        {
            if(B.Key!=EKeys::F9||B.P.X>=BoardAt.X||!FMath::IsWithin(B.Index,0,WearSlots))continue;
            const auto D=Point-B.P;
            if(D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y)Card=&B;
            else if(Preview&&!B.bPin&&Fit.Rank[B.Index]&&
                (FamilySlot(B.Index)==(Plate?Vest:Primary)||(B.Index==SideSlot&&IsMag(Part.Kind)))&&
                (!IsMag(Part.Kind)||FitsWell(Fit.GunAt(B.Index),Part.Kind)))
                Panel(B.P.X,B.P.Y,B.Size.X,2,FogStyle::Moss);
        }
        const int Slot=Card?Card->Index:INDEX_NONE;
        const int Hover=Board.At(DropAt(Point+FVector2D(GrabCell)*CellSide));
        const bool Shelf=!Card&&Board.Tiles.IsValidIndex(Hover)&&
            (Plate?IsGear(Board.Tiles[Hover].Kind)&&SlotOf(Board.Tiles[Hover].Kind)==Vest:
                IsSidearm(Board.Tiles[Hover].Kind)||RifleGun(Board.Tiles[Hover].Kind));
        if(!Card&&!Shelf)return false;
        FString Reason,Destination;
        int Previous=INDEX_NONE;
        bool Fits=false;
        FFogGunTarget Gun;
        if(Card&&FamilySlot(Slot)!=(Plate?Vest:Primary)&&!(Slot==SideSlot&&IsMag(Part.Kind)))
            Reason=Plate?TEXT("插板需要防弹衣"):IsMag(Part.Kind)?TEXT("请拖到匹配的枪械"):TEXT("请拖到主武器");
        else if(Card&&!Fit.Rank[Slot])Reason=Plate?TEXT("先穿上防弹衣"):TEXT("先装备武器");
        else if(Plate&&!Shelf)
        {
            const auto& Armor=Fit.Details[Slot];
            const int At=FogService::FieldSocket(Part.Kind,Armor);
            Previous=PlateKind((At?Armor.Back:Armor.Front).Rank);
            Destination=FogFitNote::Target(Slot,At,Fit);
            Fits=FogService::Submit(*V,At?FogService::ETask::SetBack:FogService::ETask::SetFront,
                Slot,Part.Kind-Plates,StockRow,V->Ledger.Revision,Preview?&Reason:nullptr);
        }
        else
        {
            const int Row=Shelf?V->Ledger.Shelves.IndexOfByKey(Board.Tiles[Hover]):INDEX_NONE;
            const int At=Plate?FogService::FieldSocket(Part.Kind,Board.Tiles[Hover].State):
                IsMag(Part.Kind)?FFogGunTarget::Well:IsLens(Part.Kind)?FFogGunTarget::Glass:(Part.Kind-Fittings)/2;
            if(!V->InspectRifle(Row,Slot,Gun))Reason=TEXT("这把枪暂不能装配");
            else
            {
                Previous=Gun.Installed(At);
                Destination=Shelf?FogStore::Label(Gun.Piece.Kind):Slot==SideSlot?FString(TEXT("手枪")):
                    FString::Printf(TEXT("主武器 %02d"),Slot==Fit.PrimaryAt(0)?1:2);
                Fits=V->RefitRifle(Gun,At,&Part,EFogMagOrigin::Shelf,Preview?&Reason:nullptr);
            }
        }
        if(Preview)
        {
            if(Card)FogDrop::Target(*this,*Card,Fits);
            else
            {
                const auto& Target=Board.Tiles[Hover];
                const auto Size=Shape(Target.Kind,Target.bTurned);
                const float A=BoardAt.X+CellSide*(Target.Cell%Board.Width);
                const float B=BoardAt.Y+CellSide*(Target.Cell/Board.Width);
                const float VisibleY=FMath::Max(BoardMinY,B),Bottom=FMath::Min(BoardMaxY,B+Size.Y*CellSide);
                if(Bottom>VisibleY)Panel(A,VisibleY,Size.X*CellSide,Bottom-VisibleY,FogStyle::Opacity(Fits?FogStyle::Moss:FogStyle::Alert,.24f));
            }
            if(Fits)FogDrop::Hint(*this,Point,true,FogDrop::Action(Destination,Part.Kind,Previous),
                FogDrop::Route(Previous,TEXT("储物柜")));
            else FogDrop::Hint(*this,Point,false,Reason.IsEmpty()?TEXT("无法装配"):Reason,TEXT("松开不更改装配"));
        }
        else if(!Reason.IsEmpty())V->Report=Reason;
        else if(Fits)
        {
            LastRifleClick=-10.;
            if(Shelf)PC->ShelfMark=Gun.Piece;
            PC->FocusFitting(Shelf);
            PC->Choice=Shelf?V->Ledger.Shelves.IndexOfByKey(Gun.Piece):FamilySlot(Slot);
            PC->bEditOther=Slot==OtherPrimary;PC->SyncFitting();
            if(auto* Ch=PC->Runner())Ch->ItemCue(Part.Kind,true);
        }
        return true;
    }
    if(!IsBox(Sources[Source].Kind))return false;
    const auto& PacketTile=Sources[Source];
    if(Found?(!Trade||PC->SearchPick!=Source||PC->Choice!=PacketTile.Kind):FromBag?
        (Home?PC->Choice!=V->Ledger.Shelves.IndexOfByKey(PacketTile):PC->BagPick!=Source):
        PC->ReservePick!=Source||DragKind!=PacketTile.Kind||!(DragSpec==PacketTile.State))return false;
    const int Pocket=PocketCellAt(Point);
    const int Remote=Trade?SearchCellAt(Point):INDEX_NONE;
    const bool ToCache=Remote>=0;
    const bool IntoBag=Pocket<0&&!ToCache;
    const auto& Grid=ToCache?SearchBoard:IntoBag?Board:Ready;
    const int Index=Grid.At(ToCache?Remote:IntoBag?DropAt(Point):Pocket);
    if(!Grid.Tiles.IsValidIndex(Index))return false;
    const auto& End=Grid.Tiles[Index];
    const bool Joining=IsBox(End.Kind);
    if(!Joining&&(!IsMag(End.Kind)||Found||ToCache))return false;
    const Place Src=Found?Place::Cache:FromBag?Place::Pack:Place::Pocket;
    const Place Dest=ToCache?Place::Cache:IntoBag?Place::Pack:Place::Pocket;
    if(Src==Dest&&PacketTile==End)return false;
    if(!Home&&Run->Player().Activity!=EFogActivity::None&&!Found)return false;
    if(ToCache)
    {
        const auto* Bin=Run->R().Cache(SearchSerial);
        if(!Bin||!Bin->bSearched)return false;
    }
    int Next=End.Kind,LeftOver=PacketTile.Kind;
    const int Added=StackRounds(Next,LeftOver);
    const bool Accept=(Joining?Added>0:CanTopUp(End.Kind,PacketTile.Kind))&&
        !(Home&&V->Selected.Borrowed()&&(!IntoBag||!FromBag));
    const auto Why=Calibre(End.Kind)!=Calibre(PacketTile.Kind)?TEXT("口径不符"):Joining?(Family(End.Kind)!=Family(PacketTile.Kind)?TEXT("不同弹种不能合并"):TEXT("无法继续堆叠")):
        Rounds(End.Kind)==ClipSize(End.Kind)?TEXT("弹匣已满"):TEXT("无法装入该弹匣");
    if(Preview)
    {
        const float D=ToCache?SearchSide:IntoBag?CellSide:QuickSide;
        const auto Start=Pocket>=0?PocketSites[End.Cell]:(ToCache?SearchAt:BoardAt)+D*FVector2D(End.Cell%Grid.Width,End.Cell/Grid.Width);
        const auto Dim=Shape(End.Kind,End.bTurned);
        const auto Ink=Accept?FogStyle::Moss:FogStyle::Alert;
        Panel(Start.X,Start.Y,Dim.X*D,Dim.Y*D,FogStyle::Opacity(Ink,.46f));
        const FString Title=!Accept?FString(TEXT("×")):Joining?FString::Printf(TEXT("+%d"),Added):FString(TEXT("压弹"));
        Type(Title,Start.X,Start.Y+D*Dim.Y*.5,D*Dim.X,14,FogStyle::Ivory,FogStyle::Heavy,.5f);
        if(Accept)
        {
            const int Count=Joining?Added:FMath::Min(Rounds(PacketTile.Kind),ClipSize(End.Kind)-Rounds(End.Kind));
            const auto To=ToCache?TEXT("容器"):!IntoBag?TEXT("快取"):Home?TEXT("储物柜"):TEXT("背包");
            FogDrop::Hint(*this,Point,true,FString::Printf(TEXT("%s  ·  %s %d 发"),To,Joining?TEXT("合并"):TEXT("可压入"),Count),
                Home&&!Joining?FString(TEXT("松开装入    /    Shift 选数量")):FString::Printf(TEXT("%d → %d 发    /    原堆余 %d 发"),Rounds(End.Kind),Rounds(End.Kind)+Count,Rounds(PacketTile.Kind)-Count));
        }
        else FogDrop::Hint(*this,Point,false,Why,TEXT("松开不移动"));
    }
    else if(!Accept)
    {
        if(Home)V->Report=Why;
        else PC->Notice(Why);
    }
    else if(Joining)
    {
        const bool Done=Home?V->TransferRounds(&End,!IntoBag,false,INDEX_NONE,&PacketTile,!FromBag):
            Run->StackPacket(SearchSerial,Src,PacketTile,Dest,End);
        if(Done)
        {
            PC->PickRow(INDEX_NONE);
            if(Home)
            {
                PC->SyncFitting();
                if(PC->Runner())PC->Runner()->ItemCue(End.Kind,true);
            }
        }
    }
    else if(Home)
    {
        const bool Choose=PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);
        if(!V->BeginDeskPack(End,IntoBag,PacketTile,FromBag))
            V->Report=TEXT("物品已变化，请重新选择。");
        else if(Choose)PC->PickRow(INDEX_NONE);
        else if(V->ConfirmDeskPack())
        {
            PC->PickRow(INDEX_NONE);PC->ReservePick=INDEX_NONE;PC->SyncFitting();
            if(PC->Runner())PC->Runner()->ItemCue(End.Kind,true);
        }
    }
    else if(Run->BeginPacking(Run->Player(),false,Index,Source,IntoBag,FromBag))PC->PickRow(INDEX_NONE);
    return true;
}

void ARidgeHUD::ReleaseDrag(ARidgeController* PC,FVector2D Point)
{
    // A rejected move is still a drag, never the first click on a rifle.
    if((DragIndex>=0||DragWear>=0)&&PC&&
        ((Point-LastRiflePoint).SizeSquared()>16.||bTurnTile!=LastRifle.bTurned))LastRifleClick=-10.;
    if(StageDrag(PC,Point,false)||RefitDrag(PC,Point,false)||PackDrag(PC,Point,false)){CancelDrag();return;}
    if(PC&&PC->Page==EFogPage::Transfer&&ReleaseSearch(PC,Point)){CancelDrag();return;}
    const int Item=DragIndex,Quick=DragQuick,Wear=DragWear,SourceKind=DragKind;
    const FFogSpec SourceSpec=DragSpec;
    CancelDrag();
    if(!PC)return;
    if(PC->AtFittingDesk())
    {
        using namespace FogStore;
        auto* V=PC->Voyage();
        if(!V||V->Suspended()||PC->Page!=BoardPage||V->LockerItems()!=Board.Tiles)return;
        const auto& Fit=V->Selected;
        const int Pocket=PocketCellAt(Point);
        if(Quick>=0)
        {
            if(PC->ReservePick!=Quick||!Fit.Pouches.IsValidIndex(Quick)||Fit.Pouches[Quick]!=SourceKind||
                !(FFogSpec::Magazine(Fit.LayersAt(Quick))==SourceSpec))return;
            if(Pocket>=0)
            {
                const int Cell=Fit.PocketAnchor(SourceKind,Pocket);
                if(Cell>=0&&Fit.PocketGrid().At(Cell)==Quick)return;
                auto Candidate=Fit;
                const int Moved=Cell<0?INDEX_NONE:Candidate.ShiftPocket(Quick,Cell);
                if(Moved<0){V->Report=TEXT("袋位不合适，已保留原位。");return;}
                if(!V->SetFit(Candidate))return;
                PC->ReservePick=Moved;
            }
            else
            {
                const int At=DropAt(Point);
                if(At<0)return;
                const FFogTile Drop(SourceKind,At,bTurnTile,SourceSpec);
                if(!V->StowQuick(Quick,Drop))return;
                PC->FocusFitting(true);
                PC->Choice=V->Ledger.Shelves.IndexOfByKey(Drop);
                PC->ShelfMark=Drop;
            }
            PC->SyncFitting();
            if(auto* Ch=PC->Runner())Ch->ItemCue(SourceKind,true);
            return;
        }
        if(!Board.Tiles.IsValidIndex(Item))return;
        const auto& Src=Board.Tiles[Item];
        const int Row=V->Ledger.Shelves.IndexOfByKey(Src);
        if(Row<0||PC->Choice!=Row)return;
        if(Pocket>=0)
        {
            const int Anchor=Fit.PocketAnchor(Src.Kind,Pocket);
            if(!PocketItem(Src.Kind)||Anchor<0||!Fit.PocketFits(Src.Kind,Anchor))
            {V->Report=TEXT("位置不合适，物品仍在储物柜");return;}
            if(!V->AddSupply(Src.Kind,Row,Anchor))return;
            PC->FocusFitting(false);PC->ReservePick=Fit.PocketGrid().At(Anchor);
            PC->SyncFitting();
            if(auto* Ch=PC->Runner())Ch->ItemCue(Src.Kind,true);
            return;
        }
        const int Mount=WearSlotAt(Point,Src.Kind);
        if(Mount>=0)
        {
            const int Before=Fit.Appearance();
            if(!V->Choose(Mount,GradeOf(Src.Kind),Row))return;
            PC->FocusFitting(false);PC->Choice=FamilySlot(Mount);
            PC->bEditOther=Mount==OtherPrimary&&Fit.Rank[OtherPrimary]>0;
            PC->SyncFitting();
            if(auto* Ch=PC->Runner())Ch->GearCue(Before);
            return;
        }
        if(DropAt(Point)<0)return;
    }
    if(PC->Page==EFogPage::Inventory||(PC->Page==EFogPage::Transfer&&Wear>=0))
    {
        auto* Run=PC->Fog();
        if(BoardPage!=PC->Page||!Run||!Run->bReady||Run->R().bEnded)return;
        const auto& W=Run->Player();
        if(W.Layout!=Board.Tiles)return;
        if(Wear!=INDEX_NONE)
        {
            if(PC->WearPick!=Wear||!FogStore::IsWearable(SourceKind)||!FMath::IsWithin(Wear,0,FogStore::WearSlots)||
               FogStore::SlotOf(SourceKind)!=FogStore::FamilySlot(Wear)||W.Worn.Details[Wear]!=SourceSpec||
               W.Worn.Rank[Wear]!=FogStore::GradeOf(SourceKind))return;
            if(OverDiscard(Point)){PC->FogKey(EKeys::Delete);return;}
            const int Over=WearSlotAt(Point,SourceKind);
            if(Over>=0&&FogStore::FamilySlot(Wear)==FogStore::Primary)
            {
                if(Over!=Wear)
                {
                    // Move between the two cards without changing what is held.
                    Run->Player().Worn.bSecondActive=!W.Worn.bSecondActive;
                    PC->PickRow(INDEX_NONE);
                }
                else if(Wear==FogStore::OtherPrimary)
                {
                    // Reserve the labelled corner for swapping. A click on the
                    // preview must keep the physical rifle stable for double-click.
                    for(const auto& B:Buttons)if(B.Key==EKeys::BackSpace&&B.Index==Wear&&!B.bPin)
                    {
                        const auto InSwitch=[&](FVector2D P)
                        {
                            const auto D=P-B.P;
                            return D.X>=B.Size.X-56&&D.X<B.Size.X&&D.Y>=0&&D.Y<32;
                        };
                        if(InSwitch(Point)&&InSwitch(LastRiflePoint)&&Run->SelectPrimary(true))
                        {
                            LastRifleClick=-10.;PC->PickRow(SourceKind);PC->WearPick=FogStore::Primary;
                        }
                        break;
                    }
                }
                return;
            }
            if(PC->Page==EFogPage::Transfer&&Over==Wear&&Wear==FogStore::Vest)return;
            if(PC->Page==EFogPage::Transfer&&Over==Wear)
            {
                if(Run->ChangeWear(SourceKind,INDEX_NONE,true,INDEX_NONE,nullptr,false,nullptr,Wear))PC->PickRow(INDEX_NONE);
                return;
            }
            const int Cell=DropAt(Point);
            if(Cell==INDEX_NONE)return;
            const FFogTile Drop(SourceKind,Cell,bTurnTile,W.Worn.Details[Wear]);
            if(Run->ChangeWear(SourceKind,INDEX_NONE,true,INDEX_NONE,&Drop,false,nullptr,Wear))
            {
                PC->PickRow(SourceKind);
                PC->BagPick=W.Layout.IndexOfByKey(Drop);
            }
            return;
        }
        if(OverDiscard(Point))
        {
            if(Quick!=INDEX_NONE&&PC->ReservePick==Quick&&W.Worn.Pouches.IsValidIndex(Quick)&&W.Worn.Pouches[Quick]==SourceKind)
                PC->FogKey(EKeys::Delete);
            else if(Item!=INDEX_NONE&&PC->BagPick==Item&&W.Layout.IsValidIndex(Item)&&W.Layout[Item].Kind==PC->Choice)
                PC->FogKey(EKeys::Delete);
            return;
        }
    }
    if(Quick!=INDEX_NONE)
    {
        // A press/release on the strip selects, but never discards the item.
        if(!PC||PC->ReservePick!=Quick||!(PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer))return;
        auto* Run=PC->Fog();
        if(!Run||!Run->bReady||Run->R().bEnded)return;
        const auto& W=Run->Player();
        const auto& Items=W.Worn.Pouches;
        if(!Items.IsValidIndex(Quick)||Items[Quick]!=SourceKind){PC->PickRow(0);return;}
        if(OverQuick(Point))
        {
            const int Cell=W.Worn.PocketAnchor(SourceKind,PocketCellAt(Point));
            if(W.Worn.PocketGrid().At(Cell)==Quick)return;
            const int To=Run->ReorderReserve(Quick,Cell);
            if(To>=0)PC->ReservePick=To;
            return;
        }
        if(!W.bHasPack||BoardPage!=PC->Page||W.Layout!=Board.Tiles)return;
        const int Cell=DropAt(Point);
        if(Cell==INDEX_NONE)return;
        const FFogTile Drop(SourceKind,Cell,bTurnTile,SourceSpec);
        if(Run->MoveReserve(SourceKind,Quick,INDEX_NONE,&Drop))PC->PickRow(0);
        return;
    }
    if(!PC||BoardPage!=PC->Page||!Board.Tiles.IsValidIndex(Item))return;
    const int What=Board.Tiles[Item].Kind;
    if(const int At=SafeCellAt(Point);At!=INDEX_NONE)
    {
        auto* Run=PC->Fog();
        if(!Run||!Run->bReady||Run->R().bEnded||Run->Player().Vault!=SafeBoard.Tiles)return;
        if(What<0||What>=Fog::Slots){PC->Notice(TEXT("保险箱只能放行动物资。"));return;}
        const FFogTile Drop=SafeDrop(What,At);
        if(Run->Protect(What,false,Item,&Drop))PC->PickRow(0);
        return;
    }
    if(OverQuick(Point)&&FogStore::PocketItem(What))
    {
        auto* Run=PC->Fog();
        if(Run&&Run->bReady&&!Run->R().bEnded&&Run->Player().Layout==Board.Tiles&&
            Run->MoveReserve(What,INDEX_NONE,Item,nullptr,Run->Player().Worn.PocketAnchor(What,PocketCellAt(Point))))
            PC->PickRow(INDEX_NONE);
        return;
    }
    if(AtWearSlot(Point,What))
    {
        auto* Run=PC->Fog();
        if(Run&&Run->bReady&&!Run->R().bEnded&&Run->Player().Layout==Board.Tiles&&Run->ChangeWear(What,INDEX_NONE,false,Item,nullptr,false,nullptr,WearSlotAt(Point,What)))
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
        if(!V||V->LockerItems()!=Board.Tiles||!V->ShiftStock(Board.Tiles[Item],Candidate.Tiles[Item]))return;
        PC->Choice=V->Ledger.Shelves.IndexOfByKey(Candidate.Tiles[Item]);
        PC->ShelfMark=Candidate.Tiles[Item];
        V->Report=FString::Printf(TEXT("储物柜    第 %d 行 · 第 %d 列"),At/FogStore::DepotWidth+1,At%FogStore::DepotWidth+1);
    }
    else
    {
        auto* Run=PC->Fog();
        if(!Run||!Run->bReady||Run->R().bEnded||Run->Player().Layout!=Board.Tiles)return;
        Run->Player().Layout=Candidate.Tiles;
    }
    Board=MoveTemp(Candidate);
    if(PC->Runner())PC->Runner()->ItemCue(What,true);
}

void ARidgeHUD::DrawTile(const FFogTile& T,int Cols,float X,float Y,float Side,bool Marked,bool Hover,bool Moving,
                         float ClipTop,float ClipBottom)
{
    using namespace FogStyle;
    const auto Size=FogStore::Shape(T.Kind,T.bTurned);
    const float A=X+(T.Cell%Cols)*Side+1.5f,Start=Y+(T.Cell/Cols)*Side+1.5f;
    const bool Clip=ClipBottom>ClipTop;
    const float B=Clip?FMath::Max(Start,ClipTop+1.5f):Start;
    const float W=Side*Size.X-3,H=(Clip?FMath::Min(Start+Side*Size.Y-3,ClipBottom-1.5f):Start+Side*Size.Y-3)-B;
    if(H<4||W<4)return;
    const bool Gear=FogStore::IsWearable(T.Kind);
    const bool Stock=FogStore::IsMag(T.Kind)||FogStore::IsBox(T.Kind);
    const auto Hue=Marked?Warm:Gear?FogStore::GradeOf(T.Kind)>1?Steel:Ash:
        Stock?Brass:T.Kind>=FogStore::Owned?Moss:T.Kind>=6?Brass:Ash;
    const float Light=Moving?1.f:Highlight(A,B,Hover);
    const auto Surface=Marked?SelectedInk:FMath::Lerp(SteelPlate,TabFill,Light);
    Wash(A,B,W,H,Surface,FMath::Lerp(Surface,Dark,.54f),true);
    if(FogStore::IsBox(T.Kind))Panel(A,B,W,3,RoundTint(FogStore::Family(T.Kind)));
    else Panel(A,B,W,2,Hue);
    float D=FMath::Min(W,H)-2;
    const float Shift=H>W*1.25f?6.f:0.f;
    if(T.bTurned||(Gear&&(FogStore::IsSidearm(T.Kind)||FogStore::SlotOf(T.Kind)==FogStore::Primary)))
        TileModel(FogService::CurrentModel(T.Kind,T.State),A+2,B+2,W-4,H-4,T.bTurned,false,T.State.Seated);
    else Model(FogService::CurrentModel(T.Kind,T.State),A+(W-D)*.5f,B+(H-D)*.5f-Shift,D,T.State.Seated);
    FogSheet::FScope Captions(Canvas,FogSheet::Badge);
    constexpr int SizePx=14;
    if(Gear&&(FogStore::IsSidearm(T.Kind)||FogStore::SlotOf(T.Kind)==FogStore::Primary)&&T.State.Seated>=0&&W>=54&&H>=42)
    {
        const int N=FogStore::Rounds(T.State.Seated);
        const auto Ammo=FString::Printf(TEXT("%d/%d发"),N,FogStore::ClipSize(T.State.Seated));
        const float ReadWidth=FMath::Min(W-2,65.f);
        const float LabelY=B+(FogStore::Endurance(T.Kind)?8:4);
        Panel(A+W-ReadWidth-1,LabelY,ReadWidth,16,Opacity(Dark,.91f));
        Type(Ammo,A+W-ReadWidth,LabelY+8,ReadWidth-2,14,N?Ivory:Warm,Body,.5f);
    }
    const int Max=FogStore::Endurance(T.Kind);
    if(Max)
    {
        const float Part=1.f-float(T.State.Wear)/Max;
        Meter(A+2,B+3,W-4,3,Part,Part>.45f?Moss:Warm);
    }
    if(Stock||Gear||FogStore::IsInsert(T.Kind))
    {
        // A shelf column is 22.5 units. Keep a two-digit amount legible
        // there and put its unit on the fixed shelf readout instead.
        const bool Compact=Stock&&W<36.f;
        const bool ShowCapacity=FogStore::IsMag(T.Kind)&&W>=42.f;
        if(Stock&&W>=29.f&&H>=42.f)
        {
            const float LabelWidth=FMath::Min(W,34.f);
            Panel(A,B+3,LabelWidth,15,Opacity(Dark,.89f));
            Type(FogStore::ShortGauge(T.Kind),A+1,B+10.5f,LabelWidth-2,14,
                FogStore::Calibre(T.Kind)==FogStore::ECalibre::Heavy?Warm:SeaGlass,Dial,.5f);
        }
        const FString S=ShowCapacity?FString::Printf(TEXT("%d/%d"),FogStore::Rounds(T.Kind),FogStore::ClipSize(T.Kind)):
            Stock?LexToString(FogStore::Rounds(T.Kind))+(Compact?TEXT(""):TEXT("发")):
            Max?LexToString(FogStore::Effective(T.Kind,T.State.Wear)):
            FogStore::RifleGun(T.Kind)?FString(FogStore::ShortGauge(T.Kind)):FString::ChrN(FogStore::GradeOf(T.Kind),'I');
        const float Bar=FMath::Min(W,ShowCapacity?43.f:Stock||FogStore::RifleGun(T.Kind)?36.f:(Side<41?22.f:28.f));
        const float Cap=FMath::Min(H,Compact?(H<22?13.f:15.f):17.f);
        Panel(A+W-Bar,B+H-Cap,Bar,Cap,Opacity(Dark,.96f));
        Type(S,A+W-Bar+.5f,B+H-Cap*.5f,Bar-1,SizePx,Stock?Ivory:Warm,Stock&&!Compact?Body:Dial,.5f);
    }
    if(!Stock&&W>88&&H>=37)
    {
        const float Span=W-(FogStore::RifleGun(T.Kind)?41:Gear||Max?33:8);
        Panel(A+1,B+H-19,Span+4,19,Opacity(Dark,.79f));
        Type(FogStore::Label(T.Kind),A+4,B+H-10,Span,14,Paper,Body);
    }
    if(Marked||Light>0.f)
    {
        // Draw outside the model and counter, in the gutter between cells.
        const auto Border=Marked?Warm:Opacity(SeaGlass,Light);
        const float Dp=Marked?2.f:1.f,L=A-1.f,V=B-1.f;
        Panel(L,V,W+2,Dp,Border);Panel(L,V,Dp,H+2,Border);
        Panel(L+W+2-Dp,V,Dp,H+2,Border);Panel(L,V+H+2-Dp,W+2,Dp,Border);
        if(Marked)
        {
            Panel(L,V,9,4,Border);
            Panel(L,V,4,FMath::Min(H,9.f),Border);
        }
    }
}
void ARidgeHUD::DrawGrid(ARidgeController* PC,const FFogGrid& Grid,float X,float Y,float Side,int Chosen,
                         FLinearColor Tint,bool Interactive,int32 BaseCells,int32 First,int32 Visible)
{
    using namespace FogStyle;
    const int Rows=(Grid.Capacity+Grid.Width-1)/Grid.Width;
    const int End=Visible?FMath::Min(Rows,First+Visible):Rows;
    const float TopY=Y,BottomY=Y+Side*(End-First);
    Y-=First*Side;
    if(Interactive)
    {
        if(BoardPage!=PC->Page||Board.Tiles!=Grid.Tiles||Board.Capacity!=Grid.Capacity)CancelDrag();
        Board=Grid;BoardAt=FVector2D(X,Y);CellSide=Side;BoardPage=PC->Page;
        BoardMinY=TopY;BoardMaxY=Visible?BottomY:TopY;
    }
    if(End>First)Panel(X-1,TopY-1,Side*Grid.Width+2,BottomY-TopY+2,Opacity(Tint,BaseCells>=0?.46f:.25f));
    for(int I=First*Grid.Width;I<End*Grid.Width;++I)
    {
        float U=X+I%Grid.Width*Side,V=Y+I/Grid.Width*Side;
        bool Locked=I>=Grid.Capacity;
        const bool Extra=BaseCells>=0&&I>=BaseCells&&!Locked;
        const auto Background=(I/Grid.Width)%2==0?FLinearColor(.011f,.024f,.031f):FLinearColor(.008f,.019f,.025f);
        Panel(U,V,Side-1,Side-1,Locked?Carbon:Extra?SelectedInk:Background);
        if(Extra)Panel(U+4,V+Side-5,Side-9,2,Opacity(Warm,.55f));
        if(Locked)Ink(U+8,V+Side-8,U+Side-8,V+8,Rule);
    }
    int Hot=-1;
    const bool Search=&Grid==&SearchBoard;
    const bool Staged=&Grid==&StagedBag;
    using FCueZone=FFogLanding;
    const auto Area=Search?FCueZone::Container:Staged?FCueZone::Bag:Interactive?
        (PC->AtFittingDesk()?FCueZone::Locker:FCueZone::Bag):
        (&Grid==&SafeBoard||PC->Page==EFogPage::Transfer)?FCueZone::Secure:FCueZone::AreaCount;
    if(Area!=FCueZone::AreaCount)
    {
        const auto* Job=PC->Fog();
        const bool Revealing=Search&&Job&&Job->bReady&&!Job->R().Runners.IsEmpty()&&Job->Player().Activity==EFogActivity::Search;
        ItemSignals.Observe(Area,Grid,Search?SearchSerial:Grid.Width,Revealing);
    }
    if(Interactive||Search||Staged||(SafeSide>0 && &Grid==&SafeBoard))
    {
        const auto Rel=(CursorPos-FVector2D(X,Y))/Side;
        if(Rel.X>=0&&Rel.X<Grid.Width&&Rel.Y>=First&&Rel.Y<End)
            Hot=Grid.At(int(Rel.X)+Grid.Width*int(Rel.Y));
    }
    for(int I=0;I<Grid.Tiles.Num();++I)
    {
        if((Interactive&&I==DragIndex)||(Search&&I==DragSearch)||(Staged&&I==DragPacked))continue;
        const auto& Piece=Grid.Tiles[I];
        const int Row=Piece.Cell/Grid.Width;
        if(Visible&&(Row>=End||Row+FogStore::Shape(Piece.Kind,Piece.bTurned).Y<=First))continue;
        if(Interactive&&PC->AtFittingDesk()&&PC->Voyage()->DeskPack.Goal)
        {
            const auto Temp=PC->Voyage()->DeskTile(Grid.Tiles[I],true);
            if(Temp.Kind>=0)DrawTile(Temp,Grid.Width,X,Y,Side,I==Chosen,I==Hot,false,TopY,BottomY);
            continue;
        }
        DrawTile(Grid.Tiles[I],Grid.Width,X,Y,Side,I==Chosen,I==Hot,false,TopY,BottomY);
        if(Area!=FCueZone::AreaCount&&!ItemSignals.Zones[Area].Marks.IsEmpty())
        {
            const auto Size=FogStore::Shape(Piece.Kind,Piece.bTurned);
            const float TopCell=Y+Side*Row,FromY=FMath::Max(TopCell,TopY);
            DrawArrivalMark(Area,Piece,X+Side*(Piece.Cell%Grid.Width),FromY,Side*Size.X-1,
                FMath::Min(BottomY,TopCell+Side*Size.Y)-FromY-1);
        }
        if(Search&&PC->Fog())
        {
            const auto* Bin=PC->Fog()->R().Cache(SearchSerial);
            const auto& Found=Grid.Tiles[I];
            const float Glow=Bin&&Bin->LastFind==Found?float(Bin->FindUntil-GetWorld()->GetRealTimeSeconds()):0.f;
            if(Glow>0.f)
            {
                FogSheet::FScope Highlight(Canvas,FogSheet::Reveal);
                const auto Dim=FogStore::Shape(Found.Kind,Found.bTurned);
                const float A=X+Side*(Found.Cell%Grid.Width),B=Y+Side*(Found.Cell/Grid.Width);
                if(!ItemSignals.bReduced)Panel(A,B,Side*Dim.X-1,Side*Dim.Y-1,Opacity(Brass,Glow*.62f));
                Panel(A,B,Side*Dim.X-1,2,Opacity(Warm,ItemSignals.bReduced?1.f:Glow*3.1f));
            }
        }
    }
    if(PC->Page==EFogPage::Transfer)return;
    if(Interactive&&(Grid.Tiles.IsValidIndex(DragIndex)||DragQuick!=INDEX_NONE||DragWear!=INDEX_NONE||DragPacked!=INDEX_NONE))
    {
        if(DragIndex>=0&&PC->AtFittingDesk()&&CursorPos.X>=0&&(CursorPos-LastRiflePoint).SizeSquared()>16.)
            LastRifleClick=-10.;
        if(StageDrag(PC,CursorPos,true)||RefitDrag(PC,CursorPos,true)||OverQuick(CursorPos)||PackDrag(PC,CursorPos,true))return;
        FFogTile T(DragIndex==INDEX_NONE?DragKind:Grid.Tiles[DragIndex].Kind,DropAt(CursorPos),bTurnTile,
            DragIndex==INDEX_NONE?DragSpec:Grid.Tiles[DragIndex].State);
        const auto Dim=FogStore::Shape(T.Kind,T.bTurned);
        if(const int At=SafeCellAt(CursorPos);At!=INDEX_NONE)
        {
            const auto Place=SafeDrop(T.Kind,At);
            const bool Fits=DragIndex!=INDEX_NONE&&T.Kind>=0&&T.Kind<Fog::Slots&&SafeBoard.Fits(Place);
            const auto Hue=Fits?Moss:Alert;
            const float U=SafeAt.X+(At%SafeBoard.Width-GrabCell.X)*SafeSide;
            const float V=SafeAt.Y+(At/SafeBoard.Width-GrabCell.Y)*SafeSide;
            if(Fits)
            {
                DrawTile(Place,SafeBoard.Width,SafeAt.X,SafeAt.Y,SafeSide,false,false,true);
                Panel(U+1,V+1,SafeSide*Dim.X-2,SafeSide*Dim.Y-2,Opacity(Hue,.23f));
                Panel(U,V,SafeSide*Dim.X-1,3,Hue);
            }
            else
            {
                Model(FogService::CurrentModel(T.Kind,T.State),CursorPos.X-21,CursorPos.Y-21,42,T.State.Seated);
                Panel(SafeAt.X+At%SafeBoard.Width*SafeSide,SafeAt.Y+At/SafeBoard.Width*SafeSide,SafeSide-1,SafeSide-1,Opacity(Hue,.43f));
            }
            return;
        }
        if(OverDiscard(CursorPos)||AtWearSlot(CursorPos,T.Kind)||(OverQuick(CursorPos)&&FogStore::PocketItem(T.Kind)))
        {
            Model(FogService::CurrentModel(T.Kind,T.State),CursorPos.X-26,CursorPos.Y-26,52,T.State.Seated);
            return;
        }
        const bool Fits=Grid.Fits(T,DragIndex)&&DragWear!=FogStore::Pack&&DragWear!=FogStore::Safe;
        const float U=FMath::GridSnap(float(CursorPos.X-X-.5*Side),Side)+X-GrabCell.X*Side;
        const float V=FMath::GridSnap(float(CursorPos.Y-Y-.5*Side),Side)+Y-GrabCell.Y*Side;
        const auto Location=T;
        T.Cell=0;
        DrawTile(T,Grid.Width,U,V,Side,false,false,true);
        Panel(U+1,V+1,Side*Dim.X-2,Side*Dim.Y-2,Opacity(Fits?Moss:Alert,Fits?.19f:.42f));
        Panel(U,V,Dim.X*Side,3,Fits?Moss:Alert);
        if(Location.Cell>=0)FogDrop::Tile(*this,CursorPos,Grid,Location,DragIndex,Fits,
            PC->AtFittingDesk()?TEXT("储物柜"):TEXT("背包"),DragWear==FogStore::Pack||DragWear==FogStore::Safe?
                TEXT("不能放入背包"):TEXT(""));
    }
}
