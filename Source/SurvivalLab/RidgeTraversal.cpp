#include "RidgeCharacter.h"
#include "ClinicBody.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace
{
    constexpr float FloorGap=2.f;
    float Smooth(float F){F=FMath::Clamp(F,0.f,1.f);return F*F*(3.f-2.f*F);}
    float DirectionScale(const ARidgeCharacter* R,const FVector& Axis)
    {
        if(Axis.IsNearlyZero())return 1;
        const FVector Unit=R->GetActorTransform().InverseTransformVectorNoScale(Axis.GetSafeNormal2D());
        const float Scale=Unit.X<0?R->Spec.Backward:1.f;
        return FMath::Sqrt(FMath::Square(Unit.X*Scale)+FMath::Square(Unit.Y*R->Spec.Strafe));
    }
}
float URidgeMotion::GetMaxSpeed()const
{
    auto* R=Cast<ARidgeCharacter>(CharacterOwner);
    if(!R)return Super::GetMaxSpeed();
    if(R->Transit.IsBusy())return 760.f;
    const FRidgeMovementSpec& D=R->Spec;
    float V=R->Stance==ERidgeStance::Prone?D.Crawl:R->Stance==ERidgeStance::Low?D.Crouched:R->bWalk?D.Walk:R->Sprinting()?D.Sprint:D.Run;
    const auto* Kit=R->Pack();
    const float Weight=Kit?FMath::Clamp((Kit->Kg()-2.f)*.022f,0.f,.3f):0.f;
    if(R->bFieldRunner&&R->Stance==ERidgeStance::Standing)
    {
        if(R->bClose)V=FMath::Min(V,D.Walk*1.08f);
        else if(R->Lean)V=FMath::Min(V,D.Walk*1.24f);
        else if(R->RushRemaining>0&&IsMovingOnGround())V*=1.16f;
    }
    V*=DirectionScale(R,Acceleration)*(1.f-Weight)*(1.f-R->WadeDrag);
    if(R->Clinical&&R->Clinical->Drive.bReady)
    {
        const auto& State=R->Clinical->Drive;
        if(!State.bMobile)return 0.f;
        if(!State.bWalk)V*=State.bCrawl?.30f:.55f;
        if(State.Focus>0||State.Brake>0)V=FMath::Min(V,D.Walk);
    }
    if(R->bHauling&&GetNetMode()!=NM_Standalone)V=FMath::Min(123.f,V);
    if(R->Reach!=0)V=0;
    return V;
}
float ARidgeCharacter::LoadFraction()const
{
    const auto* Items=Pack();
    const float Mass=(bFieldRunner?FieldMass:0.f)+(Items?Items->Kg():0.f);
    return FMath::Clamp((Mass-3.f)/32.f,0.f,1.f);
}
float URidgeMotion::GetMaxAcceleration()const
{
    const auto* R=Cast<ARidgeCharacter>(CharacterOwner);
    if(!R)return Super::GetMaxAcceleration();
    if(!IsMovingOnGround())return R->Spec.Acceleration;
    // A light first step responds quickly. Pushing a loaded kit up to
    // sprint speed takes longer, without changing the directional limits.
    const float Start=1.f-FMath::SmoothStep(0.f,180.f,float(Velocity.Size2D()));
    return R->Spec.Acceleration*(1.f+.23f*Start)*(1.f-.32f*R->LoadFraction());
}
void URidgeMotion::CalcVelocity(float Dt,float Grip,bool Fluid,float Decel)
{
    if(auto* R=Cast<ARidgeCharacter>(CharacterOwner);R&&IsMovingOnGround()&&!Fluid)
    {
        const float Load=R->LoadFraction();
        const float Speed=FMath::SmoothStep(65.f,405.f,float(Velocity.Size2D()));
        const float Across=FMath::Clamp(1.f-float(Velocity.GetSafeNormal2D()|Acceleration.GetSafeNormal2D()),0.f,1.f);
        Grip*=FMath::Lerp(.82f,.31f,Speed*Across)*(1.f-.39f*Load);
        Decel*=1.f-.33f*Load;
    }
    Super::CalcVelocity(Dt,Grip,Fluid,Decel);
}
bool URidgeMotion::DoJump(bool Replay,float Dt)
{
    if(const auto* Ch=Cast<ARidgeCharacter>(CharacterOwner);Ch&&Ch->Clinical&&Ch->Clinical->Drive.bReady&&
        (!Ch->Clinical->Drive.bJump||Ch->Stance==ERidgeStance::Prone))return false;
    // Choose the same assistance on local prediction and on the server. Keep
    // normal jumps, falls, vaults and the vertical impulse completely intact.
    const bool Takeoff=IsMovingOnGround();
    auto* Runner=Cast<ARidgeCharacter>(CharacterOwner);
    if(Takeoff)
    {
        if(Runner&&!Replay&&(Runner->Vitals->bExhausted||Runner->Vitals->Status.Stamina<9.f))return false;
        PlatformIn=FVector::ZeroVector;
        if(auto* Ch=Cast<ARidgeCharacter>(CharacterOwner))
        {
            FRidgeTransit Plan;
            if(Ch->ProbeLedge(Plan)==ERidgeApproach::Jump)
                PlatformIn=(Plan.Destination-Plan.Lip).GetSafeNormal2D();
        }
        // A reachable ascending foothold is a new step, not a repeated
        // flat sprint takeoff. Keep paying its stamina and landing cost.
        if(Runner&&!Replay&&PlatformIn.IsZero()&&Runner->Clock()-Runner->LastLand<.265f)return false;
    }
    const bool Jumped=Super::DoJump(Replay,Dt);
    if(!Jumped)PlatformIn=FVector::ZeroVector;
    if(Jumped&&Takeoff&&Runner)
    {
        const float Load=Runner->LoadFraction();
        const float Sprint=FMath::SmoothStep(300.f,490.f,float(Velocity.Size2D()));
        // Preserve the trajectory checked for an actual platform jump. A
        // plain sprint takeoff costs horizontal speed and recovery instead.
        if(PlatformIn.IsZero())
        {
            const float Push=1.f-Sprint*(.18f+.13f*Load);
            Velocity.X*=Push;Velocity.Y*=Push;
        }
        if(!Replay)Runner->Vitals->Exercise(.81f+.7f*Sprint+.5f*Load,.56f);
    }
    return Jumped;
}
float URidgeMotion::BoostAirControl(float Dt,float Control,const FVector& Input)
{
    // From rest at the lip, the wall has already stopped horizontal motion.
    // Restore input authority for the push off, never supply input or move
    // the capsule directly. Letting go or turning away cancels the assistance.
    if(!PlatformIn.IsZero()&&Velocity.SizeSquared2D()<FMath::Square(166.f)&&
       (Input.GetSafeNormal2D()|PlatformIn)>.58f&&Control>0)
        return 1.f;
    return Super::BoostAirControl(Dt,Control,Input);
}
bool URidgeMotion::IsValidLandingSpot(const FVector& At,const FHitResult& Hit)const
{
    // The rounded foot can touch the front corner while still going up.
    // Keep collision and sliding, but don't end a jump against that corner.
    if(Velocity.Z>0&&!PlatformIn.IsZero()&&Cast<ARidgeBarrier>(Hit.GetActor()))return false;
    return Super::IsValidLandingSpot(At,Hit);
}
void URidgeMotion::PhysCustom(float Dt,int32 Iterations)
{
    auto* R=Cast<ARidgeCharacter>(CharacterOwner);
    if(R&&R->Transit.IsBusy()){R->AdvanceTransit(Dt);return;}
    Super::PhysCustom(Dt,Iterations);
}
float ARidgeCharacter::Clock()const
{
    const auto* GS=GetWorld()->GetGameState();
    return GS?GS->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}
