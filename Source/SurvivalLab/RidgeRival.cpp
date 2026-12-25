#include "RidgeRival.h"
#include "FogDoorway.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "ClinicBody.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

namespace RidgeRace
{
    // Match the first-person viewpoint, including blocking geometry between
    // a planted capsule and its leaned head. Pose bones do not tick on a server.
    FVector Eyes(const ARidgeCharacter& Ch)
    {
        // In a match the head others see is the head that looks. It eases out
        // of cover with the pose, through the same point as the player's lens.
        if(Ch.bFieldRunner&&Ch.PoseFrame>0&&GFrameCounter-Ch.PoseFrame<=1)return Ch.FieldEye();
        const float Height=Ch.Stance==ERidgeStance::Standing?159.f:Ch.Stance==ERidgeStance::Low?103.f:35.f;
        const FVector Base=Ch.FootPoint()+FVector::UpVector*(Height-Ch.Reach*Ch.Reach*9);
        const FVector Desired=Base+Ch.GetActorForwardVector()*(Ch.Stance==ERidgeStance::Prone?53:10)
            +Ch.GetActorRightVector()*(Ch.Lean*23+Ch.Reach*49);
        FHitResult Hit;
        if(Ch.GetWorld()->SweepSingleByChannel(Hit,Base,Desired,FQuat::Identity,ECC_Camera,
            FCollisionShape::MakeSphere(6),FCollisionQueryParams(SCENE_QUERY_STAT(RivalHead),false,&Ch)))
            return Hit.Location;
        return Desired;
    }

    bool Visible(const ARidgeCharacter& Ch,const ARidgeCharacter& Other,const FVector& From,
                        const FVector& Facing,double MinDot,double Radius,FVector& Point)
    {
        if(&Ch==&Other||!Other.GetController()||Other.bMannequin||!Other.Record())return false;
        const UCapsuleComponent* Body=Other.GetCapsuleComponent();
        if(!Body->IsQueryCollisionEnabled())return false;
        const FVector Spot=Body->GetComponentLocation()+FVector::UpVector*(Body->GetScaledCapsuleHalfHeight()*.22);
        const FVector Delta=Spot-From;
        if(Delta.SizeSquared()>Radius*Radius||(Delta.GetSafeNormal()|Facing)<MinDot)return false;
        // An overlap, capsule or actor reference does not grant a sighting.
        FHitResult Hit;
        if(Ch.GetWorld()->LineTraceSingleByChannel(Hit,From,Spot,ECC_Visibility,
           FCollisionQueryParams(SCENE_QUERY_STAT(RivalVision),false,&Ch))&&Hit.GetActor()!=&Other)return false;
        Point=Spot;
        return true;
    }

    static bool Blocked(const ARidgeCharacter& Ch,const FVector& Delta,FHitResult& Hit)
    {
        const auto* Body=Ch.GetCapsuleComponent();
        const float Radius=Body->GetScaledCapsuleRadius()-1.f;
        const float Height=FMath::Max(Radius,Body->GetScaledCapsuleHalfHeight()-1.f);
        const FVector A=Ch.GetActorLocation();
        return Ch.GetWorld()->SweepSingleByChannel(Hit,A,A+Delta,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius,Height),FCollisionQueryParams(SCENE_QUERY_STAT(RivalMove),false,&Ch));
    }

    static bool SolidEnd(const ARidgeCharacter& Ch,const FVector& Delta)
    {
        const FVector End=Ch.FootPoint()+Delta;
        FHitResult Hit;
        return Ch.GetWorld()->LineTraceSingleByChannel(Hit,End+FVector(0,0,20),End-FVector(0,0,22),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(RivalLanding),false,&Ch))&&Hit.ImpactNormal.Z>.76;
    }

    static bool CanPass(const ARidgeCharacter& Ch,const FVector& Delta)
    {
        FHitResult Hit;
        return !Blocked(Ch,Delta,Hit)&&SolidEnd(Ch,Delta);
    }
}

ARidgeRivalController::ARidgeRivalController(const FObjectInitializer& ObjectInitializer)
    :Super(ObjectInitializer)
{
    bWantsPlayerState=true;
    bSetControlRotationFromPawnOrientation=false;
    PrimaryActorTick.bCanEverTick=true;
}

void ARidgeRivalController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if(auto* State=GetPlayerState<ARidgePlayerState>())State->SetIsABot(true);
}

void ARidgeRivalController::OnUnPossess()
{
    StopRace();
    if(auto* Ch=Cast<ARidgeCharacter>(GetPawn()))Sights(*Ch,0.f,false);
    OnInteract.Unbind();
    OnSignal.Unbind();
    Super::OnUnPossess();
}

