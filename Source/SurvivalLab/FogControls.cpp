#include "RidgeController.h"
#include "FogFitNote.h"
#include "FogCabin.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogContractChoice.h"
#include "FogBasin.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

UFogVoyage* ARidgeController::Voyage()const
{
    auto* Game=GetGameInstance();
    return Game?Game->GetSubsystem<UFogVoyage>():nullptr;
}
AFogRun* ARidgeController::Fog()const
{
    auto* V=Voyage();
    auto* Run=V?V->ActiveRun.Get():nullptr;
    // Solo screens assume slot zero, including settlement. The shared view has its own owner.
    return Run&&!Run->SharedRound&&Run->GetWorld()==GetWorld()?Run:nullptr;
}
bool ARidgeController::InFog()const
{
    return GetWorld()&&(Fog::FieldId(GetWorld()->GetMapName())!=INDEX_NONE||(Fog()&&Fog()->Sighting()));
}
void ARidgeController::OpenLocker()
{
    auto* V=Voyage();
    if(!V||InFog()||V->Suspended())return;
    V->Report.Reset();
    if(Quarters&&Quarters->Inside())Quarters->OpenLocker();
    else ViewPage(EFogPage::Warehouse);
}
bool ARidgeController::AtFittingDesk()const
{
    return (Page==EFogPage::Warehouse||Page==EFogPage::Loadout)&&!InFog();
}
bool ARidgeController::LiveKit()const
{
    return Page==EFogPage::Inventory||Page==EFogPage::Health;
}
bool ARidgeController::LiveExpedition()const
{
    if(Page==EFogPage::Field)return true;
    if(!InFog())return false;
    // All in-raid panels share the same world clock. The explicit pause,
    // its confirmation, and the post-raid report remain modal.
    return LiveKit()||Page==EFogPage::FieldOrders||Page==EFogPage::Transfer||
        Page==EFogPage::Loadout||Page==EFogPage::Service||Page==EFogPage::District;
}
void ARidgeController::ViewPage(EFogPage NewPage)
{
    // Only drill-down links have parents. Switching peer tabs never builds a history loop.
    if(Page!=NewPage)
        PanelReturn=(NewPage==EFogPage::Itinerary||(Page==EFogPage::FieldOrders&&NewPage==EFogPage::District)||
            (Page==EFogPage::Pause&&NewPage==EFogPage::Instructions))?Page:EFogPage::Field;
    PersonalVitals.Reset();
    CancelReview();
    if(NewPage!=Page)
    {
        if(Page==EFogPage::Presets)if(auto* V=Voyage())V->PresetPane.Open=false;
        if(NewPage!=EFogPage::SellConfirm&&NewPage!=EFogPage::Market)if(auto* V=Voyage())V->Cart.Clear();
        DepartureReason.Reset();
        FirstSteps.bGuide=false;FirstSteps.LastLine.Reset();
        VideoSheet.Close(*this);CancelKeyExchange();
        AwaitingKey=EKeys::Invalid;KeyGroup=INDEX_NONE;bRestoreKeys=false;KeyFeedback.Reset();
        GunTarget={};GunStock.Reset();GunChoice=INDEX_NONE;bGunDrag=false;
    }
    if(auto* HUD=Cast<ARidgeHUD>(GetHUD()))
    {
        HUD->ItemMenu={};
        HUD->IndexItem=INDEX_NONE;
        if(Page!=NewPage){HUD->bShelteredFit=false;HUD->LastRifleClick=-10.;}
    }
    if(NewPage!=Page&&AtFittingDesk())
        if(auto* V=Voyage();V&&V->DeskPack.Goal)V->DeskPack={};
    if(NewPage!=Page)if(auto* Run=Fog())Run->EndHaul();
    if(Page==EFogPage::Watch){StopPlayback();DutyPage={};}
    if(NewPage!=EFogPage::SellConfirm){bSelling=bConsigning=false;OfferRow=OfferRevision=INDEX_NONE;}
    if(NewPage!=EFogPage::SellConfirm)SaleRevision=SaleItem=SaleRow=INDEX_NONE;
    OverviewFirst=OverviewEnd=-1.;
    const bool WasField=Page==EFogPage::Field;
    if(NewPage!=Page)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty()&&
            Run->Player().Activity==EFogActivity::PackRounds)Run->StopPacking(Run->Player());
    const bool GoingBack=NewPage==EFogPage::Field;
    if(Page==EFogPage::Transfer&&NewPage!=Page)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().bEnded)Run->LeaveSearch(SearchId);
    if(WasField)bWasActive=bCaptured;
    bFitDrag=false;
    if(NewPage==EFogPage::Depot){FitYaw=0;bInspectFit=false;}
    if(NewPage==EFogPage::Loadout||NewPage==EFogPage::Warehouse)
    {
        if(!AtFittingDesk())FitYaw=0;
        CompareTier=0;bInspectFit=false;
    }
    if(WasField&&!GoingBack&&InFog())FitYaw=0;
    SearchId=INDEX_NONE;
    if(NewPage==EFogPage::Transfer)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())SearchId=Run->Near(Run->Player(),true,true);
    if(NewPage!=EFogPage::Fabricate)
    {
        WorkMaterial=INDEX_NONE;WorkMore=0;WorkTrail.Reset();
    }
    Page=NewPage;bEditOther=false;
    if(LiveKit())bInspectFit=false;
    ResetHeld();
    if(auto* Ch=Runner())
    {
        if(!InFog()&&WasField&&!GoingBack){TrainingView=Ch->View;bTrainingZoom=Ch->bClose;}
        Ch->bClose=false;
        if(!InFog())
        {
            Ch->PositionDepotFigure();
            if(!GoingBack)Ch->View=ERidgeCamera::Front;
            else{Ch->View=TrainingView;Ch->bClose=bTrainingZoom;}
            if(auto* V=Voyage())
            {
                const auto& Gear=V->Suspended()&&!V->Round.Runners.IsEmpty()?V->Round.Runners[0].Worn:V->Selected;
                if(GoingBack)Ch->Dress(-1);
                else if(V->Suspended()&&!V->Round.Runners.IsEmpty())
                {
                    const auto& PreviewOwner=V->Round.Runners[0];
                    Ch->DressOutfit(Gear,true,PreviewOwner.OtherMagazine,PreviewOwner.MountedSupply(FogStore::Primary));
                }
                else Ch->DressOutfit(Gear,true);
            }
            if(PlayerCameraManager)PlayerCameraManager->UpdateCamera(0.f);
        }
        if(WasField&&(NewPage==EFogPage::Inventory||NewPage==EFogPage::Transfer||NewPage==EFogPage::District))Ch->Cue(TEXT("unzip"),.19f);
        else if(!WasField&&GoingBack)Ch->Cue(TEXT("zip"),.13f);
    }
    bHelp=bMenu=bBag=bHealth=false;
    if(NewPage==EFogPage::Inventory||NewPage==EFogPage::Transfer)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())Run->ApplyCargo(Run->Player());
    if(NewPage==EFogPage::Health)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())
        {
            Run->ApplyCargo(Run->Player());
            if(!Run->Player().Condition.Obscured())MarkCare(Run->Player().QuickCareSite());
        }
    if(NewPage!=EFogPage::SellConfirm)Choice=NewPage==EFogPage::Transfer?INDEX_NONE:0;
    if(!InFog()&&(NewPage==EFogPage::Warehouse||NewPage==EFogPage::Loadout))
        RestoreShelf(ShelfTop,ARidgeHUD::ShelfPage,NewPage==EFogPage::Warehouse);
    BagPick=ReservePick=WearPick=SearchPick=INDEX_NONE;VaultPick={};bItemInfo=false;UpgradeTo=2;
    MessageEnd=0;
    if(NewPage==EFogPage::Pause)
        if(auto* Run=Fog())Run->FieldFeed={};
    auto* Match=NewPage==EFogPage::Resolve?Fog():nullptr;
    const bool Falling=Match&&(Match->ShowingLoss()||Match->Ride.Showing());
    if(Match&&!Falling&&Match->BookStart<0.)Match->BookStart=GetWorld()->GetRealTimeSeconds();
    if(GetNetMode()==NM_Standalone)
        UGameplayStatics::SetGamePaused(this,!Falling&&!LiveExpedition());
    SetCapture(GoingBack&&Quarters&&Quarters->Inside());
    if(Falling)bShowMouseCursor=false;
}
void ARidgeController::Deploy()
{
    auto* V=Voyage();
    if(!V||GetNetMode()!=NM_Standalone||bChangingWorld)return;
    V->Load();
    if(V->NeedsReport()&&Quarters)
    {
        // Keep the selected map and worn equipment while visiting the desk.
        if(!Quarters->Inside())Quarters->Board(true);
        ViewPage(EFogPage::Field);
        Quarters->Show(ECabinPage::Smith);
        if(bDepartureHints)Quarters->Hint=TEXT("按 4 报到，领取本次出击配给");
        Quarters->MessageUntil=GetWorld()->GetTimeSeconds()+5.f;
        return;
    }
    const bool Launch=!V->Suspended();
    if(!V->Start(&DepartureReason))
    {
        if(DepartureReason.IsEmpty())Notice(V->Report);
        else V->Report.Reset();
        return;
    }
    if(Launch)FirstSteps.Learn(*this,FFogFirst::Prepare|
        ((FirstSteps.bHadMissing&&!FirstSteps.bMissing)?FFogFirst::Repair:0));
    V->Volume=Volume;V->Sensitivity=Sensitivity;
    if(Quarters)Quarters->ClearPage();
    ViewPage(EFogPage::Field);
    bChangingWorld=true;
    UGameplayStatics::OpenLevel(this,Fog::FieldLevel(V->Round.EntryMap()));
}
// Quick selection wins over stale bag and container choices, including empty items.
void ARidgeController::MarkCare(int32 Site)
{
    auto* Run=Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty()||Site<0||Site>=FFogBodyState::Count)return;
    const auto& W=Run->Player();
    CareSite=Site;MessageEnd=0;
    const int Target=W.SuggestCare(Site);
    CarePick=Target>=0?Target:FogStore::Patch;
}
bool ARidgeController::UseCare(int32 Site,int32 Item,int32 Index,bool Pocket)
{
    auto* Run=Fog();
    if(!Run||!Run->BeginCare(0,Site,Item,Index,Pocket))return false;
    ViewPage(EFogPage::Field);
    if(bWasActive)SetCapture(true);
    return true;
}

