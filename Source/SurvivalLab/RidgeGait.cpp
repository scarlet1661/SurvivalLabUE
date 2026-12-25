#include "RidgeGait.h"
#include "RidgeTypes.h"

namespace RidgeGait
{
    namespace
    {
        constexpr int Samples=24;
        #include "RidgeGaitSamples.inl"
        #include "RidgeBootContact.inl"
        constexpr float Ankle=6.62f;
        float Smooth(float V){V=FMath::Clamp(V,0.f,1.f);return V*V*(3-2*V);}

        // Periodic cubic interpolation, performed on the motion descriptors
        // only. Planted world-space anchors are never interpolated.
        FMeasures Curve(const FMeasures (&Rows)[Samples],int I,float T)
        {
            const auto& A=Rows[(I+Samples-1)%Samples];
            const auto& B=Rows[I];
            const auto& C=Rows[(I+1)%Samples];
            const auto& D=Rows[(I+2)%Samples];
            auto At=[&](float FMeasures::* Member)
            {
                const float X=B.*Member,Y=C.*Member;
                return FMath::CubicInterp(X,.5f*(Y-A.*Member),Y,.5f*(D.*Member-X),T);
            };
            return {At(&FMeasures::Sway),At(&FMeasures::Height),At(&FMeasures::PelvisYaw),At(&FMeasures::HipBank),
                At(&FMeasures::ShoulderYaw),At(&FMeasures::ChestPitch),At(&FMeasures::Arm),At(&FMeasures::Forearm),
                At(&FMeasures::ElbowWide),At(&FMeasures::WristWide),At(&FMeasures::Bend),At(&FMeasures::Recovery),At(&FMeasures::Swing)};
        }
        FMeasures Mix(const FMeasures& A,const FMeasures& B,float K)
        {
            auto At=[&](float FMeasures::* M){return FMath::Lerp(A.*M,B.*M,K);};
            return {At(&FMeasures::Sway),At(&FMeasures::Height),At(&FMeasures::PelvisYaw),At(&FMeasures::HipBank),
                At(&FMeasures::ShoulderYaw),At(&FMeasures::ChestPitch),At(&FMeasures::Arm),At(&FMeasures::Forearm),
                At(&FMeasures::ElbowWide),At(&FMeasures::WristWide),At(&FMeasures::Bend),At(&FMeasures::Recovery),At(&FMeasures::Swing)};
        }

        float ContactPoint(const FRidgePose& P,float Duty)
        {
            // On an ascent the rear foot is below the hip. Move touchdown
            // up the slope before it takes weight, rather than dragging the
            // planted shoe uphill or forcing a late dip to reach it.
            const FVector Normal=P.TreadTilt.GetUpVector();
            const float Grade=FMath::Clamp(-float(Normal.X),-.085f,.195f);
            const float Advance=Grade*Smooth(P.Forward)*(1.f-.62f*P.Run);
            return Duty*(.413f+.008f*P.Run+.011f*P.Pace+Advance);
        }
    }

    FMeasures Sample(float Phase,float Run,float Pace)
    {
        const float Frame=(Phase-FMath::FloorToFloat(Phase))*Samples;
        const int I=FMath::Min(Samples-1,FMath::FloorToInt(Frame));
        const float T=Frame-I;
        if(Run<=.001f)return Curve(Walk,I,T);
        if(Pace>=.999f)return Curve(Dash,I,T);
        auto Mid=Curve(Jog,I,T);
        if(Run<.999f)Mid=Mix(Curve(Walk,I,T),Mid,Run);
        if(Pace>.001f)Mid=Mix(Mid,Curve(Dash,I,T),Pace);
        return Mid;
    }

    float StrideLength(const FRidgePose& P,float Speed,float Low)
    {
        // At the three control speeds: 122, 155 and 206 steps/min.
        const float Length=FMath::Lerp(148.f,232.f,P.Run)+88.f*P.Pace;
        const float Along=FMath::Lerp(Length,91.f,Low);
        // The lateral cycle is a lead step followed by a closing step.
        // At walking speed a full fore/aft stride would carry the hips
        // beyond the supporting boot before it could get out of the way.
        const float Shuffle=FMath::Lerp(86.f+39.f*P.Run+18.f*P.Pace,74.f,Low);
        return FMath::Lerp(Along,Shuffle,Smooth(FMath::Abs(P.Right)))*
            FMath::Clamp(.24f+.76f*Speed/150.f,.3f,1.f)*
            (1.f-.16f*FMath::Max(-P.Forward,0.f));
    }

