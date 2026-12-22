#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRecord.h"
#include "FogPointerCheck.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/PlayerCameraManager.h"

#if !UE_BUILD_SHIPPING
// Observe the uninterrupted real-time idle on the paused depot page, then
// leave the turn input test to measure the same operator after settling.
struct FFogRestProbe
{
    FBox Hip{ForceInit},Breath{ForceInit},Palm{ForceInit},Fingers{ForceInit};
    double EyeLead=0,Nod=0,Lid=0,FootDrift=0,MaxJump=0;
    int Samples=0;
    FVector LastPalm{},Soles[2]{};
    FQuat FirstHead{};
};

struct FFogTurnProbe
{
    FFogRestProbe Rest[3];
    double ArmLead=0,ArmReturn=0;
    double Time=0,StartYaw=0,Yaw=0,Peak=0,Waist=0,Separation=1000,MaxDrift=0;
    double Offset=0,Slow=0,Lift[2]{},Slide=0,HipRest=0,Lead=0,Reverse=0;
    FVector Origin{},Eye{},Foot[2]{};
    FRotator View{};
    FVector2D Previous{};
    int Capture=0,LastAir=INDEX_NONE,Steps[2]{};
    bool Balanced=true;
};

// Feed the paused fitting room and the live range the same pair of gestures.
// Measure the rendered bones, not the requested look angles or IK goals.
void ARidgeController::TurnBench(bool InCabin)
{
    using namespace FogProbe;
    if(Elapsed<.6f)return;
    auto* Ch=Runner();
    auto* Body=Ch?Ch->GetMesh():nullptr;
    const auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!Body||!PlayerCameraManager||(InCabin&&(!H||Page!=EFogPage::Depot||!Ch->DepotMeshHome)))
    {Require(false,TEXT("standing turn observer and page"));EndBench();return;}
    const double Dt=FApp::GetDeltaTime();
    const auto Bone=[&](FName Name){return Body->GetSocketLocation(Name);};
    const auto Delta=[](double A,double B){return FMath::FindDeltaAngleDegrees(A,B);};
    const auto HipYaw=(Bone(TEXT("Thigh_R"))-Bone(TEXT("Thigh_L"))).Rotation().Yaw-90.;
    const auto ChestYaw=(Bone(TEXT("Arm_R"))-Bone(TEXT("Arm_L"))).Rotation().Yaw-90.;
    const auto Facing=Body->GetComponentRotation().Yaw;
    const FVector Feet[]={Bone(TEXT("Foot_L")),Bone(TEXT("Foot_R"))};
    const auto Eye=PlayerCameraManager->GetCameraLocation();
    if(!TurnProbe)
    {
        TurnProbe=MakeShared<FFogTurnProbe>();
        if(!InCabin){bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.6f;}
        TurnProbe->Origin=Ch->GetActorLocation();TurnProbe->Eye=Eye;TurnProbe->View=PlayerCameraManager->GetCameraRotation();
        TurnProbe->StartYaw=TurnProbe->Yaw=Facing;TurnProbe->Offset=Delta(HipYaw,ChestYaw);
        TurnProbe->HipRest=Delta(Facing,HipYaw);
        for(int I=0;I<2;++I)TurnProbe->Foot[I]=Feet[I];
    }
    auto& Q=*TurnProbe;
    if(InCabin&&Stage==240)
    {
        const double Age=Ch->Pose.IdleTime;
        if(Age>21.)
        {
            for(int I=0;I<3;++I)
            {
                const auto& R=Q.Rest[I];
                if(!R.Samples){Require(false,TEXT("empty idle sample"));EndBench();return;}
                const double Sway=R.Hip.GetSize().Y,Expansion=R.Breath.GetSize().X;
                const double ReachRange=R.Palm.GetSize().Z,GripRange=R.Fingers.GetSize().X;
                UE_LOG(LogTemp,Display,TEXT("CABIN_LIFE view=%d n=%d hip=%.2f chest=%.2f eye=%.3f head=%.2f blink=%.2f grip=%.3f wrist=%.2f jump=%.2f feet=%.3f"),
                    I,R.Samples,Sway,Expansion,R.EyeLead,R.Nod,R.Lid,GripRange,ReachRange,R.MaxJump,R.FootDrift);
                Require(Sway>1.&&Expansion>1.&&R.FootDrift<.35&&R.MaxJump<1.9,
                    TEXT("weight and breath move without sliding feet or snapping wrists"));
                Require(R.EyeLead>.18&&R.Nod>3.&&R.Lid>.7&&GripRange>.045,
                    TEXT("glance leads a matching head turn, fingers and eyelids move"));
            }
            Require(Q.Rest[0].Palm.GetSize().Z>5.&&Q.Rest[2].Palm.GetSize().Z>5.,
                TEXT("a loose hand changes height as the load shifts, seen from both sides"));
            Require(Q.MaxDrift<.15&&Page==EFogPage::Depot&&Ch->bFitting,TEXT("fixed rest camera and operator capsule"));
            TurnProbe.Reset();Advance(241);return;
        }
        const int Index=Age<6.55?0:Age<13.1?1:Age<19.45?2:3;
        FitYaw=Index==3?0.f:90.f*Index;
        Q.MaxDrift=FMath::Max3(Q.MaxDrift,FVector::Distance(Q.Eye,Eye),FVector::Distance(Q.Origin,Ch->GetActorLocation()));
        if(Index==3||Age<.85+6.55*Index)return;
        auto& R=Q.Rest[Index];
        const auto Local=Body->GetComponentTransform().Inverse();
        const FVector Hips=Local.TransformPosition(Bone(TEXT("Pelvis")));
        const FVector RelativeHand=Local.TransformPosition(Bone(Index==2?TEXT("Hand_L"):TEXT("Hand_R")))-Hips;
        const FQuat HeadQ=Body->GetSocketQuaternion(TEXT("Head"));
        if(!R.Samples){R.FirstHead=HeadQ;R.Soles[0]=Feet[0];R.Soles[1]=Feet[1];}
        else R.MaxJump=FMath::Max(R.MaxJump,FVector::Distance(R.LastPalm,RelativeHand));
        R.LastPalm=RelativeHand;
        R.Hip+=Hips;R.Breath+=Local.TransformPosition(Bone(TEXT("Neck")))-Hips;R.Palm+=RelativeHand;
        R.Fingers+=FVector(Body->GetMorphTarget(Index==2?TEXT("Grip_L"):TEXT("Grip_R")),0,0);
        for(int I=0;I<2;++I)R.FootDrift=FMath::Max(R.FootDrift,FVector::Distance(R.Soles[I],Feet[I]));
        R.Lid=FMath::Max(R.Lid,double(Body->GetMorphTarget(TEXT("Blink"))));
        const double Direction=Index==1?-1.:1.;
        const double LeadIn=Age-(Index==0?2.55:Index==1?8.54:15.24);
        const double YawMove=(HeadQ*R.FirstHead.Inverse()).Rotator().Yaw*Direction;
        if(LeadIn>-.36&&LeadIn<0.&&FMath::Abs(YawMove)<3.)
            R.EyeLead=FMath::Max(R.EyeLead,-Direction*Body->GetMorphTarget(TEXT("Glance")));
        if(LeadIn>.54&&LeadIn<1.22)R.Nod=FMath::Max(R.Nod,YawMove);
        if(R.Samples%FMath::Max(1,FMath::RoundToInt(.38/Dt))==0)
            TakeFrame(FString::Printf(TEXT("life-%d-%04d"),Index,R.Samples));
        ++R.Samples;return;
    }
    const double T=Q.Time;
    if(InCabin)
    {
        const auto TurnForwardAxis=Body->GetForwardVector();
        const double Arms=TurnForwardAxis|((Bone(TEXT("Hand_R"))-Bone(TEXT("Arm_R")))-
            (Bone(TEXT("Hand_L"))-Bone(TEXT("Arm_L"))));
        if(T<1.6)Q.ArmLead=FMath::Min(Q.ArmLead,Arms);
        if(T>2.15&&T<3.)Q.ArmReturn=FMath::Max(Q.ArmReturn,Arms);
        if(T>3.6)Require(Q.ArmLead<-3.&&Q.ArmReturn>3.&&FMath::Abs(Arms)<7.,
            FString::Printf(TEXT("forearms change lead across the turn and release %.2f/%.2f/%.2f cm"),
                Q.ArmLead,Q.ArmReturn,Arms));
    }
    const double Angle=Delta(Q.StartYaw,Facing),Speed=FMath::Abs(Delta(Q.Yaw,Facing))/Dt;
    const double Twist=FMath::Abs(Delta(Q.Offset,Delta(HipYaw,ChestYaw)));
    // The shoulder line also changes during idle. Measure the pelvis against
    // the rotating root and require the lag to switch sides on the return.
    const double Lag=Delta(Q.HipRest,Delta(Facing,HipYaw));
    if(T<1.4)Q.Lead=FMath::Max(Q.Lead,Lag);
    if(T>2.15)Q.Reverse=FMath::Min(Q.Reverse,Lag);
    Q.Yaw=Facing;Q.Peak=FMath::Max(Q.Peak,Speed);
    Q.MaxDrift=FMath::Max3(Q.MaxDrift,FVector::Dist(Q.Origin,Ch->GetActorLocation()),FVector::Dist(Q.Eye,Eye));
    Q.Separation=FMath::Min(Q.Separation,FVector::Dist2D(Feet[0],Feet[1]));
    if(T<1.75)Q.Waist=FMath::Max(Q.Waist,Twist);
    if(T>=1.95&&T<2.15)Q.Slow=Angle;
    for(int I=0;I<2;++I)
    {
        const auto Z=Feet[I].Z-Body->GetComponentLocation().Z;
        if(T<1.75)Q.Lift[I]=FMath::Max(Q.Lift[I],Z);
        if(T<1.5&&Z<7.&&Q.Foot[I].Z-Body->GetComponentLocation().Z<7.)
            Q.Slide=FMath::Max(Q.Slide,FVector::Dist2D(Q.Foot[I],Feet[I]));
        Q.Foot[I]=Feet[I];
    }
    const double Floor=Body->GetComponentLocation().Z;
    const int Raised=Feet[0].Z>Floor+8.8?0:Feet[1].Z>Floor+8.8?1:INDEX_NONE;
    if(T>=2.15&&T-Dt<2.15)Q.LastAir=INDEX_NONE;
    if(Raised>=0&&Raised!=Q.LastAir)++Q.Steps[T<2.15?0:1];
    if(Raised>=0)Q.LastAir=Raised;
    Q.Balanced&=FMath::Min(Feet[0].Z,Feet[1].Z)<Floor+7.2&&Q.View.Equals(PlayerCameraManager->GetCameraRotation(),.05);
    UE_LOG(LogTemp,Verbose,TEXT("TURN_SAMPLE %.3f yaw=%.2f speed=%.1f waist=%.2f boots=%.2f/%.2f gap=%.2f"),
        T,Angle,Speed,Twist,Feet[0].Z-Body->GetComponentLocation().Z,Feet[1].Z-Body->GetComponentLocation().Z,FVector::Dist2D(Feet[0],Feet[1]));
    if(T>=.1*Q.Capture)TakeFrame(FString::Printf(TEXT("turn-%03d"),Q.Capture++));
    if(T>3.6)
    {
        Require(FMath::Abs(Q.Slow+150.)<1.&&FMath::Abs(Angle)<1.&&!bFitDrag,
            FString::Printf(TEXT("turn reached %.2f and returned %.2f"),Q.Slow,Angle));
        Require(Q.MaxDrift<.15&&Q.View.Equals(PlayerCameraManager->GetCameraRotation(),.05),
            FString::Printf(TEXT("stationary turn fixed lens and capsule drift %.3f cm"),Q.MaxDrift));
        const double Residual=FMath::Abs(Ch->Pose.Pivot)+FMath::Abs(Ch->Pose.Stand);
        Require(Q.Peak<(InCabin?455.:785.)&&Q.Waist>2.&&Q.Lead>2.&&Q.Reverse<-2.&&Residual<2.,
            FString::Printf(TEXT("limited turn %.1f deg/s, waist %.1f hip %.1f/%.1f residual %.1f"),Q.Peak,Q.Waist,Q.Lead,Q.Reverse,Residual));
        Require(Q.Lift[0]>9&&Q.Lift[1]>9&&Q.Separation>13.&&Q.Slide<.8,
            FString::Printf(TEXT("two stepping feet %.2f/%.2f cm, clearance %.2f, drift %.2f"),Q.Lift[0],Q.Lift[1],Q.Separation,Q.Slide));
        Require(Q.Balanced&&Q.Steps[0]>=3&&Q.Steps[1]>=2&&Raised<0,
            FString::Printf(TEXT("fixed view and grounded support, alternating steps %d/%d"),Q.Steps[0],Q.Steps[1]));
        Require(Fails==0,TEXT("completed stationary turn"));EndBench();return;
    }
    auto Gesture=[&](double At,double Span,double Degrees)
    {
        const double From=FMath::Clamp((T-At)/Span,0.,1.),To=FMath::Clamp((T+Dt-At)/Span,0.,1.);
        if(To<=From)return;
        if(!InCabin){InjectLook(float(Degrees*(To-From)/(.109*Sensitivity)),0);return;}
        const auto A=FVector2D(H->Left,H->Top)+FVector2D(H->Width*.5,H->Height*.5)*H->Scale;
        const auto B=A-FVector2D(Degrees*To/.625,0)*H->Scale;
        if(From==0.){Q.Previous=A;Require(ProbePointer(GetWorld(),A,EProbe::Down,A),TEXT("begin turn drag"));}
        ProbePointer(GetWorld(),B,EProbe::Move,Q.Previous);
        if(To==1.)Require(ProbePointer(GetWorld(),B,EProbe::Up,A),TEXT("release turn drag"));
        Q.Previous=B;
    };
    Gesture(.15,1.25,-150.);
    Gesture(2.15,.07,150.);
    Q.Time+=Dt;
}
#endif
