#include "RidgeCharacter.h"
#include "RidgeGait.h"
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
    using RidgeGait::Path;
    using RidgeGait::StrideLength;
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
        ETread::Plate:Support&&Support->ActorHasTag(TEXT("TreadPlank"))?ETread::Plank:GroundTread(GetWorld()->GetMapName(),Floor);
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
void ARidgeCharacter::FFootContact::Lift(float Seconds,bool Wide)
{
    bWideStep=Wide;
    FromPitch=Pitch;FromBend=Bend;FromYaw=Heading;
    Release=World;
    Duration=Seconds;bPlanted=false;Progress=0;
}

bool ARidgeCharacter::FFootContact::Land(float Dt,const FVector& Target,float Yaw,float TurnRate)
{
    // The next support cannot lift until this foot lands. At full mouse
    // speed a fixed .154 s step allowed the planted leg to trail by 140°.
    if(!bWideStep&&Duration<=.154f&&FMath::Abs(TurnRate)>350.f)
        Duration=FMath::Min(Duration,FMath::Max(.075f,54.f/FMath::Abs(TurnRate)));
    Progress=FMath::Min(1.f,Progress+Dt/Duration);
    const float T=Soft(Progress);
    World=FMath::Lerp(Release,Target,T);
    World.Z+=(Duration>.25f?11.5f:5.8f)*FMath::Square(FMath::Sin(PI*Progress));
    Heading=FromYaw+FMath::FindDeltaAngleDegrees(FromYaw,Yaw)*T;
    Pitch=FromPitch*(1-T)-8*FMath::Sin(PI*Progress);
    Bend=FromBend*(1-T);
    if(Progress<1.f)return false;
    bPlanted=true;Duration=0;Pitch=0;Bend=0;
    return true;
}

// The menu has a fixed camera and a stationary capsule. Rotate and replant
// about the display mark only. Never resume the live pawn's terrain contacts.
void ARidgeCharacter::TurnFitting(FRidgePose& Show,float Dt)
{
    const float Yaw=GetMesh()->GetComponentRotation().Yaw;
    const float Change=FMath::FindDeltaAngleDegrees(StandYaw,Yaw);
    const float Rate=Change/FMath::Max(.001f,Dt);
    StandYaw=Yaw;
    const float Give=bPreviewPrimary?12.f:23.f;
    StandTwist=FMath::Clamp(StandTwist-Change,-Give,Give)*FMath::Exp(-5.f*Dt);
    Show.Pivot=FMath::Lerp(Pose.Pivot,StandTwist,1.f-FMath::Exp(-15.f*Dt));
    Show.Stand=.27f*Show.Pivot;
    Show.LinkRotation.Yaw+=.7f*Show.Stand;
    const FQuat Facing=FRotator(0,Yaw,0).Quaternion();
    if(FitFeet[0].bPlanted&&FitFeet[1].bPlanted)
    {
        auto Lag=[&](int I){return FMath::Abs(FMath::FindDeltaAngleDegrees(FitFeet[I].Heading,Yaw));};
        const int Next=Lag(0)==Lag(1)?int(Change>0.f):int(Lag(1)>Lag(0));
        if(Lag(Next)>18.f)FitFeet[Next].Lift(.154f,false);
    }
    float Balance=0.f;
    for(int I=0;I<2;++I)
    {
        auto& C=FitFeet[I];
        if(!C.bPlanted&&!C.Land(Dt,Facing.RotateVector(Show.Ankle[I]),Yaw,Rate))
            Balance=(I?-1.f:1.f)*FMath::Sin(PI*C.Progress);
        Show.Ankle[I]=Facing.UnrotateVector(C.World);
        Show.FootYaw[I]=FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw,C.Heading),-58.f,58.f);
        Show.FootPitch[I]=C.Pitch;
    }
    Show.Turn=FMath::Lerp(Pose.Turn,Balance,1.f-FMath::Exp(-15.f*Dt));
}

