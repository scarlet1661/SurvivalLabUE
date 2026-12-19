#include "FogCabin.h"
#include "RidgeCharacter.h"
#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
    // The flat deck is level. During support the boot travels backwards in
    // local space exactly as fast as the worker moves along the passage.
    void DeckStride(FRidgePose& P,double Distance,float Length)
    {
        P.Stride=1;
        P.Phase=float(FMath::Frac(Distance/Length));
        for(int I=0;I<2;++I)
        {
            const float Cycle=FMath::Frac(P.Phase+(I?0.f:.5f));
            const float Swing=FMath::Clamp((Cycle-P.Support)/(1.f-P.Support),0.f,1.f);
            const float Lift=FMath::Sin(PI*Swing);
            const float Travel=P.Support*.5f-Cycle+FMath::SmoothStep(0.f,1.f,Swing);
            P.Ankle[I]=FVector(Length*Travel,(I?1:-1)*(10.f+1.6f*Lift),6.62f+9.f*Lift*Lift);
            P.FootYaw[I]=I?6.f:-6.f;
            P.FootPitch[I]=-15.f*FMath::Sin(2*PI*Swing)*Lift;
        }
    }
}

bool AFogCabin::OpenCrossing()
{
    auto* Base=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Trail/SK_PatrolBase.SK_PatrolBase"));
    if(!Base)return false;
    for(const TCHAR* Path:{TEXT("/Game/Ridge/Crew/SK_CrewSmith.SK_CrewSmith"),
        TEXT("/Game/Ridge/Crew/SK_CrewDeck.SK_CrewDeck"),TEXT("/Game/Ridge/Trail/SK_EarSet1.SK_EarSet1")})
    {
        auto* Clothing=LoadObject<USkeletalMesh>(nullptr,Path);
        if(!Clothing){UE_LOG(LogTemp,Error,TEXT("Missing cabin outfit %s"),Path);return false;}
        auto MakePart=[&](USkeletalMesh* Asset,USkeletalMeshComponent* Leader)
        {
            auto* Part=NewObject<USkeletalMeshComponent>(this);
            Part->SetupAttachment(Leader?Leader:GetRootComponent());
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetSkeletalMesh(Asset);
            if(!Leader)
            {
                Part->SetAnimInstanceClass(USilverMotion::StaticClass());
                Part->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            }
            else Part->SetLeaderPoseComponent(Leader,true);
            Part->RegisterComponent();
            Part->SetVisibility(false);
            Part->SetComponentTickEnabled(false);
            return Part;
        };
        auto* Worker=MakePart(Base,nullptr);
        MakePart(Clothing,Worker);
        auto* Motion=Cast<USilverMotion>(Worker->GetAnimInstance());
        if(!Motion)return false;
        Motion->bDisplay06=true;
        Motion->DisplayPose.bField=true;
        Crew.Add(Worker);
    }
    return true;
}

void AFogCabin::CrossingStep(float Dt)
{
    const bool Serving=Panel==ECabinPage::Smith;
    const bool Visiting=Serving||Panel==ECabinPage::Passage||Panel==ECabinPage::Deck||Panel==ECabinPage::Mess;
    const bool Open=bAboard&&DeckShift<0&&(Aperture>.002f||Visiting||HallFocus>0);
    HallFocus=FMath::FInterpConstantTo(HallFocus,Visiting&&Open?1.f:0.f,Dt,Visiting?2.4f:3.7f);
    CounterFocus=Serving?FMath::Min(CounterFocus+Dt*2.7f,1.f):0.f;
    // Affect only the ship's background performers. The cursor, character,
    // menu and any suspended raid keep their own unmodified time bases.
    CrewRate=FMath::Lerp(1.f,.32f,FMath::SmoothStep(0.f,1.f,HallFocus)*(Serving?0.f:1.f));
    if(Open)CrewTime+=Dt*CrewRate;
    for(int I=0;I<Crew.Num();++I)
    {
        auto* Worker=Crew[I].Get();
        if(Worker->IsVisible()!=Open)
        {
            Worker->SetVisibility(Open,true);
            Worker->SetComponentTickEnabled(Open);
        }
        if(!Open)continue;
        auto* Motion=CastChecked<USilverMotion>(Worker->GetAnimInstance());
        auto& P=Motion->DisplayPose;
        P.IdleTime=float(CrewTime+I*1.7);
        const float Blink=FMath::Fmod(P.IdleTime,3.75f+.44f*I);
        Worker->SetMorphTarget(TEXT("Blink"),1.f-FMath::SmoothStep(.01f,.09f,FMath::Abs(Blink-2.41f)));
        if(I==0)
        {
            Worker->SetRelativeLocationAndRotation({921,0,.1},FRotator(0,180,0));
            P.bAtCounter=true;
            P.LookYaw=FMath::Lerp(8.f*FMath::Sin(P.IdleTime),10.f,CounterFocus);
            P.LookPitch=FMath::Lerp(-32.f+4.f*FMath::Sin(P.IdleTime*1.5f),-4.f,CounterFocus);
        }
        else
        {
            const bool Outbound=I==1;
            const double Walk=(Outbound?125.:107.)*CrewTime;
            const double LaneY=FMath::Fmod(Walk+(Outbound?124.:20.),824.)-412.;
            const double Scale=Outbound?1.:.957;
            Worker->SetRelativeScale3D(FVector(Scale));
            Worker->SetRelativeLocationAndRotation({Outbound?695.:765.,Outbound?LaneY:-LaneY,.15},FRotator(0,Outbound?90:-90,0));
            P.LookPitch=-6.f+3.f*FMath::Sin(P.IdleTime*1.15f);
            P.LookYaw=7.f*FMath::Sin(.8f*P.IdleTime);
            DeckStride(P,Walk/Scale,Outbound?114.f:108.f);
        }
        P.PoseGloves(Worker);
    }
}

void AFogCabin::CrossingCamera(FMinimalViewInfo& Out)const
{
    if(Panel==ECabinPage::Smith)
    {
        // Cut across the moving lane instead of flying through a deckhand.
        const float Zoom=FMath::SmoothStep(0.f,1.f,CounterFocus);
        Out.Location=GetActorLocation()+FVector(775+12*Zoom,-31,142);
        Out.Rotation=FRotator(-4.8,24,0);
        Out.FOV=77-4*Zoom;
        return;
    }
    const float T=FMath::SmoothStep(0.f,1.f,HallFocus);
    const auto Eye=Out.Location-GetActorLocation();
    // Centre in the doorway before passing either jamb, even from a side approach.
    const double X=FMath::Lerp(Eye.X,FMath::Max(510.,Eye.X),double(FMath::SmoothStep(.24f,1.f,HallFocus)));
    const double Y=FMath::Lerp(Eye.Y,-9.,double(FMath::SmoothStep(0.f,.48f,HallFocus)));
    Out.Location=GetActorLocation()+FVector(X,Y,FMath::Lerp(Eye.Z,140.,double(T)));
    Out.Rotation=FQuat::Slerp(Out.Rotation.Quaternion(),FRotator(-7,13,0).Quaternion(),T).Rotator();
    Out.FOV=FMath::Lerp(Out.FOV,72.f,T);
}
