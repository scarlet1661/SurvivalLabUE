#include "FogBuddy.h"
#include "FogParty.h"
#include "FogShotFX.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

void UFogBuddy::Ready_Implementation(bool Prepared)
{
    auto* Run=Field(this);
    auto* Party=UFogParty::Get(GetWorld());
    auto* Body=Cast<ARidgeCharacter>(GetOwner());
    if(!Run||!Party||Party->Role!=UFogParty::Owner||Party->bLive||Party->bClosing||
        !Body||Body->IsLocallyControlled()||!Body->IsPlayerControlled()||!Mark.bArmed||Mark.Outcome||
        !Run->R().Runners.IsValidIndex(Mark.Id)||Run->R().Runners[Mark.Id].Body.Get()!=Body)return;
    Mark.bReady=Prepared;
    Body->ForceNetUpdate();
}

void UFogBuddy::Control_Implementation(EFogFireKey Key)
{
    if(Key==EFogFireKey::Release){bTrigger=false;return;}
    if(Key==EFogFireKey::Lower){bAim=false;return;}
    auto* Run=Field(this);
    if(!Mark.bArmed||!Info.bLive||!Run||!Run->HasAuthority()||!Run->Local||!Run->bReady||Run->R().bEnded||
       !Run->R().Runners.IsValidIndex(Mark.Id)||Busy()||Cargo.Site>=0)return;
    auto& W=Run->R().Runners[Mark.Id];
    auto* Ch=W.Body.Get();
    if(Ch!=GetOwner()||!Ch||!Ch->IsPlayerControlled()||!W.IsActive()||W.Activity!=EFogActivity::None||
        Ch->Transit.IsBusy()||!Ch->GetCharacterMovement()->IsMovingOnGround()||Ch->Sprinting())return;
    if(Key==EFogFireKey::Reload){Swap(*Run,W);return;}
    if(!W.Condition.Sim.S.Abilities().bWeapon||!Ch->HasWeaponSupport(false))return;
    if(Key==EFogFireKey::Aim){bAim=true;return;}
    if(Key!=EFogFireKey::Press||bTrigger||W.Charge<=0||Run->R().Elapsed-LastFireCommand<.045f)return;
    LastFireCommand=Run->R().Elapsed;
    const int Before=W.Charge;
    bTrigger=Run->Pulse(Mark.Id);
    if(W.Charge<Before)
        Discharge(Run->R().Pulses.Last().At,Run->R().Pulses.Last().Travel.GetSafeNormal());
}

void UFogBuddy::Swap(AFogRun& Run,FFogRunner& W)
{
    if(!W.Condition.Sim.S.Abilities().bReload||W.Charge>=W.ActiveCapacity)return;
    const int Next=W.ReadyMag();
    if(Next<0||FogStore::Rounds(W.Worn.Pouches[Next])<=W.Charge||!Run.PrepareSwap(W,Next))return;
    bTrigger=bAim=false;
    Mark.Stow=W.Body->Pose.KeepPoint;
    Mark.Take=W.Body->Pose.TakePoint;
    W.Activity=EFogActivity::Charge;
    W.ActivityLeft=W.ActivityTime=2.28f+W.MagPass.RackTime();
    Mark.ReloadAt=1;
}

void UFogBuddy::StepWeapon(AFogRun& Run,FFogRunner& W,float Dt)
{
    auto& Ch=*W.Body;
    if(Busy()||W.Activity!=EFogActivity::None||Ch.Sprinting()||!Ch.HasWeaponSupport(false))bTrigger=bAim=false;
    Ch.bClose=Mark.bAiming=bAim;
    if(W.Activity==EFogActivity::Charge)
    {
        const float Rack=W.MagPass.RackTime();
        W.ActivityLeft=FMath::Max(0.f,W.ActivityLeft-Dt);
        const float Phase=FMath::Clamp(1.f-(W.ActivityLeft-Rack)/(W.ActivityTime-Rack),0.f,1.f);
        const bool OK=!Busy()&&W.Condition.Sim.S.Abilities().bReload&&Run.StepSwap(W,Phase);
        Mark.ReloadAt=1+FMath::Clamp(FMath::RoundToInt(200*Ch.Pose.ReloadPhase),0,200);
        Mark.BoltAt=Ch.Pose.BoltPhase<0.f?0:1+FMath::Clamp(FMath::RoundToInt(200*Ch.Pose.BoltPhase),0,200);
        if(!OK||W.ActivityLeft<=0)
        {
            if(!OK)Run.RestoreSwap(W);
            Ch.Pose.ReloadPhase=Ch.Pose.BoltPhase=-1.f;
            Mark.ReloadAt=Mark.BoltAt=0;
            W.ClearAction();Run.ApplyCargo(W);
        }
        return;
    }
    if(!bTrigger)return;
    const int Before=W.Charge;
    bTrigger=Run.Pulse(Mark.Id,true);
    if(W.Charge<Before)Discharge(Run.R().Pulses.Last().At,Run.R().Pulses.Last().Travel.GetSafeNormal());
}

void UFogBuddy::Discharge_Implementation(FVector_NetQuantize10 Origin,FVector_NetQuantizeNormal Direction)
{
    auto* Ch=Cast<ARidgeCharacter>(GetOwner());
    auto* Run=Field(this);
    if(!Ch||!Run||Ch->HasAuthority()||!Run->Local||Run->R().Runners.IsEmpty())return;
    // Replicas play the server shot. They never report a hit or choose its victim.
    const auto Balance=FogStore::Balance(1,Run->Player().Worn.Details[FogStore::Primary]);
    if(Ch->IsLocallyControlled())Ch->SeatShot();
    Ch->Recoil.Fire(Balance.Vertical,Balance.Horizontal,Balance.Stability,1.f,Ch->Pose.HandSide,
        Ch->Clock()-Ch->LastFieldSend,Mark.Id*11+7);
    Ch->LastFieldSend=Ch->Clock();
    Ch->FlashShot(0,0,Balance.ShotInterval());
    if(Ch->IsLocallyControlled())Run->FieldCue(TEXT("reporta1"),.59f);
    else Ch->Cue(TEXT("reporta2"),.55f);
    FHitResult Hit;
    const FVector End=Origin+Direction*10500.f;
    const bool Block=GetWorld()->SweepSingleByChannel(Hit,Origin,End,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeSphere(3.5f),FCollisionQueryParams(SCENE_QUERY_STAT(PartyTrace),false,Ch));
    Run->R().Trails.Add({Origin,Block?Hit.ImpactPoint:End,UFogShotFX::TraceLife,Mark.Id,false});
    if(Block&&Run->ShotFX&&!Cast<ARidgeCharacter>(Hit.GetActor()))Run->ShotFX->Contact(Hit,Direction);
}

void UFogBuddy::Struck_Implementation(FVector_NetQuantizeNormal Direction,int32 RegionIndex,int32 Damage,int32 Stopped)
{
    if(auto* Body=Cast<ARidgeCharacter>(GetOwner()))
    {
        Body->ReactToImpact(Direction,RegionIndex,Damage,Stopped);
        Body->Cue(Stopped>0?TEXT("block"):TEXT("impact"),.64f);
    }
}
