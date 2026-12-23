#pragma once

#include "RidgeTypes.h"

// At the ends of the sight arc the neck has run out of motion. Keep a
// single shoulder/hand fit in that frame and let the spine carry the
// entire assembly the remaining distance. The view itself is not clamped.
struct FPatrolElevation
{
    FQuat Spine=FQuat::Identity,Chest=FQuat::Identity;
    bool Resolve(FRidgePose& Pose)
    {
        const float Over=Pose.PackPitch-Pose.WorkPitch;
        if(FMath::Abs(Over)<.001f||Pose.Focus<=0.f)return false;
        // A weapon already resting along the floor need not tip into it.
        const float Free=FMath::Max(0.f,FMath::Sign(Over)*(float(Pose.LinkRotation.Pitch)-Pose.WorkPitch));
        const float Lift=FMath::Min(Free,FMath::Abs(Over))*FMath::Sign(Over)*Pose.ShoulderMount()*
            FMath::SmoothStep(0.f,1.f,Pose.Focus);
        if(FMath::Abs(Lift)<.001f)return false;
        const auto Full=Pose.LinkRotation.Quaternion();
        Pose.PackPitch-=Lift;
        Pose.LinkRotation.Pitch-=Lift;
        Pose.LowerLook=FMath::SmoothStep(14.f,70.f,-float(Pose.LinkRotation.Pitch))*Pose.Carry;
        const auto Turn=(Full*Pose.LinkRotation.Quaternion().Inverse()).GetNormalized();
        Spine=FQuat::Slerp(FQuat::Identity,Turn,.38);
        Chest=Spine.Inverse()*Turn;
        return true;
    }
    static void Apply(FTransform& Local,const FQuat& Parent,const FQuat& Turn)
    {
        Local.SetRotation(Parent.Inverse()*Turn*Parent*Local.GetRotation());
    }
};

// Author the cheek weld around the sighting eye, keeping the distance from
// the base of the neck to the head joint constant. Used by both the animation
// worker and the player camera. The shadow body uses the same pivot.
struct FPatrolMount
{
    FVector Eye,Head;
    FQuat Rotation=FQuat::Identity;
    float Blend=0.f;
    FVector Shoulder=FVector::ZeroVector;

    FPatrolMount(const FRidgePose& P,const FVector& Neck,const FVector& Pivot,bool Fitted)
        :Eye(P.LocalEye(Pivot)),Head(Pivot)
    {
        if(!Fitted||P.Focus<=0.f)return;
        Blend=P.ShoulderMount()*FMath::SmoothStep(0.f,1.f,P.Focus)*
            (1.f-FMath::SmoothStep(0.f,40.f,FMath::Abs(P.LookYaw-P.WorkYaw)));
        if(Blend<=0.f)return;

        const float Low=FMath::SmoothStep(0.f,1.f,P.Prone);
        const float Short=Low+(1.f-Low)*FMath::SmoothStep(0.f,1.f,P.Crouch);
        const float Side=P.GripSide();
        const auto Axis=P.LinkRotation.Quaternion();
        const auto Cheek=FRotator(-13.f-4.5f*Short,Side*(17.f+4.5f*Short),Side*(23.f+7.5f*Short));
        Rotation=Axis*Cheek.Quaternion();
        // Iris on trail_head.eye relative to the shared Head joint.
        const FVector Iris(7.51,Side*3.23,5.67);
        const auto Error=Axis.UnrotateVector(Eye-Pivot-Rotation.RotateVector(Iris));
        const auto Offset=Axis.RotateVector(FVector(0.,Error.Y-.38*Side,Error.Z+.34));
        const auto Bone=Pivot-Neck;
        const auto Try=Bone+Offset*Blend;
        // Dip the cheek toward the loaded shoulder on a downward look.
        // Rotating around the view ray preserves the neck length. Carry
        // the clavicle only as far as the pad moves across the jacket.
        const float Lower=FMath::SmoothStep(4.f,48.f,-P.PackPitch);
        const float Lean=(1.f-Low)*FMath::Lerp(4.5f+5.f*Lower,18.5f*Lower,Short);
        const FVector Initial=Try.GetSafeNormal()*Bone.Size();
        const FVector DirectionOfLoad=Axis.GetForwardVector();
        const auto Turn=FQuat(DirectionOfLoad,-FMath::DegreesToRadians(Lean*Side*Blend));
        const FVector Tilted=Turn.RotateVector(Initial);
        Shoulder=(Tilted-Initial)*.82f;
        Head=Neck+Tilted;
        const auto Residual=Head-Pivot-Offset*Blend;
        // Bring the sight and both grips back together along the view ray.
        // The prone torso has less give. Its rolled shoulder travels less.
        const double Draw=FMath::Lerp(.56,.29,double(Low));
        Eye+=(Residual-DirectionOfLoad*((Residual|DirectionOfLoad)+Draw))*Blend;
    }
};
