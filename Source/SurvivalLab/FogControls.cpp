#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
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
    return Run&&Run->GetWorld()==GetWorld()?Run:nullptr;
}
bool ARidgeController::InFog()const
{
    return GetWorld()&&Fog::FieldId(GetWorld()->GetMapName())!=INDEX_NONE;
}
void ARidgeController::ViewPage(EFogPage NewPage)
{
    const bool WasField=Page==EFogPage::Field;
    const bool GoingBack=NewPage==EFogPage::Field;
    if(WasField)bWasActive=bCaptured;
    bFitDrag=false;
    if(NewPage==EFogPage::Loadout){FitYaw=0;CompareTier=0;bInspectFit=false;}
    Page=NewPage;
    ResetHeld();
    if(auto* Ch=Runner())
    {
        if(!InFog()&&WasField&&!GoingBack){TrainingView=Ch->View;bTrainingZoom=Ch->bClose;}
        Ch->bClose=false;
        if(!InFog())
        {
            if(!GoingBack)Ch->View=ERidgeCamera::Front;
            else{Ch->View=TrainingView;Ch->bClose=bTrainingZoom;}
            if(auto* V=Voyage())
            {
                const auto& Gear=V->Suspended()&&!V->Round.Runners.IsEmpty()?V->Round.Runners[0].Worn:V->Selected;
                Ch->Dress(GoingBack?-1:Gear.Appearance(),!GoingBack);
            }
            if(PlayerCameraManager)PlayerCameraManager->UpdateCamera(0.f);
        }
        if(WasField&&(NewPage==EFogPage::Inventory||NewPage==EFogPage::Transfer||NewPage==EFogPage::District))Ch->Cue(TEXT("unzip"),.19f);
        else if(!WasField&&GoingBack)Ch->Cue(TEXT("zip"),.13f);
    }
    bHelp=bMenu=bBag=bHealth=false;
    if(NewPage==EFogPage::Inventory||NewPage==EFogPage::Transfer)
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())Run->ApplyCargo(Run->Player());
    Choice=0;BagPick=ReservePick=INDEX_NONE;UpgradeTo=2;
    MessageEnd=0;
    if(GetNetMode()==NM_Standalone)
        UGameplayStatics::SetGamePaused(this,!GoingBack);
    SetCapture(false);
}
void ARidgeController::Deploy()
{
    auto* V=Voyage();
    if(!V||GetNetMode()!=NM_Standalone||bChangingWorld)return;
    V->Load();
    if(!V->Start()){Notice(V->Report);return;}
    V->Volume=Volume;V->Sensitivity=Sensitivity;
    ViewPage(EFogPage::Field);
    bChangingWorld=true;
    UGameplayStatics::OpenLevel(this,Fog::FieldLevel(V->Round.MapId));
}
// Quick selection wins over stale bag and container choices, including empty items.
bool ARidgeController::QuickKey(FKey K)
{
    if(ReservePick==INDEX_NONE||(K!=EKeys::V&&K!=EKeys::Enter&&K!=EKeys::Delete))return false;
    auto* Run=Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty())return true;
    const auto& Items=Run->Player().Worn.Pouches;
    if(!Items.IsValidIndex(ReservePick)){ReservePick=INDEX_NONE;Notice(TEXT("快取区已变化，请重新选择。"));return true;}
    const int Kind=Items[ReservePick];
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

