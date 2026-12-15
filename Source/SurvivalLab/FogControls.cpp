#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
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
    return GetWorld()&&GetWorld()->GetMapName().EndsWith(TEXT("NorthRidge"));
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
        if(NewPage==EFogPage::Inventory||NewPage==EFogPage::District)Ch->Cue(TEXT("unzip"),.19f);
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
    UGameplayStatics::OpenLevel(this,TEXT("/Game/Ridge/Maps/NorthRidge"));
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
        if(Page==EFogPage::Warehouse)
        {
            if(K==EKeys::Tab||Back){ViewPage(EFogPage::Depot);return true;}
            if(Up||Down)Choice=(Choice+(Up?Fog::Slots-1:1))%Fog::Slots;
            if(Ok)V->Sell(Choice);
            if(K==EKeys::Y)V->Sell(-1);
            if(K==EKeys::U)V->Upgrade(false);
            if(K==EKeys::I)V->Upgrade(true);
            return true;
        }
        if(Back){ViewPage(EFogPage::Field);return true;}
        if(Ok){Deploy();return true;}
        if(K==EKeys::Tab&&!V->Suspended()){V->Report.Reset();ViewPage(EFogPage::Warehouse);return true;}
        if(V->Suspended())return true;
        if(Prev||Next)V->Level=(V->Level+(Prev?2:1))%3;
        if(Up||Down)V->Kit=(V->Kit+(Up?2:1))%3;
        if(K==EKeys::G)
        {
            if(!V->bWriteBlocked)V->bPractice=!V->bPractice;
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
        if(Page==EFogPage::Inventory)
        {
            if(Up||Down)Choice=(Choice+(Up?Fog::Slots-1:1))%Fog::Slots;
            if(Ok)Run->Protect(Choice);
            if(K==EKeys::Delete)Run->Remove(Choice);
            if(K==EKeys::H){ViewPage(EFogPage::Field);Run->Action(0,EFogActivity::Mend);}
            if(K==EKeys::T){ViewPage(EFogPage::Field);Ch->ServerItem(ERidgeItem::Canteen,false);}
            return true;
        }
        if(Page==EFogPage::District)
        {
            auto& S=Run->R();
            if(Prev||Next||Up||Down)S.Focus=(S.Focus+(Prev||Up?5:1))%6;
            if(K==EKeys::One)S.Focus=0;
            if(K==EKeys::Two)S.Focus=1;
            if(K==EKeys::Three)S.Focus=2;
            if(K==EKeys::Four)S.Focus=3;
            if(K==EKeys::Five)S.Focus=4;
            if(K==EKeys::Six)S.Focus=5;
            const int32 Id=Run->Objective();
            Run->Hint=Run->Path.To(Ch->FootPoint(),Run->Spot(Id),Id<Fog::West||Id>=Fog::FirstDrop,false);
            Run->NextHint=0;
            if(Ok)ViewPage(EFogPage::Field);
            return true;
        }
        if(Ok)ViewPage(EFogPage::Field);
        return true;
    }
    if(Back||K==EKeys::P){ViewPage(EFogPage::Pause);return true;}
    if(K==EKeys::F1){ViewPage(EFogPage::Instructions);return true;}
    if(K==EKeys::M){ViewPage(EFogPage::District);return true;}
    if(K==EKeys::Tab||K==EKeys::B){ViewPage(EFogPage::Inventory);return true;}
    if(K==EKeys::F){Run->Use(0);return true;}
    if(K==EKeys::H&&(Held.Contains(EKeys::LeftAlt)||Held.Contains(EKeys::RightAlt))){Ch->ServerHand();return true;}
    if(K==EKeys::H||K==EKeys::Four){Run->Action(0,EFogActivity::Mend);return true;}
    if(K==EKeys::R){Run->Action(0,EFogActivity::Charge);return true;}
    if(K==EKeys::T){Ch->ServerItem(ERidgeItem::Canteen,false);return true;}
    if(K==EKeys::Y){Run->Tool(0);return true;}
    if(K==EKeys::J){Held.Add(K);Run->Pulse(0);return true;}
    if(K==EKeys::RightMouseButton||K==EKeys::K)
    {
        Held.Add(K);bSprintLock=bTapSprint=false;
        Ch->bClose=true;return true;
    }
    if(K==EKeys::N){ViewCycle();return true;}
    if(K==EKeys::C){Ch->PressShift();bSprintLock=bTapSprint=false;return true;}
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
