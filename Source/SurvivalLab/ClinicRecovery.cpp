#include "ClinicSim.h"

void FClinicSim::Mental(double Dt)
{
    if(S.Overdrive>0.)
    {
        S.Fear=S.Dizziness=S.Confusion=0.;
        S.Clarity=S.Composure=100.;
        return;
    }
    S.Dizziness=Clinic::Limit(S.Dizziness-3.6*Dt);
    S.Fear=Clinic::Limit(S.Fear-(S.Alcohol>0.||S.Cigarette>0.?2.:.5)*Dt);
    S.Confusion=Clinic::Limit(S.Confusion-2.5*Dt);
    S.Composure=Clinic::Limit(S.Composure-.6*Dt);
    S.Clarity=Clinic::Limit(S.Clarity+2.*Dt);
}

void FClinicSim::Metabolize(double Dt)
{
    const auto A=S.Abilities();
    if(!A.bMove)S.Gait=EClinicGait::Rest;
    else if(S.Gait!=EClinicGait::Rest)
    {
        if(S.Gait==EClinicGait::Sprint&&!A.bSprint)S.Gait=EClinicGait::Walk;
        if(S.Gait!=EClinicGait::Crawl||!A.bCrawl)
        {
            if(!A.bWalk)S.Gait=A.bLimp?EClinicGait::Limp:EClinicGait::Crawl;
            else if(S.Gait!=EClinicGait::Sprint)S.Gait=EClinicGait::Walk;
        }
    }
    const double M=Dt/60.;
    const bool Moving=S.Gait!=EClinicGait::Rest;
    const bool Empty=S.Parts[Clinic::Belly].Health<=0.;
    const double Effort=S.Gait==EClinicGait::Sprint?25.:S.Gait==EClinicGait::Crawl?9.:Moving?5.:-12.;
    S.Fatigue=Clinic::Limit(S.Fatigue+(Effort+(Moving?.6*A.Weight:0.)+(A.Oxygen<65.?8.:0.))*M);
    S.Food=Clinic::Limit(S.Food-((Moving?1.:.25)+(Empty?12.:0.))*M);
    S.Water=Clinic::Limit(S.Water-((Moving?2.:.4)+(Empty?18.:0.))*M);
    const double ShockGoal=Clinic::Limit(.8*(100.-S.HP)+.15*S.Fatigue);
    S.Shock+=(ShockGoal-S.Shock)*FMath::Min(1.,3.*M);
    const double AwareGoal=Clinic::Limit(100.-.72*S.Shock-.55*(100.-A.Oxygen)-.15*S.Fatigue-
        .15*S.Confusion-FMath::Min(30.,.3*S.Parts[Clinic::Head].Trauma)-(S.Alcohol>0.?20.:0.));
    S.Awareness+=(AwareGoal-S.Awareness)*FMath::Min(1.,5.*M);
}

void FClinicSim::Recover(double Dt)
{
    if(S.Bleeding())return;
    const bool Assisted=S.Station>0.||S.Assisted>0.;
    const bool Draining=S.Drain()>0.;
    if(Draining&&!(Assisted&&S.Parts[Clinic::Belly].Health<=0.&&S.Food>0.&&S.Water>0.))return;
    const bool Rest=S.bSeated||S.Gait==EClinicGait::Rest;
    double Budget=FMath::Min(S.Food/.18,S.Water/.24);
    const double MaxLocal=Dt*(Assisted?1.2:S.Booster>0.?.05:.025);
    double Total=0.;
    for(auto& Part:S.Parts)
    {
        if(Part.bLost||Part.Swollen()||(!Assisted&&Part.bLocked))continue;
        const double Points=FMath::Min3(MaxLocal,Part.Maximum-Part.Health,Budget);
        Part.Health+=Points;
        if(S.bRaid)Part.SystemicLoss=FMath::Max(0.,Part.SystemicLoss-Points);
        Budget-=Points;Total+=Points;
        if(Assisted&&Part.Ratio()>=.25)Part.bLocked=false;
        if(Rest&&Part.Ratio()>=.75)Part.Trauma=FMath::Max(0.,Part.Trauma-Dt*.45);
    }
    if(S.Station<=0.&&!S.bGlobalLock&&Rest&&!Draining)
    {
        const double MaxGlobal=Dt*(Assisted?.5:S.Booster>0.?.0625:.03125);
        const double Points=FMath::Min3(MaxGlobal,100.-S.HP,Budget);
        S.HP+=Points;Total+=Points;
    }
    S.Food=Clinic::Limit(S.Food-.18*Total);
    S.Water=Clinic::Limit(S.Water-.24*Total);
}

FString FClinicRecord::StationBlock(bool Start)const
{
    const auto A=Abilities();
    if(!A.bActive)return TEXT("患者无法行动");
    if(!bSeated||Seat<.99)return TEXT("需先坐稳");
    if(Start&&Busy())return TEXT("正在进行其他操作");
    if(Bleeding())return TEXT("仍在出血");
    if(!A.bLeft&&!A.bRight)return TEXT("双臂失能");
    if(!Start)return {};
    if(Credit<2500)return TEXT("余额不足 2500 CR");
    if(HP<100.||bGlobalLock)return {};
    for(const auto& P:Parts)if(!P.bLost&&P.bLocked)return {};
    return TEXT("无需输注");
}

bool FClinicSim::Station()
{
    if(!S.StationBlock().IsEmpty())return false;
    S.Credit-=2500;
    S.Station=30.;S.Restored=0.;
    S.bAim=false;S.bPaused=false;
    S.StationNote=TEXT("输注开始   −2500 CR");
    S.Report(S.StationNote);
    return true;
}

void FClinicSim::StopStation(const FString& Reason)
{
    if(S.Station<=0.)return;
    S.Station=0.;
    S.StationNote=TEXT("输注中断   ")+Reason;
    S.Report(S.StationNote,true);
}

bool FClinicSim::Carry(bool On)
{
    if(!S.Alive()||S.bCarried==On||(!S.bDummy&&!S.bRaid))return false;
    if(On&&(!S.bHelp||S.Busy()))return false;
    S.bCarried=On;S.bPaused=false;
    S.bSeated=S.bAim=false;S.Seat=0.;
    S.Gait=EClinicGait::Rest;
    S.Report(On?TEXT("队友转运"):TEXT("已放下"));
    return true;
}

bool FClinicSim::Assist()
{
    if(!S.Alive()||!S.bHelp||S.Blackout>0.||S.HP<20.||S.Awareness>=25.)return false;
    S.Awareness=FMath::Max(S.Awareness,30.);S.bPaused=false;
    S.Report(TEXT("队友协助恢复意识"),true);
    return true;
}

bool FClinicSim::Extraction()
{
    if(!S.Alive()||S.Busy()||(!S.bCarried&&!S.Abilities().bMove))return false;
    S.bAim=false;S.Extract=15.;S.bPaused=false;
    S.Report(TEXT("撤离开始"));
    return true;
}

void FClinicSim::EndExtraction(const FString& Why)
{
    if(S.Extract<=0.)return;
    S.Extract=0.;
    S.Report(TEXT("撤离中断   ")+Why);
}
