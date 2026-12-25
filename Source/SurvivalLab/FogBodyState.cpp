#include "FogRecord.h"

const TCHAR* FFogBodyState::Name(int32 Site)
{
    static const TCHAR* Names[]={TEXT("头部"),TEXT("胸部"),TEXT("腹部"),TEXT("左臂"),TEXT("右臂"),
        TEXT("左大腿"),TEXT("右大腿"),TEXT("左小腿"),TEXT("右小腿")};
    return Site>=0&&Site<Count?Names[Site]:TEXT("全身");
}

FString FFogBodyState::VisionHint()const
{
    const auto& S=Sim.S;
    if(!S.Ready()||!S.Alive()||S.Blur()+3.*S.Dazzle<=.035)return {};
    if(S.Dazzle>.01)return FString::Printf(TEXT("闪光  %d 秒"),FMath::CeilToInt32(S.Dazzle));
    if(S.Alcohol>0.)return FString::Printf(TEXT("饮剂影响视力  %d 秒"),FMath::CeilToInt32(S.Alcohol));
    if(Obscured())return TEXT("视野发虚");
    if(S.Dizziness>1.)return TEXT("眩晕中");
    return TEXT("清醒度低");
}

int32 FFogBodyState::Lost(int32 First,int32 Last)const
{
    int32 N=0;
    for(int32 I=First;I<=Last;++I)N+=Injuries[I].Disabled();
    return N;
}

void FFogBodyState::Bind(const FClinicTuning& Rules,int32 Seed,double Limit,bool Restore,double Now)
{
    static_assert(int(Count)==int(Clinic::RegionCount)&&int(ArmL)==int(Clinic::LeftArm)&&int(ShinR)==int(Clinic::RightCalf));
    if(!Restore||!Sim.S.Ready())
    {
        Sim.Start(Rules,false,Seed);
        auto& S=Sim.S;
        S.bRaid=true;S.bPaused=false;S.bAuto=false;S.Food=90.;
        S.Events.Reset();
    }
    // F6 retains the patient and its RNG, never the previous world's table pointer.
    Sim.Rules=&Rules;
    Sim.SwellingDelay=FMath::Clamp(Limit*.16,60.,90.);
    LastReal=Now;
    Project();
}

void FFogBodyState::ApplyDeparture(bool Meal,int32 CarryStress)
{
    auto& Patient=Sim.S;
    if(Meal)Patient.Food=Patient.Water=100.;
    Patient.Fear=FMath::Max(Patient.Fear,double(CarryStress));
    Project();
}

void FFogBodyState::Project()
{
    const auto& S=Sim.S;
    if(!S.Ready())return;
    Food=S.Food;Stress=S.Fear;
    Analgesia=S.Painkiller;Boost=S.Booster;Nausea=S.Alcohol;Smoke=S.Cigarette;
    for(int I=0;I<Count;++I)
    {
        const auto& P=S.Parts[I];
        auto& A=Injuries[I];
        A={};
        A.Harm=FMath::Clamp(int(FMath::RoundToInt(100.*(1.-P.Ratio()))),0,100);
        // Handling and treatment priority still use the full physiological loss.
        A.LocalHarm=P.Maximum>0.?FMath::Clamp(int(FMath::RoundToInt(
            100.*(P.Maximum-P.Health-P.SystemicLoss)/P.Maximum)),0,A.Harm):0;
        A.Pain=S.Pain(I);A.Breaks=P.Fracture;
        A.bDisabled=P.bLost||P.Health<=0.||P.Fracture>=2;
        A.Swelling=P.Swollen();
        A.Bleed=P.Rate()/60.;
        for(const auto& W:P.Wounds)
        {
            if(W.bBleeding){if(W.bHeavy)++A.Major;else ++A.Small;}
            if(W.bHeavy&&!W.bProtected&&!W.bRolled)A.Exposure+=1.f;
        }
    }
}

