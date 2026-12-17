#include "ClinicSim.h"

double FClinicPart::Rate()const
{
    double Result=0;
    for(const auto& W:Wounds)Result+=W.Rate();
    return Result;
}

int FClinicPart::Swollen()const
{
    int Total=0;
    for(const auto& W:Wounds)Total+=W.bSwollen;
    return Total;
}

void FClinicPart::Lose(double Amount)
{
    Health=FMath::Max(0.,Health-FMath::Max(0.,Amount));
    if(Health<Maximum*.25)bLocked=true;
}

FClinicWound* FClinicPart::Wound(int Id)
{
    return Wounds.FindByPredicate([Id](const FClinicWound& W){return W.Id==Id;});
}

const FClinicWound* FClinicPart::Wound(int Id)const
{
    return Wounds.FindByPredicate([Id](const FClinicWound& W){return W.Id==Id;});
}

bool FClinicRecord::Bleeding()const
{
    for(const auto& P:Parts)if(P.Rate()>0.)return true;
    return false;
}

double FClinicRecord::Drain()const
{
    if(!Ready()||bUnknown)return 0.;
    double R=(Food<=0.?5.:0.)+(Water<=0.?10.:0.)+(Parts[Clinic::Belly].Health<=0.?20.:0.);
    for(const auto& P:Parts)R+=P.Rate();
    return R;
}

double FClinicRecord::Weight()const
{
    double Result=0.;
    for(const auto& Pad:Pads)if(Pad.Protects())Result+=Pad.Nominal*Pad.Tier/3.;
    return Result;
}

double FClinicRecord::Pain(int I)const
{
    if(!Parts.IsValidIndex(I)||bUnknown)return 0.;
    const auto& P=Parts[I];
    return Clinic::Limit(.6*P.Trauma+12.*P.Fracture+15.*P.Swollen()-(Painkiller>0.||Alcohol>0.?55.:0.));
}

double FClinicRecord::Function(int I)const
{
    if(!Valid(I)||bUnknown)return 0.;
    const auto& P=Parts[I];
    if(P.Health<=0.||P.Fracture>=2)return 0.;
    return Clinic::Limit((100.-40.*(1.-P.Ratio())-.18*P.Trauma-15.*P.Swollen())*
        (P.Fracture==1?.2:1.)*(1.-.006*(100.-HP))*(1.-.003*Shock));
}

double FClinicRecord::Oxygen()const
{
    if(!Ready()||bUnknown)return 0.;
    const auto& P=Parts[Clinic::Chest];
    return Clinic::Limit(100.-.65*(100.-HP)-30.*(1.-P.Ratio())-12.*P.Fracture);
}

FClinicAbility FClinicRecord::Abilities()const
{
    FClinicAbility A;
    if(!Ready()||bUnknown)return A;
    A.bAlive=Alive();A.bAwake=!bDead&&Awareness>=25.&&Blackout<=0.;
    A.bActive=A.bAlive&&A.bAwake&&!bCarried;
    A.bBusy=Busy();
    const double L=Function(Clinic::LeftArm),R=Function(Clinic::RightArm);
    A.bLeft=A.bActive&&L>25.;A.bRight=A.bActive&&R>25.;
    const double LL=FMath::Min(Function(Clinic::LeftThigh),Function(Clinic::LeftCalf));
    const double RL=FMath::Min(Function(Clinic::RightThigh),Function(Clinic::RightCalf));
    A.Weak=FMath::Min(LL,RL);A.Strong=FMath::Max(LL,RL);
    A.Oxygen=Oxygen();A.Weight=Weight();
    const bool ReadyToGo=A.bActive&&Fatigue<98.;
    A.bWalk=ReadyToGo&&A.Weak>25.;
    A.bLimp=ReadyToGo&&!A.bWalk&&A.Strong>55.&&Valid(5)&&Valid(6)&&Valid(7)&&Valid(8);
    A.bCrawl=ReadyToGo&&(A.bLeft||A.bRight||A.Strong>20.);
    A.bInjured=A.bWalk&&A.Weak<75.;
    A.bMove=(A.bWalk||A.bLimp||A.bCrawl)&&!bSeated&&!A.bBusy;
    A.bSprint=A.bMove&&A.bWalk&&A.Weak>65.&&Fatigue<65.&&A.Oxygen>65.&&Dizziness<55.;
    A.Speed=!A.bMove?0.:A.bWalk?1.:A.bLimp?.55:.30;
    A.bWeapon=ReadyToGo&&!A.bBusy&&(A.bLeft||A.bRight);
    A.bAim=A.bWeapon;A.bReload=A.bWeapon&&A.bLeft&&A.bRight;
    if(A.bWeapon)A.Handling=Clinic::Limit(.5*(L+R)*(1.-.004*Fear)*(1.-.004*Pain(Clinic::Head))*
        (1.-.0015*(Pain(Clinic::LeftArm)+Pain(Clinic::RightArm)))*(1.-.003*Fatigue)*(1.-.005*Dizziness)*
        (1.-.002*(100.-Clarity))*(1.+.001*Composure)*(1.-FMath::Min(.30,.009*A.Weight))*(Alcohol>0.?.85:1.));
    return A;
}

