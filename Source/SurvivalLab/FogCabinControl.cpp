#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "FogCabinStores.h"
#include "FogRecord.h"
#include "FogRun.h"
#include "RidgeController.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFogCabin::Show(ECabinPage Next)
{
    if(Panel==ECabinPage::Drawer&&Site==CabinStock::Locker)PC->ShelfTop=DrawerTop;
    CancelCarry();
    DrawerTop=DepotTop=0;
    if(Next==ECabinPage::Drawer&&Site==CabinStock::Locker)
    {
        DrawerTop=PC->ShelfTop;
        PC->RestoreShelf(DrawerTop,CabinStock::PageRows,false);
    }
    Shore={};
    Panel=Next;
    bEntering=false;
    Hint.Reset();
    PC->SetMenu(Next!=ECabinPage::Room);
    if(Next==ECabinPage::Room)PC->SetCapture(true);
    else PC->Runner()->GetCharacterMovement()->StopMovementImmediately();
}

void AFogCabin::Go(FKey Shortcut)
{
    if(Shortcut.IsValid()&&PC->Voyage()&&PC->Voyage()->Suspended()&&Shortcut!=EKeys::P&&Shortcut!=EKeys::F1)
    {
        Tell(TEXT("行动暂存中，请先回行动台继续"));
        return;
    }
    Show(ECabinPage::Room);
    PC->ViewPage(EFogPage::Depot);
    if(Shortcut.IsValid())PC->Hotkey(Shortcut);
}

void AFogCabin::OpenLocker()
{
    if(!bAboard||DeckShift>=0||!PC)return;
    if(PC->Page!=EFogPage::Field)PC->ViewPage(EFogPage::Field);
    Use(CabinStock::Locker);
}

void AFogCabin::Use(int32 Index)
{
    if(Index<0)return;
    Site=Index;
    if(Site==0)
    {
        if(Aperture>=.97f)Show(ECabinPage::Passage);
        else if(!bEntering)
        {
            bEntering=bOpening=true;
            PC->Runner()->Cue(TEXT("unzip"),.22f,.65f);
        }
        return;
    }
    PC->Runner()->Cue(TEXT("button"),.23f);
    if(Site==1)Show(ECabinPage::Berth);
    else if(Site==3)Go(EKeys::N);
    else if(Site==4)Go(EKeys::J);
    else if(Site==9)Show(ECabinPage::Window);
    else if(Site==10)Go(EKeys::Q);
    else Show(ECabinPage::Drawer);
}

bool AFogCabin::Route(FKey K)
{
    if(!PC||!PC->Runner()||PC->bChangingWorld)return false;
    if(Resting())
    {
        if((K==EKeys::Escape||K==EKeys::Enter)&&RestTime>.22f)LeaveBerth();
        return true;
    }
    if(!bAboard)
    {
        if(PC->Fog())return false;
        if(K!=EKeys::F6||PC->Page!=EFogPage::Field||PC->bBag||PC->bMenu||PC->bHelp)return false;
        Board(true);
        return true;
    }
    if(Reach.Active())return Reach.Key(*this,K);
    if(DeckShift>=0&&Panel==ECabinPage::Room)return DeckKey(K);
    if(K==EKeys::F6&&DeckShift<0)
    {
        Board(false);
        return true;
    }
    // Use the normal destination handlers so a shortcut can never create
    // a room, register a lot or consume supplies on behalf of the player.
    const bool Depot=PC->Page==EFogPage::Depot;
    if((Depot||PC->Page==EFogPage::Field)&&Panel==ECabinPage::Room&&DeckShift<0&&
       !Shore.Active()&&(K==EKeys::Five||K==EKeys::I))
    {
        auto* V=PC->Voyage();
        if(!V||PC->bFitDrag)return true;
        if(V->Suspended())
        {
            if(Depot)V->Report=TEXT("先继续并结束暂存行动");
            else Tell(TEXT("按 Esc 继续并结束暂存行动"));
            return true;
        }
        if(K==EKeys::Five)Reach.Visit(*this);
        else if(!Depot)
        {
            bPartyFromCabin=true;
            Go(EKeys::I);
        }
        else return false;
        return true;
    }
    if(PC->Page!=EFogPage::Field)return false;
    if(K==EKeys::F4&&DeckShift<0&&!Shore.Active())
    {
        if(CarryFrom>=0||bPressed){Tell(TEXT("请先放下物品或按 Esc 取消"));return true;}
        Go({});
        return true;
    }
    if(Panel!=ECabinPage::Room)
    {
        if(K==EKeys::LeftMouseButton)
        {
            if(auto* HUD=Cast<ARidgeHUD>(PC->GetHUD());HUD&&PC->PointerDownAt.X>=0)
            {
                if(Panel!=ECabinPage::Drawer||!DrawerPointer(true,PC->PointerDownAt/HUD->Scale))
                    HUD->DispatchClick(PC->PointerDownAt.X,PC->PointerDownAt.Y);
            }
            return true;
        }
        if(DeckShift>=0)return DeckKey(K);
        if(Panel==ECabinPage::Drawer&&DrawerKey(K))return true;
        return MenuKey(K);
    }
    if(K==EKeys::K){UFogOrigin::Invite(*PC);return true;}
    if(K==EKeys::Y){PC->PlayNews(true);return true;}
    if(K==EKeys::LeftMouseButton)
    {
        if(!PC->bCaptured&&PC->PointerDownAt.X>=0)
            if(auto* HUD=Cast<ARidgeHUD>(PC->GetHUD());HUD&&HUD->DispatchClick(PC->PointerDownAt.X,PC->PointerDownAt.Y))return true;
        PC->SetCapture(true);
    }
    else if(K==EKeys::L)PC->SetCapture(!PC->bCaptured);
    else if(K==EKeys::Escape||K==EKeys::Enter)Go({});
    else if(K==EKeys::F)Use(Target());
    else if(K==EKeys::Tab)PC->OpenLocker();
    else if(K==EKeys::E||K==EKeys::P||K==EKeys::F1||K==EKeys::O)Go(K);
    return true;
}

