#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogBasin.h"
#include "FogPoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

namespace
{
    constexpr float AnkleHeight=6.62f;
    // Finish the horizontal reach before heel strike. The final tenth of
    // swing is for lowering the heel, even when a frame straddles contact.
    constexpr float SwingAdvance=1.105f;
    float Soft(float T){T=FMath::Clamp(T,0.f,1.f);return T*T*(3.f-2.f*T);}
    float StrideLength(const FRidgePose& P,float Speed,float Low)
    {
        const float Adduction=Soft(FMath::Abs(P.Right));
        const float Cadence=FMath::Lerp(112.f,172.f,P.Run)+94.f*P.Pace;
        const float Ratio=FMath::Clamp(.28f+.72f*Speed/145.f,.32f,1.f);
        return FMath::Lerp(Cadence,84.f,Low)*Ratio*(1-.28f*Adduction);
    }
    FVector FootPath(const FRidgePose& P,float Side,float Length,float Low,float Phase,float Duty,float T,float& Swing)
    {
        const float Sine=FMath::Sin(PI*T);
        Swing=FMath::Pow(FMath::Max(0.f,Sine),1.42f);
        const float Height=(11.2f+12.8f*P.Run+12.4f*P.Pace)*(1-.56f*Low);
        const float Lift=Swing*Height*(1.04f+.4f*FMath::Cos(PI*T));
        const float Lead=FMath::Lerp(Duty,P.Support,Soft((T-.18f)/.62f));
        const float Along=Length*(Lead*(.46f-.04f*P.Pace)-Phase+Soft((T-.068f*Sine*P.Run)*SwingAdvance));
        const float SideShift=Side*(12.4f+Low*1.1f-5.f*P.Run-1.15f*P.Pace+Swing*1.1f);
        FVector Local(P.Forward*Along+Side*Low*4,SideShift+P.Right*Along,AnkleHeight+Lift);
        // Lead with the outside foot on a lateral step, keep the knees separated.
        Local.Y=Side*FMath::Max(4.,Side*Local.Y);
        return Local;
    }
}

namespace
{
    enum class ETread:uint8 {Hard,Gravel,Plank,Plate};
    struct FStepArea
    {
        int16 X,Y,Z,HalfX,HalfY,Yaw;
        ETread Kind;
        bool Contains(FVector P)const
        {
            if(FMath::Abs(P.Z-Z)>3.)return false;
            FVector D=P-FVector(X,Y,Z);
            if(Yaw)D=FRotator(0,Yaw,0).UnrotateVector(D);
            return FMath::Abs(D.X)<=HalfX&&FMath::Abs(D.Y)<=HalfY;
        }
    };
    // Maps use simple invisible colliders. These contact areas are baked by
    // the same authoring pass as the visible top panels, grates and scree.
    constexpr FStepArea NorthSteps[]={
#include "Tread_transfer.inl"
    };
    constexpr FStepArea BasinSteps[]={
#include "Tread_basin.inl"
    };
    constexpr FStepArea YardSteps[]={
#include "Tread_yard.inl"
    };
    ETread GroundTread(const FString& Level,FVector P)
    {
        TConstArrayView<FStepArea> Areas;
        switch(Fog::FieldId(Level))
        {
        case 0: Areas=NorthSteps;break;
        case 1: Areas=BasinSteps;break;
        default:
            if(!Level.EndsWith(TEXT("Ridge06")))return ETread::Hard;
            Areas=YardSteps;
        }
        for(const auto& Area:Areas)if(Area.Contains(P))return Area.Kind;
        return ETread::Hard;
    }
}

FName ARidgeCharacter::StepSound(FVector Floor,int32 Index,const AActor* Support)const
{
    // Stock boxes are movable. Their blockers also exist before the first
    // grab, so classify the unrotated shell, not the starting coordinates.
    const auto* Obstacle=Cast<ARidgeBarrier>(Support);
    const ETread Tread=Support&&(Support->ActorHasTag(TEXT("TreadPlate"))||
        (Obstacle&&Obstacle->HalfSize.Equals(AFogPoint::CaseHalf(),.1)))?
        ETread::Plate:GroundTread(GetWorld()->GetMapName(),Floor);
    static const FName Clips[][4]={
        {TEXT("sole0"),TEXT("sole1"),TEXT("sole2"),TEXT("sole3")},
        {TEXT("gravel0"),TEXT("gravel1"),TEXT("gravel2"),TEXT("gravel3")},
        {TEXT("plank0"),TEXT("plank1"),TEXT("plank2"),TEXT("plank3")},
        {TEXT("plate0"),TEXT("plate1"),TEXT("plate2"),TEXT("plate3")}
    };
    return Clips[uint8(Tread)][Index&3];
}