FString FClinicRecord::Status()const
{
    if(bUnknown)return TEXT("未知");
    if(bDead)return TEXT("死亡");
    if(bExtracted)return TEXT("已撤离");
    if(bCarried)return TEXT("转运中");
    if(Awareness<25.||Blackout>0.)return TEXT("失去意识");
    if(Station>0.)return TEXT("输注中");
    if(Extract>0.)return TEXT("撤离中");
    if(Job.Active())return TEXT("处置中");
    if(bSeated)return TEXT("就坐");
    if(bActing)return TEXT("操作装备");
    if(bAim)return TEXT("瞄准");
    if(Gait==EClinicGait::Sprint)return TEXT("冲刺");
    if(Gait==EClinicGait::Crawl)return TEXT("匍匐");
    if(Gait==EClinicGait::Limp)return TEXT("跛行");
    if(Gait==EClinicGait::Walk)return Abilities().bInjured?TEXT("伤腿行走"):TEXT("行走");
    return Stance==2?TEXT("趴下"):Stance==1?TEXT("蹲伏"):TEXT("站立");
}

FString FClinicRecord::Flags(int Region)const
{
    if(!Parts.IsValidIndex(Region)||bUnknown)return TEXT("未知");
    const auto& Part=Parts[Region];
    int Light=0,Heavy=0;
    for(const auto& W:Part.Wounds)if(W.bBleeding){if(W.bHeavy)++Heavy;else ++Light;}
    FString Result;
    if(Part.bLost)Result=TEXT("× ");
    else if(Part.Health<=0.)Result=TEXT("0 ");
    auto Add=[&Result](const TCHAR* Letter,int N)
    {
        if(N>0)Result+=FString::Printf(TEXT("%s%d "),Letter,N);
    };
    Add(TEXT("H"),Heavy);Add(TEXT("B"),Light);
    if(!Part.bLost)Add(TEXT("F"),Part.Fracture);
    Add(TEXT("S"),Part.Swollen());
    if(Part.bLocked&&!Part.bLost)Result+=TEXT("锁 ");
    return Result.TrimEnd();
}

void FClinicRecord::Report(const FString& Note,bool Treatment)
{
    const FString Line=Clinic::Time(Clock)+TEXT("   ")+Note;
    Events.Insert(Line,0);
    if(Events.Num()>100)Events.Pop(EAllowShrinking::No);
    if(!Treatment)return;
    Treated.Insert(Line,0);
    if(Treated.Num()>100)Treated.Pop(EAllowShrinking::No);
}

FClinicRecord FClinicSim::Snapshot()const
{
    if(S.bDummy||RevealAt<0.||!S.Alive())return S;
    // Construct an allowlist so new fields cannot leak through a forgotten tooltip,
    // a remote spectator, an event string, or a future replication path.
    FClinicRecord Neutral;
    Neutral.bUnknown=true;
    Neutral.Parts.SetNum(Clinic::RegionCount);
    Neutral.Pads=S.Pads;
    Neutral.HP=-1.;
    Neutral.Adrenaline=S.Adrenaline;
    Neutral.bInspecting=S.bInspecting;
    Neutral.Inspection=S.Inspection;
    Neutral.bPaused=S.bPaused;
    Neutral.Clock=S.Clock;
    return Neutral;
}
