#include "ClinicSim.h"

FClinicWound* FClinicSim::Wound(int Region,bool Heavy,const FClinicContact* Contact)
{
    if(!S.Alive()||!S.Valid(Region))return nullptr;
    auto& W=S.Parts[Region].Wounds.AddDefaulted_GetRef();
    W.Id=NextWound++;W.Region=Region;W.bHeavy=Heavy;
    W.Contact=Contact?*Contact:FClinicContact();
    W.Contact.Region=Region;
    if(S.Selection==Region)S.WoundId=W.Id;
    StopStation(TEXT("新增出血"));
    return &W;
}

void FClinicSim::RecordImpact(FClinicContact Contact,bool Blocked,double Damage,double Pen)
{
    Contact.Ticket=NextMark++;
    Contact.Time=S.Clock;Contact.bBlocked=Blocked;
    Contact.Force=Damage+.5*Pen;
    LastHit=Contact;LastHitReal=RealNow;
    if(S.Marks.Num()>=20)S.Marks.RemoveAt(0);
    S.Marks.Add(Contact);
}

void FClinicSim::Bounce(int Forced)
{
    const bool Armed=Forced<0?S.bArmed:Forced>=2;
    S.Dizziness=FMath::Max(S.Dizziness,60.);
    S.bArmed=false;S.Overdrive=0.;
    if(Armed)
    {
        if(Forced==2||(Forced<0&&Roll()<.5))
        {
            S.Overdrive=90.;S.Painkiller=120.;S.Blackout=0.;
            Mental(0.);
            S.Report(TEXT("二次跳弹   清醒强化"));
        }
        else
        {
            S.Blackout=20.;S.bAim=false;
            S.Report(TEXT("二次跳弹   短时昏迷"));
        }
    }
    else
    {
        S.Fear=100.*Roll();S.Confusion=80.*Roll();
        S.Clarity=100.*Roll();S.Composure=30.*Roll();
        if(Forced==1||(Forced<0&&Roll()<.01)){S.bArmed=true;S.Painkiller=120.;}
        S.Report(S.bArmed?TEXT("稀有跳弹   连锁待发"):TEXT("头盔跳弹"));
    }
    S.bPaused=false;
}

