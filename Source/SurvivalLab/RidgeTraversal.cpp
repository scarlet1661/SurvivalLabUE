#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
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
    V*=DirectionScale(R,Acceleration)*(1.f-Weight);
    if(R->Reach!=0)V=0;
    return V;
}
float URidgeMotion::GetMaxAcceleration()const
{
    const auto* R=Cast<ARidgeCharacter>(CharacterOwner);
    return R?R->Spec.Acceleration:Super::GetMaxAcceleration();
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
bool ARidgeCharacter::Sprinting()const
{
    return bSprint&&!bWalk&&!Reach&&!Vitals->bExhausted&&Stance==ERidgeStance::Standing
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
    if(Side&&(Transit.IsBusy()||GetCharacterMovement()->IsFalling()))Side=0;
    if(Side)
    {
        FHitResult Hit;
        const FVector Start=GetActorLocation();
        if(GetWorld()->SweepSingleByChannel(Hit,Start,Start+GetActorRightVector()*(Side*48),FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(14),FCollisionQueryParams(SCENE_QUERY_STAT(RidgeReach),false,this)))Side=0;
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
    GetCharacterMovement()->bForceNextFloorCheck=true;
}
bool ARidgeCharacter::SetPosture(ERidgeStance Desired,bool Quick)
{
    if(uint8(Desired)>uint8(ERidgeStance::Prone)||bMannequin||Transit.IsBusy()||GetCharacterMovement()->IsFalling())return false;
    if(Desired==Stance)return true;
    const float H=Desired==ERidgeStance::Standing?Spec.StandingHeight*.5f:Desired==ERidgeStance::Low?Spec.CrouchHalfHeight:Spec.ProneHalfHeight;
    if(H>GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight())
    {
        const FVector Centre=FootPoint()+FVector(0,0,H+FloorGap);
        if(GetWorld()->OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Spec.Radius-.25f,H-.25f),FCollisionQueryParams(SCENE_QUERY_STAT(RidgeStand),false,this)))
        {
            if(IsLocallyControlled())Say(TEXT("Low ceiling   /   Move clear first"));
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
void ARidgeCharacter::Space(bool Down)
{
    if(Down)
    {
        if(bHoldingSpace||Transit.IsBusy()||!GetCharacterMovement()->IsMovingOnGround())return;
        bHoldingSpace=true;bConsumedSpace=false;HeldFor=0;
        if(Stance==ERidgeStance::Prone&&Lean)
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
        if(Transit.IsBusy()||bConsumedSpace||!GetCharacterMovement()->IsMovingOnGround()||Reach)return;
        if(Stance!=ERidgeStance::Standing){SetPosture(ERidgeStance::Standing,false);return;}
        Jump();LastJump=Clock();Cue(TEXT("fold2"),.19f);
    }
}
void ARidgeCharacter::ServerBurst_Implementation(ERidgeAction Kind){PlayBurst(Kind);}
bool ARidgeCharacter::PlayBurst(ERidgeAction Kind)
{
    if(!HasAuthority()||bMannequin||Transit.IsBusy()||!GetCharacterMovement()->IsMovingOnGround()||Clock()-LastBurst<.66f)return false;
    const bool Slide=Kind==ERidgeAction::Slide;
    if(Slide)
    {
        if(GetVelocity().Size2D()<310||Stance!=ERidgeStance::Standing||Reach||Vitals->bExhausted)return false;
        if(!SetPosture(ERidgeStance::Low,false))return false;
    }
    else if((Kind!=ERidgeAction::DodgeLeft&&Kind!=ERidgeAction::DodgeRight)||Stance!=ERidgeStance::Prone)return false;
    const FVector D=Slide?GetVelocity().GetSafeNormal2D():GetActorRightVector()*(Kind==ERidgeAction::DodgeLeft?-1.f:1.f);
    FHitResult Ground;
    const float Length=Slide?234.f:118.f;
    const FVector End=FootPoint()+D*Length;
    if(!GetWorld()->LineTraceSingleByChannel(Ground,End+FVector(0,0,18),End-FVector(0,0,22),ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(SlideFloor),false,this)))return false;
    Transit.Kind=Kind;Transit.Start=GetActorLocation();Transit.Destination=GetActorLocation()+D*Length;
    Transit.StartTime=LastBurst=Clock();Transit.Duration=Slide?.72f:.47f;
    OnRep_Transit();ForceNetUpdate();return true;
}
bool ARidgeCharacter::CanTraverse(FRidgeTransit& Plan)const
{
    if(bMannequin||Transit.IsBusy()||!GetCharacterMovement()->IsMovingOnGround()||Stance!=ERidgeStance::Standing||Reach)return false;
    const FVector Feet=FootPoint(), Facing=GetActorForwardVector(), Z=FVector::UpVector;
    FHitResult Front;
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(Traverse),false,this);
    // Only a face in front, confirmed by a top probe and real capsule clearance, can be traversed.
    if(!GetWorld()->SweepSingleByChannel(Front,Feet+Z*40,Feet+Z*40+Facing*99,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(5),Q))return false;
    UBoxComponent* Block=Cast<UBoxComponent>(Front.GetComponent());
    if(!Block||!Block->GetOwner()->ActorHasTag(TEXT("Obstacle")))return false;
    const FVector In=-Front.ImpactNormal.GetSafeNormal2D();
    if(FVector::DotProduct(Facing,In)<.54f)return false;
    const FVector Rel=Block->GetComponentTransform().InverseTransformPositionNoScale(Front.ImpactPoint);
    const auto Ext=Block->GetScaledBoxExtent();
    const bool bX=FMath::Abs(In|Block->GetForwardVector())>.7;
    const float Depth=bX?Ext.X:Ext.Y,Width=bX?Ext.Y:Ext.X;
    const FVector Tangent=bX?Block->GetRightVector():Block->GetForwardVector();
    const float Along=FMath::Clamp(float(bX?Rel.Y:Rel.X),-Width+12,Width-12);
    const FVector LipXY=Block->GetComponentLocation()-In*Depth+Tangent*Along;
    FVector Probe=LipXY+In*FMath::Min(10.f,Depth);
    Probe.Z=Feet.Z;
    FHitResult Top;
    if(!GetWorld()->LineTraceSingleByChannel(Top,Probe+Z*(Spec.MaxClimb+8),Probe+Z*20,ECC_Visibility,Q)||Top.GetComponent()!=Block||Top.ImpactNormal.Z<.87)return false;
    const float Rise=Top.ImpactPoint.Z-Feet.Z;
    if(Rise<Spec.StepHeight||Rise>Spec.MaxClimb)return false;
    const bool Low=Rise<=63;
    const float H=GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    FVector Lip=LipXY;Lip.Z=Top.ImpactPoint.Z;
    FVector Dest=Lip+In*(Low?Depth*2+Spec.Radius+14:FMath::Min(Depth,Spec.Radius+15));
    if(Low)
    {
        FHitResult Landing;
        if(!GetWorld()->LineTraceSingleByChannel(Landing,Dest+Z*12,Dest-Z*(Rise+28),ECC_Visibility,Q)||Landing.ImpactNormal.Z<.8)return false;
        if(FMath::Abs(Landing.ImpactPoint.Z-Feet.Z)>24)return false;
        Dest.Z=Landing.ImpactPoint.Z;
    }
    Dest+=Z*(H+FloorGap);
    const float Peak=Lip.Z+H+FloorGap+7;
    const auto Capsule=FCollisionShape::MakeCapsule(Spec.Radius-.4f,H-.35f);
    // Move to arm's reach before lifting. Check the exact approach, vertical and
    // overhead segments against the same capsule the character will sweep.
    FVector Approach=Lip-In*(Spec.Radius+2.f);Approach.Z=GetActorLocation().Z;
    const FVector A(Approach.X,Approach.Y,Peak),B(Dest.X,Dest.Y,Peak);
    if(GetWorld()->SweepTestByChannel(GetActorLocation(),Approach,FQuat::Identity,ECC_Pawn,Capsule,Q)
        ||GetWorld()->SweepTestByChannel(Approach,A,FQuat::Identity,ECC_Pawn,Capsule,Q)
        ||GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Capsule,Q)
        ||GetWorld()->SweepTestByChannel(B,Dest,FQuat::Identity,ECC_Pawn,Capsule,Q))return false;
    Plan.Kind=Low?ERidgeAction::Vault:ERidgeAction::Climb;
    Plan.Start=GetActorLocation();Plan.Destination=Dest;Plan.Lip=Lip;
    Plan.Duration=(Low?.78f+(Depth-22)*.0025f:1.02f+Rise*.0024f)*(Sprinting()?.86f:1.f);
    Plan.StartTime=Clock();
    for(int32 I=0;I<4;++I)if(Block->GetOwner()->ActorHasTag(FName(*FString::Printf(TEXT("Lane%d"),I))))Plan.Lane=I;
    return true;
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
        bConsumedSpace=true;Reach=0;Lean=0;
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->SetMovementMode(MOVE_Custom,1);
        if(IsLocallyControlled())Cue(Transit.IsClimb()?TEXT("grip"):TEXT("brush"),.31f);
    }
    else if(GetCharacterMovement()->MovementMode==MOVE_Custom)GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}