    float Stance(const FRidgePose& P,float Low)
    {
        const float Along=FMath::Lerp(.551f-.254f*P.Run-.073f*P.Pace,.624f,Low);
        // Leave a short transfer of weight between the two supports at
        // walking speed. Flight belongs to a running shuffle only.
        const float Lateral=FMath::Lerp(.524f,.251f,P.Run)-.056f*P.Pace+.022f*Low;
        return FMath::Lerp(Along,Lateral,Smooth(FMath::Abs(P.Right)));
    }

    FVector Path(const FRidgePose& P,float Side,float Length,float Low,float Phase,float Duty,float T)
    {
        const float Sine=FMath::Max(0.f,FMath::Sin(PI*T));
        const float Swing=FMath::Pow(Sine,1.22f);
        const float Forward=Smooth(P.Forward)*(1.f-.85f*Low);
        float Progress=Smooth(T*1.085f);
        float Height=Swing*(10.f+13.f*P.Run+12.f*P.Pace)*(1.f-.58f*Low)*(1.f+.35f*FMath::Cos(PI*T));
        if(T>0.f&&Forward>.001f)
        {
            const auto M=Sample(Phase,P.Run,P.Pace);
            // Preserve forward speed through contact. During recovery the
            // heel folds towards the seat before the shin swings forward.
            const float U=FMath::Clamp(Phase+.01f*M.Swing-ContactPoint(P,Duty),0.f,1.f);
            const float Mid=Smooth(T/.21f)*Smooth((1.f-T)/.18f);
            Progress=FMath::Lerp(Progress,U,Forward*Mid);
            Height=FMath::Lerp(Height,FMath::Max(0.f,M.Recovery-.6f)*Smooth(T/.116f)*Smooth((1.f-T)/.19f),Forward);
        }
        const float Lead=FMath::Lerp(Duty,P.Support,Smooth((T-.16f)/.64f));
        const float Along=Length*(ContactPoint(P,Lead)-Phase+Progress);
        // Land the leading boot outside the travel of the pelvis during
        // support. Close the trailing foot to the near edge, never across
        // the planted one. During recovery, match ground speed at both ends.
        const float SideStep=FMath::Abs(P.Right);
        const float Across=Length*(Smooth(T)-Phase+Lead*.5f);
        const float Width=12.4f+Low*1.1f-(4.8f+2.3f*P.Run+.9f*P.Pace)*Forward+Swing*1.18f;
        // Longer double support should not widen the lateral footprint.
        const float Open=FMath::Lerp(.405f,.5f,P.Run);
        const float Lane=FMath::Lerp(Width,11.8f+Low+Open*Length*Lead*SideStep,Smooth(SideStep));
        FVector Local(P.Forward*Along+Side*Low*4.,Side*Lane+P.Right*Across,Ankle+Height*(1.f-.39f*SideStep));
        Local.Y=Side*FMath::Max(4.,Side*Local.Y);
        return Local;
    }

    // Tread points in the 06 bind pose, relative to the ankle in cm.
    static const FVector HeelPoint(-7.06,0.,-6.6),BallJoint(11.8,0.,2.35-6.6);
    double Clearance(float Pitch,float Bend)
    {
        const auto Shoe=FRotator(Pitch,0,0).Quaternion();
        const auto Forefoot=FRotator(Pitch+Bend,0,0).Quaternion();
        const double H=Shoe.RotateVector(HeelPoint).Z;
        const double Joint=Shoe.RotateVector(BallJoint).Z;
        // The foremost tread rises onto the toe box. At the end of a
        // knee drop it is the rounded seam, not the old square corner,
        // that supports the boot. Keep the flat pivot for normal gait.
        const float Toe=Smooth((-Pitch-Bend-22.f)/30.f);
        const double Tip=Joint+Forefoot.RotateVector(FVector(7.2-1.16*Toe,0,-2.35+.94*Toe)).Z;
        const double Pad=Joint+Forefoot.RotateVector(FVector(0,0,-2.35)).Z;
        return .02-FMath::Min3(H,Pad,Tip);
    }

    // Crawl and kneel can load the outside edge and the top of the boot.
    // Project the actual articulated sole along the floor normal. Each point
    // stores its neutral position and the two toe-weighted offsets about the
    // ball joint, so a partly bent boot touches without a height correction.
    double BootSupport(const FQuat& Shoe,float Bend,bool Left)
    {
        const FVector N=Shoe.UnrotateVector(FVector::UpVector);
        const FVector Delta=FRotator(Bend,0,0).Quaternion().UnrotateVector(N)-N;
        const double Y=Left?N.Y:-N.Y;
        double Bottom=TNumericLimits<double>::Max();
        for(const auto& P:TreadSamples)
            Bottom=FMath::Min(Bottom,P[0]*N.X+P[1]*Y+P[2]*N.Z+P[3]*Delta.X+P[4]*Delta.Z);
        // The two trouser hems have different folds. Keep the original
        // contour on each side when a leg rolls completely onto its edge.
        auto Hem=[&](const auto& SamplesForLeg)
        {
            for(const auto& P:SamplesForLeg)
                Bottom=FMath::Min(Bottom,P[0]*N.X+P[1]*Y+P[2]*N.Z);
        };
        if(Left)Hem(HemSamplesL);else Hem(HemSamplesR);
        return .065-Bottom;
    }