bool ARidgeController::QuickKey(FKey K)
{
    if(ReservePick==INDEX_NONE||(K!=EKeys::V&&K!=EKeys::Enter&&K!=EKeys::Delete))return false;
    auto* Run=Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty())return true;
    const auto& Items=Run->Player().Worn.Pouches;
    if(!Items.IsValidIndex(ReservePick)){ReservePick=INDEX_NONE;Notice(TEXT("快取区已变化，请重新选择。"));return true;}
    const int Kind=Items[ReservePick];
    if(K==EKeys::Enter&&Page==EFogPage::Inventory&&FogStore::IsCare(Kind))
    {UseCare(INDEX_NONE,Kind,ReservePick,true);return true;}
    if(K==EKeys::Delete)
    {
        const bool Return=Page==EFogPage::Transfer;
        const int Here=Return?Run->Near(Run->Player()):INDEX_NONE;
        if(Return&&Here==INDEX_NONE){Notice(TEXT("不在容器旁，物品已保留。"));return true;}
        if(!Run->ReleaseExtra(Kind,Here,ReservePick))
        {Notice(TEXT("现在无法移出，物品已保留。"));return true;}
    }
    else if(!Run->MoveReserve(Kind,ReservePick))return true;
    ReservePick=BagPick=INDEX_NONE;
    if(Page!=EFogPage::Loadout)PickRow(0);
    return true;
}

