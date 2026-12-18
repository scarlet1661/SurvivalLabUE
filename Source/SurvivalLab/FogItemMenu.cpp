#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogWorkshop.h"
#include "FogCareer.h"

namespace
{
    using EPlace=EFogItemPlace;
    using EOp=EFogItemOp;
    using EIcon=EFogGlyph;

    bool HasTile(const TArray<FFogTile>& Tiles,const FFogItemMenu& M)
    {
        return Tiles.IsValidIndex(M.Index)&&Tiles[M.Index]==M.Tile;
    }

    bool ItemValid(ARidgeController& PC,const FFogItemMenu& M)
    {
        if(M.bHome)
        {
            const auto* V=PC.Voyage();
            if(!PC.AtFittingDesk()||!V||V->Suspended()||V->Ledger.Revision!=M.Container)return false;
            const auto& Fit=V->Selected;
            if(M.Place==EPlace::Locker)return HasTile(V->Ledger.Shelves,M)&&V->LockerItems().Contains(M.Tile);
            if(M.Place==EPlace::Pocket)return HasTile(Fit.PocketGrid().Tiles,M);
            return M.Place==EPlace::Outfit&&FMath::IsWithin(M.Index,0,FogStore::WearSlots)&&
                Fit.Rank[M.Index]>0&&FogStore::Kind(M.Index,Fit.Rank[M.Index])==M.Tile.Kind&&Fit.Details[M.Index]==M.Tile.State;
        }
        auto* Run=PC.Fog();
        if(!Run||!Run->bReady||Run->R().bEnded||Run->R().bAway||Run->R().Runners.IsEmpty()||
           (PC.Page!=EFogPage::Inventory&&PC.Page!=EFogPage::Transfer)||PC.SearchId!=M.Container)return false;
        const auto& W=Run->Player();
        if(!W.IsActive()||!W.Body.IsValid()||!W.Body->Pack())return false;
        if(PC.Page==EFogPage::Transfer)
        {
            auto* Bin=Run->R().Cache(M.Container);
            if(!Bin||!Bin->Readable(W)||Run->Near(W)!=M.Container)return false;
            if(M.Place==EPlace::Cache)
                return Bin->SearchList(Bin->SeenShelf(Run->MailAt(M.Container))).Contains(M.Tile);
        }
        if(M.Place==EPlace::Pack)return HasTile(W.Layout,M);
        if(M.Place==EPlace::Pocket)return HasTile(W.Worn.PocketGrid().Tiles,M);
        if(M.Place==EPlace::Vault)return M.Index>=0?HasTile(W.Vault,M):W.Protected==M.Tile.Kind;
        return M.Place==EPlace::Outfit&&FMath::IsWithin(M.Index,0,FogStore::WearSlots)&&
            W.Worn.Rank[M.Index]>0&&FogStore::Kind(M.Index,W.Worn.Rank[M.Index])==M.Tile.Kind&&
            W.Worn.Details[M.Index]==M.Tile.State;
    }

    void AddStrip(FFogItemMenu& M)
    {
        const int Left=FogStore::Rounds(M.Tile.Kind);
        M.Lines.Add({EOp::Strip,EIcon::Down,TEXT("卸出子弹"),Left?FString::Printf(TEXT("%d 发"),Left):FString(TEXT("空匣")),Left>0});
    }