    // Height under the articulated shoe on a discontinuous surface. The
    // horizontal support of the folded toe changes with the toe hinge too.
    double StairSole(const FRidgeSteps& S,const FVector& At,const FQuat& Shoe,float Bend,bool Left,const FQuat* Shin)
    {
        const FVector V=Shoe.UnrotateVector(FVector::UpVector);
        const FVector D=Shoe.UnrotateVector(S.Down);
        const double X=S.U(At);
        const auto Hinge=FRotator(Bend,0,0).Quaternion();
        const FVector DV=Hinge.UnrotateVector(V)-V,DD=Hinge.UnrotateVector(D)-D;
        // A flat support function misses the contact where an edge of
        // the tread runs into the vertical face of a riser. Project the
        // contact hull onto the run, then clip it to the higher tread.
        FVector2D CrossSection[UE_ARRAY_COUNT(TreadSamples)+UE_ARRAY_COUNT(HemSamplesL)+UE_ARRAY_COUNT(HemSamplesR)];
        int N=0;
        double First=1.e6;
        auto Sample=[&](double Along,double Height)
        {
            CrossSection[N++]={Along,Height};
            First=FMath::Min(First,Along);
        };
        for(const auto& T:TreadSamples)
        {
            const FVector Pt(T[0],Left?T[1]:-T[1],T[2]);
            Sample(X+(Pt|D)+T[3]*DD.X+T[4]*DD.Z,(Pt|V)+T[3]*DV.X+T[4]*DV.Z);
        }
        // The two trouser hems rotate with the calf, independently of the toe.
        if(Shin)
        {
            const FVector Up=Shin->UnrotateVector(FVector::UpVector);
            const FVector Run=Shin->UnrotateVector(S.Down);
            auto Hem=[&](const auto& Points)
            {
                for(const auto& T:Points)
                {
                    const FVector Pt(T[0],T[1],T[2]);
                    // Allow for the folded fabric between calf samples at
                    // a sharp corner, without raising a shoe on flat ground.
                    Sample(X+(Pt|Run)-.32,Pt|Up);
                }
            };
            if(Left)Hem(HemSamplesL);else Hem(HemSamplesR);
        }
        // The boot spans less than one tread. Find the lowest point on
        // each side, then the lower hull segment crossing the nosing.
        const double Cut=FMath::Max(0.,S.Depth*(FMath::FloorToDouble(First/S.Depth)+1.));
        FVector2D A(First,1.e6),B(Cut,1.e6);
        for(int J=0;J<N;++J)
        {
            const FVector2D& Q=CrossSection[J];
            auto& Side=Q.X<Cut?A:B;
            if(Q.Y<Side.Y)Side=Q;
        }
        const double Lower=FMath::Min(A.Y,B.Y);
        const double Top=S.Level(First);
        if(A.Y<=B.Y||Cut>=S.Extent)return Top-Lower+.12;
        for(int Pass=0;Pass<10;++Pass)
        {
            const double Slope=(B.Y-A.Y)/(B.X-A.X);
            const double Edge=A.Y+(Cut-A.X)*Slope;
            FVector2D Peak(Cut,Edge);
            double Error=.001;
            for(int J=0;J<N;++J)
            {
                const auto& Q=CrossSection[J];
                const double Diff=Edge+(Q.X-Cut)*Slope-Q.Y;
                if(Diff>Error){Error=Diff;Peak=Q;}
            }
            if(Error<=.001)break;
            if(Peak.X<Cut)A=Peak;else B=Peak;
        }
        const double Touch=A.Y+(Cut-A.X)*(B.Y-A.Y)/(B.X-A.X);
        // Leave two extra millimetres at sharp edges for lug relief.
        return Top-FMath::Min(Touch,Lower+S.Rise)+.34;
    }