bool ARidgeController::FieldBagKey(FKey K)
{
    auto* Run=Fog();
    auto* Ch=Runner();
    if(!Run||!Ch||!Run->bReady||Run->R().Runners.IsEmpty())return true;
    auto& W=Run->Player();
    const bool Wear=FMath::IsWithin(WearPick,0,FogStore::WearSlots);
    const bool FromBag=W.Layout.IsValidIndex(BagPick)&&W.Layout[BagPick].Kind==Choice;
    const bool Ok=K==EKeys::Enter;
    const bool Del=K==EKeys::Delete;
    const bool Use=Ok&&FromBag;
    if(K==EKeys::Home){FitYaw=0;bFitDrag=false;return true;}
    if(K==EKeys::X){Run->Recycle(0);PickRow(0);return true;}
    if(K==EKeys::Four||K==EKeys::T)
    {
        UseCare(INDEX_NONE,K==EKeys::Four?INDEX_NONE:FogStore::Water);return true;
    }
    if(Page==EFogPage::Health)
    {
        if(W.Condition.Obscured())return true;
        const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp;
        if(Up||K==EKeys::Down||K==EKeys::MouseScrollDown)
            MarkCare((CareSite+FFogBodyState::Count+(Up?-1:1))%FFogBodyState::Count);
        else if(K==EKeys::Right||K==EKeys::Left)
        {
            const int Count=FogStore::EndCare-FogStore::FirstCare;
            CarePick=FogStore::FirstCare+(CarePick-FogStore::FirstCare+Count+(K==EKeys::Right?1:-1))%Count;
        }
        else if(Ok||K==EKeys::Y)UseCare(CareSite,K==EKeys::Y?FogStore::CareFlush:CarePick);
        return true;
    }
    if(Use&&(Choice==FogStore::Patch||Choice==FogStore::Water||FogStore::IsCare(Choice)))
    {
        UseCare(INDEX_NONE,Choice,BagPick);return true;
    }
    if(K==EKeys::Three){if(Run->SelectPrimary(true))PickRow(INDEX_NONE);return true;}
    if(K==EKeys::Eight){Run->LeaveMail(W);PickRow(0);return true;}
    if(K==EKeys::I){if(Run->FillMag(W,ReservePick,BagPick))PickRow(0);return true;}
    if(K==EKeys::O){if(Run->SortBag(W))PickRow(0);return true;}
    const bool Previous=K==EKeys::Up||K==EKeys::Left||K==EKeys::MouseScrollUp;
    if(Previous||K==EKeys::Down||K==EKeys::Right||K==EKeys::MouseScrollDown)
    {
        const int N=W.Layout.Num();
        if(!N)return true;
        const int At=FromBag?(BagPick+N+(Previous?-1:1))%N:(Previous?N-1:0);
        PickRow(W.Layout[At].Kind);BagPick=At;
        return true;
    }
    if(Wear&&(Ok||Del))
    {
        const int Rank=W.Worn.Rank[WearPick];
        if(Rank<=0){Notice(Rank<0?TEXT("借用装备只能用同类替换。"):TEXT("这个栏位为空。"));return true;}
        if(Choice!=FogStore::Kind(WearPick,Rank)){PickRow(0);return true;}
        if(Run->ChangeWear(Choice,INDEX_NONE,true,INDEX_NONE,nullptr,Del,nullptr,WearPick))PickRow(0);
        return true;
    }
    if(!FromBag)
    {
        if(Ok||Del||K==EKeys::V)Notice(TEXT("先选择物品或装备栏。"));
        return true;
    }
    if(Del)
    {
        if(Choice<Fog::Slots)Run->Remove(Choice,BagPick);
        else if(Choice==FogStore::Mail)Run->LeaveMail(W);
        else if(Choice==FogStore::Echo)Notice(TEXT("回声档案在交付前需随身携带。"));
        else if(!Run->ReleaseExtra(Choice,INDEX_NONE,INDEX_NONE,BagPick))
        {Notice(TEXT("物品仍在背包，请移到空地再放下"));return true;}
        PickRow(0);return true;
    }
    if(Ok&&FogStore::IsWearable(Choice))
    {
        if(Run->ChangeWear(Choice,INDEX_NONE,false,BagPick))PickRow(0);
    }
    else if(K==EKeys::V||(Ok&&(FogStore::IsMag(Choice)||FogStore::IsBox(Choice)||FogStore::IsCast(Choice))))
    {
        if(Run->MoveReserve(Choice,INDEX_NONE,BagPick))PickRow(0);
    }
    else if(Ok&&Choice<Fog::Slots&&Run->Protect(Choice,false,BagPick))PickRow(0);
    return true;
}

void ARidgeController::PressTrigger(AFogRun& Run,FKey K)
{
    const bool Down=Held.Contains(EKeys::LeftMouseButton)||Held.Contains(EKeys::J);
    Held.Add(K);
    if(Runner()&&Runner()->HandlingKnife())
    {
        bLiveTrigger=false;
        if(!Down)Run.SwingKnife();
        return;
    }
    if(!Down)bLiveTrigger=Run.Pulse(0);
}