    void BuildLines(FFogItemMenu& M,const FFogRunner& W)
    {
        using namespace FogStore;
        const int K=M.Tile.Kind;
        const bool Bag=M.Place==EPlace::Pack;
        const bool Ready=M.Place==EPlace::Pocket;
        const bool Remote=M.Place==EPlace::Cache;
        const bool Worn=M.Place==EPlace::Outfit;
        const bool Trade=M.Container>=0;
        auto Add=[&](EOp Op,EIcon Mark,const FString& Name,const FString& Tip=FString(),bool Valid=true)
        {M.Lines.Add({Op,Mark,Name,Tip,Valid});};
        Add(EOp::Inspect,EIcon::Eye,TEXT("查看详情"));
        if(M.Place==EPlace::Vault)
        {
            Add(EOp::Unprotect,EIcon::Bag,M.Index<0?TEXT("取消保护"):TEXT("放回背包"));
            return;
        }
        if(Remote)
        {
            Add(EOp::Take,EIcon::Bag,K==Mail?TEXT("接收中转箱"):TEXT("放入背包"));
            if(PocketItem(K))Add(EOp::MoveQuick,EIcon::Grid,W.Worn.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        }
        if(Ready&&IsMag(K)&&W.bEquipped&&Rounds(K)&&!W.bLoanMagazine)
            Add(EOp::Reload,EIcon::Target,TEXT("装入当前武器"));
        if((Bag||Ready)&&IsMag(K))AddStrip(M);
        if((Bag||Ready)&&(IsCare(K)||K==Patch||K==Water))
            Add(EOp::Use,K==Water?EIcon::Water:EIcon::Patch,K==Water?TEXT("饮用"):IsCare(K)?Product(K).Action:TEXT("使用急救包"));
        if(Ready&&IsCast(K)&&!Trade)Add(EOp::Ready,EIcon::Target,TEXT("拿到手中"));
        if(IsGear(K))
        {
            const int Slot=SlotOf(K);
            if(Worn)
            {
                if(M.Index==OtherPrimary)Add(EOp::Switch,EIcon::Target,TEXT("切换至此武器"));
                if(Slot!=Safe&&Slot!=Pack)Add(EOp::Stow,EIcon::Bag,TEXT("卸入背包"));
            }
            else if(Slot==Primary)
            {
                Add(EOp::First,EIcon::Target,TEXT("装备至主武器 01"));
                Add(EOp::Second,EIcon::Target,TEXT("装备至主武器 02"));
            }
            else if(Slot!=Safe||!W.Worn.Rank[Safe])Add(EOp::Equip,EIcon::Kit,W.Worn.Rank[Slot]?TEXT("替换穿戴"):TEXT("穿戴"));
        }
        if(!Trade&&(Bag||Worn)&&(IsInsert(K)||(Worn&&(SlotOf(K)==Vest||SlotOf(K)==Helmet||SlotOf(K)==Primary))))
            Add(EOp::Service,EIcon::Bench,IsPlate(K)?TEXT("选取插板位"):TEXT("查看装配"));
        if(Bag&&PocketItem(K))Add(EOp::MoveQuick,EIcon::Grid,W.Worn.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        if(Ready)Add(EOp::Stow,EIcon::Bag,TEXT("放回背包"));
        if(Bag&&K>=0&&K<Fog::Slots&&!Trade)
            Add(EOp::Protect,EIcon::BoxLock,W.Worn.Rank[Safe]?TEXT("放入保险箱"):
                W.Protected==K?TEXT("取消保护"):TEXT("标记保护"));
        if((Bag||Ready||Worn)&&K!=Echo&&!(Worn&&M.Index==Safe))
        {
            const bool PackOnBack=Worn&&M.Index==Pack;
            if(Trade&&!PackOnBack)Add(EOp::Return,EIcon::Crate,TEXT("放回容器"));
            if(!Trade)Add(EOp::Discard,EIcon::Down,PackOnBack?TEXT("放下整包"):TEXT("放下物品"));
        }
    }
}

bool ARidgeHUD::OpenLockerMenu(ARidgeController* PC,FVector2D Point)
{
    using namespace FogStore;
    CancelDrag();ItemMenu={};
    auto* V=PC->Voyage();
    if(!V||!PC->AtFittingDesk()||V->Suspended())return true;
    const auto& Fit=V->Selected;
    FFogItemMenu M;
    M.bHome=true;
    M.Container=V->Ledger.Revision;
    GrabCell=FIntPoint::ZeroValue;
    const int Pick=Board.At(DropAt(Point));
    if(BoardPage==PC->Page&&CellSide>0&&Board.Tiles.IsValidIndex(Pick))
    {
        M.Tile=Board.Tiles[Pick];
        M.Index=V->Ledger.Shelves.IndexOfByKey(M.Tile);
        M.Place=EPlace::Locker;
    }
    if(!M.Open())for(const auto& Hit:Buttons)
    {
        if(Hit.Key!=EKeys::F7&&Hit.Key!=EKeys::F9)continue;
        const FVector2D D=Point-Hit.P;
        if(D.X<0||D.Y<0||D.X>=Hit.Size.X||D.Y>=Hit.Size.Y)continue;
        const int I=Hit.Index;
        if(Hit.Key==EKeys::F7&&Fit.Pouches.IsValidIndex(I))
        {
            M.Place=EPlace::Pocket;
            M.Tile=Fit.PocketGrid().Tiles[I];
        }
        else if(Hit.P.X<BoardAt.X&&Hit.Key==EKeys::F9&&FMath::IsWithin(I,0,WearSlots)&&Fit.Rank[I])
        {
            M.Place=EPlace::Outfit;
            M.Tile=FFogTile(Kind(I,Fit.Rank[I]),I,false,Fit.Details[I]);
        }
        else continue;
        M.Index=I;break;
    }
    if(!M.Open()||!ItemValid(*PC,M))return true;
    const int K=M.Tile.Kind;
    const bool Shelf=M.Place==EPlace::Locker,Ready=M.Place==EPlace::Pocket;
    PC->FocusFitting(Shelf);
    auto Add=[&](EOp Op,EIcon Mark,const FString& Name,const FString& Tip=FString(),bool Valid=true)
    {M.Lines.Add({Op,Mark,Name,Tip,Valid});};
    Add(EOp::Inspect,EIcon::Eye,TEXT("查看详情"));
    if(Shelf)
    {
        PC->Choice=M.Index;
        if(IsGear(K)&&SlotOf(K)==Primary)
        {
            for(int Card=0;Card<2;++Card)
            {
                const int Slot=Fit.PrimaryAt(Card);
                Add(Card?EOp::Second:EOp::First,EIcon::Target,
                    Card?TEXT("装备至主武器 02"):TEXT("装备至主武器 01"),
                    Fit.Rank[Slot]?TEXT("替换"):TEXT("空槽"));
            }
        }
        else if(IsGear(K))Add(EOp::Equip,EIcon::Kit,Fit.Rank[SlotOf(K)]?TEXT("替换穿戴"):TEXT("穿戴"));
        else if(K>=Device&&K<Gear)Add(EOp::Equip,EIcon::Kit,V->Module==K-Device?TEXT("卸下组件"):TEXT("装上组件"));
        if(PocketItem(K))Add(EOp::MoveQuick,EIcon::Grid,Fit.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        if(K<Device||IsPart(K)||FogWorks::Recycle(K)>=0)Add(EOp::Recipe,EIcon::Bench,TEXT("制造与回收"));
    }
    else if(!Fit.Borrowed())
    {
        if(!Ready&&M.Index==OtherPrimary)Add(EOp::Switch,EIcon::Target,TEXT("切换至此武器"));
        Add(EOp::Stow,EIcon::Crate,TEXT("卸回仓库"));
    }
    if(((Ready&&!Fit.Borrowed())||Shelf)&&IsMag(K))AddStrip(M);
    if(IsPlate(K)||IsFitting(K)||IsLens(K)||(!Shelf&&IsGear(K)&&
        (SlotOf(K)==Helmet||SlotOf(K)==Vest||SlotOf(K)==Primary)&&!Fit.Borrowed()))
        Add(EOp::Service,EIcon::Bench,IsPlate(K)?TEXT("选择插板位置"):TEXT("查看装配"));
    M.Expanded=FogStore::IsMag(M.Tile.Kind);
    M.At.X=FMath::Clamp(Point.X+12+M.Width>Width-10?Point.X-M.Width-12:Point.X+12,10.,double(Width-M.Width-10));
    M.At.Y=FMath::Clamp(Point.Y-17,10.,double(Height-M.Height()-10));
    ItemMenu=MoveTemp(M);
    if(PC->Runner())PC->Runner()->ItemCue(K);
    return true;
}

bool ARidgeHUD::OpenItemMenu(ARidgeController* PC,FVector2D Point)
{
    using namespace FogStore;
    CancelDrag();
    ItemMenu={};
    PC->bItemInfo=false;
    auto* Run=PC->Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty()||Run->R().bEnded)return true;
    const auto& W=Run->Player();
    FFogItemMenu M;
    M.Container=PC->SearchId;
    GrabCell=FIntPoint::ZeroValue;
    if(PC->Page==EFogPage::Transfer&&SearchSerial==M.Container)
    {
        const int Cell=SearchCellAt(Point);
        const int Pick=Cell<0?FallenPickAt(Point):SearchBoard.At(Cell);
        if(SearchItems.IsValidIndex(Pick))
        {M.Place=EPlace::Cache;M.Tile=SearchItems[Pick];M.Index=Pick;}
    }
    if(!M.Open()&&BoardPage==PC->Page)
    {
        const int Pick=Board.At(DropAt(Point));
        if(Board.Tiles.IsValidIndex(Pick))
        {M.Place=EPlace::Pack;M.Tile=Board.Tiles[Pick];M.Index=Pick;}
    }
    if(!M.Open())
    {
        for(const auto& B:Buttons)
        {
            const FVector2D Local=Point-B.P;
            if(Local.X<0||Local.Y<0||Local.X>=B.Size.X||Local.Y>=B.Size.Y)continue;
            if(B.Key==EKeys::F7)
            {
                const auto Ready=W.Worn.PocketGrid();
                if(!Ready.Tiles.IsValidIndex(B.Index))continue;
                M.Place=EPlace::Pocket;M.Tile=Ready.Tiles[B.Index];M.Index=B.Index;
            }
            else if((B.Key==EKeys::BackSpace||B.bPin)&&FMath::IsWithin(B.Index,0,WearSlots)&&W.Worn.Rank[B.Index]>0)
            {
                M.Place=EPlace::Outfit;M.Index=B.Index;
                M.Tile={Kind(B.Index,W.Worn.Rank[B.Index]),B.Index,false,W.Worn.Details[B.Index]};
            }
            else if(B.Key==EKeys::F11)
            {
                M.Place=EPlace::Vault;
                const int Pick=SafeSide>0?SafeBoard.At(SafeCellAt(Point)):INDEX_NONE;
                if(Pick>=0){M.Tile=SafeBoard.Tiles[Pick];M.Index=Pick;}
                else if(W.Protected==B.Index)M.Tile={B.Index,INDEX_NONE};
                else return true;
            }
            if(M.Open())break;
        }
    }
    if(!M.Open()||!ItemValid(*PC,M))return true;
    PC->PickRow(M.Tile.Kind);
    if(M.Place==EPlace::Pack)PC->BagPick=M.Index;
    if(M.Place==EPlace::Pocket)PC->ReservePick=M.Index;
    if(M.Place==EPlace::Outfit)PC->WearPick=M.Index;
    if(M.Place==EPlace::Cache)PC->SearchPick=M.Index;
    PC->bItemInfo=true;PC->MessageEnd=0;
    BuildLines(M,W);
    M.Expanded=FogStore::IsMag(M.Tile.Kind);
    M.At.X=FMath::Clamp(Point.X+12+M.Width>Width-10?Point.X-M.Width-12:Point.X+12,10.,double(Width-M.Width-10));
    M.At.Y=FMath::Clamp(Point.Y-17,10.,double(Height-M.Height()-10));
    ItemMenu=MoveTemp(M);
    if(PC->Runner())PC->Runner()->ItemCue(ItemMenu.Tile.Kind);
    return true;
}

bool ARidgeHUD::ItemMenuKey(ARidgeController* PC,FKey Key)
{
    auto& M=ItemMenu;
    if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)return false;
    if(Key==EKeys::Escape){M={};PC->bItemInfo=false;return true;}
    if(Key==EKeys::Tab||Key==EKeys::G||Key==EKeys::B||Key==EKeys::U||Key==EKeys::E)
    {M={};PC->bItemInfo=false;return false;}
    if(Key==EKeys::Enter)
    {
        ChooseItemAction(PC,M.Active>=0?M.Active:0);
        return true;
    }
    const bool Prev=Key==EKeys::Up||Key==EKeys::MouseScrollUp;
    if(Prev||Key==EKeys::Down||Key==EKeys::MouseScrollDown)
    {
        const int N=M.Lines.Num();
        for(int I=0;I<N;++I)
        {
            M.Active=M.Active<0?(Prev?N-1:0):(M.Active+N+(Prev?-1:1))%N;
            if(M.Lines[M.Active].Enabled)break;
        }
    }
    return true;
}

bool ARidgeHUD::ItemMenuClick(ARidgeController* PC,FVector2D Point)
{
    auto& M=ItemMenu;
    if(M.Inside(Point))
    {
        const int Row=M.Row(Point);
        if(Row>=0)ChooseItemAction(PC,Row);
        else if(Point.Y<M.At.Y+M.Header&&Point.X>M.At.X+M.Width-36){M={};PC->bItemInfo=false;}
        return true;
    }
    M={};
    // Clicking outside closes the popover without equipping or using an
    // object beneath it. A deliberate orbit gesture may still start here.
    for(const auto& B:Buttons)if(B.Key==EKeys::F12&&PC->Page==EFogPage::Inventory)
    {
        const auto D=Point-B.P;
        if(D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y)
        {PC->BeginFitDrag(Point,INDEX_NONE);return true;}
    }
    PC->bItemInfo=false;
    return true;
}

void ARidgeHUD::ChooseItemAction(ARidgeController* PC,int32 Row)
{
    using namespace FogStore;
    auto& M=ItemMenu;
    if(!M.Lines.IsValidIndex(Row))return;
    if(!ItemValid(*PC,M))
    {
        M={};PC->PickRow(INDEX_NONE);PC->Notice(TEXT("位置或物品已变化，请重新选择。"));return;
    }
    const auto& Line=M.Lines[Row];
    if(!Line.Enabled)return;
    if(!M.bHome&&PC->Fog()->Player().Activity==EFogActivity::Search&&M.Place!=EPlace::Cache&&Line.Op!=EOp::Inspect)return;
    const auto Op=Line.Op;
    if(Op==EOp::Inspect)
    {
        M.Expanded=!M.Expanded;
        M.At.Y=FMath::Min(M.At.Y,double(Height-M.Height()-10));
        return;
    }
    if(M.bHome)
    {
        auto* V=PC->Voyage();
        const auto Pick=MoveTemp(M);M={};
        const auto& T=Pick.Tile;
        const int K=T.Kind,Index=Pick.Index;
        const int Previous=V->Selected.Appearance();
        PC->bItemInfo=false;
        V->Report.Reset();
        bool Changed=false;
        switch(Op)
        {
        case EOp::Strip:
            Changed=V->ChangeAmmo(T,Pick.Place==EPlace::Pocket,true);break;
        case EOp::MoveQuick:
            if(V->Selected.Borrowed())V->Report=TEXT("救济套装不可混入个人物品。");
            else Changed=V->AddSupply(K,Index);
            break;
        case EOp::Equip:case EOp::First:case EOp::Second:
            if(IsGear(K))
            {
                const int Slot=Op==EOp::Equip?SlotOf(K):V->Selected.PrimaryAt(int(Op==EOp::Second));
                Changed=V->Choose(Slot,GradeOf(K),Index);
            }
            else if(K>=Device&&K<Gear)
            {
                if(V->Selected.Borrowed())V->Report=TEXT("救济装不能搭配个人组件。");
                else {V->Module=V->Module==K-Device?-1:K-Device;Changed=true;}
            }
            break;
        case EOp::Switch:
        {
            auto Next=V->Selected;
            Next.FlipPrimaries();Changed=V->SetFit(Next);break;
        }
        case EOp::Stow:
            if(Pick.Place==EPlace::Pocket)
            {
                auto Next=V->Selected;Next.RemovePocket(Index);
                Changed=V->SetFit(Next);
            }
            else Changed=V->Choose(Index,0);
            if(Changed)V->Report=TEXT("已卸回仓库。");
            break;
        case EOp::Recipe:PC->Hotkey(EKeys::N);return;
        case EOp::Service:
            if(Pick.Place==EPlace::Outfit)
            {
                PC->Choice=FamilySlot(Index);
                PC->bEditOther=Index==OtherPrimary;
            }
            PC->OpenService(K);return;
        default:return;
        }
        if(Changed)
        {
            PC->ReservePick=INDEX_NONE;
            if(PC->Page==EFogPage::Warehouse)
            {
                const auto* Match=V->Ledger.Shelves.FindByPredicate([&T](const auto& S){return S.Cell==T.Cell;});
                PC->Choice=Match?V->Ledger.Shelves.IndexOfByKey(*Match):INDEX_NONE;
            }
            PC->SyncFitting();
            if(auto* Ch=PC->Runner())
            {
                if(IsGear(K))Ch->GearCue(Previous);
                else Ch->ItemCue(K,true);
            }
        }
        else if(V->Report.IsEmpty())V->Report=TEXT("暂时无法操作，物品仍在原位。");
        return;
    }
    if(Op==EOp::Discard&&M.Place==EPlace::Outfit&&M.Index==Pack)
    {
        M.Lines.Reset();M.Active=INDEX_NONE;
        M.Lines.Add({EOp::Back,EIcon::Return,TEXT("保留背包"),{}});
        M.Lines.Add({EOp::DiscardPack,EIcon::Down,TEXT("连同包内物资放下"),TEXT("确认")});
        return;
    }
    auto* Run=PC->Fog();
    auto& W=Run->Player();
    if(Op==EOp::Back){M.Lines.Reset();BuildLines(M,W);M.Active=INDEX_NONE;return;}
    const auto Chosen=MoveTemp(M);M={};PC->bItemInfo=false;PC->MessageEnd=0;
    const auto& Item=Chosen.Tile;
    const int K=Item.Kind,Serial=Chosen.Container;
    const int Ready=Chosen.Place==EPlace::Pocket?Chosen.Index:INDEX_NONE;
    const int Bag=Chosen.Place==EPlace::Pack?Chosen.Index:INDEX_NONE;
    const int Equipped=Chosen.Place==EPlace::Outfit?Chosen.Index:INDEX_NONE;
    const int Slot=Op==EOp::First||Op==EOp::Second?W.Worn.PrimaryAt(Op==EOp::First?0:1):INDEX_NONE;
    const auto PageBefore=PC->Page;
    bool Done=false;
    if(Chosen.Place==EPlace::Cache)
    {
        if(K==Mail)Done=Run->TakeMail(W,Serial);
        else if(Op==EOp::Take)
        {
            FFogGrid To(BagWidth,W.Body->Pack()->Capacity);
            if(!W.bHasPack||!To.Restore(W.Layout)||!To.Insert(K))
            {PC->Notice(W.bHasPack?TEXT("背包里没有足够的连续空格。"):TEXT("请先穿戴背包。"));return;}
            To.Tiles.Last().State=Item.State;
            Done=Run->TakeTile(Serial,Item,&To.Tiles.Last(),false,false);
        }
        else Done=Run->TakeTile(Serial,Item,nullptr,Op!=EOp::MoveQuick,Op==EOp::MoveQuick,Slot);
    }
    else if(W.Activity!=EFogActivity::None)
    {PC->Notice(TEXT("请先结束当前动作。"));return;}
    else switch(Op)
    {
        case EOp::Reload:
            Run->Action(W.Id,EFogActivity::Charge,Ready);
            if(W.Activity==EFogActivity::Charge)
            {
                PC->ViewPage(EFogPage::Field);
                if(PC->bWasActive)PC->SetCapture(true);
                Done=true;
            }
            break;
        case EOp::Strip:Done=Run->UnloadMag(W,Ready,Bag);break;
        case EOp::First:case EOp::Second:case EOp::Equip:
            Done=Run->ChangeWear(K,INDEX_NONE,false,Bag,nullptr,false,nullptr,Slot);break;
        case EOp::MoveQuick:Done=Run->MoveReserve(K,INDEX_NONE,Bag);break;
        case EOp::Stow:
            Done=Ready>=0?Run->MoveReserve(K,Ready):
                Run->ChangeWear(K,INDEX_NONE,true,INDEX_NONE,nullptr,false,nullptr,Equipped);break;
        case EOp::Switch:Done=Run->SelectPrimary(true);break;
        case EOp::Use:Done=PC->UseCare(INDEX_NONE,K,Chosen.Index,Ready>=0);break;
        case EOp::Ready:
        {
            // Leaving a menu clears held inputs (and cancels a pending throw).
            // Finish that transition before putting the requested grenade in hand.
            const bool Resume=PC->bWasActive;
            PC->ViewPage(EFogPage::Field);
            if(Run->ReadyToss(W,K,Ready))
            {
                if(Resume)PC->SetCapture(true);
                PC->SyncFieldAim();
                return;
            }
            const FString Error=PC->MessageEnd>0.?PC->Message:FString(TEXT("暂时无法准备投掷物。"));
            PC->ViewPage(PageBefore);PC->bWasActive=Resume;
            PC->PickRow(K);PC->ReservePick=Ready;PC->Notice(Error);return;
        }
        case EOp::Protect:Done=Run->Protect(K,false,Bag);break;
        case EOp::Unprotect:Done=Run->Protect(K,true,INDEX_NONE,nullptr,Chosen.Index);break;
        case EOp::Service:PC->OpenService(K,Bag);return;
        case EOp::Return:
        {
            auto* Bin=Run->R().Cache(Serial);
            if(!Bin)break;
            auto Shelf=Bin->SeenShelf(Run->MailAt(Serial));
            if(!Shelf.Insert(K)){PC->Notice(TEXT("容器里没有足够的连续空格。"));return;}
            Shelf.Tiles.Last().State=Item.State;
            Done=Run->ReturnTile(Serial,Shelf.Tiles.Last(),Bag,Ready,Equipped);
            break;
        }
        case EOp::Discard:case EOp::DiscardPack:
            if(Equipped>=0)Done=Run->ChangeWear(K,INDEX_NONE,true,INDEX_NONE,nullptr,true,nullptr,Equipped);
            else if(K<Fog::Slots)
            {
                const int Before=W.Count(K);
                Run->Remove(K,Bag);Done=W.Count(K)<Before;
            }
            else if(K==Mail){Run->LeaveMail(W);Done=!W.bMail;}
            else Done=Run->ReleaseExtra(K,INDEX_NONE,Ready,Bag);
            break;
        default:break;
    }
    if(Done){if(PC->Page==PageBefore)PC->PickRow(INDEX_NONE);}
    else if(PC->MessageEnd<=0.)PC->Notice(TEXT("暂时无法操作，物品仍在原位。"));
}

// Walk a copy in feed order. The magazine body always keeps its original capacity.
void ARidgeHUD::MagazineDiagram(int32 Shell,const FFogSpec& Spec,float X,float Y,float W,float H)
{
    using namespace FogStyle;
    if(!FogStore::IsMag(Shell)||W<=20||H<=12)return;
    int32 Order=Spec.Layers;
    const int Slots=FogStore::ClipSize(Shell);
    const float Rib=FMath::Clamp(H*.065f,1.5f,4.f);
    const float Edge=X+W-2*Rib,Step=(Edge-X-3*Rib)/Slots;
    const FLinearColor Frame(.16f,.19f,.18f),Lip(.39f,.43f,.39f),Void(.009f,.013f,.013f);
    Panel(X+Rib,Y+Rib,Edge-X-Rib,H-Rib*2,Void);
    for(float J:{Y+Rib,Y+H-2*Rib})
    {
        Panel(X+Rib,J,Edge-X-Rib,Rib,Frame);
        Panel(X,J,Step*.8f,Rib,Lip);
        Panel(X+Step,J,Edge-X-Step,1,Opacity(Lip,.46f));
    }
    Panel(Edge,Y,Rib*2,H,Frame);
    Panel(Edge,Y,Rib*.65f,H,Lip);
    Panel(Edge+Rib,Y+Rib*2,Rib*.5f,H-Rib*4,Void);

    const float HeightPx=H-Rib*5,B=Y+Rib*2.4f;
    const float D=FMath::Min(Step*.31f,HeightPx*.137f);
    for(int I=0;I<Slots;++I)
    {
        const int Round=FogStore::Unseat(Shell,Order);
        const float A=X+Rib*1.5f+(I+.5f)*Step;
        if(Round==INDEX_NONE)
        {
            const FLinearColor Trace(.22f,.265f,.254f);
            for(float Sign:{-1.f,1.f})
            {
                const float Shoulder=A+Sign*D,Nose=A+Sign*D*.57f;
                Ink(A,B,Nose,B+.16f*HeightPx,Trace);
                Ink(Nose,B+.24f*HeightPx,Shoulder,B+.37f*HeightPx,Trace);
                Ink(Shoulder,B+.45f*HeightPx,Shoulder,B+.59f*HeightPx,Trace);
                Ink(Shoulder,B+.68f*HeightPx,Shoulder,B+.82f*HeightPx,Trace);
                Ink(Shoulder,B+.91f*HeightPx,Shoulder,B+HeightPx,Trace);
            }
            Ink(A-D,B+HeightPx,A+D,B+HeightPx,Trace);
            continue;
        }
        const FLinearColor C=RoundTint(Round),Highlight=FMath::Lerp(C,Ivory,.44f);
        auto Band=[&](float Left,float Right,float Top,float Bottom,FLinearColor Color)
        {Panel(A+Left*D,B+Top*HeightPx,(Right-Left)*D,(Bottom-Top)*HeightPx,Color);};
        Band(-.2f,.2f,0,.09f,Highlight);
        Band(-.43f,.43f,.07f,.16f,C);
        Band(-.60f,.60f,.14f,.30f,C);
        Band(-.73f,.73f,.28f,.35f,Highlight);
        Band(-1.f,1.f,.34f,.895f,C);
        Band(.56f,1.f,.36f,.895f,C*.58f);
        Band(-.65f,-.28f,.36f,.87f,Highlight);
        Band(-1.f,1.f,.93f,1.f,C);
    }
}

void ARidgeHUD::PackingBar(const FFogPacking& Work,float Progress,float X,float Y,float W,float H)
{
    using namespace FogStyle;
    const bool Compact=H<83;
    const float BX=Compact?X+W-105:X,BY=Compact?Y:Y+H-36,BW=Compact?105.f:W,BH=Compact?H:36.f;
    Panel(X,Y,W,H,FogBlack);
    MagazineDiagram(Work.Mag.Kind,Work.Mag.State,X+6,Y+3,Compact?W-120:W-12,Compact?H-6:H-43);
    Buttons.Add({{BX,BY},{BW,BH},EKeys::F,-40});
    Panel(BX,BY,BW,BH,Over(BX,BY,BW,BH)?SelectedInk:SteelPlate);
    Type(Compact?FString(TEXT("F   停止")):Work.Prompt(),BX+4,BY+BH*.5f,BW-8,16,Paper,Heavy,.5f);
    Meter(X,Y+H-2,W,2,Progress,Brass);
}

void ARidgeHUD::RenderItemMenu(ARidgeController* PC)
{
    using namespace FogStyle;
    auto& M=ItemMenu;
    if(!M.Open())return;
    // This panel stays live. Another discovery can reorder the visible list
    // without changing the chosen parcel's physical position.
    if(!ItemValid(*PC,M)){M={};PC->PickRow(INDEX_NONE);return;}
    const int K=M.Tile.Kind;
    const float D=M.Width,H=M.Height();
    M.At.X=FMath::Clamp(M.At.X,10.,double(Width-D-10));
    M.At.Y=FMath::Clamp(M.At.Y,10.,double(Height-H-10));
    const float X=M.At.X,Y=M.At.Y;
    const int Hover=M.Row(CursorPos);
    const auto* W=M.bHome?nullptr:&PC->Fog()->Player();
    const bool Reading=W&&W->Activity==EFogActivity::Search&&M.Place!=EPlace::Cache;
    const auto& Clothes=M.bHome?PC->Voyage()->Selected:W->Worn;
    const TCHAR* Source=M.Place==EPlace::Pack?TEXT("背包"):M.Place==EPlace::Vault?TEXT("保险"):
        M.Place==EPlace::Outfit?TEXT("穿戴"):M.Place==EPlace::Cache?TEXT("搜取"):
        M.Place==EPlace::Locker?TEXT("仓库"):Clothes.Rank[FogStore::Rig]?TEXT("胸挂"):TEXT("口袋");
    Panel(X-4,Y-1,D+8,H+8,Opacity(Dark,.35f));
    Panel(X-1,Y-1,D+2,H+2,Rule);
    Panel(X,Y,D,H,FogBlack);
    Panel(X,Y,D,M.Header-3,SteelPlate);
    Panel(X,Y,D,2,FogStore::IsBox(K)?RoundTint(FogStore::Family(K)):Moss);
    Model(FogService::CurrentModel(K,M.Tile.State),X+7,Y+6,49);
    Type(FogStore::Label(K),X+63,Y+23,D-95,17,Ivory,Heavy);
    const FIntPoint Cells=FogStore::Shape(K,M.Tile.bTurned);
    Type(FString::Printf(TEXT("%s     %d×%d     %.2f kg"),Source,Cells.X,Cells.Y,
        FogStore::Mass(K)+M.Tile.State.MassDelta()),X+63,Y+44,D-82,14,Ash);
    Glyph(EIcon::Close,X+D-27,Y+14,15,Over(X+D-36,Y,36,M.Header)?Ivory:Ash);
    if(M.Expanded&&FogStore::IsMag(K))
    {
        MagazineDiagram(K,M.Tile.State,X+10,Y+M.Header+1,D-20,59);
        Panel(X+12,Y+M.Top()-6,D-24,1,Rule);
    }
    else if(M.Expanded)
    {
        FString Info;
        if(FogStore::IsCare(K))Info=FogStore::Product(K).Effect;
        else if(K>=0&&K<Fog::Slots)Info=FogWorks::Uses(K);
        else if(K==FogStore::Mail||K==FogStore::Echo)Info=TEXT("任务物资    携带至交付点");
        else Info=FogStore::Status(K,M.Tile.State);
        if(Info.IsEmpty()&&FogStore::IsGear(K))Info=FogStore::Effect(FogStore::SlotOf(K),FogStore::GradeOf(K));
        if(Info.IsEmpty())Info=FogWorks::Uses(K);
        if(Info.IsEmpty())Info=FogStore::Label(K);
        Type(Info,X+14,Y+M.Header+18,D-28,15,Moss,Heavy);
        const FString Note=K<FogStore::Owned?FString(TEXT("回收估值     "))+Credit(FogStore::Resale(K)):FString(TEXT("不可出售"));
        Type(Note,X+14,Y+M.Header+45,D-28,15,Paper);
        Panel(X+12,Y+M.Top()-6,D-24,1,Rule);
    }
    for(int I=0;I<M.Lines.Num();++I)
    {
        const auto& L=M.Lines[I];
        const float R=Y+M.Top()+I*M.Step;
        const bool Danger=L.Op==EOp::Discard||L.Op==EOp::DiscardPack;
        const bool Busy=Reading&&L.Op!=EOp::Inspect;
        const bool Enabled=L.Enabled&&!Busy;
        const bool Hot=Enabled&&I==(M.Active>=0?M.Active:Hover);
        const auto Ink=!Enabled?Opacity(Ash,.73f):Danger?Alert:Hot?Warm:Ivory;
        if(Hot)
        {
            Panel(X+5,R,D-10,M.Step-1,Danger?Opacity(Alert,.115f):SelectedInk);
            Panel(X+5,R,2,M.Step-1,Ink);
        }
        if(Danger)Panel(X+12,R-1,D-24,1,Rule);
        Glyph(L.Mark,X+15,R+10,17,Enabled&&!Hot&&!Danger?Paper:Ink);
        const FString Tip=Busy?FString(TEXT("搜索中")):L.Hint;
        Type(L.Op==EOp::Inspect&&M.Expanded?FString(TEXT("收起详情")):L.Label,
            X+44,R+18,Tip.IsEmpty()?D-78:D-140,16,Ink,Hot?Heavy:Body);
        if(!Tip.IsEmpty())Type(Tip,X+D-94,R+18,78,14,Hot?Ink:Ash,Body,1);
        else if(L.Op==EOp::Inspect)Glyph(M.Expanded?EIcon::Up:EIcon::Down,X+D-31,R+11,14,Hot?Ink:Ash);
    }
}