void FFogBodyState::Hit(int32 Site,int Damage,bool Through)
{
    auto& S=Sim.S;
    if(!S.Ready()||!S.Alive()||Site<0||Site>=Count)return;
    Sim.Incoming(false);
    if(Damage<=0)return;
    // The real plate, helmet and round have already been resolved in Impact().
    S.HP=Clinic::Limit(S.HP-Damage);
    S.Fear=Clinic::Limit(S.Fear+.9*Damage);
    S.Shock=Clinic::Limit(S.Shock+.6*Damage);
    S.Confusion=Clinic::Limit(S.Confusion+.32*Damage);
    if(Site==Head)S.Dizziness=Clinic::Limit(S.Dizziness+Damage);
    auto& Part=S.Parts[Site];
    const double Prior=Part.Maximum-Part.Health;
    Part.Lose(Damage);
    Part.Trauma=Clinic::Limit(Part.Trauma+1.65*Damage);
    if(Site>=ArmL)
    {
        if(Damage>=46)Part.Fracture=2;
        else if(Damage>=32||(Prior<34.&&Prior+Damage>=34.))Part.Fracture=FMath::Min(2,Part.Fracture+1);
    }
    if(Through)Sim.Wound(Site,Damage>=32);
    Sim.DeathCheck();
    Project();
}

// The region list and the short field readout use the same live state.
FString FFogBodyState::FInjury::StateText()const
{
    FString Text;
    auto Add=[&](const TCHAR* Label,int32 N=1)
    {
        if(!N)return;
        if(!Text.IsEmpty())Text+=TEXT("  ");
        Text+=Label;
        if(N>1)Text+=FString::Printf(TEXT("×%d"),N);
    };
    if(bDisabled)Add(TEXT("失能"));
    Add(TEXT("大出血"),Major);Add(TEXT("渗血"),Small);
    Add(TEXT("骨损"),Breaks);
    if(Exposure>0&&Swelling==0)Add(TEXT("待清理"));
    if(Swelling>0)Add(TEXT("肿胀"));
    if(Pain>=10)Add(TEXT("疼痛"));
    return Text.IsEmpty()?LocalHarm?TEXT("受损"):TEXT("正常"):Text;
}

int32 FFogBodyState::Danger(int32 Site)const
{
    if(Site<0||Site>=Count)return -1;
    const auto& A=Injuries[Site];
    return A.Major*2000+A.Small*400+A.Breaks*100+A.Harm+int(A.Pain*.3f+A.Exposure*.5f+A.Swelling*.25f);
}

float FFogBodyState::PainLevel()const
{
    float Total=0;
    for(const auto& A:Injuries)Total+=A.Pain;
    return FMath::Min(Total,100.f);
}
float FFogBodyState::StepCost()const
{
    float Scale=1.f+PainLevel()*.002f+(Food<25?.16f:0.f)+(Nausea>0?.2f:0.f);
    for(int I=ThighL;I<=ShinR;++I)
        Scale+=.18f*Injuries[I].Disabled()+.095f*Injuries[I].Breaks;
    return FMath::Min(2.4f,Scale);
}

void FFogBodyState::TickCondition(float Dt,float& Link,FRidgeCondition& Vitals)
{
    if(!Sim.S.Ready()||Dt<=0)return;
    auto& S=Sim.S;
    S.HP=Link;S.Water=Vitals.Hydration;
    Sim.Run(Dt);
    Link=S.bDead?0.f:float(S.HP);
    Vitals.Hydration=S.Water;
    Project();
}

int32 FFogBodyState::Treatment(int32 K,int32 Site,int32& Wound)const
{
    if(!FogStore::IsCare(K)||!Sim.S.Ready()||Site<0||Site>=Count)return INDEX_NONE;
    const auto& S=Sim.S;
    int Use=FogStore::Product(K).Use;
    Wound=INDEX_NONE;
    if(K==FogStore::Patch)
    {
        if(Injuries[Site].Major>0)Use=Clinic::ClampWrap;
        else if(Injuries[Site].Small>0)Use=Clinic::Bandage;
        else return INDEX_NONE;
    }
    if(!S.Match(Use,Site,Wound,true))return INDEX_NONE;
    if(Use==Clinic::Relief&&PainLevel()<1.f)return INDEX_NONE;
    if((Use==Clinic::Tobacco||Use==Clinic::Drink)&&S.Fear<1.&&
       (Use!=Clinic::Drink||PainLevel()<1.f))return INDEX_NONE;
    return S.Reject(Use,Site,Wound).IsEmpty()?Use:INDEX_NONE;
}