bool ARidgeController::FogKey(FKey K)
{
    auto* Ch=Runner();
    if(!Ch||bChangingWorld)return true;
    auto* V=Voyage();
    if(!V)return false;
    auto* Run=Fog();
    const bool Back=K==EKeys::Escape;
    const bool Ok=K==EKeys::Enter;
    const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp;
    const bool Down=K==EKeys::Down||K==EKeys::MouseScrollDown;
    const bool Prev=K==EKeys::Left,Next=K==EKeys::Right;
    const bool F6=K==EKeys::F6;
    if(bFitDrag&&K==EKeys::RightMouseButton){FitYaw=FitGrabYaw;bFitDrag=false;return true;}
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
    if(K==EKeys::LeftMouseButton)
    {
        if(bCaptured&&Run&&Page==EFogPage::Field){Held.Add(K);Run->Pulse(0);}
        else OnClick();
        return true;
    }
    if(!Run&&!InFog())
    {
        if(F6)
        {
            if(GetNetMode()!=NM_Standalone){Notice(TEXT("联机训练时不切换单人行动。"));return true;}
            V->Load();
            ViewPage(Page==EFogPage::Field?EFogPage::Depot:EFogPage::Field);
            return true;
        }
        if(Page==EFogPage::Field)return false;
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
                if(Ok)V->Sell(-1);
                ViewPage(EFogPage::Warehouse);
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
            else if(Prev||Next)Sensitivity=FMath::Clamp(Sensitivity+(Prev?-.1f:.1f),.2f,2.f);
            else if(Up||Down)SetMix(Volume+(Down?-.1f:.1f));
            V->Sensitivity=Sensitivity;V->Volume=Volume;
            return true;
        }
        if(Page==EFogPage::Contracts)
        {
            if(Prev||Up||Next||Down)Choice=(Choice+(Prev||Up?Fog::Guilds:1))%(Fog::Guilds+1);
            if(Ok||Back||K==EKeys::Q)
            {
                if(Ok)
                {
                    V->Contract=Choice==Fog::Guilds?-1:Choice;
                    V->Report.Reset();
                    Ch->Cue(TEXT("paper"),.23f);
                }
                ViewPage(EFogPage::Depot);
            }
            return true;
        }
        if(Page==EFogPage::Workshop)
        {
            if(Back||K==EKeys::R){ViewPage(EFogPage::Depot);return true;}
            if(K==EKeys::Tab){V->Report.Reset();ViewPage(EFogPage::Warehouse);return true;}
            if(Prev||Up||Next||Down){Choice=(Choice+(Prev||Up?Fog::Devices-1:1))%Fog::Devices;V->Report.Reset();}
            if(K==EKeys::X){if(V->Craft(Choice))Ch->Cue(TEXT("seal"),.3f);}
            if(Ok)
            {
                if(V->Selected.Borrowed()){V->Report=TEXT("救济装不能搭配个人组件。");return true;}
                if(V->Module==Choice){V->Module=-1;V->Report=TEXT("已卸下组件。");}
                else if(V->bPractice||V->Ledger.Modules[Choice]>0)
                {
                    V->Module=Choice;
                    V->Report=V->bPractice?TEXT("已装配试用件，本局不消耗库存。"):TEXT("已装配，下次正式行动扣除一件。");
                }
                else V->Report=TEXT("库存不足，按 X 制作组件。");
            }
            return true;
        }
        if(Back){ViewPage(EFogPage::Field);return true;}
        if(Ok){Deploy();return true;}
        if(K==EKeys::P){ViewPage(EFogPage::Settings);return true;}
        if(K==EKeys::V){CycleAppearance();Ch->Dress(V->Suspended()?V->Round.Runners[0].Worn.Appearance():V->Selected.Appearance(),true);return true;}
        if(V->Suspended())return true;
        if(K==EKeys::M){ViewPage(EFogPage::LinePlan);return true;}
        if(K==EKeys::D)
        {
            V->MapId=1-V->MapId;
            if(Fog::LineJob(V->Ledger.LineRuns%3).Field>=0)V->bTrackLine=false;
            V->Report.Reset();return true;
        }
        if(K==EKeys::Tab){V->Report.Reset();ViewPage(EFogPage::Warehouse);return true;}
        if(K==EKeys::Q){ViewPage(EFogPage::Contracts);Choice=V->Contract<0?Fog::Guilds:V->Contract;return true;}
        if(K==EKeys::R){V->Report.Reset();ViewPage(EFogPage::Workshop);Choice=FMath::Max(0,V->Module);return true;}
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
    if(!Run||!Run->bReady)
    {
        if(F6&&Run)Run->SendHome(false);
        return true;
    }
    if(Page==EFogPage::Resolve)
    {
        if(!Run->R().bSaved)
        {
            if(Ok&&!Run->Settle())Notice(V->Report);
            return true;
        }
        if(Ok||Back||F6)Run->SendHome(F6);
        return true;
    }
    if(F6){Run->SendHome(true);return true;}
    if(Page!=EFogPage::Field)
    {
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
        if(Back||K==EKeys::P)
        {
            ViewPage(EFogPage::Field);return true;
        }
        if(Page==EFogPage::Pause)
        {
            if(Ok)ViewPage(EFogPage::Field);
            else if(K==EKeys::F1)ViewPage(EFogPage::Instructions);
            else if(K==EKeys::Home)ViewPage(EFogPage::Confirm);
            else if(Prev||Next)Sensitivity=FMath::Clamp(Sensitivity+(Prev?-.1f:.1f),.2f,2.f);
            else if(Up||Down)SetMix(Volume+(Down?-.1f:.1f));
            return true;
        }
        if(K==EKeys::Tab||K==EKeys::M||K==EKeys::F1)
        {
            const EFogPage Desired=K==EKeys::Tab?EFogPage::Inventory:K==EKeys::M?EFogPage::District:EFogPage::Instructions;
            const bool Return=Desired==Page;
            ViewPage(Return?EFogPage::Field:Desired);
            if(Return&&bWasActive)SetCapture(true);
            return true;
        }
        if(Page==EFogPage::Transfer||Page==EFogPage::Inventory)
        {
            auto& W=Run->Player();
            const bool FromBag=W.Layout.IsValidIndex(BagPick)&&W.Layout[BagPick].Kind==Choice;
            if(Ok&&FogStore::IsGear(Choice)&&(FromBag||Page==EFogPage::Inventory))
            {
                if(Run->ChangeWear(Choice))PickRow(0);
                return true;
            }
            if(K==EKeys::Delete&&Page==EFogPage::Transfer&&Choice>=FogStore::Gear&&Choice<FogStore::Owned&&!FromBag)
            {
                Notice(TEXT("请先点选左侧背包内要放回的物品。"));return true;
            }
            if(K==EKeys::I){if(Run->FillMag(W))PickRow(0);return true;}
            if(K==EKeys::O){Run->SortBag(W);BagPick=INDEX_NONE;return true;}
            if(K==EKeys::V||(Ok&&FromBag&&(FogStore::IsMag(Choice)||FogStore::IsBox(Choice))))
            {
                if(!FromBag)Notice(TEXT("先点选快取区或背包里的物品。"));
                else if(Run->MoveReserve(Choice,INDEX_NONE,BagPick))PickRow(0);
                return true;
            }
            if(K==EKeys::Delete&&Choice>=Fog::Slots)
            {
                if(Choice==FogStore::Mail)Run->LeaveMail(W);
                else if(!Run->ReleaseExtra(Choice,Page==EFogPage::Transfer?Run->Near(W):INDEX_NONE,INDEX_NONE,BagPick))
                    Notice(TEXT("请选择背包中的备用装备或弹药。"));
                PickRow(0);return true;
            }
            const bool Scroll=K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown;
            if(Page==EFogPage::Transfer&&(Prev||Next||Scroll))
            {
                if(const auto* Bin=Run->R().Cache(Run->Near(W)))
                {
                    const auto List=Bin->Picks();
                    const int Num=List.Num(),Id=List.IndexOfByKey(Choice);
                    const bool Backward=Prev||Up;
                    if(Num)PickRow(List[Id<0?(Backward?Num-1:0):(Id+Num+(Backward?-1:1))%Num]);
                }
                return true;
            }
            if(Page==EFogPage::Inventory&&(Prev||Next||Scroll)&&W.Layout.Num())
            {
                const int N=W.Layout.Num();
                int At=W.Layout.IsValidIndex(BagPick)?BagPick:W.Layout.IndexOfByPredicate([&](const auto& T){return T.Kind==Choice;});
                const bool Backward=Prev||Up;
                At=At<0?(Backward?N-1:0):(At+N+(Backward?-1:1))%N;
                PickRow(W.Layout[At].Kind);BagPick=At;
                return true;
            }
            if(Prev||Next)PickRow((Choice+4)%Fog::Slots);
        }
        if(Page==EFogPage::Transfer)
        {
            if(Up||Down)PickRow((Choice+(Up?Fog::Slots-1:1))%Fog::Slots);
            if(K==EKeys::One||K==EKeys::Two)
            {
                if(!Run->EquipFound(Run->Near(Run->Player()),K==EKeys::One?Fog::LinkUnit:Fog::FieldPack)&&
                   MessageEnd<=GetWorld()->GetRealTimeSeconds())Notice(TEXT("没有可装备的物品。"));
                return true;
            }
            if(K==EKeys::Eight){Run->TakeMail(Run->Player(),Run->Near(Run->Player()));return true;}
            if(Ok||K==EKeys::Three)
            {
                auto& W=Run->Player();const int Here=Run->Near(W);
                if(Choice<Fog::Slots&&Ok)Run->TakeOne(W,Choice);
                else if(Choice>=FogStore::Gear&&Choice<FogStore::Owned&&!W.Layout.IsValidIndex(BagPick))
                    Run->CollectExtra(Here,Choice,Ok);
                if(const auto* Bin=Run->R().Cache(Here);Bin&&Choice>=Fog::Slots&&!Bin->StockCount(Choice))
                {
                    const auto Available=Bin->Picks();
                    PickRow(Available.IsEmpty()?0:Available[0]);
                }
            }
            if(K==EKeys::Delete)Run->Stow(Choice);
            if(K==EKeys::G||K==EKeys::F)
            {
                ViewPage(EFogPage::Field);
                if(K==EKeys::F)Run->Use(0);
                if(bWasActive)SetCapture(true);
            }
            return true;
        }
        if(Page==EFogPage::Inventory)
        {
            if(Up||Down)PickRow((Choice+(Up?Fog::Slots-1:1))%Fog::Slots);
            if(K==EKeys::Eight){Run->LeaveMail(Run->Player());return true;}
            if(Ok&&Choice<Fog::Slots)Run->Protect(Choice);
            if(Ok&&(FogStore::IsMag(Choice)||FogStore::IsBox(Choice)))Run->MoveReserve(Choice,INDEX_NONE,BagPick);
            if(K==EKeys::X)Run->Recycle(0);
            if(K==EKeys::Delete)Run->Remove(Choice);
            if(K==EKeys::H){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);Run->Action(0,EFogActivity::Mend);}
            if(K==EKeys::T){ViewPage(EFogPage::Field);Ch->ServerItem(ERidgeItem::Canteen,false);}
            return true;
        }
        if(Page==EFogPage::District)
        {
            auto& S=Run->R();
            if(Prev||Next||Up||Down)Run->Track((S.Focus+(Prev||Up?7:1))%8,-1,true);
            const FKey Goals[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
            for(int I=0;I<8;++I)if(K==Goals[I])Run->Track(I,-1,true);
            if(Ok){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);}
            return true;
        }
        if(Ok){ViewPage(EFogPage::Field);if(bWasActive)SetCapture(true);}
        return true;
    }
    if(Back||K==EKeys::P){ViewPage(EFogPage::Pause);return true;}
    if(K==EKeys::F1){ViewPage(EFogPage::Instructions);return true;}
    if(K==EKeys::M){ViewPage(EFogPage::District);return true;}
    if(K==EKeys::Tab||K==EKeys::B){ViewPage(EFogPage::Inventory);return true;}
    if(K==EKeys::G)
    {
        auto& W=Run->Player();
        const auto* Bin=Run->R().Cache(Run->Near(W));
        if(!Bin||Bin->ClaimedBy>=0||!Bin->bSearched||Ch->Transit.IsBusy()||W.Activity!=EFogActivity::None)
        {
            Notice(TEXT("请靠近已搜索的物资箱。"));return true;
        }
        ViewPage(EFogPage::Transfer);
        const auto Available=Bin->Picks();
        Choice=Available.IsEmpty()?0:Available[0];
        return true;
    }
    if(K==EKeys::Eight||K==EKeys::Two||K==EKeys::Seven)
    {
        auto& W=Run->Player();
        const int Id=Run->Near(W);
        if(K==EKeys::Eight&&Run->MailAt(Id))
        {
            const auto* Bin=Run->R().Cache(Id);
            if(Bin&&Bin->bSearched)Run->TakeMail(W,Id);
            else Notice(TEXT("先按 F 搜索，打开后按 8 接单。"));
            return true;
        }
        if(K==EKeys::Eight&&Run->R().Line.bGone){Notice(TEXT("对手已交件。按 7 追踪委托。"));return true;}
        if(K==EKeys::Two&&!Run->HasLoad(W)){Notice(TEXT("先取得物资或中转箱再撤离。"));return true;}
        Run->Track(K==EKeys::Eight?7:K==EKeys::Two?1:6,-1,true);
        Ch->Cue(TEXT("button"),.18f);
        return true;
    }
    if(K==EKeys::F){Run->Use(0);return true;}
    if(K==EKeys::H&&(Held.Contains(EKeys::LeftAlt)||Held.Contains(EKeys::RightAlt))){Ch->ServerHand();return true;}
    if(K==EKeys::H||K==EKeys::Four){Run->Action(0,EFogActivity::Mend);return true;}
    if(K==EKeys::R){Run->Action(0,EFogActivity::Charge);return true;}
    if(K==EKeys::T){Ch->ServerItem(ERidgeItem::Canteen,false);return true;}
    if(K==EKeys::X){Run->Isolate(0);return true;}
    if(K==EKeys::Y){Run->Tool(0);return true;}
    if(K==EKeys::J){Held.Add(K);Run->Pulse(0);return true;}
    if(K==EKeys::RightMouseButton||K==EKeys::K)
    {
        Held.Add(K);bSprintLock=bTapSprint=false;
        Ch->bClose=true;return true;
    }
    if(K==EKeys::N){ViewCycle();return true;}
    if(K==EKeys::C){if(!Ch->Transit.IsBusy()){Ch->PressShift();bSprintLock=bTapSprint=false;}return true;}
    if(K==EKeys::Home||K==EKeys::F2||K==EKeys::F3||K==EKeys::F4||K==EKeys::F5)return true;
    if(Prev||Next||Up||Down)
    {
        if(K==EKeys::Left||K==EKeys::Right||K==EKeys::Up||K==EKeys::Down)Held.Add(K);
        return true;
    }
    if(K==EKeys::LeftBracket||K==EKeys::RightBracket)
    {
        Sensitivity=FMath::Clamp(Sensitivity+(K==EKeys::LeftBracket?-.1f:.1f),.2f,2.f);
        Notice(FString::Printf(TEXT("视角灵敏度   %.1f"),Sensitivity));return true;
    }
    return false;
}