bool AFogCabin::MenuKey(FKey K)
{
    if(Shore.Active())
    {
        if(K==EKeys::Five)Reach.Visit(*this);
        else Shore.Key(*PC,K);
        return true;
    }
    auto* V=PC->Voyage();
    if(!V)return true;
    if(K==EKeys::Escape||K==EKeys::BackSpace||K==EKeys::G||K==EKeys::RightMouseButton)
    {
        if(Panel==ECabinPage::Deck||Panel==ECabinPage::Mess||Panel==ECabinPage::Smith)Show(ECabinPage::Passage);
        else Show(ECabinPage::Room);
        return true;
    }
    if(Panel==ECabinPage::Passage)
    {
        if(K==EKeys::One)Show(ECabinPage::Deck);
        if(K==EKeys::Two)
        {
            if(V->Suspended())Tell(TEXT("请先结束暂存的行动，F6 可独立训练"));
            else if(!V->Selected.Rank[FogStore::Primary]&&!V->Selected.Rank[FogStore::SideSlot])
                Tell(TEXT("请先装备主武器或手枪，或按 F6 独立训练"));
            else if(!AFogRun::EnterSighting(PC))Tell(TEXT("靶场加载失败，请检查资源"));
        }
        if(K==EKeys::Three)Show(ECabinPage::Smith);
        if(K==EKeys::Four)Show(ECabinPage::Mess);
    }
    else if(Panel==ECabinPage::Deck)
    {
        if(K==EKeys::Four){Shore.Visit(*PC);return true;}
        if(K==EKeys::Three){BeginShift();return true;}
        if(K==EKeys::One||K==EKeys::Two)
        {
            if(!V->Suspended())
            {
                V->MapId=K==EKeys::One?1:0;
                V->Level=K==EKeys::One?2:0;
                V->bTrackLine=false;
            }
            Go({});
        }
    }
    else if(Panel==ECabinPage::Smith)
    {
        if(K==EKeys::One)Go(EKeys::L);
        if(K==EKeys::Two)Go(EKeys::B);
        if(K==EKeys::Three)Go(EKeys::E);
        if(K==EKeys::Four)
        {
            if(!V->CanEditWatch()){Tell(TEXT("行动中不可报到"));return true;}
            if(V->Ledger.Cabin.Issued!=V->Ledger.Expeditions)
            {
                auto Next=V->Ledger;
                Next.Cabin.Issued=Next.Expeditions;
                if(!V->Commit(Next)){Tell(V->Report);return true;}
            }
            Go({});
            V->Report=V->Selected.Rank[FogStore::Primary]>0?TEXT("已报到    /    出击时配发 12 发标准弹"):
                V->Selected.Borrowed()?TEXT("已报到    /    沿用救济配给"):TEXT("已报到    /    可空手出击");
        }
    }
    else if(Panel==ECabinPage::Mess)
    {
        if(K==EKeys::One)Go(EKeys::Q);
        if(K==EKeys::Two)Go(EKeys::J);
        if(K==EKeys::Three)
        {
            if(!V->CanEditWatch()){Tell(TEXT("当前无法用餐"));return true;}
            if(V->Ledger.Cabin.Fed){Tell(TEXT("本班已用餐"));return true;}
            auto Next=V->Ledger;Next.Cabin.Fed=1;
            if(!V->Commit(Next)){Tell(V->Report);return true;}
            PC->Runner()->ItemCue(FogStore::Water);
            Tell(TEXT("下次正式出发时饱腹、水分补满"));
        }
    }
    else if(Panel==ECabinPage::Drawer)
    {
        if(K==EKeys::Tab)Show(ECabinPage::Room);
        if(K==EKeys::One&&!V->Suspended())
        {
            PC->ShelfTop=Site==CabinStock::Locker?DrawerTop:DepotTop;
            Show(ECabinPage::Room);
            V->Report.Reset();PC->ViewPage(EFogPage::Warehouse);
        }
        if(K==EKeys::Two)Go(EKeys::E);
    }
    else if(Panel==ECabinPage::Berth&&K==EKeys::Enter)
    {
        if(!V->CanEditWatch()){Tell(TEXT("行动暂存中"));return true;}
        if(V->Ledger.Cabin.Stress)
        {
            auto Next=V->Ledger;
            Next.Cabin.Stress=0;
            if(!V->Commit(Next)){Tell(V->Report);return true;}
        }
        BeginRest(false);
    }
    return true;
}