void ARidgeRivalController::UpdateControlRotation(float Dt,bool bUpdatePawn)
{
    // AAIController normally zeroes pitch on any frame without a focus actor.
    // Here, aim follows what was actually seen, without giving a focus actor
    // to the engine that could track a departing player through a wall.
    if(!IsRacing()&&!bWatching)Super::UpdateControlRotation(Dt,bUpdatePawn);
}

void ARidgeRivalController::StopRace()
{
    if(!HasAuthority())return;
    if(auto* Ch=Cast<ARidgeCharacter>(GetPawn()))
    {
        Ch->bHoldingSpace=false;
        Ch->bSingleAim=Ch->bFreeLook=false;
        Ch->FreeYaw=Ch->FreePitch=0;
        Ch->StopJumping();
        Ch->Modifiers(false,false,0,0,false);
        if(!Ch->Transit.IsBusy()&&Ch->Stance!=ERidgeStance::Standing)Ch->SetPosture(ERidgeStance::Standing,false);
    }
    bWatching=bEaseOff=false;
    RouteIndex=INDEX_NONE;
    Route.Reset();Stops.Reset();VisibleRunner.Reset();
    bManualStops=false;
    bUsedStop=false;
    Dwell=0;
    Play=EPlay::Travel;
    DetourUntil=0;
}

void ARidgeRivalController::SetRoute(const TArray<FVector>& Points,bool bLoop,int32 Seed)
{
    if(!HasAuthority())return;
    StopRace();
    Laps=0;
    ActionCounts.Reset();
    LastGait=NAME_None;
    LastStance=ERidgeStance::Standing;
    LastTransit=ERidgeAction::Free;
    LastLean=LastReach=0;
    bLastSlow=bLastLook=false;
    if(Points.IsEmpty())return;
    for(const FVector& Point:Points)
    {
        if(Point.ContainsNaN())
        {
            UE_LOG(LogTemp,Warning,TEXT("Ridge rival rejected a non-finite waypoint"));
            return;
        }
    }
    Route=Points;
    RouteIndex=0;
    bLoopRoute=bLoop;
    Choices.Initialize(Seed);
    MoveSide=Choices.RandRange(0,1)?1:-1;
    PassSide=MoveSide;
    ComboIndex=Choices.RandRange(0,3);
    const float Now=GetWorld()->GetTimeSeconds();
    LastProgress=NextScan=ReactAt=NextPulse=NextPlay=Now;
    NextItem=Now+.4f;
    NextLook=Now+Choices.FRandRange(.6f,1.6f);
    LookEnds=0;
    Closest=DBL_MAX;
}

void ARidgeRivalController::SetInteractionStops(const TArray<int32>& Indices)
{
    if(!HasAuthority())return;
    bManualStops=true;
    Stops.Reset();
    for(int32 I:Indices)
    {
        if(Route.IsValidIndex(I))Stops.Add(I);
        else UE_LOG(LogTemp,Warning,TEXT("Ridge rival stop %d outside route length %d"),I,Route.Num());
    }
}

void ARidgeRivalController::Count(FName Action)
{
    ++ActionCounts.FindOrAdd(Action);
}

FString ARidgeRivalController::GetActionSummary()const
{
    TArray<FName> Names;
    ActionCounts.GetKeys(Names);
    Names.Sort([](const FName& A,const FName& B){return A.LexicalLess(B);});
    FString Summary=FString::Printf(TEXT("waypoint=%d laps=%d"),RouteIndex,Laps);
    for(FName K:Names)Summary+=FString::Printf(TEXT(" %s=%d"),*K.ToString(),GetActionCount(K));
    return Summary;
}

