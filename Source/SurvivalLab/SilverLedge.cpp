#include "RidgeCharacter.h"
#include "Components/CapsuleComponent.h"

namespace
{
    float EaseLedge(float A,float B,float T)
    {
        T=FMath::Clamp((T-A)/(B-A),0.f,1.f);
        return T*T*(3.f-2.f*T);
    }
    struct FLedgeKey{float At,Value;};
    // Shape-preserving cubic. Local extrema have flat tangents. A moving knee
    // does not come to rest at every intermediate knot.
    float LedgeCurve(float U,std::initializer_list<FLedgeKey> Keys)
    {
        auto Secant=[](const FLedgeKey* K){return (K[1].Value-K->Value)/(K[1].At-K->At);};
        auto Slope=[&](const FLedgeKey* K)
        {
            if(K==Keys.begin()||K+1==Keys.end())return 0.f;
            const float A=Secant(K-1),B=Secant(K);
            return A*B<=0?0.f:2*A*B/(A+B);
        };
        if(U<=Keys.begin()->At)return Keys.begin()->Value;
        for(const auto* K=Keys.begin();K+1!=Keys.end();++K)
        {
            if(U>K[1].At)continue;
            const float Span=K[1].At-K->At,T=(U-K->At)/Span;
            return FMath::Lerp(K->Value,K[1].Value,T*T*(3-2*T))+
                Span*T*(1-T)*((1-T)*Slope(K)-T*Slope(K+1));
        }
        return (Keys.end()-1)->Value;
    }
}
void ARidgeCharacter::ComputeLedgePose(FRidgePose& P)const
{
    auto& F=P.Ledge;
    F=FSilverLedge();
    if(!Transit.IsClimb())return;
    const auto& C=Transit;
    const auto In=(C.Destination-C.Lip).GetSafeNormal2D();
    const auto Feet=FootPoint();
    const float Half=GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2;
    const float H=C.Lip.Z-C.Start.Z+Half;
    const float D=(C.Destination-C.Lip)|In;
    const float Fall=C.Lip.Z-C.Destination.Z+Half;
    const float A=TransitAlpha();
    const float Range=(C.Lip-C.Start)|In;
    const float Plant=FMath::Clamp((Range-GetCapsuleComponent()->GetScaledCapsuleRadius()-3.f)*.002f+.043f,.035f,.16f);
    const float T=FMath::Clamp((A-Plant)/(1-Plant),0.f,1.f);
    const bool Quick=C.Kind==ERidgeAction::Vault;
    F.Weight=EaseLedge(0,Plant+.105f,A)*(1-EaseLedge(.885f,1,T));
    // The animation proxy refreshes this sample after movement. Compute the
    // released hand here as well as for the mesh and camera on the game thread.
    if(P.Single>0.f&&CanPointOnLedge())F.Point=EaseLedge(0.f,1.f,P.Single)*F.Weight;
    F.Align=FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw),float(In.Rotation().Yaw))*
        EaseLedge(0,Plant+.12f,A)*(1-EaseLedge(.77f,1,T));
    const FRotator Axis(0,GetActorRotation().Yaw+F.Align,0);
    F.Lip=Axis.UnrotateVector(C.Lip-Feet);
    F.Span=C.GripSpan;
    auto Sample=[&](std::initializer_list<FLedgeKey> Keys){return LedgeCurve(T,Keys);};
    const float LiftOff=99.2f-H;
    const float Front=C.bAirCatch?17.f:6.75f;
    const float Back=C.bAirCatch?13.f:6.75f;
    const float Down=FMath::Clamp(LiftOff-11.f,-63.f,17.f);
    if(!Quick)
    {
        // Rise, transfer weight over the leading boot, then step through.
        // Low ledges and catches near the jump apex start with the shoulders
        // well above the lip. Sink through the knees and hinge at the waist
        // before unweighting the feet, keeping both palms inside arm reach.
        const float Dip=FMath::Min(Down,10.f);
        const float Rise=FMath::Min(16.f,Dip+(H>122?34.f:14.f));
        const float X=Sample({{0,-37},{.155f,-43},{.32f,-41},{.45f,-30},{.54f,-19},{.67f,4},{.84f,D-6},{1,D}});
        const float Z=Sample({{0,LiftOff},{.145f,Dip},{.29f,Rise},{.40f,FMath::Max(Rise+7,13.f)},{.53f,41},{.68f,57},{.86f,88},{1,99.2f}});
        F.Hip=F.Lip+FVector(X,Sample({{0,0},{.22f,2},{.56f,-2},{.71f,-6},{.96f,0}}),Z);
        F.Bend=Sample({{0,0},{.13f,29},{.32f,50},{.47f,61},{.65f,53},{.85f,23},{1,0}});
        F.Bend+=11.f*EaseLedge(0,.16f,T)*(1-EaseLedge(.29f,.46f,T))*EaseLedge(100,68,H);
        F.Twist=Sample({{0,0},{.19f,3},{.49f,-10},{.70f,7},{1,0}});
        const float First=FMath::Min(19.f,D-2.f);
        F.Ankle[0]=F.Lip+FVector(
            Sample({{0,-37},{.16f,-39},{.31f,-55},{.415f,-50},{.51f,-30},{.63f,First},{.78f,First},{.93f,D-2},{1,D}}),
            -12.4f-3.8f*EaseLedge(.26f,.42f,T)*(1-EaseLedge(.49f,.64f,T)),
            Sample({{0,-H+Front},{.13f,-H+Front},{.29f,FMath::Min(Rise-56.f,-H+37.f)},{.40f,-46},{.49f,5},{.555f,18},{.635f,7},{.77f,7},{.844f,14},{.96f,6.75f}}));
        F.Ankle[1]=F.Lip+FVector(
            Sample({{0,-37},{.18f,-44},{.43f,-58},{.62f,-56},{.70f,-45},{.81f,-7},{.94f,D},{1,D}}),
            12.4f,Sample({{0,-H+Back},{.21f,-H+Back},{.34f,FMath::Max(-H+Back,Rise-80.f)},{.51f,-44},{.65f,-19},{.755f,14},{.83f,24},{.95f,6.75f}}));
        // Allow room for the raised knee shell. Keep the shin outside the
        // corner until it has cleared the lip, then align it with the foot.
        // Hands, the standing step, the capsule and the landing do not move.
        F.Knee[0]=Sample({{0,.2f},{.27f,.52f},{.405f,1.03f},{.486f,.82f},{.58f,.35f},{.72f,.19f},{1,.18f}});
        if(C.bAirCatch)
        {
            const float Retract=1.f-EaseLedge(.018f,.165f,T);
            F.Ankle[0].X-=7.5f*Retract;
            F.Hip.X-=3.f*Retract;
        }
        F.Knee[1]=Sample({{0,.2f},{.33f,.47f},{.58f,.34f},{.79f,.25f},{1,.17f}});
        F.Pitch[0]=Sample({{0,0},{.14f,0},{.285f,-28},{.46f,-16},{.55f,6},{.63f,0},{.77f,0},{.84f,-9},{.94f,0}});
        F.Pitch[1]=Sample({{0,0},{.22f,0},{.39f,-28},{.60f,-38},{.71f,-26},{.805f,-10},{.93f,0}});
    }
    else
    {
        // Pass the parapet in one motion. The landing boot crosses first.
        const float X=Sample({{0,-37},{.16f,-40},{.30f,-31},{.46f,3},{.62f,D*.61f},{.83f,D-8},{1,D}});
        const float Z=Sample({{0,LiftOff},{.142f,21},{.30f,36},{.482f,59},{.66f,67},{.82f,91-Fall*.8f},{.90f,83-Fall},{1,99.2f-Fall}});
        F.Hip=F.Lip+FVector(X,Sample({{0,0},{.18f,4},{.46f,-6},{.81f,2},{1,0}}),Z);
        F.Bend=Sample({{0,0},{.15f,55},{.31f,66},{.54f,44},{.79f,16},{.89f,28},{1,0}});
        F.Twist=Sample({{0,0},{.16f,4},{.40f,-17},{.68f,-8},{1,0}});
        F.Ankle[0]=F.Lip+FVector(Sample({{0,-37},{.17f,-44},{.255f,-33},{.356f,1},{.53f,D*.62f},{.76f,D+4},{.88f,D+4},{1,D}}),
            -12.4f-4*FMath::Sin(T*PI),Sample({{0,Front-H},{.091f,Front-H},{.215f,-10},{.32f,19},{.49f,25},{.73f,13},{.875f,7-Fall},{1,7-Fall}}));
        F.Ankle[1]=F.Lip+FVector(Sample({{0,-37},{.19f,-51},{.35f,-65},{.50f,-47},{.635f,D*.15f},{.8f,D-40},{.972f,D}}),
            13.f,Sample({{0,Back-H},{.17f,Back-H},{.34f,-26},{.465f,2},{.58f,25},{.78f,19},{.955f,7-Fall},{1,7-Fall}}));
        F.Knee[0]=.28f+.62f*EaseLedge(.055f,.17f,T)*(1-EaseLedge(.25f,.45f,T));
        F.Knee[1]=.23f+.38f*EaseLedge(.11f,.22f,T)*(1-EaseLedge(.5f,.63f,T));
        F.Pitch[0]=Sample({{0,0},{.12f,0},{.22f,-14},{.36f,8},{.61f,12},{.86f,0}});
        F.Pitch[1]=Sample({{0,0},{.17f,0},{.40f,-24},{.52f,-39},{.73f,-23},{.93f,0}});
    }
    // A broad knee-height platform is a step-up, not a vault. When the
    // approach is shallow the tucked boot must not sweep under the floor.
    if(!Quick&&H<78.f)
    {
        const float Tuck=EaseLedge(78.f,39.f,H)*EaseLedge(0,.125f,T)*(1-EaseLedge(.42f,.62f,T));
        for(int I=0;I<2;++I)
        {
            const float ToeDrop=FMath::Max(0.f,-FMath::Sin(FMath::DegreesToRadians(F.Pitch[I])))*17.f;
            F.Ankle[I].Z=FMath::Max(F.Ankle[I].Z,F.Lip.Z-H+6.75f+ToeDrop);
            F.Knee[I]+=Tuck*.74f;
            F.Ankle[I].X-=Tuck*(I?9.f:4.f);
        }
    }
    F.Grip[0]=Quick?0.f:EaseLedge(.016f,.17f,T)*(1-EaseLedge(.368f,.532f,T));
    F.Grip[1]=EaseLedge(Quick?.013f:.045f,Quick?.145f:.193f,T)*
        (1-EaseLedge(Quick?.237f:.389f,Quick?.419f:.567f,T));
}
