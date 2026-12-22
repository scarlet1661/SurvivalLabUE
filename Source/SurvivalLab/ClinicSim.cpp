#include "ClinicSim.h"

void FClinicSim::Start(const FClinicTuning& Tuning,bool Dummy,int Seed)
{
    Rules=&Tuning;
    Stream.Initialize(Seed);
    S.bDummy=Dummy;
    Reset();
}

void FClinicSim::Reset(bool KeepArmor,bool Revive,FClinicBag* Inventory)
{
    if(!Rules)return;
    Interrupt(Inventory,TEXT("重置"));
    FClinicRecord Before=MoveTemp(S);
    S=FClinicRecord();
    S.bDummy=Before.bDummy;
    S.Credit=S.bDummy?5000:0;
    S.Points=S.bDummy?-1:0;
    S.bAuto=Before.bAuto;
    for(const auto& Row:Rules->Regions)
    {
        FClinicPart& Region=S.Parts.AddDefaulted_GetRef();
        Region.Maximum=Region.Health=Row.Maximum;
    }
    for(const auto& Row:Rules->Armor)
    {
        FClinicPad& Pad=S.Pads.AddDefaulted_GetRef();
        Pad.Maximum=Row.Maximum;Pad.Current=Row.Maximum;
        Pad.Tier=Row.Tier;Pad.Nominal=Row.Mass;
    }
    if(KeepArmor||Revive)
    {
        S.Pads=MoveTemp(Before.Pads);
        if(!Revive)for(auto& Pad:S.Pads)Pad.Current=Pad.Maximum;
    }
    Debt=Manual=0.;
    ExamAt=RevealAt=-1.;
    bExamVisible=false;
    LastHit=FClinicContact();
    LastHitReal=-100.;
    if(Revive)
    {
        S.Credit=Before.Credit;S.Points=Before.Points;S.Clock=Before.Clock;
        S.Stance=2;S.Revives=Before.Revives+1;S.bPaused=false;
        S.Events=MoveTemp(Before.Events);S.Treated=MoveTemp(Before.Treated);
        S.Report(TEXT("人偶复位   趴姿"));
    }
    else S.Report(S.bDummy?TEXT("训练人偶已就位"):TEXT("训练开始"));
}

double FClinicSim::Roll()
{
    if(Rolls.IsEmpty())return Stream.FRand();
    const double X=Rolls[0];
    Rolls.RemoveAt(0);
    return FMath::Clamp(X,0.,.99999999);
}

void FClinicSim::Inspect(bool Visible)
{
    if(S.bDummy||bExamVisible==Visible)return;
    bExamVisible=Visible;
    ExamAt=Visible&&RevealAt>=0.?RealNow:-1.;
    S.bInspecting=ExamAt>=0.;
    S.Inspection=0.;
}

void FClinicSim::RealTime(double Dt,bool Visible)
{
    if(!S.Ready()||Dt<0.)return;
    RealNow+=Dt;
    if(S.bDummy)
    {
        if(S.bDead&&Visible&&S.bAuto)
        {
            S.AutoRemaining=FMath::Max(0.,S.AutoRemaining-Dt);
            if(S.AutoRemaining<=1.e-8)Reset(true,true);
        }
        return;
    }
    S.Adrenaline=FMath::Max(0.,S.Adrenaline-Dt);
    if(RevealAt<0.)return;
    if(ExamAt>=0.)S.Inspection=Clinic::Sat(RealNow-ExamAt);
    if(S.Inspection>=1.-1.e-9||RealNow+1.e-9>=RevealAt||!S.Alive())
    {
        S.bInspecting=false;RevealAt=ExamAt=-1.;
        S.Report(S.HP>=100.&&!S.Bleeding()?TEXT("检查结束   未受伤"):TEXT("检查结束   读数已更新"));
    }
}

void FClinicSim::Incoming(bool Hit)
{
    if(S.bDummy||!S.Alive())return;
    S.Adrenaline=30.;
    RevealAt=RealNow+30.;
    ExamAt=bExamVisible?RealNow:-1.;
    S.Inspection=0.;S.bInspecting=bExamVisible;
    S.Report(TEXT("受到攻击   检查自身状态"));
    if(!Hit)return;
    const int Region=Clinic::Belly+FMath::Min(4,FMath::FloorToInt(5.*Roll()));
    Wound(Region,false);
    DamagePlayer(8.,Region);
}

