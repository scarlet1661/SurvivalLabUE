#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "FogRun.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/SkinnedAsset.h"
#include "RidgeSight.h"
#include "Engine/LocalPlayer.h"
#include "SceneView.h"

namespace
{
    // A fixed point in game space, independent of scene hits and camera cuts.
    double ReticlePlane(const ARidgeCharacter& Pawn)
    {
        if(Pawn.bFieldRunner)
            if(const auto* PC=Cast<ARidgeController>(Pawn.GetController()))
                if(const auto* Lane=PC->Fog();Lane&&Lane->Sighting())return 100.*Lane->LaneZero;
        return 3200.;
    }
    FVector ClipView(const ARidgeCharacter& Pawn,const FVector& From,const FVector& To,float Radius)
    {
        FHitResult Hit;
        FVector Result=To;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(FieldView),false,&Pawn);
        for(auto Channel:{ECC_Camera,ECC_Visibility})
        {
            if(Pawn.GetWorld()->SweepSingleByChannel(Hit,From,Result,FQuat::Identity,Channel,
                FCollisionShape::MakeSphere(Radius),Params))
            {
                if(Hit.bStartPenetrating)return From;
                Result=Hit.Location+(From-Hit.Location).GetSafeNormal()*.5;
            }
        }
        return Result;
    }
}

void ARidgeCharacter::FaceRotation(FRotator Requested,float Dt)
{
    // Keep mouse input responsive. The chest leads and the feet follow at a
    // finite turn rate, including on very large mouse or gamepad deltas.
    if(IsLocallyControlled()&&IsPlayerControlled()&&Dt>0&&!Transit.IsClimb()&&!bFitting)
    {
        const float Lead=FMath::Abs(float(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,Requested.Yaw)));
        const bool Prone=Stance==ERidgeStance::Prone;
        // Mouse input advances only within the neck limit (19 / 36 deg).
        // Beyond that is a discontinuous view change, e.g. leaving inspection.
        // Make the feet turn through it at walking cadence. Do not accelerate
        // the entire pose straight to a newly restored view in one stride.
        const float Follow=FMath::SmoothStep(Prone?3.f:8.f,Prone?13.f:24.f,Lead);
        const float Discontinuity=FMath::SmoothStep(Prone?22.f:40.f,Prone?44.f:70.f,Lead);
        const float CatchUp=Follow*(1.f-Discontinuity);
        const float Rate=FMath::Lerp(BodyTurnSpeed(),Prone?435.f:Stance==ERidgeStance::Low?680.f:845.f,CatchUp);
        Requested.Yaw=FMath::FixedTurn(float(GetActorRotation().Yaw),float(Requested.Yaw),Rate*Dt);
    }
    Super::FaceRotation(Requested,Dt);
}