void ARidgeRivalController::ObserveActions(const ARidgeCharacter& Ch)
{
    // Count changes that the shared character accepted, never planned moves.
    if(Ch.Stance!=LastStance)
    {
        if(Ch.Stance==ERidgeStance::Low)Count(TEXT("Crouch"));
        if(Ch.Stance==ERidgeStance::Prone)Count(TEXT("Prone"));
        LastStance=Ch.Stance;
    }
    if(Ch.Transit.Kind!=LastTransit)
    {
        switch(Ch.Transit.Kind)
        {
        case ERidgeAction::Climb:Count(TEXT("Climb"));break;
        case ERidgeAction::Vault:Count(TEXT("Vault"));break;
        case ERidgeAction::Slide:Count(TEXT("Slide"));break;
        case ERidgeAction::DodgeLeft:
        case ERidgeAction::DodgeRight:Count(TEXT("Dodge"));break;
        default:break;
        }
        LastTransit=Ch.Transit.Kind;
    }
    if(Ch.Lean&&Ch.Lean!=LastLean)Count(TEXT("Lean"));
    if(Ch.Lean&&Ch.bSlow&&(!bLastSlow||Ch.Lean!=LastLean))Count(TEXT("SlowLean"));
    if(Ch.Reach&&Ch.Reach!=LastReach)Count(TEXT("Step"));
    if(Ch.bFreeLook&&!bLastLook)Count(TEXT("Look"));
    LastLean=Ch.Lean;LastReach=Ch.Reach;bLastSlow=Ch.bSlow;bLastLook=Ch.bFreeLook;
    FName Gait=NAME_None;
    if(Ch.GetCharacterMovement()->IsFalling()&&Ch.GetVelocity().Z>50)Gait=TEXT("Jump");
    else if(Ch.GetCharacterMovement()->IsMovingOnGround()&&Ch.GetVelocity().Size2D()>18)
    {
        if(Ch.Stance==ERidgeStance::Prone)Gait=TEXT("Crawl");
        else if(Ch.Stance==ERidgeStance::Standing)
            Gait=Ch.Sprinting()?TEXT("Sprint"):Ch.bWalk?TEXT("Walk"):TEXT("Run");
    }
    if(!Gait.IsNone()&&Gait!=LastGait)Count(Gait);
    LastGait=Gait;
}

void ARidgeRivalController::AdvancePoint(float Now)
{
    Dwell=0;bUsedStop=false;
    DetourUntil=0;
    Closest=DBL_MAX;LastProgress=Now;
    if(++RouteIndex<Route.Num())return;
    ++Laps;
    if(!bLoopRoute){StopRace();return;}
    RouteIndex=0;
}

bool ARidgeRivalController::ProcessStop(ARidgeCharacter& Ch,float Dt,float Now,double Distance)
{
    if(!Ch.GetCharacterMovement()->IsMovingOnGround()||FMath::Abs(Ch.FootPoint().Z-Route[RouteIndex].Z)>72)
        return false;
    bool bStop=Stops.Contains(RouteIndex);
    if(!bManualStops&&Distance<80)
    {
        if(auto* Station=Ch.Nearest())
            bStop=Station->Kind==ERidgeStation::Supply||Station->Kind==ERidgeStation::Recorder||Station->Kind==ERidgeStation::Return;
    }
    if(!bStop)
    {
        if(Distance<=76)AdvancePoint(Now);
        return !IsRacing();
    }
    if(Distance>StopRadius&&(!bUsedStop||Distance>StopRadius+24))
    {
        Dwell=0;
        return false;
    }
    Play=EPlay::Travel;
    Ch.Modifiers(false,false,0,0,false);
    Ch.bFreeLook=false;Ch.FreeYaw=Ch.FreePitch=0;
    LastProgress=Now;
    if(Ch.GetVelocity().Size2D()>38)return true;
    Dwell+=Dt;
    if(!bUsedStop&&Dwell>=.18f)
    {
        // Mark before invoking user code. A completed extraction may unpossess
        // this runner, destroy the competition or replace this route immediately.
        bUsedStop=true;
        Count(TEXT("Interact"));
        if(OnInteract.IsBound())OnInteract.Execute();else Ch.UseLocal();
        return true;
    }
    if(Dwell>=FMath::Max(.55f,StopSeconds))AdvancePoint(Now);
    return true;
}

void ARidgeRivalController::Scan(const ARidgeCharacter& Ch,float Now)
{
    NextScan=Now+Choices.FRandRange(.079f,.126f)/(1.f+.19f*SkillRank);
    const FVector Eye=RidgeRace::Eyes(Ch);
    const FVector Heading=Ch.AimHeading().Vector();
    const float Radius=FMath::Clamp(SightRadius,0.f,100000.f);
    const double MinDot=FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfViewDegrees,5.f,89.f)));
    TArray<FOverlapResult> Nearby;
    if(Radius>0)GetWorld()->OverlapMultiByObjectType(Nearby,Eye,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Radius),FCollisionQueryParams(SCENE_QUERY_STAT(RivalScan),false,&Ch));

    ARidgeCharacter* Seen=nullptr;
    double Best=DBL_MAX;
    for(const auto& Result:Nearby)
    {
        auto* Other=Cast<ARidgeCharacter>(Result.GetActor());
        FVector Point;
        if(!IsValid(Other)||!RidgeRace::Visible(Ch,*Other,Eye,Heading,MinDot,Radius,Point))continue;
        const double Range=FVector::Dist(Point,Eye);
        const double Priority=Range*(VisibleRunner.Get()==Other?.73:1.);
        if(Priority>=Best)continue;
        Best=Priority;
        Seen=Other;ObservedPoint=Point;ObservedDistance=float(Range);
    }
    if(Seen&&Seen!=VisibleRunner.Get())
    {
        ReactAt=Now+FMath::Max(.08f,ReactionSeconds)*Choices.FRandRange(.84f,1.19f);
        NextPlay=FMath::Max(NextPlay,ReactAt);
    }
    if(Seen)
    {
        SampledVelocity=Seen->GetVelocity().GetClampedToMaxSize(580);
        LastSeenAt=Now;
    }
    VisibleRunner=Seen;
}