float ARidgeCharacter::TransitAlpha()const{return FMath::Clamp((Clock()-Transit.StartTime)/FMath::Max(.01f,Transit.Duration),0.f,1.f);}
FVector ARidgeCharacter::TransitPoint(float T)const
{
    if(!Transit.IsClimb())
    {
        return FMath::Lerp(Transit.Start,Transit.Destination,1.f-FMath::Square(1-T));
    }
    const bool Low=Transit.Kind==ERidgeAction::Vault;
    const float Peak=Transit.Lip.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+FloorGap+7;
    const float A=Low?.34f:.53f, B=Low?.75f:.84f;
    const FVector In=(Transit.Destination-Transit.Lip).GetSafeNormal2D();
    FVector Approach=Transit.Lip-In*(Spec.Radius+2.f);Approach.Z=Transit.Start.Z;
    const float Plant=FMath::Clamp(float((Approach-Transit.Start).Size())*.0026f,.025f,.19f);
    const FVector HighA(Approach.X,Approach.Y,Peak);
    const FVector HighB(Transit.Destination.X,Transit.Destination.Y,Peak);
    if(T<Plant)return FMath::Lerp(Transit.Start,Approach,1.f-FMath::Square(1-T/Plant));
    if(T<A)return FMath::Lerp(Approach,HighA,Smooth((T-Plant)/(A-Plant)));
    if(T<B)return FMath::Lerp(HighA,HighB,Smooth((T-A)/(B-A)));
    return FMath::Lerp(HighB,Transit.Destination,Smooth((T-B)/(1-B)));
}
void ARidgeCharacter::AdvanceTransit(float Dt)
{
    if(!Transit.IsBusy()||GetLocalRole()==ROLE_SimulatedProxy)return;
    const float T=TransitAlpha();
    auto* M=GetCharacterMovement();
    M->Velocity=FVector::ZeroVector;
    const FVector Target=TransitPoint(T);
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
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    if(!HasAuthority())return;
    if(Success&&Old.IsClimb()&&Old.Lane>=0&&Old.Lane<4)
    {
        if(auto* R=Record())
        {
            R->LaneBits|=1<<Old.Lane;
            if(R->StartTimeSeconds<=0)R->StartTimeSeconds=Old.StartTime;
            R->ForceNetUpdate();OnLaneComplete(Old.Lane);
            Say(FString::Printf(TEXT("Lane 0%d   /   Clear       %d of 4"),Old.Lane+1,R->Passed()));
        }
    }
    if(!Success)Say(TEXT("Path blocked"));
    ForceNetUpdate();
}