void FClinicSim::DamagePlayer(double Amount,int Region)
{
    if(!S.Alive()||S.bDummy||!S.Valid(Region)||Amount<=0.)return;
    S.HP=Clinic::Limit(S.HP-Amount);
    S.Parts[Region].Lose(Amount);S.bPaused=false;
    DeathCheck();
}

void FClinicSim::Land(double FallMetres)
{
    if(!S.Alive()||S.bDummy||FallMetres<=1.)return;
    const double N=FMath::Min(9,FMath::RoundToInt(5.*(FallMetres-1.)));
    if(N<=0.)return;
    S.HP=Clinic::Limit(S.HP-N);
    S.Parts[Clinic::LeftCalf].Lose(N*.5);
    S.Parts[Clinic::RightCalf].Lose(N*.5);S.bPaused=false;
    DeathCheck();
}

void FClinicSim::PlayerFrag(double Distance,bool Behind,FClinicBag& Bag)
{
    if(!S.Alive()||S.bDummy||Distance>4.35)return;
    Incoming(false);
    const int Gross=FMath::CeilToInt(17.*Clinic::Sat(1.-Distance/4.35));
    DamagePlayer(Gross-Bag.Absorb(Gross,Behind),Clinic::Chest);
}

void FClinicSim::Flash(double Distance,double Facing)
{
    if(!S.Alive())return;
    if(S.bDummy)
    {
        if(Distance>4.1)return;
        S.Dazzle=3.;S.Confusion=Clinic::Limit(S.Confusion+22.);
        S.Report(TEXT("闪光   暂停镜像"));
    }
    else
    {
        if(Distance>6.5)return;
        const double Exposure=Clinic::Sat(1.-Distance/6.5)*(.22+.78*Clinic::Sat((Facing+.4)/1.4));
        S.Dazzle=FMath::Max(S.Dazzle,2.65*Exposure);
    }
    S.bPaused=false;
}

void FClinicSim::Run(double Dt,FClinicBag* Inventory,bool FollowClock)
{
    if(!S.Ready()||!S.Alive())return;
    if(!S.bPaused||FollowClock)Debt+=FMath::Max(0.,Dt)*S.Speed;
    if(S.bPaused&&!FollowClock&&Manual<=0.)return;
    double Budget=4.;
    while(Budget>1.e-9&&S.Alive())
    {
        double& Pool=Manual>1.e-9?Manual:Debt;
        if(Pool<=1.e-9||(S.bPaused&&!FollowClock&&Manual<=1.e-9))break;
        // The last station substep ends exactly at 30 s. Never count post-station
        // global regeneration as transfusion, even at 60x on a long frame.
        double StepTime=FMath::Min3(.04,Budget,Pool);
        if(S.Station>0.)StepTime=FMath::Min(StepTime,S.Station);
        if(S.Extract>0.)StepTime=FMath::Min(StepTime,S.Extract);
        Pool-=StepTime;Budget-=StepTime;
        Step(StepTime,Inventory);
    }
    if(Manual<1.e-9)Manual=0.;
    if(Debt<1.e-9)Debt=0.;
}

void FClinicSim::LockCheck()
{
    if(S.HP<25.)S.bGlobalLock=true;
    for(auto& P:S.Parts)if(P.Ratio()<.25)P.bLocked=true;
}

void FClinicSim::DeathCheck(FClinicBag* Bag,bool FromDrain)
{
    if(!S.Alive())return;
    LockCheck();
    if(S.HP<=0.)S.Cause=FromDrain&&S.Bleeding()&&S.Food>0.&&S.Water>0.&&S.Parts[Clinic::Belly].Health>0.?
        TEXT("失血过多"):TEXT("全身衰竭");
    else if(S.Parts[Clinic::Head].Health<=0.)S.Cause=TEXT("头部重创");
    else if(S.Parts[Clinic::Chest].Health<=0.)S.Cause=TEXT("胸部重创");
    else return;
    S.bDead=true;S.Awareness=0.;S.bPaused=true;
    S.bCarried=S.bSeated=S.bAim=S.bHolding=S.bActing=false;
    S.Gait=EClinicGait::Rest;
    S.AutoRemaining=S.bDummy?5.:0.;
    Interrupt(Bag,TEXT("死亡"));
    StopStation(TEXT("死亡"));
    EndExtraction(TEXT("死亡"));
    S.bInspecting=false;
    ExamAt=RevealAt=-1.;
    S.Report(S.Cause+TEXT("   存活 ")+Clinic::Time(S.Clock));
}