void ARidgeRivalController::Face(ARidgeCharacter& Ch,const FVector& Direction,float Dt)
{
    if(Ch.Transit.IsClimb()||Direction.IsNearlyZero())return;
    const FRotator Goal=Direction.Rotation();
    FRotator Facing=GetControlRotation().GetNormalized();
    const double Limit=FMath::Min(32.f,FMath::Clamp(TurnDegreesPerSecond,60.f,540.f)*Dt);
    Facing.Yaw+=FMath::Clamp(FMath::FindDeltaAngleDegrees(Facing.Yaw,Goal.Yaw),-Limit,Limit);
    Facing.Pitch+=FMath::Clamp(FMath::Clamp(Goal.Pitch,-72.,72.)-Facing.Pitch,-Limit*.7,Limit*.7);
    Facing.Roll=0;
    SetControlRotation(Facing);
    Ch.FaceRotation(Facing,Dt);
}

void ARidgeRivalController::TrySignal(ARidgeCharacter& Ch,float Now)
{
    ARidgeCharacter* Other=VisibleRunner.Get();
    if(!Other||bHandsBusy||!OnSignal.IsBound()||Now<NextPulse||Now<ReactAt||Ch.Transit.IsClimb()||Ch.bFreeLook)return;
    const FVector Eye=RidgeRace::Eyes(Ch);
    const FVector Heading=GetControlRotation().Vector();
    FVector LivePoint;
    // Re-check at the actual input edge. Never rotate to a fresh sample here.
    if(!RidgeRace::Visible(Ch,*Other,Eye,Heading,.9962,SightRadius,LivePoint))return;
    NextPulse=Now+FMath::Max(.25f,SignalInterval)*Choices.FRandRange(.89f,1.24f);
    Count(TEXT("Signal"));
    TGuardValue<float> Sample(ConfirmedRange,float(FVector::Distance(Eye,LivePoint)));
    OnSignal.Execute();
}

void ARidgeRivalController::Sights(ARidgeCharacter& Ch,float Now,bool bFree)
{
    const bool Free=Ch.bFieldRunner&&!bHandsBusy&&!Ch.bFreeLook&&!Ch.HandlingKnife()&&!Ch.bHauling;
    // During a supported knee slide or at arm's length, forgo the full
    // shoulder mount. Pulse still applies the normal single-hand penalty.
    const float Seen=SeenRange(Now);
    const bool Slide=Ch.Transit.Kind==ERidgeAction::Slide;
    const bool Single=Free&&Seen>0.f&&(Slide||(bFree&&Seen<235.f))&&Ch.HasWeaponSupport(true);
    if(Ch.bFieldRunner)Ch.bSingleAim=Single;
    const bool Up=Single||RidgeRace::HoldSights(bSights,bFree&&Free&&!Ch.Transit.IsBusy(),
        VisibleRunner.IsValid(),Now,ReactAt,FMath::Min(.18f,.5f*ReactionSeconds),LastSeenAt);
    // Put down only what was raised here. Checks may pose an idle rival.
    if(Up||bSights)Ch.bClose=Up;
    if(Up&&!bSights)Count(TEXT("Sights"));
    bSights=Up;
}