FVector FRidgePose::LocalEye(FVector Head)const
{
    // Sample the same joint on the game thread and the animation worker.
    // Stabilise footsteps but preserve physical lateral exposure.
    const float Low=FMath::SmoothStep(0.f,1.f,Prone);
    const float Exposure=FMath::Clamp(Head.Y,-83.,83.);
    const float SideBlend=FMath::SmoothStep(0.f,.27f,FMath::Abs(Lean)+FMath::Abs(Reach));
    const float Ahead=FMath::Clamp(float(Head.X)+10.f,11.f,33.f)+
        2.5f*FMath::SmoothStep(12.f,54.f,-WorkPitch);
    // Lean over the rig on a deep downward look. The world camera still
    // sweeps back from walls in ClipView, using this same requested origin.
    // With the rifle slung there is no fore-end to peer over. Leaving the
    // lens out there places the hands too close, especially when crouched.
    const float LeanForward=LowerLook*(21.f+3.8f*Crouch)*(1.f-Low)*(1.f-.56f*PressHold);
    const float Steady=(1.f-Focus)*(1.f-Low)*(1.f-SideBlend);
    const FVector Normal(FMath::Lerp(Ahead,27.f,Low)+LeanForward-.88f*ForwardLoad*Steady,
        Exposure*SideBlend-.76f*SideLoad*Steady,EyeLevel-.48f*FMath::Abs(ForwardLoad)*Steady);
    // The head is well ahead of the capsule while loading the palms and
    // can be below its centre on a vault. The normal standing X clamp or
    // a pelvis-height approximation would detach the lens from the face.
    const float Follow=FMath::SmoothStep(0.f,.72f,Ledge.Weight);
    const FVector Face=Head+FRotator(0,Ledge.Align,0).RotateVector(FVector(9.0,0,4.1));
    const float Weld=ShoulderMount()*FMath::SmoothStep(0.f,1.f,Focus);
    const float Tucked=Low+(1.f-Low)*FMath::SmoothStep(0.f,1.f,Crouch);
    const float PitchDown=FMath::SmoothStep(0.f,34.f,-WorkPitch);
    const float Steep=FMath::SmoothStep(32.f,67.f,-PackPitch);
    // Keep the shoulder span through a cross-body transfer. The cheek moves
    // in towards the comb but the clavicles retain their anatomical reach.
    const float Seating=1.f-(1.f-Low)*FMath::SmoothStep(18.f,46.f,-PackPitch);
    const float Pull=.54f+.43f*Low*FMath::SmoothStep(3.f,17.f,-PackPitch);
    const double Relief=8.0-Seating*Pull+StockClearance(Low,Tucked-Low)+1.39*Tucked+.6*Low+PitchDown*(1.65+.23*Low)+2.14*Steep*(1.-Low);
    const float Bend=TorsoPitch(Low,Tucked-Low);
    // Keep a steady cheek distance on the selected side of the comb.
    // When looking up the eye arcs with the head, even if the belly is
    // against the ground and the chest cannot straighten as far.
    const float Lift=FMath::Clamp(PackPitch,0.f,50.f);
    const FVector Offset=FRotator(Lift,0,0).RotateVector(FVector(10.,GripSide()*Relief,3.6+.122*FMath::Min(0.f,Bend)));
    const FVector Sight=Head+Offset;
    FVector GroundEye=FMath::Lerp(Normal,OnTread(Normal),Low);
    if(Stairs.Active())
    {
        const double Blend=Stairs.Weight();
        GroundEye.Z=FMath::Lerp(GroundEye.Z,Head.Z+FMath::Lerp(5.4,-.8,double(Tucked)),Blend);
        GroundEye+=Stairs.Inset*(Blend*FMath::SmoothStep(0.f,.37f,Prone));
    }
    const FVector Mounted=FMath::Lerp(GroundEye,Sight,Weld);
    return FMath::Lerp(Mounted,Face,Follow);
}

FVector ARidgeCharacter::FieldEye()const
{
    const FVector Feet=FootPoint();
    const FQuat Facing=GetActorQuat();
    const auto* Body=GetMesh();
    FVector Pivot=Body->GetSocketLocation(TEXT("Head")),Neck=Pivot;
    const bool Mounted=Pose.Focus>0.f&&Pose.ShoulderMount()>0.f&&!bMannequin&&!IsSilver()&&Body->GetSkinnedAsset();
    if(Mounted)
    {
        const auto& Rig=Body->GetSkinnedAsset()->GetRefSkeleton();
        const int I=Rig.FindBoneIndex(TEXT("Head"));
        if(I>=0&&Rig.GetParentIndex(I)>=0)
        {
            const auto Base=Body->GetSocketTransform(Rig.GetBoneName(Rig.GetParentIndex(I)));
            Pivot=Base.TransformPosition(Rig.GetRefBonePose()[I].GetLocation());
            Neck=Base.GetLocation();
        }
    }
    auto At=[&](const FVector& WorldPoint){return Facing.UnrotateVector(WorldPoint-Feet);};
    const auto Requested=[&]()
    {
        FPatrolElevation Lift;
        if(Mounted&&Pose.PackPitch!=Pose.WorkPitch)
        {
            auto Fit=Pose;
            if(Lift.Resolve(Fit))
            {
                // Undo the two component-space turns at their actual pivots
                // to solve the same cheek contact as the animation worker.
                const auto Base=At(Body->GetSocketLocation(TEXT("Spine")));
                const auto Root=At(Body->GetSocketLocation(TEXT("Chest")));
                const auto Unturned=Base+Lift.Spine.UnrotateVector(Root-Base);
                const auto Turn=Lift.Spine*Lift.Chest;
                const auto Recover=[&](const FVector& Point){return Unturned+Turn.UnrotateVector(At(Point)-Root);};
                const FPatrolMount Frame(Fit,Recover(Neck),Recover(Pivot),true);
                return Root+Turn.RotateVector(Frame.Eye-Unturned);
            }
        }
        return FPatrolMount(Pose,At(Neck),At(Pivot),Mounted).Eye;
    };
    const FVector Centre=Feet+FVector::UpVector*FMath::Min(Pose.EyeLevel,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*1.76f);
    return ClipView(*this,Centre,Feet+Facing.RotateVector(Requested()),4.2f);
}

