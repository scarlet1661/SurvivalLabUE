#include "FogRecord.h"

const TCHAR* FFogBodyState::Name(int32 Site)
{
    static const TCHAR* Names[]={TEXT("头部"),TEXT("胸部"),TEXT("腹部"),TEXT("左臂"),TEXT("右臂"),
        TEXT("左大腿"),TEXT("右大腿"),TEXT("左小腿"),TEXT("右小腿")};
    return Site>=0&&Site<Count?Names[Site]:TEXT("全身");
}

int32 FFogBodyState::Lost(int32 First,int32 Last)const
{
    int32 N=0;
    for(int32 I=First;I<=Last;++I)N+=Injuries[I].Disabled();
    return N;
}

void FFogBodyState::Hit(int32 Site,int Damage,bool Through)
{
    if(Site<0||Site>=Count||Damage<=0)return;
    auto& A=Injuries[Site];
    const int Before=A.Harm;
    A.Harm=FMath::Min(100,A.Harm+Damage);
    A.Pain=FMath::Min(100.f,A.Pain+Damage*1.32f);
    Stress=FMath::Min(100.f,Stress+Damage*.87f);
    if(Site>=ArmL)
    {
        A.bDisabled|=A.Harm>=42;
        if((Before<34&&A.Harm>=34)||Damage>=34)A.Breaks=FMath::Min(A.Breaks+1,3);
    }
    if(Through||Damage>=16)
    {
        if(Damage>=32)A.Major=FMath::Min(A.Major+1,4);
        else A.Small=FMath::Min(A.Small+1,5);
        A.Recount();
        A.Exposure=FMath::Min(100.f,A.Exposure+9.f);
    }
    else A.Swelling=FMath::Min(100.f,A.Swelling+Damage*.86f);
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
    if(Exposure>=36)Add(TEXT("恶化"));
    if(Swelling>10)Add(TEXT("肿胀"));
    if(Pain>=10)Add(TEXT("疼痛"));
    return Text.IsEmpty()?Harm?TEXT("受损"):TEXT("正常"):Text;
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
    for(const auto& A:Injuries)Total+=A.Pain+.45f*A.Swelling+A.Breaks*10.f;
    return FMath::Min(Total,100.f)*(Analgesia>0?.16f:1.f);
}
float FFogBodyState::StepCost()const
{
    float Scale=1.f+PainLevel()*.002f+(Food<25?.16f:0.f)+(Nausea>0?.2f:0.f);
    for(int I=ThighL;I<=ShinR;++I)
        Scale+=.18f*Injuries[I].Disabled()+.095f*Injuries[I].Breaks;
    return FMath::Min(2.4f,Scale);
}

float FFogBodyState::TickCondition(float Dt,FRidgeCondition& Vitals)
{
    if(Dt<=0.f)return 0;
    auto Decay=[Dt](float& Value,float RatePerSecond=1.f)
    {
        Value=FMath::Max(0.f,Value-RatePerSecond*Dt);
    };
    Decay(Food,.087f);Decay(Stress,.065f);
    Decay(Analgesia);Decay(Guard);Decay(Smoke);Decay(Nausea);
    if(Boost>0)
    {
        Vitals.Stamina=FMath::Min(100.f,Vitals.Stamina+FMath::Min(Boost,Dt)*6.5f);
        Decay(Boost);
        if(Boost<=0)Nausea=18.f;
    }
    float Loss=0.f;
    for(auto& A:Injuries)
    {
        if(!A.Present())continue;
        Decay(A.Pain,.048f);Decay(A.Swelling,.024f);
        if(Guard>0)Decay(A.Exposure,.7f);
        else if(A.Bleed>0)A.Exposure=FMath::Min(100.f,A.Exposure+Dt*.32f);
        Loss+=A.Bleed+(A.Exposure>=36?.062f:0.f);
    }
    Drain+=FMath::Min(1.88f,Loss)*Dt;
    const float Amount=FMath::FloorToFloat(Drain+.000001f);
    Drain=Loss>0?FMath::Max(0.f,Drain-Amount):0.f;
    return Amount;
}

bool FFogBodyState::Accepts(int32 K,int32 Site,bool External)const
{
    using namespace FogStore;
    if(Site<0||Site>=Count)return false;
    const auto& A=Injuries[Site];
    if(External)return K==CareSpirit&&A.Exposure>0;
    switch(K)
    {
        case CareBrace:return A.Breaks>0;
        case CareGauze:return A.Small>0;
        case CareSeal:return A.Small>0||A.Major>0;
        case CareRelief:return PainLevel()>0&&Analgesia<=0;
        case CareRation:return Food<98;
        case CareTobacco:return Stress>5&&Smoke<=0;
        case CareSpirit:return Stress>5&&Nausea<=0;
        case CareAntibiotic:return A.Exposure>0&&Guard<=0;
        case CareTonic:return Boost<=0&&Nausea<=0;
        default:return false;
    }
}

void FFogBodyState::Treat(int32 Site,int32 K,bool External,float& Link,FRidgeCondition& Vitals)
{
    using namespace FogStore;
    auto& A=Injuries[Site];
    switch(K)
    {
        case Patch:
        {
            // A kit stabilises one selected site. No free reset of other regions or lost function.
            const int Room=FMath::Max(0,A.Harm-(A.bDisabled?42:0));
            const int Repair=FMath::Min(Room,26);
            const bool Alone=Danger(Site)==0;
            Link=FMath::Min(100.f,Link+(Alone?42:12+Repair));
            A.Harm-=Repair;
            A.Pain=FMath::Max(0.f,A.Pain-21);
            A.Swelling=FMath::Max(0.f,A.Swelling-20);
            if(A.Major)--A.Major;
            else if(A.Small)--A.Small;
            break;
        }
        case Water:Vitals.Hydration+=32;Vitals.Stamina+=40;break;
        case CareBrace:--A.Breaks;A.Pain=FMath::Max(0.f,A.Pain-16);break;
        case CareGauze:--A.Small;break;
        case CareSeal:if(A.Major)--A.Major;else --A.Small;break;
        case CareRelief:Analgesia=48;Vitals.Hydration-=8;break;
        case CareRation:Food=FMath::Min(100.f,Food+47);Vitals.Hydration-=4;Vitals.Stamina+=22;break;
        case CareTobacco:Stress=FMath::Max(0.f,Stress-27);Smoke=27;break;
        case CareSpirit:
            if(External)A.Exposure=0;
            else {Stress=FMath::Max(0.f,Stress-36);Vitals.Stamina-=15;Nausea=12;}
            break;
        case CareAntibiotic:Guard=65;A.Exposure=0;break;
        case CareTonic:Boost=26;Vitals.Stamina+=14;break;
        default:return;
    }
    A.Recount();
    Vitals.Hydration=FMath::Clamp(Vitals.Hydration,0.f,100.f);
    Vitals.Stamina=FMath::Clamp(Vitals.Stamina,0.f,100.f);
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
    const float Shock=FMath::Clamp(1.f-HitAge*.24f,0.f,1.f);
    const float Target=FMath::Clamp(71.f+43.f*Pace+36.f*Spent+23.f*Injury+24.f*Shock+Load*5.f+Stress*.1f+PainLevel()*.095f,54.f,180.f);
    const float Decay=Target>Beat?1.22f:.51f;
    Beat=Target+(Beat-Target)*FMath::Exp(-Decay*Dt);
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
