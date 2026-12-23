#include "FogBuddy.h"
#include "FogParty.h"
#include "FogShotFX.h"
#include "FogRun.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "ClinicBody.h"
#include "EngineUtils.h"

namespace
{
    FFogEquipment RescueKit(bool Armed=false)
    {
        FFogEquipment Out;
        Out.Rank[FogStore::Pack]=1;
        Out.Rank[FogStore::Rig]=2;
        Out.Rank[FogStore::Vest]=1;
        Out.Rank[FogStore::Helmet]=1;
        if(Armed)
        {
            Out.Rank[FogStore::Primary]=1;
            Out.Rank[FogStore::Rig]=3;
            for(int I=0;I<2;++I)verify(Out.PutPocket(FogStore::Rifle(0)));
        }
        for(int K:{FogStore::Patch,FogStore::Patch,FogStore::CareBrace})verify(Out.PutPocket(K));
        return Out;
    }
}
void AFogRun::RegisterCrew(ARidgeCharacter* Body)
{
    auto& S=R();
    if(!Body->Record()||!Body->Pack()||Body->bMannequin||!Body->IsPlayerControlled()||
        Body->Buddy->Mark.Id>=0||S.bEnded)return;
    const int32 Index=S.Runners.Num();
    auto& W=S.Runners.AddDefaulted_GetRef();
    W.Body=Body;W.Id=Index;W.CrewId=1;
    W.Worn=RescueKit();
    W.bHasPack=true;W.bEquipped=false;W.bMagazine=false;W.Charge=0;
    W.LastSafe=Body->FootPoint();
    auto* Kit=Body->Pack();
    Kit->bScanner=false;
    Kit->bSeparateHands=true;
    Kit->Capacity=FogStore::PackSize(1);
    Kit->MaxKg=FogStore::LoadKg(1);
    auto* Rules=GetWorld()->GetSubsystem<UClinicRules>();
    check(Rules&&Rules->bReady);
    W.Condition.Bind(Rules->Data,S.Seed^(Index*65537),S.Limit,false,GetWorld()->GetRealTimeSeconds());
    Body->Clinical->ProjectMobility(W.Condition.Sim.S);
    Body->bFieldRunner=Body->bWearingPack=true;
    Body->Buddy->Mark.Id=Index;
    Body->Buddy->Mark.Crew=W.CrewId;
    if(auto* Party=UFogParty::Get(GetWorld());Party&&Party->Role==UFogParty::Owner)
    {
        Party->Arm(W);
        if(Body->IsLocallyControlled())
        {
            Local=CastChecked<ARidgeController>(Body->GetController());
            SetUpScene();PrepareShotFX();
        }
    }
    ApplyCargo(W);
    Body->Buddy->Report(*this,W);
    Body->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("FOG_CREW join=%d field=%d practice=%d human=%d"),Index,S.MapId,S.bPractice,Body->IsPlayerControlled());
}

void UFogParty::Arm(FFogRunner& W)
{
    auto& Ch=*W.Body.Get();
    auto& Mark=Ch.Buddy->Mark;
    Mark.bReady=Ch.IsLocallyControlled();
    Mark.bArmed=true;
    W.CrewId=bOpposed?W.Id+1:1;
    Mark.Crew=W.CrewId;
    W.Worn=RescueKit(true);
    W.ActiveCapacity=W.Charge=FogStore::RifleSize;
    W.bEquipped=W.bMagazine=true;
    if(!Ch.Pack()->Pieces(ERidgeItem::Scanner))verify(Ch.Pack()->Change(ERidgeItem::Scanner,1));
    Ch.Pack()->bScanner=true;
}