bool ARidgeController::FogKey(FKey K)
{
    auto* Ch=Runner();
    if(!Ch||bChangingWorld)return true;
    auto* V=Voyage();
    if(!V)return false;
    auto* Run=Fog();
    // The cancellation key remains usable over a live inventory or map. It can
    // never arm boarding from a menu or also apply the selected inventory action.
    if(K==EKeys::F&&Run&&Run->bReady&&!Run->SharedRound&&!Run->Sighting()&&!Run->R().bEnded&&
        !Run->R().Runners.IsEmpty()&&Run->Player().Exit>=0&&LiveExpedition())
    {
        Run->Use(0);return true;
    }
    if(RemedyDown>=0.)
    {
        if(K==EKeys::Escape||K==EKeys::RightMouseButton){EndRemedy(false);return true;}
        if(K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown)
            TrackRemedy(FVector2D::ZeroVector,K==EKeys::MouseScrollDown?1:-1);
        if(K==EKeys::Tab||K==EKeys::B)EndRemedy(false);
        else if(K!=EKeys::W&&K!=EKeys::A&&K!=EKeys::S&&K!=EKeys::D)return true;
    }
    if(EditingKeys()&&K!=EKeys::LeftMouseButton)
    {
        if(SwapFrom.IsValid()&&K==EKeys::Enter)KeyPanelAction(-3);
        else if(K==EKeys::Escape||K==EKeys::K)KeyPanelAction(-1);
        else if(K==EKeys::Tab)KeyPanelAction(-10-(KeyGroup+1)%4);
        return true;
    }
    if(K==EKeys::K&&(Page==EFogPage::Settings||Page==EFogPage::Pause))
    {
        KeyPanelAction(-10);return true;
    }
    if(V->DeskPack.Goal&&AtFittingDesk())
    {
        const auto& Job=V->DeskPack;
        if(K==EKeys::F||K==EKeys::Escape||K==EKeys::Tab||K==EKeys::RightMouseButton)
        {V->DeskPack={};V->Report=TEXT("已取消，弹药未变");}
        else if(K==EKeys::Enter)
        {
            const int Cue=Job.Mag.Kind;
            if(V->ConfirmDeskPack()){ReservePick=INDEX_NONE;SyncFitting();Ch->ItemCue(Cue,true);}
        }
        else if(K==EKeys::Home)V->SetDeskRounds(1);
        else if(K==EKeys::End)V->SetDeskRounds(Job.Goal);
        else if(K==EKeys::Left||K==EKeys::Down||K==EKeys::MouseScrollDown)V->SetDeskRounds(Job.Done-1);
        else if(K==EKeys::Right||K==EKeys::Up||K==EKeys::MouseScrollUp)V->SetDeskRounds(Job.Done+1);
        return K!=EKeys::LeftMouseButton;
    }
    if(Run&&Run->bReady&&Page==EFogPage::Field&&!Run->R().bEnded&&!Run->R().Runners.IsEmpty())
    {
        if(K==EKeys::Nine)
        {
            bLiveTrigger=false;
            Run->ToggleSidearm();
            return true;
        }
        if(Ch->UsingSidearm())
        {
            if(K==EKeys::R){bLiveTrigger=false;Run->ExchangeSideMag();return true;}
            if(K==EKeys::Three)
            {
                bLiveTrigger=false;
                if(Ch->bSideOut)Run->ToggleSidearm();
                return true;
            }
            if(K==EKeys::One){Notice(TEXT("手枪    /    单发"));return true;}
            if(K==EKeys::H)
            {
                // Keep the requested hand in the same pack as a rifle swap.
                // A short magazine already in transit must finish its trip.
                if(Ch->bSideOut){bLiveTrigger=false;Ch->ServerHand();}
                return true;
            }
        }
        if(K==EKeys::Zero)
        {
            bLiveTrigger=false;
            Run->ToggleKnife();
            return true;
        }
        if(Ch->HandlingKnife())
        {
            if(K==EKeys::Three){if(Ch->bKnifeOut)Run->ToggleKnife();return true;}
            if(K==EKeys::One||K==EKeys::H||K==EKeys::R||K==EKeys::I||K==EKeys::V||
                K==EKeys::Five||K==EKeys::Six||K==EKeys::ThumbMouseButton||K==EKeys::ThumbMouseButton2)
            {Notice(KeyName(EKeys::Zero)+TEXT("   收刀"));return true;}
        }
    }
    if(Run&&Run->bReady&&Page==EFogPage::Field&&!Run->R().bEnded&&!Run->Sighting()&&
        !Run->R().Runners.IsEmpty()&&TossKey(*Run,K))return true;
    if(Run&&Run->GripSite>=0&&K!=EKeys::V&&K!=EKeys::W&&K!=EKeys::A&&K!=EKeys::S&&K!=EKeys::D)Run->EndHaul();
    if(Run&&Run->Hauling())
    {
        if(K==EKeys::V)return true;
        if(K==EKeys::W||K==EKeys::A||K==EKeys::S||K==EKeys::D)return false;
        // At B1, checking the destination must not silently drop the load.
        if(Page==EFogPage::Field&&(K==EKeys::F||(Run->bLabChoice&&(K==EKeys::Two||K==EKeys::Escape)))&&
            Run->AtLabAccess()&&Run->PassageKey(K))return true;
        Run->EndHaul();
        if(K==EKeys::LeftMouseButton||K==EKeys::J||K==EKeys::Escape)return true;
    }
    if(Run&&Run->bReady&&!Run->R().Runners.IsEmpty()&&Run->Player().Activity==EFogActivity::PackRounds)
    {
        if(K==EKeys::F){Run->StopPacking(Run->Player());return true;}
        if(K==EKeys::R||K==EKeys::H||K==EKeys::I)return true;
        if(Page!=EFogPage::Field&&K!=EKeys::Escape&&K!=EKeys::Tab&&K!=EKeys::G&&K!=EKeys::LeftMouseButton)return true;
    }
    const bool Back=K==EKeys::Escape;
    const bool Ok=K==EKeys::Enter;
    const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp;
    const bool Down=K==EKeys::Down||K==EKeys::MouseScrollDown;
    const bool Prev=K==EKeys::Left,Next=K==EKeys::Right;
    const bool F6=K==EKeys::F6;
    if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&(H->IndexItem>=0||K==EKeys::F2)&&H->IndexKey(this,K))return true;
    if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&H->ItemMenu.Open()&&H->ItemMenuKey(this,K))return true;
    if(AtFittingDesk()||Page==EFogPage::Market)
        if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&H->ScrollShelf(this,K))return true;
    if(bFitDrag&&(Back||K==EKeys::RightMouseButton)){FitYaw=FitGrabYaw;bFitDrag=false;return true;}
    if(auto* HUD=Cast<ARidgeHUD>(GetHUD());HUD&&HUD->Dragging()&&K!=EKeys::LeftMouseButton)
    {
        if(K==EKeys::R)
        {
            HUD->bTurnTile=!HUD->bTurnTile;
            Swap(HUD->GrabCell.X,HUD->GrabCell.Y);
        }
        else if(K==EKeys::RightMouseButton||Back)HUD->CancelDrag();
        return true;
    }
    if((Page==EFogPage::Inventory||Page==EFogPage::Transfer||AtFittingDesk())&&K==EKeys::RightMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&PointerDownAt.X>=0)
            if(H->DispatchClick(PointerDownAt.X,PointerDownAt.Y,true))return true;
        bItemInfo=false;return true;
    }
    if(Run&&!Run->bReady)
    {
        if(F6)Run->SendHome(false);
        else if(Run->bMapFault&&K==EKeys::LeftMouseButton)OnClick();
        return true;
    }
    if(K==EKeys::LeftMouseButton)
    {
        if(bCaptured&&Run&&Page==EFogPage::Field){PressTrigger(*Run,K);}
        else OnClick();
        return true;
    }
    if(Page==EFogPage::Depot||Page==EFogPage::Instructions)
    {
        if(FirstSteps.bGuide)
        {
            if(K==EKeys::Home){bDepartureHints=!bDepartureHints;SaveDisplay();}
            else if(Back||Ok||K==EKeys::F1||K==EKeys::PageDown)FirstSteps.bGuide=false;
            return true;
        }
        if(!bFitDrag&&K==(Page==EFogPage::Depot?EKeys::F1:EKeys::PageDown))
        {
            FirstSteps.bGuide=true;
            return true;
        }
    }
    if(Page==EFogPage::Depot&&K==EKeys::Home)
    {
        FitYaw=0;bFitDrag=false;
        return true;
    }
    if(Run&&Run->Sighting())
    {
        if(F6||(Page==EFogPage::Field&&Back)){Run->SendHome(false);return true;}
        if(Page==EFogPage::Field&&(K==EKeys::PageUp||K==EKeys::PageDown))
        {
            // Fixed training graduations plus the normal field setting. Never
            // infer a range from a camera trace or from the nearest target.
            constexpr int Stops[]={10,25,32,50};
            for(int I=0;I<4;++I)if(Stops[I]==Run->LaneZero)
            {
                Run->LaneZero=Stops[FMath::Clamp(I+(K==EKeys::PageUp?1:-1),0,3)];
                break;
            }
            return true;
        }
        if(Page==EFogPage::Field&&K==EKeys::F)
        {
            if(Held.Contains(K))return true;
            Held.Add(K);
            const int Target=Run->Near(Run->Player());
            if(Target>=Fog::FirstDrop)
            {
                const auto* Site=Run->Node(Target);
                const auto* Bin=Run->R().Cache(Target);
                double Score=0.;
                Run->Use(0,!Site||!Bin||Run->AimPiece(*Site,*Bin,Score)<0);
            }
            else Run->SupplySighting();
            return true;
        }
        if(K==EKeys::M||K==EKeys::U||K==EKeys::O||K==EKeys::F1||K==EKeys::P)return true;
        if(Page==EFogPage::Field&&(K==EKeys::Two||K==EKeys::Seven||K==EKeys::Eight||K==EKeys::Y||K==EKeys::Home))return true;
    }
    // Inspect a route without touching the departure, accepting a job or billing the locker.
    if(!Run&&!InFog()&&Page==EFogPage::Itinerary)
    {
        if(Back||K==EKeys::O||Ok||V->Suspended())
        {
            if(Ok&&!V->Suspended()&&PreviewField!=V->MapId)
            {
                V->MapId=PreviewField;
                V->bTrackLine=false;
                V->Report.Reset();
            }
            const int Row=Choice;
            ViewPage(PanelReturn);
            Choice=Row;
        }
        else
        {
            if(Next||Down||Prev||Up)
                PreviewField=(PreviewField+(Next||Down?1:Fog::FieldCount-1))%Fog::FieldCount;
            const FKey Fields[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
            static_assert(UE_ARRAY_COUNT(Fields)==Fog::FieldCount);
            for(int I=0;I<Fog::FieldCount;++I)if(Fields[I]==K)PreviewField=I;
        }
        return true;
    }
    if(!Run&&!InFog()&&!V->Suspended()&&!bFitDrag&&K==EKeys::O&&
       (Page==EFogPage::Depot||Page==EFogPage::Contracts))
    {
        const int Row=Choice;
        PreviewField=V->MapId;
        ViewPage(EFogPage::Itinerary);
        Choice=Row;
        return true;
    }
    if(!Run&&!InFog()&&Page==EFogPage::Presets&&V->PresetPane.Handle(*this,K))return true;
    if(!F6&&ServiceKey(K))return true;
    if(!Run&&!InFog())
    {
        // Match the strip buttons before a peer page can consume another
        // tab's shortcut. The original handlers own toggles, item context,
        // confirmations and all explicit accept / consume actions.
        const bool Fitting=AtFittingDesk()||Page==EFogPage::Market||Page==EFogPage::Bench;
        const bool Strip=Fitting||Page==EFogPage::Contracts||Page==EFogPage::LinePlan||
            Page==EFogPage::Presets||Page==EFogPage::Workshop||Page==EFogPage::Fabricate||
            (Page==EFogPage::Watch&&!DutyPage.Screen);
        const bool ToPeer=(K==EKeys::M&&Page!=EFogPage::LinePlan)||(K==EKeys::Q&&Page!=EFogPage::Contracts)||
            (K==EKeys::R&&Page!=EFogPage::Presets)||K==EKeys::P||
            (!Fitting&&(K==EKeys::Tab||K==EKeys::E||K==EKeys::B));
        if(Strip&&ToPeer)
        {
            if(bFitDrag||WorkPending>=0||V->Suspended())return true;
            ViewPage(EFogPage::Depot);
        }
        if(F6)
        {
            if(GetNetMode()!=NM_Standalone){Notice(TEXT("联机训练时不切换单人行动。"));return true;}
            V->Load();
            ViewPage(Page==EFogPage::Field?EFogPage::Depot:EFogPage::Field);
            return true;
        }
        if(Page==EFogPage::Field)return false;
        if(AtFittingDesk())
        {
            if(K==EKeys::U||K==EKeys::I)FocusFitting(true);
            else if(K==EKeys::X||K==EKeys::G||K==EKeys::T||K==EKeys::Delete)FocusFitting(false);
        }
        if(Page==EFogPage::Market&&MerchantKey(K))return true;
        if(WorkKey(K))return true;
        if(OutfitKey(K))return true;
        if(Page==EFogPage::LinePlan)
        {
            if(Ok)
            {
                const int Map=Fog::LineJob(V->Ledger.LineRuns%3).Field;
                if(Map>=0)V->MapId=Map;
                V->bTrackLine=true;
                V->Report.Reset();
            }
            if(Back||Ok||K==EKeys::M)ViewPage(EFogPage::Depot);
            return true;
        }
        if(Page==EFogPage::SellConfirm)
        {
            if(Back||Ok)
            {
                const bool Same=V->Ledger.Revision==SaleRevision;
                const bool Seller=bSelling,Multiple=V->Cart.Open();
                const int Row=OfferRevision==SaleRevision?OfferRow:INDEX_NONE;
                const int PreviousOfferChoice=Choice;
                bool Success=false;
                if(Ok)
                {
                    if(!Same)V->Report=TEXT("库存已变，请重新选择。");
                    else if(Multiple)Success=V->Cart.Apply(*V);
                    else if(SaleItem>=0)Success=V->Trade(SaleItem,SaleRow,bConsigning);
                    else Success=V->Sell(-1);
                }
                const bool Restore=Same&&!Success;
                if(!Same)V->Cart.Clear();
                const FString NoticeText=V->Report;
                ViewPage(EFogPage::Market);
                if(Restore)Choice=PreviousOfferChoice;
                if(Restore&&Multiple){bSelling=true;OfferRevision=V->Ledger.Revision;OfferRow=Row;}
                else if(!Restore||Seller)SelectOffer(Restore?Row:INDEX_NONE);
                if(Ok)V->Report=NoticeText;else V->Report.Reset();
            }
            return true;
        }
        if(Page==EFogPage::ExitGame)
        {
            if(Back)ViewPage(EFogPage::Settings);
            else if(Ok&&!bTesting)UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
            return true;
        }
        if(Page==EFogPage::Settings)
        {
            if(Back||Ok||K==EKeys::P)ViewPage(EFogPage::Depot);
            else if(K==EKeys::Home)ViewPage(EFogPage::ExitGame);
            return true;
        }
        if(Page==EFogPage::Contracts)
        {
            if(Prev||Up||Next||Down)Choice=(Choice+(Prev||Up?Fog::Guilds:1))%(Fog::Guilds+1);
            if(Ok||Back||K==EKeys::Q)
            {
                const Fog::FContractPick OrderPick(*V,Choice);
                if(Ok&&!OrderPick.Current)
                {
                    V->Contract=OrderPick.Guild;
                    V->Report.Reset();
                    Ch->Cue(TEXT("paper"),.23f);
                }
                ViewPage(EFogPage::Depot);
            }
            return true;
        }
        if(Page==EFogPage::Workshop||Page==EFogPage::Presets)
        {
            if(Back||K==EKeys::R){ViewPage(EFogPage::Depot);return true;}
            if(K==EKeys::Tab){OpenLocker();return true;}
            if(Prev||Up||Next||Down)PickRow((Choice+(Prev||Up?Fog::Devices-1:1))%Fog::Devices);
            if(K==EKeys::X&&Page==EFogPage::Workshop){if(V->Craft(Choice))Ch->Cue(TEXT("seal"),.3f);}
            if(Ok)
            {
                if(V->Selected.Borrowed()){V->Report=TEXT("救济装不能搭配个人组件。");return true;}
                if(V->Module==Choice){V->Module=-1;V->Report=TEXT("已卸下组件。");}
                else if(V->bPractice||V->Ledger.Modules[Choice]>0)
                {
                    V->Module=Choice;
                    V->Report=V->bPractice?TEXT("已装配试用件，本局不消耗库存。"):TEXT("已装配，下次正式行动扣除一件。");
                }
                else V->Report=Page==EFogPage::Presets?FString::Printf(TEXT("%s 缺 1 件，预设未变"),Fog::Recipe(Choice).Name):TEXT("库存不足，按 X 制作组件。");
            }
            return true;
        }
        if(Back){ViewPage(EFogPage::Field);return true;}
        if(Ok){Deploy();return true;}
        if(Page==EFogPage::Depot&&K==EKeys::H)
        {
            bDepartureHints=!bDepartureHints;
            SaveDisplay();
            return true;
        }
        if(K==EKeys::P){ViewPage(EFogPage::Settings);return true;}
        if(K==EKeys::V)
        {
            CycleAppearance();
            if(V->Suspended()&&!V->Round.Runners.IsEmpty())
            {
                const auto& PreviewOwner=V->Round.Runners[0];
                Ch->DressOutfit(PreviewOwner.Worn,true,PreviewOwner.OtherMagazine,PreviewOwner.MountedSupply(FogStore::Primary));
            }
            else Ch->DressOutfit(V->Selected,true);
            return true;
        }
        if(V->Suspended())return true;
        if(Page==EFogPage::Depot&&K==EKeys::T)
        {
            V->CycleShift();
            if(Quarters&&Quarters->Inside())Quarters->UpdateCoast();
            return true;
        }
        if(Prev||Next||Up||Down||K==EKeys::G||K==EKeys::D)DepartureReason.Reset();
        if(K==EKeys::PageDown&&Page==EFogPage::Depot)
        {
            V->MapId=Fog::DistrictRaid(V->MapId)?(V->MapId+1<Fog::FieldCount?V->MapId+1:0):Fog::Tiger;
            V->bTrackLine=false;
            V->Report.Reset();DepartureReason.Reset();
            return true;
        }
        if(Fog::DistrictRaid(V->MapId)&&K==EKeys::M)
        {
            V->Report=TEXT("街区自由出击，原委托保留。按 D 返回试验区。");
            return true;
        }
        if(K==EKeys::M){ViewPage(EFogPage::LinePlan);return true;}
        if(K==EKeys::D)
        {
            V->MapId=V->MapId==0?1:0;
            if(Fog::LineJob(V->Ledger.LineRuns%3).Field>=0)V->bTrackLine=false;
            V->Report.Reset();return true;
        }
        if(K==EKeys::Tab){OpenLocker();return true;}
        if(K==EKeys::Q){ViewPage(EFogPage::Contracts);Choice=V->Contract<0?Fog::Guilds:V->Contract;return true;}
        if(K==EKeys::R){V->Report.Reset();ViewPage(EFogPage::Presets);Choice=FMath::Max(0,V->Module);return true;}
        if(Prev||Next)V->Level=(V->Level+(Prev?2:1))%3;
        if((Up||Down)&&!V->Selected.Borrowed())V->Kit=(V->Kit+(Up?2:1))%3;
        if(K==EKeys::G)
        {
            if(!V->bWriteBlocked)
            {
                V->bPractice=!V->bPractice;
                if(!V->bPractice&&V->Module>=0&&!V->Ledger.Modules[V->Module])V->Module=-1;
            }
            else Notice(V->Report);
        }
        return true;
    }

    if(!Run)return true;
    if(Page==EFogPage::Resolve)
    {
        if(Run->ShowingLoss())return true;
        if(Run->Ride.Showing())
        {
            if(Ok||Back||K==EKeys::SpaceBar)Run->FinishRide();
            return true;
        }
        if(!Run->R().bSaved)
        {
            if(Ok&&!Run->Settle())Notice(V->Report);
            return true;
        }
        auto& Book=Run->R().Receipt;
        if(!Run->R().bPractice&&(K==EKeys::M||(Back&&Book.bMap)))
        {
            Book.bMap=!Book.bMap;return true;
        }
        if(!Book.bMap&&(Up||Down||Prev||Next))
        {
            Book.Page=FMath::Clamp(Book.Page+(Up||Prev?-1:1),0,Book.Pages()-1);
            return true;
        }
        // Only navigate. Inventory, the trade and the next raid still require
        // their normal confirmations after the map change.
        EFogPage To=EFogPage::Field;
        if(Run->R().bPractice&&K!=EKeys::Q&&!Ok&&!Back&&!F6)return true;
        if(K==EKeys::Tab)To=EFogPage::Warehouse;
        else if(K==EKeys::Q)To=EFogPage::Contracts;
        else if(K==EKeys::B)To=EFogPage::Market;
        else if(K==EKeys::E)To=EFogPage::Loadout;
        else if(K==EKeys::N)To=EFogPage::Depot;
        if(Ok||Back||F6||To!=EFogPage::Field)
        {
            Book.Destination=To;
            Run->SendHome(F6);
        }
        return true;
    }
    if(F6)
    {
        if(Page==EFogPage::Transfer)Run->LeaveSearch(SearchId);
        Run->SendHome(true);return true;
    }
    if(Page!=EFogPage::Field)
    {
        if((Page==EFogPage::Inventory||Page==EFogPage::Transfer)&&VaultPick.Kind>=0&&
            (Ok||K==EKeys::Delete||K==EKeys::V))
        {
            // Never apply the current selection to a second item of the same
            // kind in the bag or the open container.
            const auto& W=Run->Player();
            const bool Legacy=VaultPick.Cell<0;
            const int I=Legacy?INDEX_NONE:W.Vault.IndexOfByKey(VaultPick);
            if(VaultPick.Kind!=Choice||(Legacy?(W.Worn.Rank[FogStore::Safe]||W.Protected!=Choice):I<0))
            {PickRow(INDEX_NONE);Notice(TEXT("保险箱已变化，请重新选择。"));return true;}
            if(Ok&&Run->Protect(Choice,true,INDEX_NONE,nullptr,I))PickRow(INDEX_NONE);
            return true;
        }
        if((Page==EFogPage::Inventory||Page==EFogPage::Transfer||Page==EFogPage::Loadout)&&QuickKey(K))return true;
        if(Page==EFogPage::Loadout)return FieldOutfitKey(K);
        if(Page==EFogPage::Inventory&&K==EKeys::E)
        {
            const int Slot=FogStore::IsGear(Choice)?FogStore::SlotOf(Choice):FogStore::Vest;
            ViewPage(EFogPage::Loadout);PickRow(Slot);return true;
        }
        if(Page==EFogPage::Confirm)
        {
            if(Back)ViewPage(EFogPage::Pause);
            else if(Ok)Run->EndRound(EFogOutcome::Abandoned);
            return true;
        }
        if(Back&&bItemInfo){bItemInfo=false;return true;}
        if((Page==EFogPage::District&&PanelReturn==EFogPage::FieldOrders&&(Back||K==EKeys::M))||
            (Page==EFogPage::Instructions&&PanelReturn==EFogPage::Pause&&(Back||K==EKeys::F1)))
        {ViewPage(PanelReturn);return true;}
        if(Back||K==EKeys::P)
        {
            const bool Recapture=bWasActive&&LiveExpedition();
            ViewPage(EFogPage::Field);
            if(Recapture)SetCapture(true);
            return true;
        }
        if(Page==EFogPage::Pause)
        {
            if(Ok)ViewPage(EFogPage::Field);
            else if(K==EKeys::F1)ViewPage(EFogPage::Instructions);
            else if(K==EKeys::Home)ViewPage(EFogPage::Confirm);
            return true;
        }
        if(K==EKeys::Tab||K==EKeys::M||K==EKeys::F1||K==EKeys::B||K==EKeys::U)
        {
            const EFogPage Desired=K==EKeys::Tab?EFogPage::Inventory:K==EKeys::B?EFogPage::Health:
                K==EKeys::M?EFogPage::District:K==EKeys::U?EFogPage::FieldOrders:EFogPage::Instructions;
            const bool Return=Desired==Page;
            ViewPage(Return?EFogPage::Field:Desired);
            if(Return&&bWasActive)SetCapture(true);
            return true;
        }
        if(LiveKit())return FieldBagKey(K);
        if(Page==EFogPage::Transfer)
        {
            auto& W=Run->Player();
            // Repeated interact, including a held key, has no transfer semantics.
            if(K==EKeys::F)return true;
            if(K==EKeys::G)
            {
                ViewPage(EFogPage::Field);
                if(bWasActive)SetCapture(true);
                return true;
            }
            auto* Bin=Run->R().Cache(SearchId);
            if(!Bin||!Bin->Readable(W)||Run->Near(W)!=SearchId)
            {Notice(TEXT("容器已不可用。"));return true;}
            auto Shelf=Bin->SeenShelf(Run->MailAt(SearchId));
            const auto List=Bin->SearchList(Shelf);
            if(Prev||Next||Up||Down)
            {
                const int Num=List.Num();
                const bool Reverse=Prev||Up;
                if(Num)
                {
                    const int At=SearchPick<0?(Reverse?Num-1:0):(SearchPick+Num+(Reverse?-1:1))%Num;
                    PickRow(List[At].Kind);SearchPick=At;
                }
                return true;
            }
            if(K==EKeys::I){if(Run->FillMag(W,ReservePick,BagPick))PickRow(INDEX_NONE);return true;}
            if(K==EKeys::O){if(Run->SortBag(W))PickRow(INDEX_NONE);return true;}
            if(K==EKeys::One||K==EKeys::Two)
            {
                if(!Bin->bSearched)
                {
                    const int Slot=K==EKeys::One?FogStore::Primary:FogStore::Pack;
                    const auto* Item=List.FindByPredicate([&](const FFogTile& T)
                    {return FogStore::IsGear(T.Kind)&&FogStore::SlotOf(T.Kind)==Slot;});
                    if(Item&&Run->TakeTile(SearchId,*Item,nullptr,true,false))PickRow(INDEX_NONE);
                    return true;
                }
                if(Run->EquipFound(SearchId,K==EKeys::One?Fog::LinkUnit:Fog::FieldPack))PickRow(INDEX_NONE);
                else if(MessageEnd<=GetWorld()->GetRealTimeSeconds())Notice(TEXT("没有可装备的物品。"));
                return true;
            }
            if(K==EKeys::Eight){if(Run->TakeMail(W,SearchId))PickRow(INDEX_NONE);return true;}
            const bool FromBag=W.Layout.IsValidIndex(BagPick)&&W.Layout[BagPick].Kind==Choice;
            const bool Quick=FogStore::PocketItem(Choice);
            if(FromBag)
            {
                bool Moved=false;
                if(Ok&&FogStore::IsWearable(Choice))Moved=Run->ChangeWear(Choice,INDEX_NONE,false,BagPick);
                else if(K==EKeys::V||(Ok&&Quick))Moved=Run->MoveReserve(Choice,INDEX_NONE,BagPick);
                else if(K==EKeys::Delete)
                {
                    if(!Shelf.Insert(Choice)){Notice(TEXT("容器里没有连续空格。"));return true;}
                    Shelf.Tiles.Last().State=W.Layout[BagPick].State;
                    Moved=Run->ReturnTile(SearchId,Shelf.Tiles.Last(),BagPick,INDEX_NONE,INDEX_NONE);
                }
                if(Moved)PickRow(INDEX_NONE);
                return true;
            }
            if(K==EKeys::Delete){Notice(TEXT("先选择要放回的物品。"));return true;}
            if(!(Ok||K==EKeys::Three||K==EKeys::V)||WearPick>=0||ReservePick>=0)return true;
            const int Index=SearchPick>=0?SearchPick:List.IndexOfByPredicate([&](const auto& T){return T.Kind==Choice;});
            if(!List.IsValidIndex(Index)||List[Index].Kind!=Choice)return true;
            const auto& Piece=List[Index];
            if(Ok&&Piece.Kind==FogStore::Mail){if(Run->TakeMail(W,SearchId))PickRow(INDEX_NONE);return true;}
            const int Slot=FogStore::IsWearable(Choice)?FogStore::SlotOf(Choice):INDEX_NONE;
            const bool Wear=Ok&&Slot>=0&&!(Slot==FogStore::Safe&&W.Worn.Rank[Slot])&&
                ((Slot==FogStore::Primary&&!W.Worn.Rank[FogStore::OtherPrimary])||W.Worn.Rank[Slot]!=FogStore::GradeOf(Choice)||W.Worn.Details[Slot]!=Piece.State);
            if(FogStore::IsBox(Choice))
            {
                const bool Room=W.Worn.Pouches.ContainsByPredicate([&](int P)
                {return FogStore::SameRounds(P,Choice)&&FogStore::Rounds(P)<FogStore::LooseMax;});
                const bool IntoRig=K==EKeys::V||(Ok&&(Room||FFogEquipment(W.Worn).PutPocket(Choice)));
                if(Run->StackPacket(SearchId,EFogItemPlace::Cache,Piece,IntoRig?EFogItemPlace::Pocket:EFogItemPlace::Pack))PickRow(INDEX_NONE);
                return true;
            }
            const bool ToRig=Quick&&(K==EKeys::V||(Ok&&FFogEquipment(W.Worn).PutPocket(Choice)));
            if(K==EKeys::V&&!ToRig){Notice(TEXT("请选择备用弹匣或弹药。"));return true;}
            FFogGrid Bag(FogStore::BagWidth,Ch->Pack()->Capacity);
            if(!Wear&&!ToRig)
            {
                if(!W.bHasPack){Notice(TEXT("先将背包拖到穿戴栏"));return true;}
                if(!Bag.Restore(W.Layout)){Notice(TEXT("格位已变，请重开背包再取"));return true;}
                if(!Bag.Insert(Choice)){Notice(FogFitNote::NoRoom(Bag,Choice));return true;}
                Bag.Tiles.Last().State=Piece.State;
            }
            const int PreviousCount=W.Worn.Pouches.Num();
            if(Run->TakeTile(SearchId,Piece,Wear||ToRig?nullptr:&Bag.Tiles.Last(),Wear,ToRig))
            {
                // Keep the actual piece selected, exactly like a drag. In
                // particular Delete must never act on the next lookalike.
                PickRow(Choice);
                if(!Wear&&!ToRig)BagPick=W.Layout.IndexOfByKey(Bag.Tiles.Last());
                else if(ToRig&&W.Worn.Pouches.Num()==PreviousCount+1)ReservePick=PreviousCount;
                else if(Wear)WearPick=Slot;
            }
            return true;
        }
        if(Page==EFogPage::District||Page==EFogPage::FieldOrders)
        {
            auto& S=Run->R();
            if(K==EKeys::BackSpace)
            {
                if(S.bRouteMuted)
                {
                    Run->Track(S.Focus,S.BeyondLabGate>=0?S.BeyondLabGate:S.MarkNode,true);
                }
                else
                {
                    S.bRouteMuted=true;S.bManualTrack=true;S.bFork=false;
                    Run->RefreshRoute();
                }
                return true;
            }
            if(K==EKeys::V)
            {
                const int NextBox=FogWorks::NextLead(V->Ledger,S,Run->Player(),Ch->FootPoint());
                if(NextBox>=0)Run->Track(0,NextBox,true);
                return true;
            }
            if(S.City())
            {
                if(Prev||Next||Up||Down||K==EKeys::One||K==EKeys::Two)
                    Run->Track(0,(Prev||Up||K==EKeys::One)?Fog::West:Fog::East,true);
                if(K==EKeys::Three)Run->Track(0,-1,true);
                if(S.MapId==Fog::Campus&&(K==EKeys::Four||K==EKeys::Five||K==EKeys::Six))
                    Run->Track(0,K==EKeys::Four?Fog::AidHall:K==EKeys::Five?Fog::Maize:Fog::LostAndFound,true);
                if(S.MapId==Fog::Lab&&(K==EKeys::Four||K==EKeys::Five||K==EKeys::Six))
                {
                    const int Target=K==EKeys::Four?Fog::AccessDesk:K==EKeys::Five?Fog::RecordsCase:Fog::CoreCase;
                    Run->Track(0,Target,true);
                }
                if(K==EKeys::Four&&S.MapId==Fog::Hall)Run->Track(0,Fog::LabAccess,true);
                if(Ok){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);}
                return true;
            }
            if(K==EKeys::J&&FogWatch::CanMark(S,V->Ledger))Run->Track(0,FogWatch::Desk(S.MapId).Node,true);
            auto Available=[&](int I){return !(I==6&&S.Contract<0)&&!(I==7&&S.Line.bGone);};
            if(Prev||Next||Up||Down)
            {
                int I=S.Focus;
                do { I=(I+(Prev||Up?7:1))%8; } while(!Available(I));
                Run->Track(I,-1,true);
            }
            const FKey Goals[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
            for(int I=0;I<8;++I)if(K==Goals[I]&&Available(I))Run->Track(I,-1,true);
            if(Ok){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);}
            return true;
        }
        if(Ok){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);}
        return true;
    }
    if(Run->PassageKey(K))return true;
    if(K==EKeys::O){MapDoubleTap();return true;}
    if(K==EKeys::U){ViewPage(EFogPage::FieldOrders);return true;}
    if(Back||K==EKeys::P){ViewPage(EFogPage::Pause);return true;}
    if(K==EKeys::F1){ViewPage(EFogPage::Instructions);return true;}
    if(K==EKeys::M){ViewPage(EFogPage::District);return true;}
    if(K==EKeys::Tab||K==EKeys::B){ViewPage(K==EKeys::B?EFogPage::Health:EFogPage::Inventory);return true;}
    if(K==EKeys::G)
    {
        const auto& W=Run->Player();
        if(Run->R().Cache(Run->Near(W,true,true))&&W.Activity==EFogActivity::None)Run->Use(0,true);
        else Notice(TEXT("请靠近可搜索的容器。"));
        return true;
    }
    if(K==EKeys::Eight||K==EKeys::Two||K==EKeys::Seven)
    {
        auto& W=Run->Player();
        const int Id=Run->Near(W);
        if(K==EKeys::Seven&&Run->R().Contract<0){Notice(TEXT("本局未接委托 · 回舱后可接取"));return true;}
        if(K==EKeys::Eight&&Run->MailAt(Id))
        {
            const auto* Bin=Run->R().Cache(Id);
            if(Bin&&Bin->bSearched)Run->TakeMail(W,Id);
            else Notice(TEXT("先按 ")+KeyName(EKeys::F)+TEXT(" 搜索，打开后按 ")+KeyName(EKeys::Eight)+TEXT(" 接单。"));
            return true;
        }
        if(K==EKeys::Eight&&Run->R().Line.bGone){Notice(Run->R().Contract>=0?TEXT("对手已交件 · ")+KeyName(EKeys::Seven)+TEXT(" 追踪委托"):FString(TEXT("对手已交件")));return true;}
        if(K==EKeys::Two&&!Run->HasLoad(W)){Notice(TEXT("先取得物资或中转箱再撤离。"));return true;}
        Run->Track(K==EKeys::Eight?7:K==EKeys::Two?1:6,-1,true);
        Ch->Cue(TEXT("button"),.18f);
        return true;
    }
    if(K==EKeys::F)
    {
        if(Held.Contains(K))return true;
        Held.Add(K);Run->Use(0);return true;
    }
    if(K==EKeys::One)
    {
        auto& Shooter=Run->Player();
        if(Shooter.bEquipped&&Shooter.Activity==EFogActivity::None)
        {
            bLiveTrigger=false;
            Shooter.CountView.Stop();
            Shooter.bSemi=!Shooter.bSemi;
            Ch->Cue(TEXT("button"),.16f);
            Notice(Shooter.bSemi?TEXT("单发"):TEXT("全自动"));
        }
        return true;
    }
    if(K==EKeys::Three){bLiveTrigger=false;Run->SelectPrimary(false);return true;}
    if(K==EKeys::H){Ch->ServerHand();return true;}
    if(K==EKeys::Four)
    {
        if(Run->Player().Activity!=EFogActivity::None||Ch->Transit.IsBusy())
        {Notice(TEXT("请先完成当前动作。"));return true;}
        bLiveTrigger=false;
        RemedyDown=GetWorld()->GetRealTimeSeconds();
        RemedyItem=INDEX_NONE;
        RemedyOffset=MouseAccum=RemainingLook=FVector2D::ZeroVector;
        SyncFieldAim();
        return true;
    }
    if(K==EKeys::R){Run->Reload(Run->Player());return true;}
    if(K==EKeys::T){Run->BeginCare(0,INDEX_NONE,FogStore::Water);return true;}
    if(K==EKeys::X){Run->BreakAway(0);return true;}
    if(K==EKeys::Y){Run->Tool(0);return true;}
    if(K==EKeys::J){PressTrigger(*Run,K);return true;}
    if(K==EKeys::RightMouseButton||K==EKeys::K||K==EKeys::MiddleMouseButton)
    {
        Held.Add(K);SyncFieldAim();return true;
    }
    // V still belongs to quick access in panels. In the field it is hold-to-tow.
    if(K==EKeys::V)
    {
        if(!Held.Contains(K)){Held.Add(K);Run->ArmGrip();}
        return true;
    }
    if(K==EKeys::N)
    {
        Ch->bActionView=!Ch->bActionView;
        Notice(Ch->bActionView?TEXT("动作镜头   自动"):TEXT("仅第一人称"));
        return true;
    }
    if(K==EKeys::C){if(!Ch->Transit.IsBusy()){Ch->PressShift();bSprintLock=bTapSprint=false;}return true;}
    if(K==EKeys::Home||K==EKeys::F2||K==EKeys::F3||K==EKeys::F4||K==EKeys::F5)return true;
    if(Prev||Next||Up||Down)
    {
        if(K==EKeys::Left||K==EKeys::Right||K==EKeys::Up||K==EKeys::Down)Held.Add(K);
        return true;
    }
    if(K==EKeys::LeftBracket||K==EKeys::RightBracket)
    {
        StepSensitivity(K==EKeys::RightBracket,true);return true;
    }
    return false;
}
