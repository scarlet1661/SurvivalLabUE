#pragma once

#include "CoreMinimal.h"

struct FReferenceSkeleton;
struct FRidgePose;
class USkeletalMeshComponent;

// Both the joint solve and the leather correctives consume these exact values.
// Order matches Tools/Trail/articulation.py (local rotation vectors in radians).
struct FRidgeGripWeights
{
    enum EShape { Grip,Cup,Gather,ThumbPress,Cradle,Enclose,Hook,Clasp,Fore,Wield,IndexOut,IndexArc,Count };
    float Hand[2][Count]{};
    void Apply(USkeletalMeshComponent* Body)const;
};

namespace RidgeArticulation
{
    bool HasPatrolJoints(const FReferenceSkeleton& Ref);
    float ToeHinge(const FRidgePose& P,int I);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    bool ReadSurface(USkeletalMeshComponent* Body,TArray<FVector3f>& Points);
    bool BootHeights(USkeletalMeshComponent* Mesh,const FPlane& Floor,double& Left,double& Right,double* Knees=nullptr,double* ToeTread=nullptr);
#endif
        // Mesh-pose indices. A mesh with a shared USkeleton can omit the newer
    // glove, boot or kneecap joints. Never borrow the layout of another mesh.
    struct FJoints
    {
        int32 Pelvis,Spine,Chest,Neck,Head,Pack,Crest,Tail_01,Tail_02,Tail_03;
        struct FSide
        {
            int32 Clavicle,Arm,Forearm,Hand,Thigh,Shin,Foot,Temple,Eye;
            int32 Cap,Ball,Twist[2],Finger[5][3];
        } Side[2];
        void Bind(const FReferenceSkeleton& Ref);
    };

    void Solve(const FRidgePose& P,const FReferenceSkeleton& Ref,const FJoints& Joints,TArrayView<const FTransform> Rest,TArrayView<FTransform> World);
}
