#include "FogBrief.h"
#include "FogParty.h"
#include "FogWatch.h"
#include "FogBuddy.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    bool ReadyAtWindow(const AFogRun& Run,const FFogRunner& W,bool Starting)
    {
        const auto* Body=W.Body.Get();
        if(!Body||!Body->IsPlayerControlled()||!W.IsActive()||!Body->Buddy->Info.bLive||
           Body->Buddy->Busy()||Body->Buddy->bAim||Body->Buddy->bTrigger||Body->Buddy->Cargo.Site>=0||
           Body->Transit.IsBusy()||!Body->GetCharacterMovement()->IsMovingOnGround()||Body->Sprinting()||
           Body->Stance==ERidgeStance::Prone||!W.Condition.Sim.S.Abilities().bActive||!Run.NearWatch(*Body))return false;
        const auto D=FogWatch::Desk(Run.R().MapId).Dial()-Body->FootPoint();
        return D.Size2D()<=(Starting?88.:108.)&&
            Body->GetControlRotation().Vector().GetSafeNormal2D().Dot(D.GetSafeNormal2D())>=(Starting?.32:.08);
    }
}
void FFogBrief::Start(AFogRun& Run,FFogRunner& W)
{
    auto& Ch=*W.Body.Get();
    auto& Cargo=Ch.Buddy->Cargo;
    if(!Run.HasAuthority()||!Run.PartyStock.Trip.IsValid()||Cargo.Copy||W.Activity!=EFogActivity::None)return;
    if(!ReadyAtWindow(Run,W,true))return Ch.ClientNotice(TEXT("走近窗台，放下瞄准并面向设备"));
    W.Activity=EFogActivity::Transcribe;
    W.ActivityLeft=W.ActivityTime=Run.WatchDuration();
    Cargo.Copy=1;++Cargo.Visit;
    Ch.MulticastCollect();Ch.ForceNetUpdate();
}

void FFogBrief::Tick(AFogRun& Run,FFogRunner& W,float Dt)
{
    auto& Ch=*W.Body.Get();
    auto& Cargo=Ch.Buddy->Cargo;
    if(!ReadyAtWindow(Run,W,false))
    {
        Cargo.Copy=0;W.ClearAction();++Cargo.Visit;Ch.ForceNetUpdate();
        Ch.ClientNotice(TEXT("记录中断，返回窗台可重试"));return;
    }
    W.ActivityLeft=FMath::Max(0.f,W.ActivityLeft-Dt);
    Cargo.Copy=FMath::Clamp(FMath::FloorToInt(100.f*(1.f-W.ActivityLeft/W.ActivityTime)),1,99);
    if(W.ActivityLeft<=0.f)
    {
        Cargo.Copy=100;W.ClearAction();++Cargo.Visit;Ch.ForceNetUpdate();
    }
}
void FFogBrief::Update(ARidgeController& PC)
{
    auto* Run=UFogBuddy::Field(&PC);
    auto* Ch=PC.Runner();
    if(!Run||!Ch||!Ch->IsLocallyControlled())return;
    const auto& Aid=*Ch->Buddy;
    if(bOpen&&!Aid.Mark.Outcome&&(Aid.Busy()||Aid.Cargo.Site>=0))
    {
        bOpen=bHearing=false;
        PC.SetCapture(Aid.Cargo.Site<0);
    }
    if(Aid.Cargo.Copy>0&&Aid.Cargo.Copy<100&&!Aid.Busy())
    {
        if(!Ch->Pose.bWatchReach)
        {
            PC.MessageEnd=0;
            Run->PlayStation(Run->R().MapId?TEXT("rub"):TEXT("tune"),.24f,false);
        }
        Run->GuideHand(*Ch,Aid.Cargo.Copy*.01f);
    }
    else if(Ch->Pose.bWatchReach)
    {
        Ch->Pose.bWatchReach=false;Ch->Pose.DeskReach=0;
        Run->MoveWatch(Aid.Cargo.Copy==100?1.f:0.f);
        if(Aid.Cargo.Copy==100)Ch->Cue(TEXT("seal"),.2f);
    }
}