void ARidgeRivalController::UseKit(ARidgeCharacter& Ch,float Now)
{
    URidgePack* Bag=Ch.Pack();
    if(!Bag||Now<NextItem||Ch.Transit.IsBusy()||Ch.UsingSidearm()||Ch.HandlingKnife()||Ch.bHauling)return;
    NextItem=Now+.62f;
    if((Ch.Vitals->Status.Stamina<23||Ch.Vitals->Status.Hydration<35)&&Bag->Pieces(ERidgeItem::Canteen)>0)
    {
        const int32 Before=Bag->Pieces(ERidgeItem::Canteen);
        Ch.ServerItem(ERidgeItem::Canteen,false);
        if(Bag->Pieces(ERidgeItem::Canteen)<Before)Count(TEXT("Drink"));
    }
    else if(Bag->Pieces(ERidgeItem::Scanner)&&!Bag->bScanner)
    {
        Ch.ServerCameraRig(true);
        if(Bag->bScanner)Count(TEXT("Equip"));
    }
    else if(Bag->bScanner&&Ch.Lean&&Bag->bLeftHand!=(Ch.Lean<0))
    {
        const bool Before=Bag->bLeftHand;
        Ch.ServerHand();
        if(Before!=Bag->bLeftHand)Count(TEXT("Hand"));
    }
}

FVector ARidgeRivalController::Steer(ARidgeCharacter& Ch,FVector Heading,double Distance,float Now,bool& bClimb)
{
    bClimb=false;
    if(Distance+26<Closest){Closest=Distance;LastProgress=Now;}
    const bool Stuck=Now-LastProgress>1.55f;
    if(Stuck)
    {
        LastProgress=Now;Closest=Distance;PassSide=-PassSide;
        DetourUntil=0;
    }
    const float Speed=float(Ch.GetVelocity().Size2D());
    // For an interaction the last waypoint deliberately lies inside the
    // stop radius of the prop. Steering beyond the real stopping point can
    // misread the prop itself as a detour, especially at a low seat.
    const bool Approach=Ch.bFieldRunner&&bManualStops&&Stops.Contains(RouteIndex);
    const double Travel=Approach?FMath::Max(0.,Distance-StopRadius):Distance;
    const double Range=FMath::Min(Travel,double(144.f+Speed*.15f));
    FHitResult Hit;
    if(!RidgeRace::Blocked(Ch,Heading*Range,Hit))
    {
        if(!Stuck)return Heading;
    }
    else if(Ch.bFieldRunner&&Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(FogDoorway::Panel))
    {
        // Keep the current waypoint. Do not spend the next few frames
        // sidestepping into its jamb once the opening becomes passable.
        DetourUntil=0;
        return FVector::ZeroVector;
    }
    else if(const auto* Barrier=Cast<ARidgeBarrier>(Hit.GetActor()))
    {
        const float Rise=Barrier->GetActorLocation().Z+Barrier->HalfSize.Z-Ch.FootPoint().Z;
        if(!Stuck&&Barrier->ActorHasTag(TEXT("Obstacle"))&&Rise>=Ch.Spec.StepHeight&&Rise<=Ch.Spec.MaxClimb
           &&(-Hit.ImpactNormal.GetSafeNormal2D()|Heading)>.6)
        {
            // A route crossing a measured obstacle still needs a genuine,
            // sustained Space press and a successful character clearance probe.
            bClimb=true;
            return Heading;
        }
    }
    if(Now<DetourUntil&&RidgeRace::CanPass(Ch,Detour*86))return Detour;

    // Briefly commit to a side around moving competitors or solid scenery.
    // A blocked waypoint is never marked as visited to recover progress.
    const double TestLength=FMath::Clamp(Range,87.,157.);
    for(float Angle:{30.f,57.f,84.f,109.f,142.f})
    {
        for(int32 Side:{PassSide,-PassSide})
        {
            const FVector Test=Heading.RotateAngleAxis(Angle*Side,FVector::UpVector);
            if(!RidgeRace::CanPass(Ch,Test*TestLength))continue;
            PassSide=Side;
            Detour=Test;DetourUntil=Now+.31f;
            return Test;
        }
    }
    return FVector::ZeroVector;
}