void AFogRun::LeaveCrew(FFogRunner& W,EFogOutcome Outcome)
{
    if(!W.IsActive())return;
    auto& S=W.Condition.Sim.S;
    const int32 Earned=PartyStock.Trip.IsValid()?PartyStock.Finish(*this,W,Outcome):500;
    if(auto* Body=W.Body.Get())
    {
        Body->Buddy->Release(*this);
        if(Outcome==EFogOutcome::Evacuated)
        {
            S.bExtracted=true;S.Credit+=Earned;++R().Escaped;
        }
        Body->GetCharacterMovement()->StopMovementImmediately();
        Body->GetCharacterMovement()->DisableMovement();
        Body->SetActorEnableCollision(false);
        Body->ForceNetUpdate();
    }
    S.bPaused=true;
    W.Outcome=Outcome;
    if(auto* Body=W.Body.Get())Body->Buddy->Report(*this,W);
    UE_LOG(LogTemp,Display,TEXT("FOG_CREW end=%d outcome=%d credit=%d clock=%.2f"),W.Id,int(Outcome),int32(S.Credit),double(S.Clock));
}
void AFogRun::StepCrew(float Dt)
{
    auto& S=R();
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=Cast<ARidgeController>(It->Get());PC&&PC->Runner())RegisterCrew(PC->Runner());
    if(S.Runners.IsEmpty()||S.bEnded)return;
    bReady=true;
    auto* Party=UFogParty::Get(GetWorld());
    if(Party&&Party->Assemble(*this))return;
    S.Elapsed+=Dt;
    if(S.MapId==1)TickTide();
    TickTransport();
    // Advance every participant before committing either end of a paired
    // action. The result cannot depend on which player joined first.
    for(auto& W:S.Runners)
    {
        if(!W.IsActive())continue;
        auto* Ch=W.Body.Get();
        if(!Ch||!Ch->IsPlayerControlled()||!Ch->Pack()){LeaveCrew(W,EFogOutcome::Abandoned);continue;}
        if(S.Elapsed>=S.Limit){LeaveCrew(W,EFogOutcome::Expired);continue;}
        auto& Sim=W.Condition.Sim;
        Sim.RealTime(Dt,false);
        Sim.S.Gait=Ch->GetVelocity().Size2D()<12.?EClinicGait::Rest:Ch->Sprinting()?EClinicGait::Sprint:
            Ch->Stance==ERidgeStance::Prone?EClinicGait::Crawl:EClinicGait::Walk;
        W.Condition.TickCondition(Dt,W.Link,Ch->Vitals->Status);
        if(W.Link<=0.f){LeaveCrew(W,EFogOutcome::Lost);continue;}
        if(!Sim.S.Abilities().bAwake&&Ch->Stance!=ERidgeStance::Prone&&!Ch->Transit.IsBusy())
        { Ch->Stance=ERidgeStance::Prone;Ch->OnRep_Stance(); }
    }
    if(Party&&Party->Role==UFogParty::Owner)
    {
        for(auto& W:S.Runners)if(W.IsActive())W.Body->Buddy->StepWeapon(*this,W,Dt);
        TickPulses(Dt);
        PartyStock.Tick(*this,Dt);
    }
    for(auto& W:S.Runners)if(W.IsActive())W.Body->Buddy->Step(*this,W,Dt);
    for(auto& W:S.Runners)if(W.IsActive())
    {
        auto* Body=W.Body.Get();
        auto* Aid=Body->Buddy.Get();
        Body->Clinical->ProjectMobility(W.Condition.Sim.S);
        Aid->Report(*this,W);
        auto& Drive=Body->Clinical->Drive;
        if(Aid->Busy())
        {
            Drive.bJump=Drive.bClimb=Drive.bAllow=Drive.bRun=false;
            if(Aid->Mark.Helping>=0||Aid->Mark.bLeaving||Aid->Bandager>=0)Drive.bMobile=false;
        }
    }
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeRescue"))&&GetNetMode()==NM_DedicatedServer)RescueProbe(Dt);
#endif
    if(S.Elapsed>=S.Limit)S.bEnded=true;
}