void FClinicSim::RollSwelling(FClinicWound& W)
{
    if(W.bHeavy&&W.Age>=SwellingDelay-1.e-8&&!W.bRolled)
    {
        W.bRolled=true;
        if(!W.bProtected&&Roll()<.2)
        {
            W.bSwollen=true;
            S.Report(FString::Printf(TEXT("%s   #%d 出现肿胀"),*Rules->Regions[W.Region].Label,W.Id));
        }
    }
}

void FClinicSim::Step(double Dt,FClinicBag* Inventory)
{
    if(!S.Alive()||Dt<=0.)return;
    S.Clock+=Dt;
    for(auto& P:S.Parts)for(auto& W:P.Wounds)W.Age+=Dt;
    S.Dazzle=FMath::Max(0.,S.Dazzle-Dt);
    for(auto& P:S.Parts)for(auto& W:P.Wounds)RollSwelling(W);
    const double M=Dt/60.;
    const double Loss=S.Drain()*M;
    S.HP=Clinic::Limit(S.HP-Loss);
    for(auto& P:S.Parts)if(!P.bLost)
    {
        const double Shared=Loss*.0035*P.Maximum;
        if(S.bRaid)P.SystemicLoss+=FMath::Min(P.Health,Shared);
        P.Lose(Shared+.08*M*P.Rate());
    }
    DeathCheck(Inventory,Loss>0.);
    if(S.bDead)return;
    Metabolize(Dt);
    Mental(Dt);
    S.Seat=FMath::Clamp(S.Seat+(S.bSeated?1.:-1.)*Dt*2.5,0.,1.);
    auto A=S.Abilities();
    if(S.Station>0.)
    {
        const FString Block=S.StationBlock(false);
        if(!Block.IsEmpty())StopStation(Block);
    }
    if(S.Job.Active())
    {
        if(!S.bHelp&&(!A.bActive||(!A.bLeft&&!A.bRight)))Interrupt(Inventory,TEXT("失去处置能力"));
        else
        {
            S.Job.Remaining-=Dt*S.WorkSpeed();
            // A raid uses the original physical pocket or pack tile, validated
            // by the owning runner immediately before committing the dose.
            if(S.Job.Remaining<=1.e-8)
            {
                S.Job.Remaining=0.;
                if(!S.bRaid)Complete(Inventory);
            }
        }
    }
    const bool EndStation=S.Station>0.&&S.Station-Dt<=1.e-8;
    if(S.Station>0.)
    {
        const double N=FMath::Min3(100.-S.HP,60.-S.Restored,2.*Dt);
        S.HP+=N;S.Restored+=N;
        if(S.HP>=25.-1.e-8)S.bGlobalLock=false;
    }
    Recover(Dt);
    if(S.Station>0.)S.Station=EndStation?0.:S.Station-Dt;
    if(S.Extract>0.)
    {
        A=S.Abilities();
        if(!S.bCarried&&!(A.bWalk||A.bLimp||A.bCrawl))EndExtraction(TEXT("失去行动能力"));
        else if((S.Extract-=Dt)<=1.e-8)
        {
            S.Extract=0.;S.bExtracted=true;S.bPaused=true;S.bCarried=false;
            S.Credit+=500;S.Report(TEXT("撤离成功   +500 CR"));
        }
    }
    for(double* Timer:{&S.Painkiller,&S.Alcohol,&S.Cigarette,&S.Overdrive,&S.Blackout,&S.Assisted,&S.Booster})
        *Timer=(*Timer<=Dt+1.e-8)?0.:*Timer-Dt;
    if(EndStation)
    {
        S.Assisted=90.;S.StationNote=TEXT("输注完成   辅助恢复 90 秒");
        S.Report(S.StationNote,true);
    }
    if(!S.Abilities().bAim)S.bAim=false;
}