void ARidgeRivalController::ChoosePlay(ARidgeCharacter& Ch,float Now,const FVector& Heading)
{
    if(Play!=EPlay::Travel||!VisibleRunner.IsValid()||Now<ReactAt||Now<NextPlay
       ||ObservedDistance>1470||!Ch.GetCharacterMovement()->IsMovingOnGround())return;
    const float Speed=float(Ch.GetVelocity().Size2D());
    const bool bFast=Ch.Sprinting()&&Speed>326;
    const FVector Right=Ch.GetActorRightVector();
    MoveSide=-MoveSide;
    if(!RidgeRace::CanPass(Ch,Right*(MoveSide*126)))MoveSide=-MoveSide;
    const bool bRoom=RidgeRace::CanPass(Ch,Right*(MoveSide*126));
    PlayStarted=Now;
    NextPlay=Now+Choices.FRandRange(1.26f,1.79f);
    bDoSecondMove=false;
    // A player coming around a corner and a player in a long open lane
    // produce different sequences even for the same route and random seed.
    int32 Option=ComboIndex++%4;
    if(SkillRank==1)
    {
        NextPlay=Now+Choices.FRandRange(1.13f,1.57f);
        if(!bRoom&&Option==1)Option=bFast?0:3;
    }
    if(SkillRank>=2)
    {
        // Pick a movement from room in the playable scene and the last visible animation.
        NextPlay=Now+(bExpert?Choices.FRandRange(.78f,1.08f):Choices.FRandRange(.97f,1.39f));
        const bool Pursuit=ObservedDistance>920;
        const bool Advance=SampledVelocity.Size2D()>275;
        if(!bRoom)Option=bFast?0:3;
        else if(!Pursuit&&Advance&&Option!=3)Option=1;
        else if(Pursuit&&bFast&&Option==1)Option=0;
        if(Option==1&&Now-LastDuel<2.1f)Option=3;
        if(Option==1)LastDuel=Now;
    }
    if(bFast&&Option==0&&RidgeRace::CanPass(Ch,Ch.GetVelocity().GetSafeNormal2D()*257))
    {
        Ch.PressShift();
        Play=Ch.Transit.Kind==ERidgeAction::Slide?EPlay::Slide:EPlay::Recover;
    }
    else if(Option==1&&bRoom&&ObservedDistance<1140)
    {
        if(Ch.Stance!=ERidgeStance::Prone)Ch.PressProne();
        Play=Ch.Stance==ERidgeStance::Prone?EPlay::Dive:EPlay::Recover;
        NextPlay=Now+(Ch.bQuickDrop?1.73f:2.42f);
    }
    else if(Option==2&&Ch.CanJump()&&RidgeRace::CanPass(Ch,Heading*215))
    {
        Ch.Modifiers(false,false,0,0,false);
        Ch.Space(true);Ch.Space(false);
        Play=EPlay::Jump;
    }
    else if(bRoom&&ObservedDistance>234)
    {
        Play=EPlay::SideStep;
    }
    else Play=EPlay::Feint;
}

