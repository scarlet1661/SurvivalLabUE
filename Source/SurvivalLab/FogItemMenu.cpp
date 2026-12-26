#include "RidgeController.h"
#include "FogKeyHints.h"
#include "FogFitNote.h"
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
            if(M.Place==EPlace::Pack)return HasTile(Fit.Packed,M);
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

    FString SaleBlock(const FFogTile& T)
    {
        using namespace FogStore;
        if(T.Kind<0||T.Kind>=Owned||Resale(T.Kind,T.State)<=0)return TEXT("不可出售");
        if(T.State.Sight||T.State.HasFittings())return TEXT("出售前取下配件");
        if(T.State.Seated>=0)return TEXT("出售前卸下弹匣");
        if(T.State.Loaded())return TEXT("出售前取下插板");
        return {};
    }

    // Keep high-frequency actions next to the item. Dismantling precedes
    // the final trade/drop group and is never an implicit Enter action.
    void OrderActions(FFogItemMenu& M)
    {
        auto Group=[&](const FFogItemLine& L)
        {
            if(L.Risk())return 5;
            if(L.Separate())return 4;
            if(L.Op==EOp::Inspect||L.Op==EOp::Guide)return 3;
            if(!L.Enabled)return 2;
            if(L.Op==EOp::Reload||L.Op==EOp::Use||L.Op==EOp::Take||L.Op==EOp::Ready||
                (L.Op==EOp::Service&&FogStore::IsInsert(M.Tile.Kind)))return 0;
            return 1;
        };
        M.Lines.StableSort([&](const FFogItemLine& A,const FFogItemLine& B){return Group(A)<Group(B);});
        M.Active=INDEX_NONE;
    }

    void AnchorMenu(const ARidgeHUD& H,FFogItemMenu& M,FVector2D P)
    {
        OrderActions(M);
        M.Origin=P;
        const auto& T=M.Tile;
        auto Grid=[&](const FFogGrid& G,FVector2D Base,float Side)
        {
            if(T.Cell<0||Side<=0||G.Width<1)return;
            const auto D=FogStore::Shape(T.Kind,T.bTurned);
            M.Origin=Base+FVector2D(T.Cell%G.Width,T.Cell/G.Width)*Side;
            M.Extent=FVector2D(D.X,D.Y)*Side;
        };
        if(M.Place==EPlace::Cache&&T.Cell<0)
        {
            for(const auto& Box:H.BodyHits)if(Box.Pick==M.Index)
            {
                const auto D=P-Box.Pos;
                if(D.X>=0&&D.Y>=0&&D.X<Box.Size.X&&D.Y<Box.Size.Y)
                {M.Origin=Box.Pos;M.Extent=Box.Size;break;}
            }
        }
        else if(M.Place==EPlace::Cache)Grid(H.SearchBoard,H.SearchAt,H.SearchSide);
        else if(M.Place==EPlace::Vault)Grid(H.SafeBoard,H.SafeAt,H.SafeSide);
        else if(M.Place==EPlace::Pack&&M.bHome)Grid(H.StagedBag,H.StagedAt,H.StagedSide);
        else if(M.Place==EPlace::Pack||M.Place==EPlace::Locker)Grid(H.Board,H.BoardAt,H.CellSide);
        else
        {
            const auto Key=M.Place==EPlace::Pocket?EKeys::F7:M.bHome?EKeys::F9:EKeys::BackSpace;
            for(const auto& B:H.Buttons)
            {
                if(B.Key!=Key||B.Index!=M.Index)continue;
                const auto D=P-B.P;
                if(D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y){M.Origin=B.P;M.Extent=B.Size;break;}
            }
        }
        M.PlaceNear(H.Width,H.Height);
    }
    void AddSplit(FFogItemMenu& M)
    {
        const int N=FogStore::Rounds(M.Tile.Kind)/2;
        if(N)M.Lines.Add({EOp::Split,EIcon::Grid,TEXT("拆分一半"),FString::Printf(TEXT("%d 发"),N),true});
    }

    void AddStrip(FFogItemMenu& M)
    {
        const int Left=FogStore::Rounds(M.Tile.Kind);
        M.Lines.Add({EOp::Strip,EIcon::Down,M.bHome?TEXT("卸弹  Shift 选数量"):TEXT("卸出子弹"),Left?FString::Printf(TEXT("%d 发"),Left):FString(TEXT("空匣")),Left>0});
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
        Add(EOp::Guide,EIcon::File,TEXT("查看图鉴"),TEXT("Alt + 右键"));
        if(M.Place==EPlace::Vault)
        {
            Add(EOp::Unprotect,EIcon::Bag,M.Index<0?TEXT("取消保护"):TEXT("放回背包"));
            return;
        }
        if(Remote)
        {
            Add(EOp::Take,EIcon::Bag,K==Mail?TEXT("接收中转箱"):TEXT("放入背包"),
                K!=Mail&&!W.bHasPack?TEXT("未穿戴"):TEXT(""),K==Mail||W.bHasPack);
            if(PocketItem(K))Add(EOp::MoveQuick,EIcon::Grid,W.Worn.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        }
        const bool Side=W.Body.IsValid()&&W.Body->bSideOut;
        if((Ready||Bag)&&IsMag(K))
        {
            const auto* Why=WellIssue(W.Worn.GunAt(Side?SideSlot:Primary),K);
            if(!Side&&W.bLoanMagazine)Why=TEXT("救济匣不可拆");
            Add(EOp::Reload,EIcon::Target,Why?Why:TEXT("装入当前武器"),{},!Why);
        }
        if((Bag||Ready)&&IsMag(K))AddStrip(M);
        if((Bag||Ready)&&IsBox(K))AddSplit(M);
        if((Bag||Ready)&&(IsCare(K)||K==Patch||K==Water))
            Add(EOp::Use,K==Water?EIcon::Water:EIcon::Patch,K==Water?TEXT("饮用"):IsCare(K)?Product(K).Action:TEXT("使用急救包"));
        if(Ready&&IsCast(K)&&!Trade)Add(EOp::Ready,EIcon::Target,TEXT("拿到手中"));
        if(IsWearable(K))
        {
            const int Slot=SlotOf(K);
            if(Worn)
            {
                if(Slot==Primary&&W.MountedSupply(M.Index)>=0&&!(M.Index==Primary?W.bLoanMagazine:W.bOtherLoan))
                    Add(EOp::Unseat,EIcon::Down,TEXT("卸下弹匣"),TEXT("放入快取"));
                if(M.Index==OtherPrimary)Add(EOp::Switch,EIcon::Target,TEXT("切换至此武器"));
                if(M.Index==SideSlot)
                {
                    Add(EOp::Switch,EIcon::Target,Side?TEXT("收起手枪"):TEXT("取出手枪"));
                    if(M.Tile.State.Seated>=0)Add(EOp::Unseat,EIcon::Down,TEXT("卸下弹匣"),TEXT("放入快取"));
                }
                if(Slot!=Safe&&Slot!=Pack&&W.bHasPack)Add(EOp::Stow,EIcon::Bag,TEXT("卸入背包"));
            }
            else if(Slot==Primary)
            {
                Add(EOp::First,EIcon::Target,TEXT("装备至主武器 01"));
                Add(EOp::Second,EIcon::Target,TEXT("装备至主武器 02"));
            }
            else if(Slot!=Safe||!W.Worn.Rank[Safe])Add(EOp::Equip,EIcon::Kit,W.Worn.Rank[Slot]?TEXT("替换穿戴"):TEXT("穿戴"));
        }
        if((Bag&&(IsInsert(K)||RifleGun(K)||(IsGear(K)&&SlotOf(K)==Vest)))||(Worn&&(SlotOf(K)==Vest||SlotOf(K)==Helmet||SlotOf(K)==Primary)))
            Add(EOp::Service,EIcon::Bench,IsPlate(K)?TEXT("选取插板位"):IsGear(K)&&SlotOf(K)==Vest?TEXT("前后插板管理"):
                Worn&&SlotOf(K)==Helmet?TEXT("查看防护"):TEXT("枪械改装"));
        if(Bag&&PocketItem(K))Add(EOp::MoveQuick,EIcon::Grid,W.Worn.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        if(Ready&&W.bHasPack)Add(EOp::Stow,EIcon::Bag,TEXT("放回背包"));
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

bool ARidgeHUD::ItemShortcut(ARidgeController* PC,FVector2D Point)
{
    const bool GearKey=PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt);
    const bool BagKey=PC->IsInputKeyDown(EKeys::LeftControl)||PC->IsInputKeyDown(EKeys::RightControl);
    if(!GearKey&&!BagKey)return false;
    if(GearKey&&BagKey)return true;
    const bool Home=PC->AtFittingDesk();
    if(Home)OpenLockerMenu(PC,Point);
    else OpenItemMenu(PC,Point);
    if(!ItemMenu.Open())return false;
    const auto& Fit=Home?PC->Voyage()->Selected:PC->Fog()->Player().Worn;
    const auto Preferred=Fit.Rank[Fit.PrimaryAt(0)]&&!Fit.Rank[Fit.PrimaryAt(1)]?EOp::Second:EOp::First;
    const int Row=ItemMenu.Lines.IndexOfByPredicate([&](const auto& L)
    {
        if(!L.Enabled)return false;
        if(GearKey)return L.Op==Preferred||L.Op==EOp::Equip;
        if(Home)return L.Op==EOp::ToPack;
        return L.Op==EOp::Take||L.Op==EOp::Stow||L.Op==EOp::Unprotect;
    });
    if(Row>=0)ChooseItemAction(PC,Row);
    else
    {
        ItemMenu={};
        const FString Message=GearKey?TEXT("该物品不能直接穿戴。"):TEXT("不能移入背包。");
        if(Home)PC->Voyage()->Report=Message;else PC->Notice(Message);
    }
    return true;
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
    const int InBag=StagedBag.At(StagedCell(Point));
    if(!M.Open()&&BoardPage==PC->Page&&StagedBag.Tiles.IsValidIndex(InBag))
    {
        M.Index=InBag;M.Tile=StagedBag.Tiles[InBag];M.Place=EPlace::Pack;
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
    const bool Bag=M.Place==EPlace::Pack;
    PC->FocusFitting(Shelf);
    PC->BagPick=Bag?M.Index:INDEX_NONE;
    PC->ReservePick=Ready?M.Index:INDEX_NONE;
    auto Add=[&](EOp Op,EIcon Mark,const FString& Name,const FString& Tip=FString(),bool Valid=true)
    {M.Lines.Add({Op,Mark,Name,Tip,Valid});};
    Add(EOp::Inspect,EIcon::Eye,TEXT("查看详情"));
    Add(EOp::Guide,EIcon::File,TEXT("查看图鉴"),TEXT("Alt + 右键"));
    if(Shelf||Bag)
    {
        PC->Choice=Bag?Pack:M.Index;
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
        else if(IsWearable(K))Add(EOp::Equip,EIcon::Kit,Fit.Rank[SlotOf(K)]?TEXT("替换穿戴"):TEXT("穿戴"));
        else if(K>=Device&&K<Gear)Add(EOp::Equip,EIcon::Kit,V->Module==K-Device?TEXT("卸下组件"):TEXT("装上组件"));
        if(PocketItem(K)&&!Fit.Borrowed())Add(EOp::MoveQuick,EIcon::Grid,Fit.Rank[Rig]?TEXT("移入胸挂"):TEXT("放入口袋"));
        if(Shelf&&K>=Gear&&K<Owned&&!Fit.Borrowed())
            Add(EOp::ToPack,EIcon::Bag,TEXT("放入背包"),Fit.Rank[Pack]?TEXT("Ctrl"):TEXT("未穿戴"),Fit.Rank[Pack]>0);
        if(Bag)Add(EOp::Stow,EIcon::Crate,TEXT("卸回储物柜"));
        if(Shelf&&(K<Device||IsPart(K)||FogWorks::Recycle(K)>=0))Add(EOp::Recipe,EIcon::Bench,TEXT("制造与回收"));
    }
    else if(!Fit.Borrowed())
    {
        if(!Ready&&M.Index==OtherPrimary)Add(EOp::Switch,EIcon::Target,TEXT("切换至此武器"));
        if(Ready)Add(EOp::ToPack,EIcon::Bag,TEXT("放入背包"),Fit.Rank[Pack]?TEXT("Ctrl"):TEXT("未穿戴"),Fit.Rank[Pack]>0);
        Add(EOp::Stow,EIcon::Crate,TEXT("卸回储物柜"));
    }
    if(IsMag(K)&&!Fit.Borrowed()&&Fit.Rank[Primary])
    {
        const auto* Why=WellIssue(Fit.GunAt(Primary),K);
        Add(EOp::Reload,EIcon::Target,Why?Why:Fit.bSecondActive?TEXT("装入主武器 02"):TEXT("装入主武器 01"),{},!Why);
    }
    if(((Ready&&!Fit.Borrowed())||Shelf)&&IsMag(K))AddStrip(M);
    if(((Ready&&!Fit.Borrowed())||Shelf)&&IsBox(K))AddSplit(M);
    if(!Bag&&(IsSidearm(K)||(IsGear(K)&&SlotOf(K)==Primary))&&(Shelf||!Fit.Borrowed()))
    {
        if(!IsSidearm(K))Add(EOp::Service,EIcon::Bench,TEXT("枪械改装"));
        if((Shelf?M.Tile.State.Seated:Fit.Attached(M.Index))>=0)
            Add(EOp::Unseat,EIcon::Down,TEXT("卸下弹匣"),TEXT("放回储物柜"));
    }
    else if(Shelf&&IsGear(K)&&SlotOf(K)==Vest)Add(EOp::Service,EIcon::Bench,TEXT("前后插板管理"));
    else if(!Bag&&(IsPlate(K)||IsFitting(K)||IsLens(K)||(!Shelf&&IsGear(K)&&
        (SlotOf(K)==Helmet||SlotOf(K)==Vest)&&!Fit.Borrowed())))
        Add(EOp::Service,EIcon::Bench,IsPlate(K)?TEXT("选择插板位置"):TEXT("查看装配"));
    M.Expanded=FogStore::IsMag(M.Tile.Kind);
    if(Shelf&&SaleBlock(M.Tile).IsEmpty()&&!V->bWriteBlocked)
        Add(EOp::Offer,EIcon::Crate,TEXT("前往市场出售"),FogStyle::Credit(FogStore::Resale(K,M.Tile.State)));
    if(Shelf)PC->ShelfMark=M.Tile;
    AnchorMenu(*this,M,Point);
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
    if(M.Place==EPlace::Vault)PC->VaultPick=M.Tile;
    PC->bItemInfo=true;PC->MessageEnd=0;
    BuildLines(M,W);
    M.Expanded=FogStore::IsMag(M.Tile.Kind);
    M.bSide=M.Expanded&&PC->Page==EFogPage::Inventory&&(M.Place==EPlace::Pocket||M.Place==EPlace::Pack);
    AnchorMenu(*this,M,Point);
    ItemMenu=MoveTemp(M);
    if(PC->Runner())PC->Runner()->ItemCue(ItemMenu.Tile.Kind);
    return true;
}

bool ARidgeHUD::ItemMenuKey(ARidgeController* PC,FKey Key)
{
    auto& M=ItemMenu;
    if(Key==EKeys::F2)
    {
        if(!ItemValid(*PC,M)){M={};PC->PickRow(INDEX_NONE);PC->Notice(TEXT("物品位置已变，请重新选择"));return true;}
        OpenIndex(PC,M.Tile.Kind);return true;
    }
    if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)return false;
    if(Key==EKeys::Escape)
    {
        if(!M.Lines.IsEmpty()&&M.Lines[0].Op==EOp::Back)ChooseItemAction(PC,0);
        else{M={};PC->bItemInfo=false;}
        return true;
    }
    if(Key==EKeys::Tab||Key==EKeys::G||Key==EKeys::B||Key==EKeys::U||Key==EKeys::E)
    {M={};PC->bItemInfo=false;return false;}
    if(Key==EKeys::Enter)
    {
        const int SafeRow=M.Lines.IndexOfByPredicate([](const FFogItemLine& L)
            {return L.Op==EOp::Inspect||L.Op==EOp::Back;});
        ChooseItemAction(PC,M.Active>=0?M.Active:SafeRow);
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
        else if(Point.Y<M.At.Y+M.Header&&Point.X>M.At.X+M.Width-36)ItemMenuKey(PC,EKeys::Escape);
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
        M={};PC->PickRow(INDEX_NONE);PC->Notice(TEXT("物品位置已变，未操作，请重新选择"));return;
    }
    const auto& Line=M.Lines[Row];
    if(!Line.Enabled)return;
    if(Line.Op==EOp::Guide){OpenIndex(PC,M.Tile.Kind);return;}
    if(!M.bHome&&PC->Fog()->Player().Activity==EFogActivity::Search&&M.Place!=EPlace::Cache&&Line.Op!=EOp::Inspect)return;
    const auto Op=Line.Op;
    if(Op==EOp::Inspect)
    {
        M.Expanded=!M.Expanded;
        M.Active=INDEX_NONE;
        M.PlaceNear(Width,Height);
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
        case EOp::Reload:
        {
            FFogGunTarget Gun;
            const auto Origin=Pick.Place==EPlace::Pocket?EFogMagOrigin::Pocket:
                Pick.Place==EPlace::Pack?EFogMagOrigin::Bag:EFogMagOrigin::Shelf;
            Changed=V->InspectRifle(INDEX_NONE,Primary,Gun)&&V->RefitRifle(Gun,FFogGunTarget::Well,&T,Origin);
            break;
        }
        case EOp::Split:
            Changed=V->TransferRounds(&T,Pick.Place==EPlace::Pocket,false,INDEX_NONE,nullptr,false,0,true);break;
        case EOp::Strip:
            if(PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift))
            {
                if(!V->BeginDeskStrip(T,Pick.Place==EPlace::Locker))V->Report=TEXT("请重新选择弹匣");
                return;
            }
            Changed=V->ChangeAmmo(T,Pick.Place==EPlace::Pocket,true);break;
        case EOp::ToPack:
            Changed=V->PackPiece(Index,INDEX_NONE,false,Pick.Place==EPlace::Pocket);
            break;
        case EOp::MoveQuick:
            if(V->Selected.Borrowed())V->Report=TEXT("救济套装不可混入个人物品。");
            else if(Pick.Place==EPlace::Pack)Changed=V->MovePacked(Index,INDEX_NONE,false,true);
            else Changed=V->AddSupply(K,Index);
            break;
        case EOp::Equip:case EOp::First:case EOp::Second:
            if(IsWearable(K))
            {
                const int Slot=Op==EOp::Equip?SlotOf(K):V->Selected.PrimaryAt(int(Op==EOp::Second));
                Changed=Pick.Place==EPlace::Pack?V->WearPacked(Index,Slot):V->Choose(Slot,GradeOf(K),Index);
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
            if(Pick.Place==EPlace::Pack)
            {
                auto Next=V->Selected;Next.Packed.RemoveAt(Index);
                Changed=V->SetFit(MoveTemp(Next));
            }
            else if(Pick.Place==EPlace::Pocket)
            {
                auto Next=V->Selected;Next.RemovePocket(Index);
                Changed=V->SetFit(Next);
            }
            else Changed=V->Choose(Index,0);
            if(Changed)V->Report=TEXT("已卸回储物柜。");
            break;
        case EOp::Offer:
            // Pass the exact physical row to the market. No trade occurs here.
            if(Pick.Place==EPlace::Locker&&SaleBlock(T).IsEmpty())
            {
                PC->ViewPage(EFogPage::Market);
                PC->SelectOffer(Index);
            }
            return;
        case EOp::Recipe:PC->Hotkey(EKeys::N);return;
        case EOp::Unseat:
        {
            FFogGunTarget Target;
            const bool Worn=Pick.Place==EPlace::Outfit;
            if(V->InspectRifle(Worn?INDEX_NONE:Index,Worn?Index:INDEX_NONE,Target))
                Changed=V->RefitRifle(Target,FFogGunTarget::Well,nullptr);
            else V->Report=TEXT("枪械已移动，请重新选择。");
            break;
        }
        case EOp::Service:
            if(IsGear(K)&&(SlotOf(K)==Primary||(Pick.Place==EPlace::Locker&&SlotOf(K)==Vest)))
            {
                const bool Worn=Pick.Place==EPlace::Outfit;
                PC->OpenRifle(Worn?INDEX_NONE:Index,Worn?Index:INDEX_NONE);
                return;
            }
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
            PC->BagPick=PC->ReservePick=INDEX_NONE;
            if(Op==EOp::ToPack)
            {
                PC->FocusFitting(false);PC->PickRow(Pack);
                PC->BagPick=V->Selected.Packed.Num()-1;
            }
            if(PC->Page==EFogPage::Warehouse)
            {
                const auto* Match=V->Ledger.Shelves.FindByPredicate([&T](const auto& S){return S.Cell==T.Cell;});
                PC->Choice=Match?V->Ledger.Shelves.IndexOfByKey(*Match):INDEX_NONE;
            }
            PC->SyncFitting();
            if(auto* Ch=PC->Runner())
            {
                if(IsWearable(K))Ch->GearCue(Previous);
                else Ch->ItemCue(K,true);
            }
        }
        else if(V->Report.IsEmpty())V->Report=TEXT("物品未动，请重新选择后再试");
        return;
    }
    if(Op==EOp::Discard&&M.Place==EPlace::Outfit&&M.Index==Pack)
    {
        M.Lines.Reset();M.Active=INDEX_NONE;
        M.Lines.Add({EOp::Back,EIcon::Return,TEXT("取消，保留背包"),{}});
        M.Lines.Add({EOp::DiscardPack,EIcon::Down,TEXT("放下整包和包内物资"),TEXT("确认")});
        return;
    }
    auto* Run=PC->Fog();
    auto& W=Run->Player();
    if(Op==EOp::Back){M.Lines.Reset();BuildLines(M,W);OrderActions(M);M.PlaceNear(Width,Height);return;}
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
        else if(IsBox(K)&&(Op==EOp::Take||Op==EOp::MoveQuick))
            Done=Run->StackPacket(Serial,EPlace::Cache,Item,Op==EOp::Take?EPlace::Pack:EPlace::Pocket);
        else if(Op==EOp::Take)
        {
            FFogGrid To(BagWidth,W.Body->Pack()->Capacity);
            if(!W.bHasPack){PC->Notice(TEXT("先穿戴背包再取"));return;}
            if(!To.Restore(W.Layout)){PC->Notice(TEXT("格位已变，请重开背包再取"));return;}
            if(!To.Insert(K)){PC->Notice(FogFitNote::NoRoom(To,K));return;}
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
        case EOp::Unseat:
        {
            FString Result;
            const int Mount=Op==EOp::Unseat?Equipped:W.Body.IsValid()&&W.Body->bSideOut?SideSlot:Primary;
            Done=Run->RefitMagazine(Mount,Op==EOp::Unseat?nullptr:&Item,Ready>=0,Result);
            if(Done&&(W.Activity==EFogActivity::Charge||(W.Body.IsValid()&&W.Body->Pose.PistolReload>=0.f)))
            {
                PC->ViewPage(EFogPage::Field);
                if(PC->bWasActive)PC->SetCapture(true);
            }
            else PC->Notice(Result);
            break;
        }
        case EOp::Split:
            Done=Run->SplitPacket(Item,Bag>=0);
            if(!Done)PC->Notice(TEXT("请在同一容器留一个空格。"));
            break;
        case EOp::Strip:Done=Run->UnloadMag(W,Ready,Bag);break;
        case EOp::First:case EOp::Second:case EOp::Equip:
            Done=Run->ChangeWear(K,INDEX_NONE,false,Bag,nullptr,false,nullptr,Slot);break;
        case EOp::MoveQuick:Done=Run->MoveReserve(K,INDEX_NONE,Bag);break;
        case EOp::Stow:
            Done=Ready>=0?Run->MoveReserve(K,Ready):
                Run->ChangeWear(K,INDEX_NONE,true,INDEX_NONE,nullptr,false,nullptr,Equipped);break;
        case EOp::Switch:
            if(Equipped==SideSlot&&W.Body.IsValid())
            {
                const bool Was=W.Body->bSideOut;
                Run->ToggleSidearm();
                Done=Was!=W.Body->bSideOut;
                if(Done)PC->ViewPage(EFogPage::Field);
            }
            else Done=Run->SelectPrimary(true);
            break;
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
        case EOp::Service:
            if(Bag>=0&&IsGear(K)&&(SlotOf(K)==Primary||SlotOf(K)==Vest)){PC->OpenRifle(Bag);return;}
            PC->WearPick=Equipped;
            PC->OpenService(K,Bag);return;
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
    else if(PC->MessageEnd<=0.)PC->Notice(TEXT("物品未动，请重新选择后再试"));
}

// Walk a copy in feed order. The magazine body always keeps its original capacity.
namespace
{
    FLinearColor SeriesInk(int Kind)
    {
        return Kind==2?FLinearColor(.887f,.345f,.195f):
            Kind==1?FLinearColor(.30f,.604f,.754f):FogStyle::Brass;
    }
    int TypeAt(int K,const FFogSpec& State,int Index)
    {
        auto Sequence=State.Layers;
        for(int I=0;I<Index;++I)FogStore::Unseat(K,Sequence);
        return FogStore::Unseat(K,Sequence);
    }
}

// The display reads a copy in firing order. Groups of four or five share a heavier
// stop. The gaps belong to the neighbouring marks for comfortable scrubbing.
int32 ARidgeHUD::AmmoTrack(int32 Shell,const FFogSpec& Spec,float X,float Y,float W,float H,bool Inspect)
{
    using namespace FogStore;
    using namespace FogStyle;
    if(!IsMag(Shell)||W<40||H<12)return INDEX_NONE;
    const int Cap=ClipSize(Shell),Rows=Cap>15?2:1,Cols=Cap/Rows;
    const int Group=Cols%5?4:5;
    const float Step=W/Cols,RowH=H/Rows;
    int Hit=INDEX_NONE;
    if(Inspect&&CursorPos.X>=X&&CursorPos.X<X+W&&CursorPos.Y>=Y&&CursorPos.Y<Y+H)
    {
        const int D=FMath::FloorToInt((CursorPos.X-X)/Step)+Cols*FMath::FloorToInt((CursorPos.Y-Y)/RowH);
        if(D>=0&&D<Rounds(Shell))Hit=D;
    }
    auto Sequence=Spec.Layers;
    for(int I=0;I<Cap;++I)
    {
        const int Kind=Unseat(Shell,Sequence),Col=I%Cols,Row=I/Cols;
        const bool Selected=Inspect&&Kind>=0&&I==(Hit>=0?Hit:0);
        const float A=X+Col*Step,B=Y+Row*RowH;
        const float Centre=A+Step*.5f,Base=B+RowH-4.f;
        const float D=FMath::Max(2.f,FMath::Min(12.f,Step-4.5f));
        const float L=Centre-D*.5f,Tall=FMath::Min(26.f,RowH-8.f);
        const float Head=Base-Tall;
        if(Col&&Col%Group==0)Panel(A-.65f,Head-1,1.2f,Tall+2,Rule);
        Panel(L,Head,D,Tall,Opacity(Ash,.075f));
        if(Kind<0)
        {
            Panel(L,Base-2,D,2,Opacity(Ash,.32f));
            continue;
        }
        const FLinearColor C=SeriesInk(Kind);
        const float Tip=Kind==1?4.f:Kind==2?2.5f:0.f;
        Wash(L,Head+Tip,D,Tall-Tip,C,C*.67f,true);
        if(Kind==1)
        {
            Panel(L+D*.18f,Head+2.f,D*.64f,2,C);
            Panel(L+D*.35f,Head,D*.30f,2,C);
        }
        else if(Kind==2)
        {
            Panel(L,Head,D*.28f,2.5f,C);
            Panel(L+D*.72f,Head,D*.28f,2.5f,C);
        }
        if(Tall>12.f)Panel(L,Base-4.f,D,1.5f,Carbon);
        if(Selected)
        {
            Panel(L-1,Base+1,D+2,2,Ivory);
            Panel(L,Head-3,D,1.5f,Ivory);
        }
    }
    return Hit;
}

void ARidgeHUD::MagazineCard(int K,const FFogSpec& Spec,const FString& Parent,float X,float Y,bool Turned)
{
    using namespace FogStore;
    using namespace FogStyle;
    const int N=Rounds(K),Capacity=ClipSize(K);
    const FIntPoint Span=Shape(K,Turned);
    const float W=223.f;
    const bool Open=!ItemMenu.bSide||ItemMenu.Expanded;
    Type(ShortGauge(K),X,Y+20,36,15,Ivory,Heavy);
    Type(TEXT("/  ")+Parent,X+39,Y+20,76,14,Paper);
    Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Span.X,Span.Y,Mass(K)+Spec.MassDelta()),
        X+116,Y+20,107,14,Ash,Body,1);
    Panel(X,Y+38,W,1,Rule);
    if(!Open)
    {
        Model(FogStore::Model(K),X+22,Y+43,174);
        Type(FogStore::Label(K),X,Y+239,W,19,Ivory,Heavy,.5f);
        return;
    }
    const int Hit=AmmoTrack(K,Spec,X,Y+113,W,Capacity>15?52:34,true);
    const int Focus=FMath::Max(0,Hit);
    const int Round=TypeAt(K,Spec,Focus);
    Type(FString::Printf(TEXT("%02d"),N),X-1,Y+77,64,48,N?Ivory:Alert,Dial);
    Type(FString::Printf(TEXT("/ %d 发"),Capacity),X+63,Y+86,70,18,Ash,Body);
    if(Round>=0)
    {
        InspectRound(Round,X+110,Y+45,116,63);
        const auto& Data=Series(Round);
        const float At=Y+(Capacity>15?187.f:171.f);
        Panel(X,At-8,3,17,SeriesInk(Round));
        Type(Hit>0?FString::Printf(TEXT("第 %d 发"),Hit+1):FString(TEXT("下一发")),X+10,At,88,16,Paper);
        Type(FString(Data.Name)+TEXT("弹"),X+94,At,W-94,19,Ivory,Heavy,1);
        Type(FString::Printf(TEXT("伤害   %d      穿透   %d"),Data.Damage,Data.Penetration),X,At+29,W,15,Ash);
        if(Spec.Layers)
        {
            int Position=0;
            for(int I=0;I<Families;++I)
            {
                const int FamilyId=(Family(K)+I)%Families;
                const int Total=CountOf(K,Spec.Layers,FamilyId);
                if(!Total)continue;
                const float LegendW=W/Families;
                const float A=X+Position++*LegendW;
                Panel(A,Y+246,5,13,SeriesInk(FamilyId));
                Type(FString::Printf(TEXT("%s%d发"),Series(FamilyId).Name,Total),A+8,Y+252,LegendW-9,14,Paper,Heavy);
            }
        }
        else Type(TEXT("回收   ")+Credit(Resale(K,Spec)),X,Y+251,W,14,Ash);
    }
    else
    {
        Model(FogStore::Model(K),X+135,Y+41,70);
        Type(TEXT("空弹匣"),X,Y+191,W,19,Ivory,Heavy);
        Type(TEXT("拖入散装弹装填"),X,Y+223,W,15,Paper);
    }
}