    // Rotate about the planted rear tread, then the ball, not the ankle.
    // The moving ankle is only a pose target. Ground anchors, movement,
    // step audio and collision still use the unrolled world point.
    static FVector RollOffset(float Flex,float Yaw)
    {
        const FVector Pivot=Flex>0.f?HeelPoint:BallJoint;
        const auto Pitch=FRotator(Flex,0,0).Quaternion();
        return FRotator(0.,Yaw,0.).RotateVector(Pivot-Pitch.RotateVector(Pivot));
    }

    void Settle(FRidgePose& P,int I,float Pitch)
    {
        P.Ankle[I]+=RollOffset(Pitch,P.FootYaw[I]);
        P.FootPitch[I]=Pitch;
        P.BallPitch[I]=FMath::Clamp(-Pitch,0.f,37.f);
    }

    void Roll(FRidgePose& P,int I,float Phase,float Duty,float Low,float Blend)
    {
        P.BallPitch[I]=0;
        if(Blend<=.001f)return;
        const float T=FMath::Max(0.f,(Phase-Duty)/(1.f-Duty));
        const float Q=FMath::Clamp(Phase/FMath::Max(.01f,Duty),0.f,1.f);
        const float Advance=Smooth(P.Forward);
        const float Heel=(14.f-P.Run*7.f)*(1.f-Smooth(Q/.22f));
        const float Push=(34.f-6.f*P.Run)*Smooth((Q-.58f)/.42f);
        const float Fold=Smooth(T/.193f);
        const float Touch=Smooth((T-.79f)/.21f);
        const float Moving=FMath::Lerp(-34.f+6.f*P.Run,FMath::Clamp(Sample(Phase,P.Run,P.Pace).Bend*.77f,-63.f,18.f),Fold);
        const float ForwardPitch=T>0.f?FMath::Lerp(Moving,14.f-P.Run*7.f,Touch):Heel-Push;
        const float Other=-9.f*FMath::Sin(T*PI*2.f)*FMath::Sin(T*PI);
        const float Flex=FMath::Lerp(Other,ForwardPitch,Advance)*Blend*(1-.65f*Low);
        const float Ball=FMath::Clamp(-Flex,0.f,37.f)*(1.f-Fold+Touch);
        const float Ground=(1.f-Fold)+Touch;
        // The 06 shoe bends 2.35 cm above the tread, not at floor height.
        // Both parts share the ball pivot, including during toe release.
        auto& Point=P.Ankle[I];
        Point+=RollOffset(Flex,P.FootYaw[I])*Ground;
        if(T>0.f)Point.Z=FMath::Max(Point.Z,Clearance(Flex,Ball));
        P.FootPitch[I]=Flex;
        P.BallPitch[I]=Ball;
    }

    void FlexCrouch(FRidgePose& P,int I,float Low)
    {
        // In a stationary crouch the front boot is flat while the
        // trailing heel is free. A moving foot rolls through its own
        // contact. Never accumulate the pivot in the footprint record.
        if(Low<.001f)return;
        auto& At=P.Ankle[I];
        const float X=float(At.X);
        const float Support=34.f*Smooth((8.f-X)/24.f);
        const float Step=13.f+37.f*Smooth((15.f-X)/40.f);
        const float Before=P.FootPitch[I];
        const float Drop=FMath::Lerp(Support,Step,Smooth(P.Stride));
        const float Pitch=FMath::Lerp(Before,FMath::Min(Before,-Drop),Low);
        if(Pitch>=Before)return;
        const float Bend=FMath::Clamp(P.BallPitch[I]+Before-Pitch,0.f,47.f);
        const double Rise=Clearance(Pitch,Bend)-Clearance(Before,P.BallPitch[I]);
        const auto Pivot=[&](float Angle){return FRotator(Angle,0,0).RotateVector(BallJoint);};
        const auto Offset=FRotator(0.,P.FootYaw[I]+(I?8.5:-8.5),0.).RotateVector(Pivot(Before)-Pivot(Pitch));
        At+=FVector(Offset.X,Offset.Y,Rise);
        P.FootPitch[I]=Pitch;
        P.BallPitch[I]=Bend;
    }

    void WalkDeck(FRidgePose& P,double Distance,float Length)
    {
        P.Stride=1.f;
        P.Phase=FMath::Frac(float(Distance/Length));
        P.Support=Stance(P,0.f);
        for(int I=0;I<2;++I)
        {
            const float Phase=FMath::Frac(P.Phase+(I?0.f:.5f));
            const float T=FMath::Max(0.f,(Phase-P.Support)/(1.f-P.Support));
            P.Ankle[I]=Path(P,I?1.f:-1.f,Length,0.f,Phase,P.Support,T);
            P.FootYaw[I]=0.f;P.FootPitch[I]=0.f;
            Roll(P,I,Phase,P.Support,0.f,1.f);
        }
    }
}