void ARidgeRivalController::Drive(ARidgeCharacter& Ch,FVector Heading,double Distance,float Now,float Dt,bool bClimb)
{
    const bool Ground=Ch.GetCharacterMovement()->IsMovingOnGround();
    const bool NearStop=Distance<240&&(Stops.Contains(RouteIndex)||!bManualStops);
    const bool Attention=VisibleRunner.IsValid()&&Now>=ReactAt;
    FVector ToSeen=ObservedPoint-RidgeRace::Eyes(Ch);
    if(SkillRank>=1&&Attention)
    {
        const float Delay=FMath::Clamp(Now-LastSeenAt,0.f,.11f);
        ToSeen+=SampledVelocity*Delay*(SkillRank==1?.4f:SkillRank==2?.72f:1.f);
    }
    const bool Looking=Attention&&!bClimb&&!Ch.bHoldingSpace&&(bExpert||(Heading|ToSeen.GetSafeNormal2D())>-.56-.165*SkillRank);
    const bool Engage=SkillRank>=1&&Looking&&Distance>195&&ObservedDistance<890+290*SkillRank;
    const bool TravelOnly=bClimb||Ch.bHoldingSpace||(NearStop&&!Engage);
    if(TravelOnly)Play=EPlay::Travel;
    if(!TravelOnly&&Looking)ChoosePlay(Ch,Now,Heading);
    if(Ch.Transit.IsBusy())return;

    const float Age=Now-PlayStarted;
    const bool Quick=Ch.bQuickDrop;
    bool Walk=NearStop&&Distance<155;
    int32 Tilt=0,ReachSide=0;
    bool Slow=false;
    float Swerve=0;
    switch(Play)
    {
    case EPlay::SideStep:
        if(Age<.55f)
        {
            ReachSide=MoveSide;Tilt=MoveSide;Slow=true;
            Ch.Modifiers(false,false,Tilt,ReachSide,true);
            // Shift while Alt+side remains depressed must not cancel the step.
            if(Age>.14f&&Ch.Stance==ERidgeStance::Standing&&Ch.Reach)Ch.PressShift();
        }
        else if(Age<.88f){Walk=true;Tilt=-MoveSide;Swerve=-.36f*MoveSide;}
        else Play=EPlay::Recover;
        break;
    case EPlay::Feint:
        if(Age<.58f)
        {
            Tilt=Age<.31f?MoveSide:-MoveSide;
            Walk=Age<.18f;Swerve=Tilt*.53f;
        }
        else Play=EPlay::Recover;
        break;
    case EPlay::Jump:
        if(!Ground||Age<.14f)Swerve=MoveSide*.32f;
        else Play=EPlay::Recover;
        break;
    case EPlay::Slide:
        if(Age<.91f){Tilt=MoveSide;Walk=true;}
        else Play=EPlay::Recover;
        break;
    case EPlay::Dive:
        if(Age>=(Quick?.36f:1.06f)&&!bDoSecondMove&&Ground)
        {
            bDoSecondMove=true;
            if(Ch.Stance==ERidgeStance::Prone&&RidgeRace::CanPass(Ch,Ch.GetActorRightVector()*(MoveSide*121)))
            {
                Ch.Modifiers(false,false,MoveSide,0,false);
                Ch.Space(true);Ch.Space(false);
                if(Ch.Transit.IsBusy())return;
            }
        }
        if(Age>(Quick?1.03f:1.72f))Play=EPlay::Recover;
        break;
    default:break;
    }
    if(Play==EPlay::Recover||Play==EPlay::Travel)
    {
        if(Ground&&Ch.Stance!=ERidgeStance::Standing)Ch.SetPosture(ERidgeStance::Standing,false);
        Play=EPlay::Travel;
    }

    // While searching, the body continues along the route independently of gaze.
    if(!Attention&&!TravelOnly&&Play==EPlay::Travel&&Now>=NextLook)
    {
        LookEnds=Now+.54f;
        NextLook=Now+Choices.FRandRange(2.1f,3.9f);
        MoveSide=-MoveSide;
    }
    Ch.bFreeLook=!Attention&&!TravelOnly&&Now<LookEnds;
    if(Ch.bFreeLook)
    {
        const float Blend=FMath::Sin((LookEnds-Now)*PI/.54f);
        Ch.FreeYaw=MoveSide*47.f*Blend;Ch.FreePitch=3.f*Blend;
    }
    else Ch.FreePitch=Ch.FreeYaw=0;

    Face(Ch,Looking?ToSeen:Heading,Dt);
    if(Engage&&Play==EPlay::Travel&&!ReachSide)
    {
        const FVector Across=Ch.GetActorRightVector()*(MoveSide*126);
        if(!RidgeRace::CanPass(Ch,Across))MoveSide=-MoveSide;
        Swerve=MoveSide*(.29f+.18f*SkillRank);
        Tilt=MoveSide;
        if(ObservedDistance>900)Walk=true;
    }
    if(Swerve!=0)
    {
        const FVector Curved=(Heading+Ch.GetActorRightVector()*Swerve).GetSafeNormal2D();
        if(RidgeRace::CanPass(Ch,Curved*123))Heading=Curved;
    }
    const float Forward=float(Heading|Ch.GetActorForwardVector());
    const float Side=float(Heading|Ch.GetActorRightVector());
    const bool Sprint=Play==EPlay::Travel&&!Walk&&Distance>264&&Forward>.63f
        &&Ch.Stance==ERidgeStance::Standing&&!Ch.Vitals->bExhausted&&Ch.Vitals->Status.Stamina>12;
    // Raised only while already slow or leaning. A run keeps the rifle low.
    Sights(Ch,Now,!Sprint&&!bClimb&&!Ch.bHoldingSpace&&(Looking||!Attention)&&
        (Walk||Tilt||Ch.Stance!=ERidgeStance::Standing));
    Ch.Modifiers(Sprint,Walk,Tilt,ReachSide,Slow);
    if(bClimb&&Ground&&Forward>.79f&&Ch.Stance==ERidgeStance::Standing&&!Ch.bHoldingSpace)
    {
        HoldStart=Now;
        Ch.Space(true);
    }
    if(Ch.bHoldingSpace&&Now-HoldStart>.93f)Ch.Space(false);
    const float Amount=NearStop?FMath::Clamp(float(Distance/108.),.34f,1.f):1.f;
    if(!ReachSide)Ch.MoveAxes(Forward*Amount,Side*Amount);
}