void UFogBuddy::Show(ARidgeCharacter& Body)
{
    if(Mark.Id<0||!Body.Record()||!Body.Pack())return;
    if(!bDressed)
    {
        Body.bFieldRunner=Body.bWearingPack=true;
        Body.IdleOffset=.4f+Mark.Id*1.819f;
        Body.View=ERidgeCamera::Eye;
        Body.BindFieldProp();
        if(Mark.bArmed)Body.WornMagazine=FogStore::MagazineStyle(FogStore::Rifle(0));
        Body.DressOutfit(RescueKit(Mark.bArmed),false);
        Body.RefreshFieldProp();Body.ResetCamera();
        bDressed=true;
    }
    if(Mark.bArmed&&!Body.HasAuthority())
    {
        Body.bClose=Mark.bAiming&&!Busy();
        auto& P=Body.Pose;
        P.ReloadPhase=Mark.ReloadAt?(Mark.ReloadAt-1)/200.f:-1.f;
        P.BoltPhase=Mark.BoltAt?(Mark.BoltAt-1)/200.f:-1.f;
        P.ExchangeOld=P.ExchangeNew=FogStore::MagazineStyle(FogStore::Rifle(0));
        P.KeepPoint=Mark.Stow;P.TakePoint=Mark.Take;
        Body.IncomingMagazine=P.ExchangeNew;
    }
    const bool Dragged=Mark.CarriedBy>=0;
    if(Body.IsLocallyControlled()&&!Body.HasAuthority())
    {
        auto* Motion=Body.GetCharacterMovement();
        if(Dragged&&!bMovingPatient){Motion->StopMovementImmediately();Motion->DisableMovement();}
        if(Dragged)Body.SetActorLocation(TowLocation,false,nullptr,ETeleportType::TeleportPhysics);
        else if(bMovingPatient)Motion->SetMovementMode(MOVE_Walking);
        bMovingPatient=Dragged;
    }
    auto& Hands=Body.Pose.Aid;
    if(Mark.Helping>=0&&Mark.Remedy>=0)
    {
        const int32 Part=Mark.Helping==Mark.Id?Info.Region:PartnerCare;
        if(!Hands.bActive||Hands.Item!=Mark.Remedy||Hands.Site!=Part)
            Body.BeginFieldAid(Mark.Remedy,Part);
        Hands.Phase=.01f*Mark.Gesture;
    }
    else Hands.bActive=false;
    Body.bHauling=Mark.Pulling>=0||(Mark.Helping>=0&&Mark.Remedy<0);
    if(Body.bHauling)
    {
        auto& P=Body.Pose;
        P.DeskReach=1.f;
        P.DeskTurn=-18.f+4.f*P.Stride*FMath::Sin(P.Phase*2*PI);
        P.DeskPalm=FVector(42.,17.,63.-28.*P.Crouch+3.*P.Stride);
    }
    else if(!Body.Pose.bWatchReach)Body.Pose.DeskReach=0;
    if(Busy())Body.bClose=false;
    if(Mark.Outcome&&Mark.Outcome!=uint8(EFogOutcome::Lost))Body.SetActorHiddenInGame(true);
}

void AFogRun::DrawCrew(float Dt)
{
    auto* PC=Cast<ARidgeController>(GetWorld()->GetFirstPlayerController());
    auto* Ch=PC?PC->Runner():nullptr;
    if(!Ch||!Ch->Pack()||Ch->Buddy->Mark.Id<0)return;
    for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
    {
        auto& Aid=*It->Buddy;
        Aid.Show(**It);
        if(*It!=Ch)
        {
            // Others see a hand at the window, never the owner's copy counter or journal.
            if(Aid.Mark.bWorkingAtDesk&&!Aid.Busy())
            {
                Aid.DeskGesture=FMath::Min(.78f,Aid.DeskGesture+Dt/WatchDuration());
                GuideHand(**It,Aid.DeskGesture);
            }
            else if(It->Pose.bWatchReach)
            {
                Aid.DeskGesture=0.f;It->Pose.bWatchReach=false;
                if(!It->bHauling)It->Pose.DeskReach=0.f;
            }
        }
        Aid.Towing(**It,Dt);
    }
    if(GetNetMode()!=NM_Client){if(Local)AnimateScene(Dt);return;}
    auto& S=R();
    if(!Local)
    {
        Local=PC;
        S.Runners.AddDefaulted();
        Player().Body=Ch;
        Player().Worn=RescueKit(Ch->Buddy->Mark.bArmed);
        if(Ch->Buddy->Mark.bArmed)PrepareShotFX();
        SetUpScene();
        TickTransport();
        if(!Local->bTesting&&!Ch->Buddy->Mark.bArmed)Local->SetCapture(true);
    }
    auto& Me=Player();
    Me.Body=Ch;
    Me.Id=Ch->Buddy->Mark.Id;
    Me.CrewId=Ch->Buddy->Mark.Crew;
    Me.Exit=Ch->Buddy->Info.Gate;
    Me.Waiting=Ch->Buddy->Info.Phase*.01f*GateTime(Me.Exit);
    S.Elapsed=Ch->Buddy->Info.Tick*.1f;
    if(ShotFX)TickPulses(Dt);
    if(S.MapId==1)TickTide();
    AnimateScene(Dt);
}