void ARidgeHUD::PackingBar(const FFogPacking& Work,float Progress,float X,float Y,float W,float H)
{
    using namespace FogStyle;
    const bool Compact=H<83||W>H*2.5f;
    const float BX=Compact?X+W*.53f:X,BY=Compact?Y+(H-42)*.5f:Y+H-39;
    const float BW=Compact?W*.47f:W,BH=Compact?42.f:37.f;
    Wash(X,Y,W,H,SeaInk,Carbon,true);
    const float Room=Compact?H:H-42;
    const float TrackH=FMath::Min(Room-6,FogStore::ClipSize(Work.Mag.Kind)>15?50.f:32.f);
    const float Start=Room>95?Y+Room-TrackH-8:Y+(Room-TrackH)*.5f;
    if(Room>95)
    {
        Type(FString::Printf(TEXT("%02d"),FogStore::Rounds(Work.Mag.Kind)),X+12,Y+34,55,43,Ivory,Dial);
        Type(FString::Printf(TEXT("/ %d 发"),FogStore::ClipSize(Work.Mag.Kind)),X+69,Y+40,58,17,Ash,Body);
        Type(Work.bUnload?TEXT("卸弹"):TEXT("压入"),X+129,Y+36,W-142,17,Moss,Heavy,1);
    }
    AmmoTrack(Work.Mag.Kind,Work.Mag.State,X+6,Start,Compact?W*.52f-12:W-12,TrackH);
    Buttons.Add({{BX,BY},{BW,BH},EKeys::F,-40});
    const bool Hover=Over(BX,BY,BW,BH);
    LedgerLeaf(BX,BY,BW,BH,Hover?SelectedInk:SteelPlate,Hover?Brass:SeaGlass,.055f);
    const auto* Controller=Cast<ARidgeController>(PlayerOwner);
    const FString Hint=Controller&&Controller->Fog()?FogKeys::Prompt(Controller,Work.Prompt()):Work.Prompt();
    const FString Prompt=Compact?Hint.Replace(TEXT("    "),TEXT("  ")).Replace(TEXT(" / "),TEXT("/")):Hint;
    Type(Prompt,BX+4,BY+BH*.5f,BW-8,Compact?14:16,Ivory,Heavy,.5f);
    ActionTrack(X,Y+H-3,W,3,Progress,Brass);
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
        M.Place==EPlace::Locker?TEXT("储物柜"):Clothes.Rank[FogStore::Rig]?TEXT("胸挂"):TEXT("口袋");
    Panel(X-4,Y-1,D+8,H+8,Opacity(Dark,.35f));
    Panel(X-1,Y-1,D+2,H+2,Rule);
    Panel(X,Y,D,H,FogBlack);
    Wash(X,Y,D,M.Header-3,ChannelBlue,SeaInk);
    Panel(X,Y,D,2,FogStore::IsBox(K)?RoundTint(FogStore::Family(K)):SeaGlass);
    const bool Section=M.Expanded&&FogStore::IsMag(K);
    if(Section&&!M.bSide)
    {
        const int Index=AmmoTrack(K,M.Tile.State,X+11,Y+M.Header+28,D-22,47,true);
        const int Round=TypeAt(K,M.Tile.State,FMath::Max(Index,0));
        const FString What=Round<0?FString(TEXT("空匣    拖入散装弹")):
            (Index>0?FString::Printf(TEXT("第 %d 发    "),Index+1):FString(TEXT("下一发    ")))+
            FogStore::Series(Round).Name+TEXT("弹");
        Type(What,X+13,Y+M.Header+14,D-79,15,Round<0?Ash:Paper,Heavy);
        if(Round>=0)RoundDetail(Round,X+D-64,Y+M.Header,48,28);
    }
    if(FogStore::IsBox(K))RoundDetail(FogStore::Family(K),X+6,Y+5,55,50);
    else Model(FogService::CurrentModel(K,M.Tile.State),X+7,Y+6,49,M.Tile.State.Seated);
    Type(FogStore::Label(K),X+63,Y+23,D-95,17,Ivory,Heavy);
    const FIntPoint Cells=FogStore::Shape(K,M.Tile.bTurned);
    Type(FString::Printf(TEXT("%s     %d×%d     %.2f kg"),Source,Cells.X,Cells.Y,
        FogStore::Mass(K)+M.Tile.State.MassDelta()),X+63,Y+44,D-82,14,Ash);
    Glyph(EIcon::Close,X+D-27,Y+14,15,Over(X+D-36,Y,36,M.Header)?Ivory:Ash);
    if(Section&&!M.bSide)Panel(X+12,Y+M.Top()-6,D-24,1,Rule);
    else if(M.Expanded&&!Section)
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
        const auto Why=SaleBlock(M.Tile);
        const FString Note=Why.IsEmpty()?FString(TEXT("回收估值     "))+Credit(FogStore::Resale(K,M.Tile.State)):Why;
        Type(Note,X+14,Y+M.Header+45,D-28,15,Paper);
        Panel(X+12,Y+M.Top()-6,D-24,1,Rule);
    }
    for(int I=0;I<M.Lines.Num();++I)
    {
        const auto& L=M.Lines[I];
        const float R=Y+M.Top()+I*M.Step;
        const bool Danger=L.Risk();
        const bool Busy=Reading&&L.Op!=EOp::Inspect&&L.Op!=EOp::Guide;
        const bool Enabled=L.Enabled&&!Busy;
        const bool Hot=Enabled&&I==(M.Active>=0?M.Active:Hover);
        const float Gap=L.Separate()?5.f:0.f;
        const auto Ink=!Enabled?Opacity(Ash,.73f):Danger?Alert:Hot?Warm:Ivory;
        const float Light=Highlight(X+5,R,Hot);
        if(Light>0.f&&Enabled)
        {
            Wash(X+5,R+Gap,D-10,M.Step-Gap-1,Danger?Opacity(Alert,.15f*Light):Opacity(SelectedInk,Light),Ghost);
            Panel(X+5,R+Gap,3,M.Step-Gap-1,Opacity(Ink,Light));
        }
        if(L.Separate())Panel(X+12,R+2,D-24,1,Danger?Opacity(Alert,.58f):Rule);
        Glyph(L.Mark,X+15,R+10,17,Enabled&&!Hot&&!Danger?Paper:Ink);
        const FString Tip=Busy?FString(TEXT("搜索中")):L.Hint;
        const float TipSpace=Tip.IsEmpty()?0.f:FMath::Clamp(float(TypeWidth(Tip,14,Body))+2.f,36.f,78.f);
        Type(L.Op==EOp::Inspect&&M.bSide?FString(M.Expanded?TEXT("收起弹序"):TEXT("查看弹序")):
            L.Op==EOp::Inspect&&M.Expanded?FString(TEXT("收起详情")):L.Label,
            X+44,R+18,Tip.IsEmpty()?D-78:D-66-TipSpace,16,Ink,Hot?Heavy:Body);
        if(!Tip.IsEmpty())Type(Tip,X+D-16-TipSpace,R+18,TipSpace,14,Hot?Ink:Ash,Body,1);
        else if(L.Op==EOp::Inspect)Glyph(M.Expanded?EIcon::Up:EIcon::Down,X+D-31,R+11,14,Hot?Ink:Ash);
    }
}