void ARidgeRivalController::Watch()
{
    if(!HasAuthority()||bWatching)return;
    StopRace();bWatching=true;
    NextScan=GetWorld()->GetTimeSeconds();
}
void ARidgeRivalController::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!HasAuthority()||Dt<=0)return;
    auto* Ch=Cast<ARidgeCharacter>(GetPawn());
    if(!bWatching&&!IsRacing())
    {
        if(IsValid(Ch)&&bSights)Sights(*Ch,0.f,false);
        return;
    }
    if(!IsValid(Ch)||Ch->bMannequin||!Ch->Record()||!Ch->Vitals)return;
    ObserveActions(*Ch);
    const float Now=GetWorld()->GetTimeSeconds();
    // Watch() normally scans and tracks. During glare even a stationary
    // defender must lose the sample, then reacquire and react again.
    const bool Blind=Ch->bFieldRunner&&Ch->Clinical&&Ch->Clinical->Drive.Dazzle>.28f;
    if(Blind||Ch->Pose.CastTop>0.f)
    {
        VisibleRunner.Reset();ObservedPoint=SampledVelocity=FVector::ZeroVector;
        LastSeenAt=-100.f;ObservedDistance=0.f;LastProgress=NextScan=Now;
        Sights(*Ch,Now,false);
        Ch->Modifiers(false,false,0,0,false);
        return;
    }
    if(Now>=NextScan)Scan(*Ch,Now);
    if(PullCase>=0||Ch->bHauling||Ch->Pose.PistolReload>=0.f||Ch->HandlingKnife())
    {
        Sights(*Ch,Now,false);
        Ch->Modifiers(false,true,0,0,false);
        if(BackStep&&Ch->bHauling&&!HasContact())Ch->MoveAxes(-.7f,0.f);
        if(Ch->bKnifeOut&&SeenRange(Now)>0.f)
        {
            Face(*Ch,ObservedPoint-RidgeRace::Eyes(*Ch),Dt);
            if(Ch->Pose.Blade>=1.f&&Ch->Pose.BladeSwing<0.f)TrySignal(*Ch,Now);
        }
        LastProgress=Now;
        return;
    }
    if(bEaseOff||Ch->Pose.PackStyle>=0)
    {
        // Keep the route and last legitimate sighting, relinquish movement
        // input and let character braking do the work. Hands are occupied.
        bEaseOff=false;
        Sights(*Ch,Now,false);
        Ch->Modifiers(false,false,0,0,false);
        LastProgress=Now;
        return;
    }
    if(bWatching)
    {
        Sights(*Ch,Now,true);
        if(Ch->Transit.IsBusy())return;
        if(VisibleRunner.IsValid()&&Now>=ReactAt)
        {
            Face(*Ch,ObservedPoint-RidgeRace::Eyes(*Ch),Dt);
            TrySignal(*Ch,Now);
        }
        else if(!VisibleRunner.IsValid())
        {
            // Look around locally. No target information survives a lost sighting.
            const float Rate=23.f+6.f*SkillRank;
            Face(*Ch,FRotator(-3,GetControlRotation().Yaw+Rate*Dt,0).Vector(),Dt);
        }
        UseKit(*Ch,Now);return;
    }
    if(Ch->Transit.IsBusy())
    {
        if(Ch->bHoldingSpace)Ch->Space(false);
        Sights(*Ch,Now,false);
        LastProgress=Now;
        if(!Ch->Transit.IsClimb())TrySignal(*Ch,Now);
        return;
    }
    const FVector Feet=Ch->FootPoint();
    if(ProcessStop(*Ch,Dt,Now,FVector::Dist2D(Route[RouteIndex],Feet)))
    {
        if(SkillRank>=2&&VisibleRunner.IsValid()&&Now>=ReactAt)
        {
            Face(*Ch,ObservedPoint-RidgeRace::Eyes(*Ch),Dt);
            TrySignal(*Ch,Now);
        }
        // Finishing a stop may have released this pawn.
        if(GetPawn()==Ch)Sights(*Ch,Now,SkillRank>=2);
        return;
    }
    UseKit(*Ch,Now);
    const FVector Delta=Route[RouteIndex]-Feet;
    const double Distance=Delta.Size2D();
    bool bClimb=false;
    FVector Heading=Delta.GetSafeNormal2D();
    if(Ch->GetCharacterMovement()->IsMovingOnGround())
    {
        Heading=Steer(*Ch,Heading,Distance,Now,bClimb);
        if(Heading.IsNearlyZero()&&Ch->bFieldRunner)
        {
            Face(*Ch,VisibleRunner.IsValid()?ObservedPoint-RidgeRace::Eyes(*Ch):Delta,Dt);
            Ch->Modifiers(false,false,0,0,false);
            Sights(*Ch,Now,true);
            TrySignal(*Ch,Now);
            return;
        }
    }
    Drive(*Ch,Heading,Distance,Now,Dt,bClimb);
    if(Ch->Transit.IsBusy())Sights(*Ch,Now,false);
    if(!bClimb)TrySignal(*Ch,Now);
}
