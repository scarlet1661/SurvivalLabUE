#include "FogInjuryView.h"
#include "FogRun.h"
#include "FogInk.h"

FFogInjuryView FFogInjuryView::Read(const FFogRunner& Who,float Time)
{
    FFogInjuryView View;
    const auto& Body=Who.Condition;
    const auto& State=Body.Sim.S;
    if(!State.Ready()||!State.Alive())return View;

    const float Age=Time-Who.LastHit;
    if(Age>=0.f&&Age<.78f)
    {
        const float Hit=FMath::SmoothStep(0.f,35.f,float(Who.LastDamage));
        View.Impact=(1.f-FMath::SmoothStep(.04f,.78f,Age))*(.18f+.82f*Hit);
    }
    const float Weak=1.f-FMath::SmoothStep(9.f,88.f,Who.Link);
    const float Faint=1.f-FMath::SmoothStep(15.f,85.f,float(State.Awareness));
    const float Stun=FMath::SmoothStep(3.f,65.f,float(State.Shock));
    const float Dizzy=FMath::SmoothStep(2.f,66.f,float(State.Dizziness));
    // Use the simulated oxygen supply (blood loss and chest condition).
    // An unknown reading has a zero sentinel, not a hypoxic patient.
    const float LowSupply=State.bUnknown?0.f:1.f-FMath::SmoothStep(28.f,74.f,float(State.Oxygen()));
    View.Strain=FMath::Min(1.f,.75f*Weak+.55f*Faint+.26f*Stun+.20f*Dizzy+.22f*LowSupply);
    double Bleeding=0.;
    for(const auto& Site:State.Parts)Bleeding+=Site.Rate();
    View.Flow=FMath::Sqrt(FMath::Clamp(float(Bleeding/140.),0.f,1.f));
    // One gentle swell on the falling side of the existing ECG, including
    // the real exertion delay. No camera shake or independent flash clock.
    View.Pulse=.5f+.5f*FMath::Cos((Body.Phase-.46f)*2.f*PI);
    return View;
}

FFogInjuryView FFogInjuryView::Local(const AFogRun* Match)
{
    if(!Match||!Match->bReady||Match->Sighting())return {};
    const auto& State=Match->R();
    if(State.bEnded||State.Runners.IsEmpty())return {};
    return Read(Match->Player(),State.Elapsed);
}

float FFogInjuryView::Edge(bool InMenu)const
{
    const float Hit=Impact*.41f;
    // Keep corners steady while reading, including the quick-care wheel.
    if(InMenu)return FMath::Min(.23f,Hit*.48f+Strain*.13f+Flow*.062f);
    const float Ongoing=Strain*.21f+Flow*(.095f+.038f*Pulse);
    return FMath::Min(.54f,Hit+Ongoing);
}

void FFogInjuryView::Draw(ARidgeHUD& HUD,UCanvas& Screen,bool InMenu)const
{
    const float Alpha=Edge(InMenu);
    if(Alpha<.002f||Screen.SizeX<=0||Screen.SizeY<=0)return;
    // Four bands fan from a clear ellipse to the exact screen corners. The
    // full-screen colour stays neutral. Only peripheral pixels receive tint.
    const float Warmth=FMath::Min(1.f,Impact+.58f*Flow);
    const FLinearColor Base=FMath::Lerp(FLinearColor(.011f,.014f,.016f),FLinearColor(.305f,.037f,.016f),Warmth);
    const FVector2D Middle(Screen.SizeX*.5,Screen.SizeY*.5);
    const double Open=InMenu?.87:.63-.13*Strain;
    FogInk::FFieldInk Ink(HUD,Screen);
    constexpr int Segments=56;
    FVector2D Previous[5];
    for(int I=0;I<=Segments;++I)
    {
        const double Angle=2.*PI*I/Segments;
        const FVector2D Axis(FMath::Cos(Angle),FMath::Sin(Angle));
        const FVector2D Inside=Axis*Open,Outside=Axis/FMath::Max(FMath::Abs(Axis.X),FMath::Abs(Axis.Y));
        FVector2D Band[5];
        for(int J=0;J<=4;++J)
        {
            const double U=J*.25;
            Band[J]=Middle+Middle*FMath::Lerp(Inside,Outside,U);
            if(I==0||J==0)continue;
            const float Near=float(U-.25),Far=float(U);
            Ink.Quad(Previous[J-1],Band[J-1],Band[J],Previous[J],
                FogStyle::Opacity(Base,Alpha*Near*Near),FogStyle::Opacity(Base,Alpha*Far*Far));
        }
        for(int J=0;J<=4;++J)Previous[J]=Band[J];
    }
    Ink.Render();
}