FVector ARidgeCharacter::FootPoint()const
{
    return GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+FloorGap);
}
bool ARidgeCharacter::CanPointOnLedge()const
{
    // Pointing over the lip is a pose only. It never supplies shooting support.
    if(Transit.Kind!=ERidgeAction::Climb||!bFieldRunner||bRangeSafe||UsingSidearm()||HandlingKnife()||
       Pose.SwitchHands>0.f||Pose.Sling>0.f||Pose.ReloadPhase>=0.f||Pose.DrawPhase>=0.f||
       Pose.PackStyle>=0||Pose.Aid.Blend>0.f||bHauling)return false;
    const auto* Bag=Pack();
    const auto Rise=Transit.Lip.Z-Transit.Start.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+FloorGap;
    return (Transit.bAirCatch||Rise>63.)&&Bag&&Bag->bScanner&&Bag->Pieces(ERidgeItem::Scanner)>0;
}
bool ARidgeCharacter::HasWeaponSupport(bool OneHand)const
{
    const auto* Move=GetCharacterMovement();
    // A knee slide follows its floor in custom movement. Losing the floor
    // clears the transit and switches to falling before the next shot.
    if(Transit.Kind==ERidgeAction::Slide)
        return OneHand&&Move->MovementMode==MOVE_Custom&&Stance==ERidgeStance::Low&&KneeSpeed>0.f;
    return !Transit.IsBusy()&&Move->IsMovingOnGround();
}
bool ARidgeCharacter::Sprinting()const
{
    if(Clinical&&Clinical->Drive.bReady&&(!Clinical->Drive.bRun||Clinical->Drive.bAim||Clinical->Drive.Focus>0||Clinical->Drive.Brake>0))return false;
    return bSprint&&!(bFieldRunner&&(bClose||Lean))&&!bWalk&&!Reach&&!Vitals->bExhausted&&Stance==ERidgeStance::Standing
        && FVector::DotProduct(GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D(),GetActorForwardVector())>.5f;
}
void ARidgeCharacter::MoveAxes(float X,float Y)
{
    if(Transit.IsBusy()||bMannequin||Reach)return;
    const auto V=FVector(X,Y,0).GetClampedToMaxSize(1);
    AddMovementInput(GetActorForwardVector(),V.X);
    AddMovementInput(GetActorRightVector(),V.Y);
    if((FMath::Abs(X)+FMath::Abs(Y))>.1&&HasAuthority())
        if(auto* R=Record();R&&R->StartTimeSeconds<=0)R->StartTimeSeconds=Clock();
}
void ARidgeCharacter::Modifiers(bool Run,bool SlowWalk,int32 Tilt,int32 Side,bool Slow)
{
    Tilt=FMath::Clamp(Tilt,-1,1); Side=FMath::Clamp(Side,-1,1);
    if(Transit.IsBusy()&&Transit.Kind!=ERidgeAction::Slide){Tilt=Side=0;}
    if(Side&&(Transit.IsBusy()||GetCharacterMovement()->IsFalling()))Side=0;
    if(Side)
    {
        FHitResult Hit;
        const FVector Start=GetActorLocation();
        const auto Front=GetActorForwardVector()*7.5;
        const auto Out=GetActorRightVector()*Side;
        const auto Foot=FootPoint()+Front+Out*75;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(RidgeReach),false,this);
        if(GetWorld()->SweepSingleByChannel(Hit,Start,Start+Out*64,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(14),Params)||
            GetWorld()->SweepSingleByChannel(Hit,FootPoint()+FVector(0,0,15),Foot+FVector(0,0,15),FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(9),Params)||
            !GetWorld()->LineTraceSingleByChannel(Hit,Foot+FVector(0,0,13),Foot-FVector(0,0,18),ECC_Visibility,Params)||Hit.ImpactNormal.Z<.68)
            Side=0;
    }
    if(Run==bSprint&&SlowWalk==bWalk&&Lean==Tilt&&Side==Reach&&Slow==bSlow)return;
    if(Side&&!Reach)GetCharacterMovement()->StopMovementImmediately();
    bSprint=Run;bWalk=SlowWalk;Lean=Tilt;Reach=Side;bSlow=Slow;
    if(!HasAuthority())ServerModifiers(Run,SlowWalk,Tilt,Side,Slow);
}
void ARidgeCharacter::ServerModifiers_Implementation(bool Run,bool SlowWalk,int8 Tilt,int8 Side,bool Slow){Modifiers(Run,SlowWalk,Tilt,Side,Slow);}
void ARidgeCharacter::OnRep_Stance(){ UpdateCapsule();OnPostureChanged(Stance); }
void ARidgeCharacter::UpdateCapsule()
{
    UCapsuleComponent* C=GetCapsuleComponent();
    const float Old=C->GetUnscaledCapsuleHalfHeight();
    const float Height=Stance==ERidgeStance::Standing?Spec.StandingHeight*.5f:Stance==ERidgeStance::Low?Spec.CrouchHalfHeight:Spec.ProneHalfHeight;
    const float Change=Height-Old;
    if(FMath::IsNearlyZero(Change))return;
    const FVector Lift(0,0,Change);
    const bool bAdjust=GetLocalRole()!=ROLE_SimulatedProxy;
    if(bAdjust&&Change>0)SetActorLocation(GetActorLocation()+Lift,false,nullptr,ETeleportType::TeleportPhysics);
    C->SetCapsuleSize(Spec.Radius,Height,true);
    if(bAdjust&&Change<0)SetActorLocation(GetActorLocation()+Lift,false,nullptr,ETeleportType::TeleportPhysics);
    if(bAdjust)EyeHeightOffset-=Change;
    GetMesh()->SetRelativeLocation(FVector(0,0,-Height-FloorGap));
    CacheInitialMeshOffset(GetMesh()->GetRelativeLocation(),GetMesh()->GetRelativeRotation());
    // The weapon and magazines are children of the capsule. Its centre
    // just moved, whereas the feet and the evaluated wrists stayed put.
    if(LinkProp)RefreshFieldProp();
    GetCharacterMovement()->bForceNextFloorCheck=true;
}
bool ARidgeCharacter::SetPosture(ERidgeStance Desired,bool Quick)
{
    if(uint8(Desired)>uint8(ERidgeStance::Prone)||bMannequin||Transit.IsBusy()||GetCharacterMovement()->IsFalling())return false;
    if(Desired==Stance)return true;
    if(Clinical->Drive.bReady&&(!Clinical->Drive.bMobile||(!Clinical->Drive.bWalk&&Desired!=ERidgeStance::Prone)))return false;
    const float H=Desired==ERidgeStance::Standing?Spec.StandingHeight*.5f:Desired==ERidgeStance::Low?Spec.CrouchHalfHeight:Spec.ProneHalfHeight;
    if(H>GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight())
    {
        const FVector Centre=FootPoint()+FVector(0,0,H+FloorGap);
        if(GetWorld()->OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Spec.Radius-.25f,H-.25f),FCollisionQueryParams(SCENE_QUERY_STAT(RidgeStand),false,this)))
        {
            if(IsLocallyControlled())Say(TEXT("上方空间不足"));
            return false;
        }
    }
    bQuickDrop=Desired==ERidgeStance::Prone&&Quick&&Stance==ERidgeStance::Standing&&GetVelocity().Size2D()>285;
    Stance=Desired;
    if(Stance!=ERidgeStance::Standing)bSprint=false;
    OnRep_Stance();
    if(!HasAuthority())ServerStance(Desired,bQuickDrop);
    ForceNetUpdate();
    if(IsLocallyControlled())Cue(TEXT("shift"),.22f);
    return true;
}
void ARidgeCharacter::ServerStance_Implementation(ERidgeStance S,bool Quick)
{
    if(!SetPosture(S,Quick))ClientSetPosture(Stance);
}
void ARidgeCharacter::ClientSetPosture_Implementation(ERidgeStance S){Stance=S;OnRep_Stance();}
void ARidgeCharacter::PressShift()
{
    if(!Reach&&Sprinting()&&GetVelocity().Size2D()>318&&!Transit.IsBusy())
    {
        if(HasAuthority())PlayBurst(ERidgeAction::Slide);else ServerBurst(ERidgeAction::Slide);
    }
    else SetPosture(Stance==ERidgeStance::Low?ERidgeStance::Standing:ERidgeStance::Low,false);
}
void ARidgeCharacter::PressProne()
{
    SetPosture(Stance==ERidgeStance::Prone?ERidgeStance::Standing:ERidgeStance::Prone,Sprinting());
}
void ARidgeCharacter::OnMovementModeChanged(EMovementMode Previous,uint8 PreviousCustom)
{
    Super::OnMovementModeChanged(Previous,PreviousCustom);
    const auto* M=GetCharacterMovement();
    if(bFieldRunner&&M->IsFalling())
    {
        // Movement can leave the floor after this frame's input pass. Keep
        // the middle-button gaze, but drop aim before the pose is evaluated.
        bFreeLook=bFreeLook||bSingleAim;
        bSingleAim=bClose=false;
    }
    if(M->IsFalling()&&(Previous==MOVE_Walking||Previous==MOVE_NavWalking))LaunchFloor=FootPoint().Z;
    else if(!M->IsFalling())
    {
        LaunchFloor.Reset();
        if(auto* Motion=Cast<URidgeMotion>(GetCharacterMovement()))Motion->PlatformIn=FVector::ZeroVector;
    }
}
void ARidgeCharacter::StartOrdinaryJump()
{
    if(Vitals->bExhausted||Vitals->Status.Stamina<9.f||!CanJump()||(Clinical->Drive.bReady&&(!Clinical->Drive.bJump||Stance==ERidgeStance::Prone)))return;
    if(Clock()-LastLand<.265f)
    {
        FRidgeTransit Step;
        if(ProbeLedge(Step)!=ERidgeApproach::Jump)return;
    }
    bConsumedSpace=true;
    Jump();LastJump=Clock();Cue(TEXT("fold2"),.19f);
}
namespace
{
    // A sprint can start outside hand reach. Only reserve the hold gesture
    // when a real vault or high face blocks the next running step. This never
    // authorizes a traversal; the full probe still runs at contact.
    bool SprintObstacleAhead(const ARidgeCharacter& Ch)
    {
        if(!Ch.bSprint||(Ch.Clinical->Drive.bReady&&!Ch.Clinical->Drive.bClimb))return false;
        const auto* Motion=Ch.GetCharacterMovement();
        const FVector Forward=Ch.GetActorForwardVector();
        if((Motion->GetCurrentAcceleration()|Forward)<=0.f&&(Motion->Velocity|Forward)<=0.f)return false;
        const FVector Feet=Ch.FootPoint();
        const FVector Start=Feet+FVector::UpVector*(Motion->MaxStepHeight+1);
        FHitResult Hit;
        if(!Ch.GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Forward*(Ch.Spec.Sprint*.45f),
            ECC_Pawn,FCollisionQueryParams(SCENE_QUERY_STAT(RidgeApproach),false,&Ch)))return false;
        const auto* B=Cast<ARidgeBarrier>(Hit.GetActor());
        if(!B||B->Lane<0||!B->ActorHasTag(TEXT("Obstacle"))||B->Shape.Get()!=Hit.GetComponent()||
            (Hit.ImpactNormal|Forward)>-.75f)return false;
        const auto Ext=B->Shape->GetScaledBoxExtent();
        const float Rise=B->GetActorLocation().Z+Ext.Z-Feet.Z;
        const float Plant=Ch.GetCapsuleComponent()->GetScaledCapsuleRadius()+12.f;
        return Rise<=Ch.Spec.MaxClimb&&(Rise>Motion->GetMaxJumpHeight()-FloorGap||FMath::Min(Ext.X,Ext.Y)<Plant);
    }
}
void ARidgeCharacter::Space(bool Down)
{
    if(Down)
    {
        if(bHoldingSpace||Transit.IsBusy()||bMannequin||(Clinical->Drive.bReady&&!Clinical->Drive.bJump))return;
        bGrabInFlight=GetCharacterMovement()->IsFalling();
        if(!bGrabInFlight&&!GetCharacterMovement()->IsMovingOnGround())return;
        bHoldingSpace=true;bConsumedSpace=bFollowJumpGrip=false;HeldFor=0;
        if(!bGrabInFlight&&Stance==ERidgeStance::Standing)
        {
            FRidgeTransit Plan;
            const auto Approach=ProbeLedge(Plan);
            if(Approach==ERidgeApproach::Jump||(Approach==ERidgeApproach::None&&!SprintObstacleAhead(*this)))
            {
                // Commit once at the press edge. A refused jump (recovery, fatigue,
                // lateral reach) must not fire later when the key is released.
                if(!Reach)StartOrdinaryJump();
                bFollowJumpGrip=Approach==ERidgeApproach::None&&!Reach&&
                    (bConsumedSpace||Clock()-LastLand<.265f);
                if(!bFollowJumpGrip)bConsumedSpace=true;
            }
        }
        else if(Stance==ERidgeStance::Prone&&Lean)
        {
            bConsumedSpace=true;
            const auto Kind=Lean<0?ERidgeAction::DodgeLeft:ERidgeAction::DodgeRight;
            if(HasAuthority())PlayBurst(Kind);else ServerBurst(Kind);
        }
    }
    else
    {
        if(!bHoldingSpace)return;
        bHoldingSpace=false;
        if(bFollowJumpGrip){bFollowJumpGrip=false;return;}
        if(Transit.IsBusy()||bConsumedSpace||bGrabInFlight||!GetCharacterMovement()->IsMovingOnGround()||Reach)return;
        if(Stance!=ERidgeStance::Standing){SetPosture(ERidgeStance::Standing,false);return;}
        StartOrdinaryJump();
    }
}
void ARidgeCharacter::ServerBurst_Implementation(ERidgeAction Kind){PlayBurst(Kind);}
namespace
{
    // A prone runner extends well beyond the upright movement capsule. Check
    // both ends as well as the pelvis, using the same collision filters as movement.
    bool ClearDodge(const ARidgeCharacter& Ch,const FVector& Start,const FVector& End)
    {
        const auto* C=Ch.GetCapsuleComponent();
        const auto Channel=C->GetCollisionObjectType();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(DodgeRoom),false,&Ch);
        const FCollisionResponseParams Response(C->GetCollisionResponseToChannels());
        if(Ch.GetWorld()->SweepTestByChannel(Start,End,FQuat::Identity,Channel,
            C->GetCollisionShape(-.15f),Query,Response))return false;
        // The boots reach about 120 cm behind the root, the head about 60
        // in front. Keep the long test parallel to the current walking surface.
        const auto& Floor=Ch.GetCharacterMovement()->CurrentFloor;
        const FVector Normal=Floor.IsWalkableFloor()?Floor.HitResult.ImpactNormal:FVector::UpVector;
        const FVector Along=FVector::VectorPlaneProject(Ch.GetActorForwardVector(),Normal).GetSafeNormal();
        const FVector Offset=-Along*29.-FVector(0,0,11);
        return !Ch.GetWorld()->SweepTestByChannel(Start+Offset,End+Offset,
            FQuat::FindBetweenNormals(FVector::UpVector,Along),Channel,
            FCollisionShape::MakeCapsule(18.f,107.f),Query,Response);
    }

    bool DodgePath(const ARidgeCharacter& Ch,const FVector& Direction,FVector& Destination)
    {
        const auto* C=Ch.GetCapsuleComponent();
        const auto* M=Ch.GetCharacterMovement();
        const FVector Feet=Ch.FootPoint();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(DodgeFloor),false,&Ch);
        const FCollisionResponseParams Response(C->GetCollisionResponseToChannels());
        auto Ground=[&](FVector At,double& Z)
        {
            FHitResult Hit;
            if(!Ch.GetWorld()->LineTraceSingleByChannel(Hit,At+FVector(0,0,21),At-FVector(0,0,23),
                C->GetCollisionObjectType(),Query,Response)||Hit.bStartPenetrating||!M->IsWalkable(Hit))return false;
            Z=Hit.ImpactPoint.Z;
            return true;
        };
        constexpr double Span=118.;
        double Begin,End;
        if(!Ground(Feet,Begin)||!Ground(Feet+Direction*Span,End)||End-Begin>18.||Begin-End>22.)return false;
        const FVector Start=Ch.GetActorLocation();
        Destination=Start+Direction*Span+FVector(0,0,End-Begin);
        if(!ClearDodge(Ch,Start,Destination))return false;
        // A straight motion may follow a continuous grade, but never bridge a gap.
        // The leading shoulder must still have support beyond the landing centre.
        for(int I=1;I<=12;++I)
        {
            const double Alpha=I*.1;
            double Z;
            const FVector At=Feet+Direction*(Span*Alpha)+FVector(0,0,(End-Begin)*Alpha);
            if(!Ground(At,Z)||FMath::Abs(Z-FMath::Lerp(Begin,End,Alpha))>4.)return false;
        }
        return true;
    }
}
bool ARidgeCharacter::PlayBurst(ERidgeAction Kind)
{
    if(!HasAuthority()||bMannequin||Transit.IsBusy()||!GetCharacterMovement()->IsMovingOnGround()||Clock()-LastBurst<.66f)return false;
    const bool Slide=Kind==ERidgeAction::Slide;
    const FVector D=Slide?GetVelocity().GetSafeNormal2D():GetActorRightVector()*(Kind==ERidgeAction::DodgeLeft?-1.f:1.f);
    const float Speed=GetVelocity().Size2D();
    FVector Destination;
    if(Slide)
    {
        if(Speed<310||!Sprinting()||Clock()-LastBurst<1.25f||!SetPosture(ERidgeStance::Low,false))return false;
        Destination=GetActorLocation()+D;
        Vitals->Exercise(1.1f,.21f);
    }
    else
    {
        if((Kind!=ERidgeAction::DodgeLeft&&Kind!=ERidgeAction::DodgeRight)||Stance!=ERidgeStance::Prone)return false;
        if(Lean!=(Kind==ERidgeAction::DodgeLeft?-1:1)||(Clinical->Drive.bReady&&!Clinical->Drive.bJump))return false;
        if(!DodgePath(*this,D,Destination))
        {
            if(IsLocallyControlled())Say(TEXT("通道被挡住了"));
            return false;
        }
    }
    Transit.Kind=Kind;Transit.Start=GetActorLocation();Transit.Destination=Destination;
    Transit.EntrySpeed=Slide?FMath::Min(Spec.Sprint,Speed)*.86f:0.f;
    Transit.StartTime=LastBurst=Clock();Transit.Duration=Slide?Transit.EntrySpeed/1040.f:.47f;
    OnRep_Transit();ForceNetUpdate();return true;
}
namespace
{
    // Capsule travels above the lip, the skeleton reaches down to the actual footholds.
    // All clearance tests and runtime movement use this function, including on clients.
    FVector LedgeRoute(const FRidgeTransit& T,float Alpha,float Radius,float Half)
    {
        const bool Low=T.Kind==ERidgeAction::Vault;
        const FVector Axis=(T.Destination-T.Lip).GetSafeNormal2D();
        const float Depth=(T.Destination-T.Lip).Size2D();
        const float Near=Radius+3.f;
        const float Gap=(T.Lip-T.Start)|Axis;
        const float Plant=FMath::Clamp((Gap-Near)*.002f+.043f,.035f,.16f);
        const float U=FMath::Clamp((Alpha-Plant)/(1-Plant),0.f,1.f);
        const float Apex=T.Lip.Z+Half+FloorGap+(Low?5.f:6.f);
        const double Lift=FMath::Lerp(T.Start.Z,double(Apex),double(Smooth((U-.025f)/(Low?.305f:.43f))));
        const float Crossing=Smooth((U-(Low?.235f:.33f))/(Low?.588f:.61f));
        FVector At=T.Lip+Axis*FMath::Lerp(-Near,Depth,Crossing);
        At.Z=FMath::Lerp(Lift,T.Destination.Z,double(Smooth((U-(Low?.776f:.72f))/(Low?.224f:.28f))));
        if(Alpha<Plant)
        {
            At=FMath::Lerp(T.Start,At,1.f-FMath::Square(1.f-Alpha/Plant));
        }
        return At;
    }
}
bool ARidgeCharacter::CanTraverse(FRidgeTransit& Plan)const
{
    return ProbeLedge(Plan)==ERidgeApproach::Grip;
}
ERidgeApproach ARidgeCharacter::ProbeLedge(FRidgeTransit& Plan)const
{
    Plan=FRidgeTransit();
    const auto* Motion=GetCharacterMovement();
    const bool Air=Motion->IsFalling();
    if((Clinical->Drive.bReady&&!Clinical->Drive.bClimb)||bMannequin||Transit.IsBusy()||Stance!=ERidgeStance::Standing||Reach||
        (!Air&&!Motion->IsMovingOnGround())||(Air&&Motion->Velocity.Z< -545.f))return ERidgeApproach::None;
    const FVector Feet=FootPoint(),Facing=GetActorForwardVector(),Z=FVector::UpVector;
    const float H=GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Radius=GetCapsuleComponent()->GetScaledCapsuleRadius();
    // Use the actual movement component, including per-volume gravity. Leave
    // a small crest clearance. A platform needs a full capsule and room to
    // plant the feet. A narrow hurdle may still be vaulted by holding Space.
    const float Apex=Motion->GetMaxJumpHeight();
    const float JumpRise=Apex-FloorGap;
    const float Plant=Radius+12.f;
    const float Down=FMath::Max(1.f,-Motion->GetGravityZ());
    const float Speed=Motion->Velocity.Size2D();
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(RidgeCatch),false,this);
    const FVector Origin=GetActorLocation();
    // Evaluate nearby faces in their own coordinate system. A grazing ray must not
    // miss an entire broad wall or choose the far side of a thin barrier.
    TArray<FOverlapResult> Nearby;
    // At a sprint a normal take-off can precede hand reach. This extra
    // search distance is never added to a climb or a vault.
    const float Search=Air?119.f:FMath::Clamp(2.f*Speed*Motion->JumpZVelocity/Down,119.f,290.f);
    GetWorld()->OverlapMultiByChannel(Nearby,Feet+Z*84,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(Search),Q);
    double Best=TNumericLimits<double>::Max();
    auto Result=ERidgeApproach::None;
    const auto Capsule=FCollisionShape::MakeCapsule(Radius-.26f,H-.22f);
    for(const auto& Candidate:Nearby)
    {
        const auto* B=Cast<ARidgeBarrier>(Candidate.GetActor());
        if(!B||B->Lane<0||!B->ActorHasTag(TEXT("Obstacle"))||B->Shape.Get()!=Candidate.GetComponent()||B->GetActorUpVector().Z<.995)continue;
        const auto Ext=B->Shape->GetScaledBoxExtent();
        const FVector Centre=B->GetActorLocation();
        const float TopZ=Centre.Z+Ext.Z;
        const float Rise=TopZ-Feet.Z;
        if(Rise<=(Air?24.f:Motion->MaxStepHeight)||Rise>Spec.MaxClimb||Centre.Z-Ext.Z>Feet.Z+20.f)continue;
        const bool Platform=FMath::Min(Ext.X,Ext.Y)>=Plant;
        // Airborne feet are not a new launch floor. In particular a genuine
        // 95 cm catch must not be reclassified as a step near the apex.
        if(Air&&Platform&&LaunchFloor.IsSet()&&Feet.Z>=LaunchFloor.GetValue()-FloorGap&&
           TopZ-LaunchFloor.GetValue()<=JumpRise)continue;
        const bool Easy=!Air&&Platform&&Rise<=JumpRise;
        for(const auto& In:{B->GetActorForwardVector(),-B->GetActorForwardVector(),B->GetActorRightVector(),-B->GetActorRightVector()})
        {
            const double Dot=In|Facing;
            if(Dot<.46)continue;
            const bool AlongX=FMath::Abs(In|B->GetActorForwardVector())>.8;
            const float Depth=AlongX?Ext.X:Ext.Y,Width=AlongX?Ext.Y:Ext.X;
            const FVector Side=Z^In;
            const float Range=((Centre-Feet)|In)-Depth;
            const float Offset=(Feet-Centre)|Side;
            const float Span=FMath::Min(19.f,Width-6.f);
            const float Approach=Motion->Velocity|In;
            if(Approach< -40.f)continue;
            float ReachLimit=Radius+36.f+FMath::Clamp(Approach*.06f,0.f,Air?13.f:26.f);
            if(Easy)
            {
                const float Flight=(Motion->JumpZVelocity+FMath::Sqrt(2.f*Down*(Apex-Rise)))/Down;
                // The farthest takeoff lands one foot plant inside the face.
                // Using the far edge here waits too long at sprint speed.
                ReachLimit=FMath::Clamp(Approach*Flight-Plant,Radius+36.f,270.f);
            }
            if(Range<Radius-1.5f||Range>ReachLimit||Depth<13.f||Span<12.f||FMath::Abs(Offset)>Width+5.f)continue;
            const float Lateral=(Facing|Side);
            if((Offset*Lateral)>0&&FMath::Abs(Offset)>Width-4)continue;
            const float Margin=Width-Span-4.f;
            const float Along=FMath::Clamp(Offset+Lateral*FMath::Clamp((Range-Radius)*.28f,0.f,13.f),-Margin,Margin);
            const double Score=Range+FMath::Abs(Along-Offset)*.6+(1.-Dot)*47.;
            if(Score>=Best)continue;
            FVector Lip=Centre-In*Depth+Side*Along;Lip.Z=TopZ;
            const auto Supported=[&](const FVector& P,const UPrimitiveComponent* Surface)
            {
                FHitResult Floor;
                return GetWorld()->LineTraceSingleByChannel(Floor,P+Z*7,P-Z*5,ECC_Visibility,Q)
                    &&Floor.GetComponent()==Surface&&Floor.ImpactNormal.Z>.88&&FMath::Abs(Floor.ImpactPoint.Z-P.Z)<1.2;
            };
            const FVector Seat=Lip+In*7;
            if(!Supported(Seat-Side*Span,B->Shape)||!Supported(Seat+Side*Span,B->Shape))continue;
            if(Easy)
            {
                // Keep the choice local to this face, without pulling a jumping
                // player sideways onto a corner or into a blocked landing.
                const FVector Landing=Lip+In*Plant;
                const FVector Top=Landing+Z*(H+FloorGap);
                const FVector Crest=Origin+Z*Apex;
                if(FMath::Abs(Offset)>Width-Radius||!Supported(Landing,B->Shape)||
                   GetWorld()->OverlapBlockingTestByChannel(Top,FQuat::Identity,ECC_Pawn,Capsule,Q)||
                   GetWorld()->SweepTestByChannel(Origin,Crest,FQuat::Identity,ECC_Pawn,Capsule,Q)||
                   GetWorld()->SweepTestByChannel(Crest,Top+Z*(Apex-Rise),FQuat::Identity,ECC_Pawn,Capsule,Q))continue;
                Best=Score;
                Result=ERidgeApproach::Jump;
                Plan=FRidgeTransit();
                Plan.Lip=Lip;Plan.Destination=Landing;
                continue;
            }
            // A jump shortens the remaining reach. It must never make a chest-high
            // wall into a vault all the way back down to the other side.
            const bool Low=Rise<=63.f&&Ext.Z*2<=63.f&&Depth<=81.f;
            FVector Dest=Lip+In*(Low?2*Depth+Radius+14:FMath::Min(Depth,Radius+12.f));
            if(Low)
            {
                FHitResult Landing;
                if(!GetWorld()->LineTraceSingleByChannel(Landing,Dest+Z*14,Dest-Z*(Rise+105),ECC_Visibility,Q)||
                    Landing.ImpactNormal.Z<.85||FMath::Abs(Landing.ImpactPoint.Z-Feet.Z)>(Air?86:24)||TopZ-Landing.ImpactPoint.Z>76.f)continue;
                Dest.Z=Landing.ImpactPoint.Z;
                if(!Supported(Dest+Side*13,Landing.GetComponent())||!Supported(Dest-Side*13,Landing.GetComponent())||
                    !Supported(Dest+In*16,Landing.GetComponent()))continue;
            }
            else if(Depth<18||!Supported(Dest,B->Shape))continue;
            Dest+=Z*(H+FloorGap);
            if(GetWorld()->OverlapBlockingTestByChannel(Dest,FQuat::Identity,ECC_Pawn,Capsule,Q))continue;
            FRidgeTransit Test;
            Test.Kind=Low?ERidgeAction::Vault:ERidgeAction::Climb;
            Test.Start=Origin;Test.Destination=Dest;Test.Lip=Lip;
            Test.GripSpan=Span;Test.bAirCatch=Air;
            Test.Duration=(Low?.72f+FMath::Max(0.f,Depth-22)*.0034f:.85f+Rise*.00335f)
                *(Sprinting()?.88f:1.f)+FMath::Max(0.f,Range-60.f)*.0021f;
            Test.StartTime=Clock();Test.Lane=B->Lane;
            FVector Last=Origin;
            bool Clear=true;
            for(int I=1;I<=14;++I)
            {
                const auto Next=LedgeRoute(Test,I/14.f,Radius,H);
                if(GetWorld()->SweepTestByChannel(Last,Next,FQuat::Identity,ECC_Pawn,Capsule,Q)){Clear=false;break;}
                Last=Next;
            }
            if(Clear){Plan=Test;Best=Score;Result=ERidgeApproach::Grip;}
        }
    }
    return Result;
}
void ARidgeCharacter::ServerTraverse_Implementation()
{
    FRidgeTransit NewPlan;
    if(!CanTraverse(NewPlan))return;
    Transit=NewPlan;OnRep_Transit();ForceNetUpdate();
}
void ARidgeCharacter::OnRep_Transit()
{
    if(Transit.IsBusy())
    {
        KneeSpeed=Transit.EntrySpeed;
        if(Transit.Kind==ERidgeAction::Slide)
        {
            // Carry the last running pose into the kneel. Re-centring the
            // two feet here used to collapse a full stride in one frame.
            Pose.LeadBoot=Pose.Ankle[1].X>Pose.Ankle[0].X?1:0;
            KneeEntry=Pose.LinkRotation;
            for(int I=0;I<2;++I)
            {
                auto& Boot=Contact[I];
                Boot=FFootContact{};
                Boot.Release=Pose.Ankle[I];
                Boot.FromYaw=Pose.FootYaw[I];
                Boot.FromPitch=Pose.FootPitch[I];
                Boot.FromBend=Pose.BallPitch[I];
            }
            const auto& Start=GetCharacterMovement()->CurrentFloor;
            KneeSurface=Start.IsWalkableFloor()?FPlane(Start.HitResult.ImpactPoint,Start.HitResult.ImpactNormal):
                FPlane(FootPoint(),FVector::UpVector);
        }
        bConsumedSpace=true;bFollowJumpGrip=false;bBraceSound=false;Reach=0;Lean=0;
        StopJumping();
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->SetMovementMode(MOVE_Custom,1);
        if(IsLocallyControlled())Cue(TEXT("brush"),Transit.IsClimb()?.19f:.31f);
    }
    else if(GetCharacterMovement()->MovementMode==MOVE_Custom)GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}