FVector ARidgeCharacter::FieldFocus()const
{
    return FieldEye()+WeaponHeading().Vector()*ReticlePlane(*this);
}

bool ARidgeCharacter::CanFrameAction(const FVector& Eye,FVector& Offset)const
{
    Offset=FVector::ZeroVector;
    if(!bActionView||!bFieldRunner||bFitting||bFreeLook||bClose||Pose.Focus>.14f||
       Pose.Prone>.16f||Pose.Slide>.08f||GetCharacterMovement()->IsFalling())return false;
    const FVector Ahead=AimHeading().Vector();
    const FVector Right=GetActorRightVector();
    const float Side=FMath::Clamp(Pose.Lean+Pose.Reach,-1.f,1.f);
    const float CastAge=Clock()-LastCast;
    const bool Toss=CastAge>=0&&CastAge<.68f;
    const bool Vault=Transit.Kind==ERidgeAction::Vault&&Pose.Ledge.Weight>.65f&&
        Eye.Z>Transit.Lip.Z+18&&TransitAlpha()<.82f;
    const double Exposed=(Eye-FootPoint())|Right;
    if(!Vault&&(Transit.IsBusy()||FMath::Abs(Side)<.33f||Side*Exposed<5.5))return false;
    if((Ahead|GetActorForwardVector())<.57f)return false;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(ActionLens),false,this);
    // A corner must hide the unshifted position and the shifted player
    // must actually see around it. An open floor never triggers a pullback.
    const FVector Centre=Eye-Right*Exposed;
    FHitResult Cover;
    if(!Vault&&(!GetWorld()->LineTraceSingleByChannel(Cover,Centre,Centre+Ahead*123,ECC_Visibility,Params)||
       FMath::Abs(Cover.ImpactNormal.Z)>.46))return false;
    const FVector CheckAt=Eye+Ahead*(Vault?140:Cover.Distance+49);
    if(GetWorld()->SweepTestByChannel(Eye,CheckAt,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(3.4f),Params))return false;
    // The lens always moves BACK, to at most the player's eye level. Check
    // the swept volume and the return sightline before granting any motion.
    const double Swing=Vault?73.:Side*(Toss?29.:24.);
    const FVector Back=Ahead.GetSafeNormal2D();
    const FVector Desired=Eye-Back*(Vault?174.:Toss?107.:84.)+Right*Swing-FVector(0,0,Vault?3.:9.);
    const FVector End=ClipView(*this,Eye,Desired,8.f);
    if(FVector::DistSquared(End,Eye)<(Vault?118*118:43*43)||
       GetWorld()->LineTraceTestByChannel(End,CheckAt,ECC_Visibility,Params))return false;
    Offset=End-Eye;
    return true;
}

float ARidgeCharacter::AimZoom()const
{
    return Transit.IsClimb()?0.f:FMath::SmoothStep(.12f,1.f,Pose.Focus)*(1.f-Pose.Crowded);
}
float ARidgeCharacter::ScopeBlend()const
{
    if(UsingSidearm()||!LinkProp||!LinkProp->IsVisible()||WornCode<0||((WornCode>>26)&3)!=2)return 0.f;
    return FMath::SmoothStep(.42f,1.f,AimZoom())*(1.f-Pose.Single);
}
void ARidgeCharacter::FieldCamera(float Dt,FMinimalViewInfo& Out)
{
    const FVector Eye=FieldEye();
    FVector Allowed;
    const bool Legal=CanFrameAction(Eye,Allowed);
    // Ease back into the eyes before the vault lands and loses clearance.
    const bool Committed=Transit.Kind==ERidgeAction::Vault?TransitAlpha()<.58f:
        (Lean||Reach)&&FMath::Abs(Pose.Lean+Pose.Reach)>.7f;
    const float Frame=FMath::Clamp(Dt,0.f,.0667f);
    ActionMix=Legal?FMath::FInterpConstantTo(ActionMix,Committed?1.f:0.f,Frame,Committed?3.85f:8.5f):0.f;
    if(Legal)
    {
        if(ActionOffset.IsNearlyZero()||ActionMix<.02f)ActionOffset=Allowed;
        else ActionOffset=FMath::VInterpTo(ActionOffset,Allowed,Frame,15.f);
        ActionOffset=ActionOffset.GetClampedToMaxSize(Allowed.Size());
    }
    else ActionOffset=FVector::ZeroVector;
    const float T=FMath::SmoothStep(0.f,1.f,ActionMix);
    Out.Location=T>0?ClipView(*this,Eye,Eye+ActionOffset*T,6.f):Eye;
    ActionDistance=FVector::Dist(Out.Location,Eye);
    const FRotator Heading=AimHeading();
    Out.Rotation=T>0?(Eye+Heading.Vector()*ReticlePlane(*this)-Out.Location).Rotation():Heading;
    const bool Crossing=Transit.Kind==ERidgeAction::Vault;
    Out.Rotation.Roll=Heading.Roll+Pose.Lean*FMath::Lerp(FRidgePose::LeanRoll,2.1f,T)+Pose.Reach*T*1.4f+Pose.SideLoad*.84f*(1.f-Pose.Focus);
    const float Zoom=AimZoom();
    // Zoom the actual world. No opaque scope mask and no second view through walls.
    const float Lens=ScopeBlend();
    const float Reference=80.f-Lens*30.f-Zoom*14.f*(1.f-Pose.Single)-T*(Crossing?2.f:12.f)+Pose.Pace*Pose.Stride*(1-Zoom)*2.4f;
    const auto* OwnerPC=Cast<ARidgeController>(Controller);
    Out.FOV=OwnerPC?OwnerPC->LensDegrees(Reference):Reference;
}

