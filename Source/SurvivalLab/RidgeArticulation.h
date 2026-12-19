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
    bool BootHeights(USkeletalMeshComponent* Mesh,const FPlane& Floor,double& Left,double& Right,double* Knees=nullptr);
#endif
    void Solve(const FRidgePose& P,const FReferenceSkeleton& Ref,TArrayView<const FTransform> Rest,TArrayView<FTransform> World);
}