float ARidgeCharacter::TransitAlpha()const{return FMath::Clamp((Clock()-Transit.StartTime)/FMath::Max(.01f,Transit.Duration),0.f,1.f);}
FVector ARidgeCharacter::TransitPoint(float T)const
{
    if(!Transit.IsClimb())
    {
        const float Blend=Transit.Kind==ERidgeAction::Slide?1.f-FMath::Square(1-T):Smooth(T);
        return FMath::Lerp(Transit.Start,Transit.Destination,Blend);
    }
    return LedgeRoute(Transit,T,GetCapsuleComponent()->GetScaledCapsuleRadius(),GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}
void ARidgeCharacter::AdvanceTransit(float Dt)
{
    if(!Transit.IsBusy()||GetLocalRole()==ROLE_SimulatedProxy)return;
    const float T=TransitAlpha();
    auto* M=GetCharacterMovement();
    if(Transit.Kind==ERidgeAction::Slide)
    {
        // Momentum is spent once, on entry. Split long frames so a short
        // floor change or a lip is never skipped at higher running speeds.
        const FVector Along=(Transit.Destination-Transit.Start).GetSafeNormal2D();
        float Remaining=Dt;
        while(Remaining>KINDA_SMALL_NUMBER)
        {
            const float H=FMath::Min(Remaining,1.f/90.f);
            Remaining-=H;
            const FVector Here=GetActorLocation();
            constexpr float Lift=7.f;
            FFindFloorResult Floor;
            M->FindFloor(Here+Along*(KneeSpeed*H)+FVector(0,0,Lift),Floor,false);
            const float Rise=Lift+FloorGap-Floor.GetDistanceToFloor();
            if(!Floor.IsWalkableFloor()||Rise<-8.f)
            {
                // Keep existing forward momentum on leaving the ground.
                M->Velocity=Along*KneeSpeed;
                FinishTransit(false);
                return;
            }
            // Only gravity along the direction of travel counts. Traversing
            // a hillside across the contour is still a short knee stop.
            const auto N=Floor.HitResult.ImpactNormal;
            KneeSurface=FPlane(Floor.HitResult.ImpactPoint,N);
            const float Down=FMath::Clamp(float(N|Along),-.72f,.72f);
            const float Glide=FMath::SmoothStep(.105f,.225f,Down);
            const float Resist=FMath::Lerp(1040.f,82.f,Glide);
            const float Gravity=-M->GetGravityZ()*Down*N.Z;
            const float Drag=Resist-Gravity;
            const float Time=Drag>0?FMath::Min(H,KneeSpeed/Drag):H;
            const float Next=FMath::Clamp(KneeSpeed-Drag*Time,0.f,Spec.Sprint);
            const float Distance=.5f*(KneeSpeed+Next)*Time;
            FHitResult Hit;
            M->SafeMoveUpdatedComponent(Along*Distance+FVector(0,0,Rise),GetActorQuat(),true,Hit);
            KneeSpeed=Next;
            if(Hit.bBlockingHit||KneeSpeed<5.f)
            {
                M->Velocity=FVector::ZeroVector;
                FinishTransit(true);
                return;
            }
            M->Velocity=Along*KneeSpeed;
        }
        return;
    }
    M->Velocity=FVector::ZeroVector;
    if(!bBraceSound&&Transit.IsClimb()&&T>=.21f)
    {
        if(IsLocallyControlled())Cue(TEXT("grip"),.32f,Transit.Kind==ERidgeAction::Vault?1.11f:.96f);
        bBraceSound=true;
    }
    const FVector Target=TransitPoint(T);
    if(!Transit.IsClimb()&&!ClearDodge(*this,GetActorLocation(),Target))
    {
        FinishTransit(false);return;
    }
    FHitResult Hit;
    M->SafeMoveUpdatedComponent(Target-GetActorLocation(),GetActorQuat(),true,Hit);
    if(Hit.IsValidBlockingHit()&&(Target-GetActorLocation()).Size()>1.5)
    {
        FinishTransit(false);return;
    }
    if(T>=1)FinishTransit((Transit.Destination-GetActorLocation()).Size()<2.5);
}
void ARidgeCharacter::FinishTransit(bool Success)
{
    const auto Old=Transit;Transit=FRidgeTransit();
    GetCharacterMovement()->SetMovementMode(Success?MOVE_Walking:MOVE_Falling);
    GetCharacterMovement()->bForceNextFloorCheck=true;
    if(Success&&Old.IsClimb()&&IsLocallyControlled())
    {
        // Walking's floor result still refers to takeoff on this frame.
        const auto Feet=FootPoint();
        FHitResult Floor;
        GetWorld()->LineTraceSingleByChannel(Floor,Feet+FVector(0,0,8),Feet-FVector(0,0,14),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ClimbLanding),false,this));
        Cue(StepSound(Floor.bBlockingHit?Floor.ImpactPoint:Feet,++Sole,Floor.GetActor()),
            Old.Kind==ERidgeAction::Vault?.29f:.18f,.94f);
    }
    if(!HasAuthority())return;
    if(Success&&Old.IsClimb()&&Old.Lane>=0&&Old.Lane<4)
    {
        if(auto* R=Record())
        {
            R->LaneBits|=1<<Old.Lane;
            if(R->StartTimeSeconds<=0)R->StartTimeSeconds=Old.StartTime;
            R->ForceNetUpdate();OnLaneComplete(Old.Lane);
            Say(FString::Printf(TEXT("第 0%d 道    通过    %d / 4"),Old.Lane+1,R->Passed()));
        }
    }
    if(!Success&&Old.Kind!=ERidgeAction::Slide)Say(TEXT("通道被挡住了"));
    ForceNetUpdate();
}