void ARidgeCharacter::Footfall(bool bShuffle,FVector Floor,const AActor* Support)
{
    const float Now=Clock();
    if(bMannequin||Now-LastStep<.125f||Now-LastLand<.117f)return;
    LastStep=Now;
    ++Sole;
    const bool Crawl=Stance==ERidgeStance::Prone;
    if(!Crawl)
    {
        const float Force=bShuffle?.068f:.09f+.1f*Pose.Stride+.074f*Pose.Pace;
        const float Water=Floor.Z>3.?0.f:FMath::Clamp(WadeDrag/.44f,0.f,1.f);
        Cue(StepSound(Floor,Sole,Support),Force*(1-.56f*Water),.944f+.024f*(Sole%5));
        if(Water>.025f)
            Cue(FName(*FString::Printf(TEXT("wade%d"),Sole%4)),Force*.92f*Water,1.03f-.026f*(Sole%5));
    }
    Cue(FName(*FString::Printf(TEXT("fold%d"),(Sole+1)%4)),Crawl?.11f:bShuffle?.023f:.045f,.96f+.017f*(Sole%4));
}

// Resolve contacts in world space on the game thread. Animation workers only see
// the two local ankle goals; neither visual support nor foot IK moves the capsule.
void ARidgeCharacter::UpdateFootwork(float Dt,const FVector& Delta,bool bMoving,bool bGround)
{
    auto& P=Pose;
    const FVector Base=FootPoint();
    const float Yaw=GetActorRotation().Yaw;
    const FQuat Facing=FRotator(0,Yaw,0).Quaternion();
    const float Speed=GetVelocity().Size2D();
    const float Distance=Delta.Size2D();
    const float PrevSpeed=LastSpeed;
    LastSpeed=Speed;
    const float Effort=bMoving?FMath::Clamp((Speed-PrevSpeed)/FMath::Max(Dt,1.f/180)/1000.f,-1.f,1.f):0.f;
    P.Impulse=FMath::FInterpTo(P.Impulse,Effort,Dt,10.f);
    const FVector Current=GetVelocity().GetSafeNormal2D()*Speed;
    const FVector DeltaSpeed=Facing.UnrotateVector(Current-PrevGroundVelocity);
    const bool bRestart=bMoving&&(PrevSpeed<5||(Current|PrevGroundVelocity)<0.);
    PrevGroundVelocity=Current;
    const float Load=bGround&&!Transit.IsBusy()&&Distance<65?1.f/FMath::Max(1.f,850.f*Dt):0.f;
    const float Absorb=1.f-FMath::Exp(-11.f*Dt);
    P.SideLoad=FMath::Lerp(P.SideLoad,FMath::Clamp(float(DeltaSpeed.Y)*Load,-1.f,1.f),Absorb);
    P.ForwardLoad=FMath::Lerp(P.ForwardLoad,FMath::Clamp(float(DeltaSpeed.X)*Load,-1.f,1.f),Absorb);
    P.Run=FMath::FInterpTo(P.Run,Soft((Speed-135.f)/155.f),Dt,13.f);
    P.Pace=FMath::FInterpTo(P.Pace,Soft((Speed-298.f)/246.f),Dt,12.f);
    P.Arc=FMath::FInterpTo(P.Arc,FMath::Clamp(float(GetVelocity().Z)/320.f,-1.f,1.f),Dt,17.f);
    const float Low=Soft(P.Crouch);
    const float Length=StrideLength(P,Speed,Low);
    P.Support=FMath::Lerp(.6f-.188f*P.Run-.114f*P.Pace,.624f,Low);
    const bool Crawl=Stance==ERidgeStance::Prone;
    if(bRestart)
    {
        P.Phase=NextSupport==1?.221f:.721f;
        // A reversal passes through zero with a boot still in the air. Join the
        // new stride where that boot already is, so it finishes its own swing
        // and the planted partner keeps the weight.
        int Free=INDEX_NONE;
        if(!Crawl)for(int I=0;I<2;++I)
            if(!Contact[I].bPlanted&&(Free<0||Contact[I].World.Z<Contact[Free].World.Z))Free=I;
        double Best=1.e9;
        for(int N=2;Free>=0&&N<=8;++N)
        {
            const float T=.1f*N,Phase=P.Support+T*(1-P.Support);
            float Swing;
            const FVector Goal=Base+Facing.RotateVector(FootPath(P,Free?1.f:-1.f,Length,Low,Phase,P.Support,T,Swing));
            const double Gap=FVector::DistSquared2D(Goal,Contact[Free].World);
            if(Gap<Best){Best=Gap;P.Phase=FMath::Frac(Phase+(Free?0.f:.5f));}
        }
    }
    const float Old=P.Phase;
    if(bMoving)P.Phase=FMath::Frac(P.Phase+Distance/(Crawl?54.f:Length));
    if(bMoving&&Crawl&&((Old<.5f&&P.Phase>=.5f)||Old>P.Phase))Footfall(false,Base);

    const bool Reset=bInitialPose||Distance>65||FMath::Abs(Delta.Z)>43;
    bInitialPose=false;
    const bool Regular=bGround&&!Transit.IsBusy()&&!Crawl&&P.Prone<.5f;
    FVector Targets[2];
    float Needs[2]{};
    bool InStep=false;
    for(int I=0;I<2;++I)
    {
        const float Side=I?1.f:-1.f;
        auto& C=Contact[I];
        const float Open=FMath::Max(0.f,Reach*Side);
        // Keep the support boot underneath the knee through a stance change.
        // The crouched rest offset alone must not trigger another shuffle.
        Targets[I]=Base+Facing.RotateVector(FVector(Side*Low*4+7.5f*Open,Side*(12.4f+1.1f*Low+62*Open),AnkleHeight));
        if(Reset||!Regular)
        {
            C=FFootContact{};
            C.World=Targets[I];C.Heading=Yaw;
        }
        const float YawError=FMath::Abs(FMath::FindDeltaAngleDegrees(C.Heading,Yaw));
        const float Gap=FVector::Dist2D(Targets[I],C.World);
        Needs[I]=FMath::Max(Gap/5.2f,YawError/19.f);
        if(!C.bPlanted&&C.Duration==0)Needs[I]+=50;
        InStep|=C.Duration>0;
    }
    // At rest, one foot follows the turn while its partner stays planted.
    // Finish any airborne recovery first when braking in the middle of a stride.
    const int Pick=Needs[0]>Needs[1]?0:Needs[1]>Needs[0]?1:NextSupport;
    for(int I=0;I<2;++I)
    {
        const float Side=I?1.f:-1.f;
        auto& C=Contact[I];
        bool Strike=false,Shuffle=false;
        if(Regular&&bMoving)
        {
            const float Phase=FMath::Frac(P.Phase+(I?0.f:.5f));
            // Keep a foot's timing for its whole cycle. A sudden change to walking
            // speed must not extend a planted sprint foot beyond the leg's reach.
            if(Phase<C.LastPhase||bRestart)C.Duty=P.Support;
            C.LastPhase=Phase;
            // Caught in mid-flight, the second boot takes a swing of its own.
            if(bRestart&&!C.bPlanted&&Phase<C.Duty)C.Duty=FMath::Min(C.Duty,FMath::Max(0.f,(Phase-.2f)/.8f));
            if((C.bPlanted||C.Duration>0)&&(Phase>.08f||C.bWideStep)&&
                FVector::DistSquared2D(C.World,Base)>42*42)
                C.Duty=FMath::Min(C.Duty,Phase);
            const float T=FMath::Max(0.f,(Phase-C.Duty)/(1-C.Duty));
            float Swing;
            const FVector Local=FootPath(P,Side,Length,Low,Phase,C.Duty,T,Swing);
            const FVector Goal=Base+Facing.RotateVector(Local);
            const bool Touch=Phase<C.Duty;
            if(Touch)
            {
                if(!C.bPlanted||C.Duration>0)
                {
                    const bool SetDown=C.World.Z-Base.Z<AnkleHeight+1.1f&&FVector::DistSquared2D(C.World,Goal)<25*25;
                    C.World=SetDown?FVector(C.World.X,C.World.Y,Goal.Z):Goal;
                    C.Heading=Yaw;
                    Strike=PrevSpeed>5;
                    NextSupport=1-I;
                }
                C.Duration=0;C.Pitch=0;C.bPlanted=true;C.bWideStep=false;
            }
            else
            {
                const float Angle=(-12.f-18.f*P.Run-13.f*P.Pace)*Swing*FMath::Cos(PI*(T-.12f)*1.52f)*P.Forward;
                if(C.bPlanted||C.Duration>0||bRestart)
                {
                    C.Start=T;C.FromPitch=C.Pitch-Angle;
                    C.Offset=C.World-Goal;
                    // Start swing at the previous ground point with continuous world velocity.
                    C.Release=C.World;
                    C.Offset.Z=0;
                    C.bWideStep=false;
                    C.FromYaw=C.Heading;C.Duration=0;
                }
                const float Blend=Soft(SwingAdvance*(T-C.Start)/FMath::Max(.025f,1.f-C.Start));
                C.World=Goal+C.Offset*(1-Blend);
                // A first moving phase can begin halfway through swing. A boot
                // leaving a side step must rise from its last evaluated height.
                constexpr float LiftWindow=.145f;
                if(C.Start>LiftWindow)
                {
                    const float Duration=FMath::Clamp(1.f-C.Start,.025f,LiftWindow);
                    C.World.Z=FMath::Lerp(C.Release.Z,Goal.Z,double(Soft((T-C.Start)/Duration)));
                }
                C.Heading=C.FromYaw+FMath::FindDeltaAngleDegrees(C.FromYaw,Yaw)*Blend;
                C.Pitch=Angle+C.FromPitch*(1-Blend);
                C.bPlanted=false;
            }
        }
        else if(Regular)
        {
            // Reversing a step before touchdown used to change the interpolation
            // endpoint mid-arc. Start the return at the current boot position.
            const bool Wide=Reach*Side>0.f;
            const bool Reversed=C.Duration>0&&C.bWideStep!=Wide;
            if(Reversed||(!C.bPlanted&&C.Duration==0)||(!InStep&&Pick==I&&Needs[I]>1))
            {
                const float Gap=FVector::Dist(C.World,Targets[I]);
                C.bWideStep=Wide;
                C.FromPitch=C.Pitch;C.FromYaw=C.Heading;
                C.Release=C.World;
                C.Duration=!C.bPlanted&&!Reversed?.132f:Gap>48.f?.39f:Gap>30.f?.32f:.154f;
                C.bPlanted=false;C.Progress=0;
            }
            if(!C.bPlanted)
            {
                C.Progress=FMath::Min(1.f,C.Progress+Dt/C.Duration);
                const float T=Soft(C.Progress);
                C.World=FMath::Lerp(C.Release,Targets[I],T);
                C.World.Z+=(C.Duration>.25f?11.5f:5.8f)*FMath::Square(FMath::Sin(PI*C.Progress));
                C.Heading=C.FromYaw+FMath::FindDeltaAngleDegrees(C.FromYaw,Yaw)*T;
                C.Pitch=C.FromPitch*(1-T)-8*FMath::Sin(PI*C.Progress);
                if(C.Progress>=1.f)
                {
                    C.bPlanted=true;C.Duration=0;C.Pitch=0;
                    NextSupport=1-I;Strike=true;Shuffle=true;
                }
            }
        }
        // Maintain a safe, bounded reach on discontinuous network corrections or sharp turns.
        FVector Local=Facing.UnrotateVector(C.World-Base);
        if(Regular&&C.bPlanted)
        {
            // On key-up the extended foot may still be bearing weight while
            // the other finishes a crouch step. Its reach ends at the next
            // ordinary foot plant, never on the input edge.
            if(Local.SizeSquared2D()>(C.bWideStep?81*81:57*57)||FMath::Abs(Local.Z-AnkleHeight)>21)
            {
                Local=Facing.UnrotateVector(Targets[I]-Base);
                C.World=Targets[I];C.Heading=Yaw;
            }
            if(Strike||FMath::Abs(Delta.Z)>.5f)
            {
                FHitResult Floor;
                if(GetWorld()->LineTraceSingleByChannel(Floor,C.World+FVector(0,0,14),C.World-FVector(0,0,28),
                    ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(SilverStep),false,this))&&Floor.ImpactNormal.Z>.68f)
                {
                    if(Strike)Footfall(Shuffle,Floor.ImpactPoint,Floor.GetActor());
                    if(FMath::Abs(Delta.Z)>.5f)
                    {
                        C.World.Z=Floor.ImpactPoint.Z+AnkleHeight;
                        Local.Z=C.World.Z-Base.Z;
                    }
                }
            }
        }
        P.Ankle[I]=Local;
        P.FootYaw[I]=FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw,C.Heading),-58.f,58.f)+Side*9.f*FMath::Max(0.f,P.Reach*Side);
        P.FootPitch[I]=C.Pitch;
    }
}
