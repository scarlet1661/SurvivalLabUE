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
    ResetHeld();
    if(auto* Ch=Runner())
    {
        if(!InFog()&&WasField&&!GoingBack){TrainingView=Ch->View;bTrainingZoom=Ch->bClose;}
        Ch->bClose=false;
        if(!InFog())
        {
            if(!GoingBack)Ch->View=ERidgeCamera::Front;
            else{Ch->View=TrainingView;Ch->bClose=bTrainingZoom;}
            if(PlayerCameraManager)PlayerCameraManager->UpdateCamera(0.f);
        }
        if(NewPage==EFogPage::Inventory||NewPage==EFogPage::Transfer||NewPage==EFogPage::District)Ch->Cue(TEXT("unzip"),.19f);
        else if(!WasField&&GoingBack)Ch->Cue(TEXT("zip"),.13f);
    }
    bHelp=bMenu=bBag=bHealth=false;
    Page=NewPage;
    Choice=0;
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
        if(Page==EFogPage::Warehouse)
        {
            if(K==EKeys::Tab||Back){V->Report.Reset();ViewPage(EFogPage::Depot);return true;}
            if(K==EKeys::R){V->Report.Reset();ViewPage(EFogPage::Workshop);Choice=FMath::Max(0,V->Module);return true;}
            if(Up||Down)Choice=(Choice+(Up?Fog::Slots-1:1))%Fog::Slots;
            if(Ok)V->Sell(Choice);
            if(K==EKeys::Y)
            {
                if(V->Ledger.Quantity())ViewPage(EFogPage::SellConfirm);
                else V->Report=TEXT("仓库没有可出售的物资。");
            }
            if(K==EKeys::V)V->Deliver();
            if(K==EKeys::U)V->Upgrade(false);
            if(K==EKeys::I)V->Upgrade(true);
            return true;
        }
        if(Back){ViewPage(EFogPage::Field);return true;}
        if(Ok){Deploy();return true;}
        if(K==EKeys::P){ViewPage(EFogPage::Settings);return true;}
        if(K==EKeys::V){CycleAppearance();return true;}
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
        if(Up||Down)V->Kit=(V->Kit+(Up?2:1))%3;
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
        if((Prev||Next)&&(Page==EFogPage::Transfer||Page==EFogPage::Inventory))Choice=(Choice+4)%Fog::Slots;
        if(Page==EFogPage::Transfer)
        {
            if(Up||Down)Choice=(Choice+(Up?Fog::Slots-1:1))%Fog::Slots;
            if(K==EKeys::Eight){Run->TakeMail(Run->Player(),Run->Near(Run->Player()));return true;}
            if(Ok)Run->TakeOne(Run->Player(),Choice);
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
            if(Up||Down)Choice=(Choice+(Up?Fog::Slots-1:1))%Fog::Slots;
            if(K==EKeys::Eight){Run->LeaveMail(Run->Player());return true;}
            if(Ok)Run->Protect(Choice);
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
        Choice=Bin->Contents.IsEmpty()?0:Bin->Contents[0];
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
