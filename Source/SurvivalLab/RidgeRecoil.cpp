#include "RidgeTypes.h"

void FRidgeRecoil::Tick(float Dt)
{
    if(Dt<=0.f)return;
    // The initial impact is fast. Returning the stock to the shoulder is
    // slower and slightly underdamped. Never overwrite mouse input.
    Muzzle.Tick(Dt,21.,33.);
    Shoulder.Tick(Dt,6.6,6.9);
    Stock*=FMath::Exp(-18.f*Dt);
    if(Stock<.00001f)Stock=0.f;
}

void FRidgeRecoil::Fire(float Vertical,float Horizontal,float Stability,float Support,float Side,float Interval,int32 Identity)
{
    if(Interval>.42f){Cycle=0;Burst=(Burst+1)%8191;}
    Identity+=Burst*13;
    ++Cycle;
    // Use a per-shooter sequence so a different burst never rerolls loot.
    // The first impulse, a short climbing burst, and sustained fire differ.
    const float Travel=FMath::Clamp((Cycle-1)*.16f,0.f,1.f);
    const float Jitter=FMath::Sin(Identity*.91f+Cycle*2.82f)*.58f+
        FMath::Sin(Identity*2.34f+Cycle*1.28f)*.42f;
    const float Bias=FMath::Cos(.62f*Cycle+Identity*.21f);
    const float Power=Support*(1.f+.32f*Travel)*(1.f+.07f*Jitter);
    const float Up=Vertical*.012f*Power;
    const float Lateral=Horizontal*.016f*Power*(Jitter+.52f*Bias+.21f*Side);
    const float Twist=Side*Up*.18f+Lateral*.29f;
    const float Steadiness=FMath::Clamp(Stability*.01f,0.f,1.f);
    const FVector Shot(Up,Lateral,Twist);
    Muzzle.Rate+=Shot*60.;
    Shoulder.Rate+=Shot*(14.6f-6.6f*Steadiness+Travel*3.f);
    // Only human-scale displacement is shown on the weapon. Saturation
    // prevents long bursts from rotating a wrist behind the shoulder.
    Muzzle.Rate=Muzzle.Rate.GetClampedToMaxSize(388.);
    Shoulder.Rate=Shoulder.Rate.GetClampedToMaxSize(75.);
    Stock=FMath::Min(1.42f,Stock+.36f+.48f*Up);
}
