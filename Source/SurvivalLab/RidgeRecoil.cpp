#include "RidgeTypes.h"

void FRidgeRecoil::Tick(float Dt)
{
    if(Dt<=0.f)return;
    // The initial impact is fast. Returning the stock to the shoulder is
    // slower and slightly underdamped. Never overwrite mouse input.
    Muzzle.Tick(Dt,23.,37.);
    Shoulder.Tick(Dt,7.4,9.7);
    Climb.Tick(Dt,4.4,5.1);
    Stock*=FMath::Exp(-18.f*Dt);
    if(Stock<.00001f)Stock=0.f;
}

void FRidgeRecoil::Fire(float Vertical,float Horizontal,float Stability,float Support,float Side,float Interval,int32 Identity)
{
    if(Interval>.42f){Cycle=0;Walk=0.f;Burst=(Burst+1)%8191;}
    Identity+=Burst*13;
    ++Cycle;
    // Use a per-shooter sequence so a different burst never rerolls loot.
    // The first impulse, a short climbing burst, and sustained fire differ.
    const float Steady=FMath::Clamp(Stability*.01f,0.f,1.f);
    const float Link=Cycle==1?0.f:1.f-FMath::SmoothStep(.12f,.39f,Interval);
    const float Travel=Link*FMath::SmoothStep(1.f,7.f,float(Cycle));
    const float Jitter=FMath::Sin(Identity*.91f+Cycle*2.82f)*.58f+
        FMath::Sin(Identity*2.34f+Cycle*1.28f)*.42f;
    // The wrist turns with the last few impulses. A tap starts from rest.
    const float Bias=FMath::Cos(.62f*Cycle+Identity*.21f);
    Walk=FMath::Clamp(Walk*.72f*Link+.36f*Jitter+.25f*Bias,-1.f,1.f);
    const float Seat=Cycle==1?1.18f:1.f-.08f*Steady*Link;
    const float Power=Support*(1.f+.10f*Jitter);
    const float Up=Vertical*.0146f*Power;
    const float SideKick=Horizontal*.0187f*Power;
    const float Lateral=SideKick*(Jitter+.26f*Bias+.16f*Side);
    const float Twist=Side*Up*.22f+Lateral*.37f;
    Muzzle.Rate+=FVector(Up*Seat,Lateral,Twist)*68.;
    Shoulder.Rate+=FVector(Up,Lateral*.8,-Twist*.25)*(16.9-6.8*Steady);
    // Sustained fire builds a slower climb and correlated lateral drift.
    // The sight and eye share that motion, but only part of the fast kick.
    // A sustained burst loads the shoulder faster than it can recover.
    // Keep the horizontal walk restrained even when vertical travel grows.
    const float Drive=(Link+.46f*Travel)*(1.f-.46f*Steady);
    Climb.Rate+=FVector(Up*(9.15f-.95f*Travel),SideKick*(6.1f*Walk+Side),Twist*.65f)*Drive;
    Muzzle.Rate=Muzzle.Rate.GetClampedToMaxSize(500.);
    Shoulder.Rate=Shoulder.Rate.GetClampedToMaxSize(84.);
    Climb.Rate=Climb.Rate.GetClampedToMaxSize(26.);
    Stock=FMath::Min(1.42f,Stock+.32f+.49f*Seat*Up);
}