void FFogBodyState::Update(float Dt,float Stamina,float Speed,float Lift,float Single,float Effort,float Link,float HitAge)
{
    if(Dt<=0.f)return;
    const float Pace=FMath::Clamp(Speed/520.f,0.f,1.f);
    const float Spent=FMath::Clamp(1.f-Stamina*.01f,0.f,1.f);
    const float Injury=FMath::Clamp(1.f-Link*.01f,0.f,1.f);
    const float Load=FMath::Clamp(Lift,0.f,1.f);
    const float Arms=1.f+.4f*Lost(ArmL,ArmR)+.0025f*(Injuries[ArmL].Harm+Injuries[ArmR].Harm);
    const float Gain=(16.f-7.f*Spent-5.f*Pace)/Arms*(Smoke>0?.65f:1.f);
    const float HoldCost=(5.7f+PainLevel()*.025f+4.8f*Pace+5.9f*Single)*Effort*Arms;
    Hold=FMath::Clamp(Hold+Dt*FMath::Lerp(Gain,-HoldCost,Load),0.f,100.f);
    const float Shock=FMath::Clamp(1.f-HitAge/4.2f,0.f,1.f);
    // Ramp up sustained work, letting a single footstep pass. Resting fatigue
    // remains visible without a second full effort multiplier on the pack.
    const float Move=42.f*Pace*(.8f+.2f*Pace)*FMath::Min(Effort,1.35f);
    const float Drive=FMath::Clamp(Move+29.f*Spent*(.42f+.58f*Pace)+4.f*Load,0.f,91.f);
    EffortTime=Pace>.04f||Load>.1f?FMath::Min(1.f,EffortTime+Dt):0.f;
    const float Onset=FMath::Clamp((EffortTime-.28f)/.46f,0.f,1.f);
    const float Desired=FMath::Lerp(11.f*Spent,Drive,Onset);
    Workload=Desired+(Workload-Desired)*FMath::Exp(-Dt*(Desired>Workload?1.08f:.36f));
    // Shock bypasses the running ramp. Health, pain and the injury display
    // still come from the wound system, independently of recovery here.
    const float Target=FMath::Clamp(71.f+Workload+23.f*Injury+25.f*Shock+Stress*.1f+PainLevel()*.095f,54.f,180.f);
    const float Decay=Target>Beat?(Shock>0.f?1.35f:.90f):.26f;
    Beat+=FMath::Min((14.5f+24.f*Shock)*Dt,(Target-Beat)*(1.f-FMath::Exp(-Decay*Dt)));
    // Stylised pulse trace. Record each point once as time passes rather than
    // stretching older beats when the runner changes pace.
    Pending+=Dt*Rate;
    const int32 Steps=FMath::FloorToInt(Pending);
    Pending-=Steps;
    for(int J=0;J<Steps;++J)
    {
        Phase+=Beat/(60.f*Rate);
        Phase-=FMath::FloorToFloat(Phase);
        auto Pulse=[&](float Peak,float Spread){return FMath::Max(0.f,1.f-FMath::Abs(Phase-Peak)/Spread);};
        const float Y=.15f*Pulse(.14f,.073f)-.2f*Pulse(.32f,.041f)+Pulse(.376f,.046f)-
            .36f*Pulse(.44f,.049f)+.25f*Pulse(.70f,.125f);
        Strip[Cursor]=Y;
        Cursor=(Cursor+1)%Points;
        Recorded=FMath::Min(Points,Recorded+1);
    }
}