FClinicHit FClinicSim::Impact(FClinicContact Contact,double Pen,double Damage,FClinicBag* Bag)
{
    using namespace Clinic;
    FClinicHit Out;
    const int I=Contact.Region,Surface=Contact.Surface;
    if(!S.bDummy||!S.Alive()||!S.Valid(I)||!Covers(I,Surface)||!FMath::IsFinite(Pen)||!FMath::IsFinite(Damage))return Out;
    Pen=FMath::Clamp(Pen,0.,50.);Damage=FMath::Clamp(Damage,1.,80.);
    const double Original=Pen;
    auto& Local=S.Parts[I];const double Before=Local.Health;
    Out.bValid=true;
    S.bPaused=false;
    bool Protected=false;
    auto Pass=[&](int Layer,double D)
    {
        if(Layer==Skin)return true;
        const int First=Layer>=Front&&Layer<=Front3?Front:Layer>=Rear&&Layer<=Rear3?Rear:Layer;
        const int Count=First==Front||First==Rear?3:1;
        for(int K=First;K<First+Count;++K)
        {
            auto& Pad=S.Pads[K];
            if(!Pad.Protects())continue;
            Protected=true;
            const bool Through=Pen>=10.*Pad.Tier;
            Pad.Current=FMath::Max(0.,Pad.Current-5.-.1*D);
            if(!Through)return false;
            Pen=FMath::Max(0.,Pen-5.*Pad.Tier);
        }
        return true;
    };
    if(Surface==Helmet&&S.Pads[Helmet].Protects()&&Roll()*100.<S.Ricochet)
    {
        S.Pads[Helmet].Current=FMath::Max(0.,S.Pads[Helmet].Current-4.);
        Out.bBlocked=Out.bBounce=true;
        Bounce();
    }
    else if(!Pass(Surface,Damage))
    {
        Out.bBlocked=true;
        const double N=FMath::Max(.5,.065*Damage);
        Local.Lose(N);
        Local.Trauma=FMath::Min(160.,Local.Trauma+.8*N);
        S.Shock=Limit(S.Shock+2.);
    }
    else
    {
        const double N=Protected?.78*Damage:Damage;
        Local.Lose(N);
        Local.Trauma=FMath::Min(160.,Local.Trauma+.45*N);
        S.Shock=Limit(S.Shock+5.);
        if(N>Before)
        {
            int Count=0;
            for(const auto& P:S.Parts)if(&P!=&Local&&!P.bLost&&P.Health>0.)++Count;
            if(Count>0)for(auto& P:S.Parts)
                if(&P!=&Local&&!P.bLost&&P.Health>0.)P.Lose((N-Before)/Count);
        }
        if(Before<=0.&&I>=LeftArm)
        {
            Wound(I,true,&Contact);
            Local.bLost=Local.bLocked=true;
            if(I==LeftThigh||I==RightThigh)
            {
                auto& Calf=S.Parts[I+2];
                Calf.bLost=Calf.bLocked=true;Calf.Health=0.;Calf.Wounds.Reset();
                if(S.Selection==I+2)S.WoundId=-1;
            }
        }
        if(!Local.bLost)
        {
            if(I!=Belly&&Roll()<FMath::Min(.85,.05+.009*Damage))
                Local.Fracture=FMath::Min(2,Local.Fracture+1);
            if(Roll()<FMath::Min(.72,.06+.012*Pen))Wound(I,true,&Contact);
            else if(Roll()<FMath::Min(.90,.32+.004*Damage))Wound(I,false,&Contact);
        }
        if(I==Head)
        {
            S.Overdrive=0.;S.Dizziness=FMath::Max(60.,S.Dizziness);
            S.Fear=Limit(S.Fear+20.);S.Confusion=Limit(S.Confusion+15.);S.Clarity=Limit(S.Clarity-15.);
        }
        if(S.bThrough&&((I==Chest&&Surface>=Front&&Surface<=Rear3)||Surface==AbdFront||Surface==AbdRear))
        {
            const bool Back=(Surface>=Rear&&Surface<=Rear3)||Surface==AbdRear;
            const bool Exit=Pass(Face(I,!Back),Damage*.5);
            S.Report(Exit?TEXT("对侧检验   穿过"):TEXT("对侧检验   截停"));
        }
    }
    Out.Residual=Pen;Out.Loss=Before-Local.Health;
    RecordImpact(Contact,Out.bBlocked,Damage,Original);
    const FString LayerName=Surface==Skin?TEXT("裸露"):Rules->Armor[Surface].Label;
    const TCHAR* Result=Out.bBounce?TEXT("跳弹"):Out.bBlocked?TEXT("截停"):TEXT("穿过");
    S.LastImpact=FString::Printf(TEXT("%s · %s · %s · 部位损失 %.1f"),*Rules->Regions[I].Label,*LayerName,Result,Out.Loss);
    // Keep the precise value and the position for each history entry, even after marks are cleared.
    S.Report(FString::Printf(TEXT("%s  %s  %s  −%.2f    (%.0f, %.0f, %.0f)"),*Rules->Regions[I].Label,*LayerName,
        Result,Out.Loss,Contact.World.X,Contact.World.Y,Contact.World.Z));
    DeathCheck(Bag);
    return Out;
}

void FClinicSim::DummyFrag(double Distance,bool Right,const FClinicContact& Contact,FClinicBag* Bag)
{
    if(!S.bDummy||!S.Alive()||Distance>4.35)return;
    const double U=Clinic::Sat(1.-Distance/4.35);
    const int N=Right?1:0;
    FClinicContact Touch=Contact;
    for(int I:{5+N,7+N,3+N,2,1})if(S.Valid(I)){Touch.Region=I;break;}
    Touch.Surface=Clinic::Skin;
    auto& P=S.Parts[Touch.Region];
    const int Local=FMath::RoundToInt(4.+19.*U);
    P.Lose(Local);P.Trauma=FMath::Min(100.,P.Trauma+10.+22.*U);
    Wound(Touch.Region,U>.5,&Touch);
    S.HP=U>.76?0.:Clinic::Limit(S.HP-FMath::RoundToInt(19.+100.*U));
    S.bPaused=false;
    RecordImpact(Touch,false,Local,0.);
    S.Report(TEXT("爆震   ")+Rules->Regions[Touch.Region].Label);
    DeathCheck(Bag);
}