// Geometry and labels share one physical visibility test so text, trails
// and the 3D model cannot disagree at the edge of the action frame.
bool ARidgeController::ActionSight(const ARidgeCharacter* RivalBody,const FVector& Eye)const
{
    const auto* Self=Runner();
    if(!Self||!RivalBody)return false;
    if(Self==RivalBody||Self->ActionDistance<.01f)return true;
    int32 Width=0,Height=0;GetViewportSize(Width,Height);
    const auto* Local=GetLocalPlayer();
    if(!Local||Width<=0||Height<=0)return false;
    // Recreate the unshifted view with the same axis policy as the player's
    // renderer. The action camera itself has a different FOV and origin.
    const FIntRect Bounds(0,0,Width,Height);
    FSceneViewProjectionData Frustum;
    Frustum.SetViewRectangle(Bounds);
    FMinimalViewInfo Physical;
    Physical.FOV=ViewDegrees;
    FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(Physical,Local->AspectRatioAxisConstraint,Bounds,Frustum);
    const double Horiz=1./Frustum.ProjectionMatrix.M[0][0];
    const double Vert=1./Frustum.ProjectionMatrix.M[1][1];
    auto Facing=Self->AimHeading();
    Facing.Roll+=Self->Pose.Lean*FRidgePose::LeanRoll+Self->Pose.SideLoad*.84f*(1.f-Self->Pose.Focus);
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(BodySight),false,Self);
    for(auto Bone:{TEXT("Head"),TEXT("Chest"),TEXT("Pelvis")})
    {
        const auto To=RivalBody->GetMesh()->GetSocketLocation(Bone);
        const FVector Relative=Facing.UnrotateVector(To-Eye);
        if(Relative.X<=0||FMath::Abs(Relative.Y)>Relative.X*Horiz||FMath::Abs(Relative.Z)>Relative.X*Vert)continue;
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Eye,To,ECC_Visibility,Q)||
           Hit.GetActor()==RivalBody)return true;
    }
    return false;
}

void ARidgeController::UpdateHiddenComponents(const FVector& View,TSet<FPrimitiveComponentId>& Hidden)
{
    Super::UpdateHiddenComponents(View,Hidden);
    auto* Self=Runner();
    auto* Run=Fog();
    if(!Self||!Run||!Run->bReady||Self->ActionDistance<.01f)return;
    // Do not reveal a rival that the player's physical viewpoint cannot see,
    // even at the edge of the pulled-back frame. No change to simulation.
    const FVector Eye=Self->FieldEye();
    for(const auto& Other:Run->R().Runners)
    {
        auto* RivalBody=Other.Body.Get();
        if(!RivalBody||RivalBody==Self)continue;
        if(ActionSight(RivalBody,Eye))continue;
        TInlineComponentArray<UPrimitiveComponent*> Parts(RivalBody);
        for(auto* Part:Parts)Hidden.Add(Part->GetPrimitiveSceneId());
    }
}