void ARidgeCharacter::UpdateFootwork(float Dt,const FVector& Delta,bool bMoving,bool bGround,float TurnRate)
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
    const bool CheckSteps=bFieldRunner&&bGround&&!Transit.IsBusy()&&
        ((Base.X>2340.&&Base.X<3420.)||(Base.X>8100.&&Base.X<11100.));
    P.Stairs=CheckSteps?FRidgeSteps::At(Base,Facing,GetWorld()->GetMapName()):FRidgeSteps{};
    const auto& Stairs=P.Stairs;
    const float Flight=float(Stairs.Weight());
    const float Ordinary=StrideLength(P,Speed,Low);
    const float Length=FMath::Lerp(Ordinary,FMath::Min(Ordinary,float(2.*Stairs.Depth)*(1.f+.73f*P.Run)),Flight);
    P.Support=FMath::Lerp(RidgeGait::Stance(P,Low),.56f-.19f*P.Run+.04f*Low,Flight);
    const bool Crawl=Stance==ERidgeStance::Prone;
    if(bRestart)
    {
        const bool Lateral=FMath::Abs(P.Right)>.56f&&!Crawl;
        // A standing start has no uphill lead yet. Place the first support
        // later in its arc to keep it under the body until the other lands.
        const float Climb=FMath::Clamp(-float(P.TreadTilt.GetUpVector().X),0.f,.2f)*FMath::Max(0.f,P.Forward);
        const float Start=.221f+.35f*Climb;
        P.Phase=Lateral?(P.Right<0.f?.008f:.508f):(NextSupport==1?Start:Start+.5f);
        // A reversal passes through zero with a boot still in the air. Join the
        // new stride where that boot already is, so it finishes its own swing
        // and the planted partner keeps the weight.
        int Free=INDEX_NONE;
        if(!Crawl&&!Lateral)for(int I=0;I<2;++I)
            if(!Contact[I].bPlanted&&(Free<0||Contact[I].World.Z<Contact[Free].World.Z))Free=I;
        double Best=1.e9;
        for(int N=2;Free>=0&&N<=8;++N)
        {
            const float T=.1f*N,Phase=P.Support+T*(1-P.Support);
            const FVector Goal=Base+Facing.RotateVector(Path(P,Free?1.f:-1.f,Length,Low,Phase,P.Support,T));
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
    // On a descent keep the last two footprints until both legs have
    // left them. Resetting them to the idle stance on the Z edge snaps
    // the swinging foot backwards before the knee has even flexed.
    const bool Descending=Crawl&&P.Prone<.99f&&bGround&&!Transit.IsBusy()&&!Reset;
    // The capsule contacts the slope off-centre. Use its actual support
    // plane, not the capsule bottom, as the origin of both tread pivots.
    const bool Gliding=Transit.Kind==ERidgeAction::Slide;
    const auto* Movement=GetCharacterMovement();
    FFindFloorResult ProxyFloor;
    const bool Probe=Gliding&&GetLocalRole()==ROLE_SimulatedProxy;
    if(Probe)Movement->FindFloor(GetActorLocation(),ProxyFloor,false);
    const auto& FloorInfo=Probe?ProxyFloor:Movement->CurrentFloor;
    const auto& Hit=FloorInfo.HitResult;
    // A custom slide is outside walking mode. The authority has already
    // swept this exact patch, while a simulated observer samples its own.
    const FPlane Surface=Gliding&&!Probe?KneeSurface:
        (bGround||Probe)&&FloorInfo.IsWalkableFloor()?FPlane(Hit.ImpactPoint,Hit.ImpactNormal):
            FPlane(Base,FVector::UpVector);
    const bool Graded=!Stairs.Active()&&Surface.Z>.68&&Surface.Z<.99999;
    const FVector Normal=Graded?Facing.UnrotateVector(Surface.GetNormal()).GetSafeNormal():FVector::UpVector;
    const double Plane=Graded?-Surface.PlaneDot(Base):0.;
    P.TreadTilt=Graded?FQuat::FindBetweenNormals(FVector::UpVector,Normal):FQuat::Identity;
    P.TreadZero=FMath::Clamp(Plane/Normal.Z,-8.,8.);
    if(Stairs.Active()&&P.Prone>0.f)
    {
        // Torso spans several nosings. Individual contacts below still
        // use their own discrete treads rather than this inclined plane.
        const double X=Stairs.Along;
        const double Grade=(Stairs.Nose(X-54.)-Stairs.Nose(X+54.))/108.;
        P.TreadTilt=FQuat::FindBetweenNormals(FVector::UpVector,
            (FVector::UpVector+Stairs.Down*(Grade*Soft(P.Prone/.32f))).GetSafeNormal());
        P.TreadZero=Stairs.Nose(X)*Soft(P.Prone/.32f);
    }
    // On a pivot the advancing shoe opens into the turn before the hip
    // catches up. Predict a small part of the turn only during the step.
    // The partner keeps its original world heading through weight transfer.
    const float LeadYaw=Regular&&!bMoving&&!Reach?
        FMath::Clamp(TurnRate*.039f,-13.f,13.f):0.f;
    const FQuat LandingFacing=FRotator(0,Yaw+LeadYaw,0).Quaternion();
    FVector Targets[2];
    float Needs[2]{};
    bool InStep=false;
    for(int I=0;I<2;++I)
    {
        const float Side=I?1.f:-1.f;
        auto& C=Contact[I];
        const float Open=FMath::Max(0.f,Reach*Side);
        // Stagger the feet on a low stop. Pick one plant at a time,
        // keep the hips between them and leave the base unchanged on H.
        // A boot returning from a wide peek uses the same landing.
        const bool Brace=Stance==ERidgeStance::Low&&!bMoving&&!Gliding;
        // A crouch can start in the middle of a lateral reach. Move that
        // foot's landing with the knees instead of redirecting it on keydown.
        const float Stagger=(Open>0.f||C.bWideStep)&&!bMoving&&!Gliding?
            FMath::SmoothStep(0.f,.65f,P.Crouch):float(Brace);
        const float Along=FMath::Lerp(Side*Low*4.f,I?-18.f:14.f,Stagger);
        const float Width=FMath::Lerp(12.4f+1.1f*Low,16.f,Stagger);
        Targets[I]=Base+LandingFacing.RotateVector(FVector(Along+7.5f*Open,Side*(Width+62*Open),AnkleHeight));
        if(Gliding){C.World=Targets[I];C.Heading=Yaw;}
        else if(Reset||(!Regular&&!Descending))
        {
            C=FFootContact{};
            C.World=Targets[I];C.Heading=Yaw;
        }
        const float YawError=FMath::Abs(FMath::FindDeltaAngleDegrees(C.Heading,Yaw+LeadYaw));
        const float Gap=FVector::Dist2D(Targets[I],C.World);
        Needs[I]=FMath::Max(Gap/5.2f,YawError/19.f);
        if(!C.bPlanted&&C.Duration==0)Needs[I]+=50;
        InStep|=C.Duration>0;
    }
    // At rest, one foot follows the turn while its partner stays planted.
    // Finish any airborne recovery first when braking in the middle of a stride.
    const bool OpenTurn=FMath::Abs(LeadYaw)>2.f&&Contact[0].bPlanted&&Contact[1].bPlanted&&
        FMath::Abs(Needs[0]-Needs[1])<.35f;
    const int Pick=OpenTurn?int(LeadYaw>0.f):Needs[0]>Needs[1]?0:Needs[1]>Needs[0]?1:NextSupport;
    for(int I=0;I<2;++I)
    {
        const float Side=I?1.f:-1.f;
        auto& C=Contact[I];
        bool Strike=false,Shuffle=false;
        const float StartPitch=C.Pitch;
        double Recovery=0.;
        if(Stairs.Active()&&C.bPlanted)C.World.Z=Base.Z+AnkleHeight;
        const bool WasPlanted=C.bPlanted;
        if(Regular&&bMoving)
        {
            const float Phase=FMath::Frac(P.Phase+(I?0.f:.5f));
            // Never lengthen an established stance when slowing down. When
            // accelerating, let the loaded foot lift earlier, starting from
            // its actual contact. Holding the walk duty through the first jog
            // step yanked the hips down to reach a boot left far behind.
            if(Phase<C.LastPhase||bRestart)C.Duty=P.Support;
            else if(C.bPlanted && !C.bWideStep)
                C.Duty=FMath::Min(C.Duty,FMath::Max(C.LastPhase,P.Support));
            C.LastPhase=Phase;
            // Caught in mid-flight, the second boot takes a swing of its own.
            if(bRestart&&!C.bPlanted&&Phase<C.Duty)C.Duty=FMath::Min(C.Duty,FMath::Max(0.f,(Phase-.2f)/.8f));
            if((C.bPlanted||C.Duration>0)&&(Phase>.08f||C.bWideStep)&&
                FVector::DistSquared2D(C.World,Base)>53*53)
                C.Duty=FMath::Min(C.Duty,Phase);
            const float T=FMath::Max(0.f,(Phase-C.Duty)/(1-C.Duty));
            const FVector Local=Path(P,Side,Length,Low,Phase,C.Duty,T);
            Recovery=FMath::Sin(PI*T);
            const FVector Goal=Base+Facing.RotateVector(Local);
            const bool Touch=Phase<C.Duty;
            if(Touch)
            {
                if(!C.bPlanted||C.Duration>0)
                {
                    const bool SetDown=C.World.Z-Base.Z<AnkleHeight+1.1f&&FVector::DistSquared2D(C.World,Goal)<4*4;
                    C.World=SetDown?FVector(C.World.X,C.World.Y,Goal.Z):Goal;
                    C.Heading=Yaw;
                    Strike=PrevSpeed>5;
                    NextSupport=1-I;
                }
                C.Duration=0;C.Pitch=0;C.bPlanted=true;C.bWideStep=false;
            }
            else
            {
                if(C.bPlanted||C.Duration>0||bRestart)
                {
                    C.Start=T;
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
                // Shifting onto the other leg takes longer in a wide stance.
                const float Adjust=Reach?.20f:.154f;
                C.Lift(!C.bPlanted&&!Reversed?.132f:Gap>48.f?.39f:Gap>30.f?.32f:Adjust,Wide);
            }
            if(!C.bPlanted)
            {
                if(C.Land(Dt,Targets[I],Yaw+LeadYaw,TurnRate))
                {
                    NextSupport=1-I;Strike=true;Shuffle=true;
                }
            }
            else
            {
                C.Pitch=FMath::FInterpConstantTo(C.Pitch,0.f,Dt,210.f);
                C.Bend=FMath::FInterpConstantTo(C.Bend,0.f,Dt,210.f);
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
            if(Strike||(!Stairs.Active()&&!Graded&&FMath::Abs(Delta.Z)>.5f))
            {
                FHitResult Floor;
                if(GetWorld()->LineTraceSingleByChannel(Floor,C.World+FVector(0,0,14),C.World-FVector(0,0,28),
                    ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(SilverStep),false,this))&&Floor.ImpactNormal.Z>.68f)
                {
                    if(Strike)Footfall(Shuffle,Floor.ImpactPoint,Floor.GetActor());
                    if(!Stairs.Active()&&!Graded&&FMath::Abs(Delta.Z)>.5f)
                    {
                        C.World.Z=Floor.ImpactPoint.Z+AnkleHeight;
                        Local.Z=C.World.Z-Base.Z;
                    }
                }
            }
            if(Graded)
            {
                // Swing and shuffle are authored in flat space. Never add
                // the ramp height again when lifting a planted foot.
                C.World.Z=Base.Z+AnkleHeight;
                Local.Z=AnkleHeight;
            }
        }
        P.Ankle[I]=Local;
        // Open the toes gently with the knees, preserving the support pivot.
        const float TurnOut=6.5f*Low*(1.f-P.Stride)*(1.f-P.Slide)*(1.f-P.Prone);
        P.FootYaw[I]=FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw,C.Heading),-58.f,58.f)+
            Side*(TurnOut+9.f*FMath::Max(0.f,P.Reach*Side));
        P.FootPitch[I]=C.Pitch;
        P.BallPitch[I]=C.Bend;
        if(Regular&&bMoving)
        {
            RidgeGait::Roll(P,I,C.LastPhase,C.Duty,Low,P.Stride*(1.f-P.Prone)*(1.f-P.Slide));
            // A reversal can skip the zero-speed frame. Preserve the previous
            // heel or toe support while this boot still carries the weight.
            if(WasPlanted&&C.bPlanted&&Speed<110.f&&FMath::Abs(StartPitch)>FMath::Abs(P.FootPitch[I])+210.f*Dt)
            {
                P.Ankle[I]=Local;
                RidgeGait::Settle(P,I,FMath::FInterpConstantTo(StartPitch,P.FootPitch[I],Dt,210.f));
            }
            // On braking, the return starts at the pose that was actually
            // displayed, including the lifted heel and independent toes.
            C.Pitch=P.FootPitch[I];C.Bend=P.BallPitch[I];
        }
        else if(Regular&&C.bPlanted&&C.Pitch!=0.f)
            RidgeGait::Settle(P,I,C.Pitch);
        else if((Regular||Descending)&&(C.Pitch!=0.f||C.Bend!=0.f))
        {
            const auto Rise=RidgeGait::Clearance(C.Pitch,C.Bend)-AnkleHeight;
            P.Ankle[I].Z=FMath::Max(P.Ankle[I].Z,FMath::Min(Local.Z,double(AnkleHeight))+Rise);
        }
        if(bGround&&!Transit.IsBusy())
            RidgeGait::FlexCrouch(P,I,Low*(1.f-Soft(P.Prone/.32f))*(1.f-P.Slide)*(1.f-P.Seat));
        if(Stairs.Active()&&(Regular||Descending))
        {
            if(!bMoving&&!C.bPlanted)Recovery=FMath::Sin(PI*C.Progress);
            Stairs.Place(P.Ankle[I],Local,Recovery);
        }
        if(Graded)
        {
            const FVector Pivot(Local.X,Local.Y,0.);
            const double Rise=(Plane-FVector::DotProduct(Pivot,Normal))/Normal.Z;
            P.Ankle[I]=Pivot+FVector(0.,0.,FMath::Clamp(Rise,-35.,35.))+
                P.TreadTilt.RotateVector(P.Ankle[I]-Pivot);
        }
        if(P.Slide>0.f)
        {
            // Leading sole brakes flat. The other knee sinks onto its pad
            // with the trailing toe bent, not driven through the slab.
            if(Gliding)
            {
                P.Ankle[I]=C.Release;P.FootYaw[I]=C.FromYaw;
                P.FootPitch[I]=C.FromPitch;P.BallPitch[I]=C.FromBend;
            }
            const bool Lead=P.LeadBoot==I;
            const float Blend=Soft(P.Slide);
            const float Toe=FMath::Lerp(P.FootPitch[I],Lead?0.f:-86.f,Blend);
            const float Bend=FMath::Lerp(P.BallPitch[I],Lead?0.f:29.f,Blend);
            const FVector Placed=P.OnTread(FVector(Lead?36.:-39.,Side*(Lead?14.:17.),RidgeGait::Clearance(Toe,Bend)));
            P.FootYaw[I]*=1.f-Blend;
            auto& A=P.Ankle[I];
            A=FMath::Lerp(A,Placed,Blend);
            const double Lift=RidgeGait::Clearance(Toe,Bend)-(FVector::DotProduct(A,Normal)-Plane);
            if(Lift>0.)A+=Normal*Lift;
            P.FootPitch[I]=Toe; P.BallPitch[I]=Bend;
        }
    }
}
