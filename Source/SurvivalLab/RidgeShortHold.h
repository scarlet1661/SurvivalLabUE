#pragma once
#include "RidgeTypes.h"

// Shared timing for the support glove, visible short magazine and sound.
// The old and incoming items are never both presented as being in the grip.
namespace RidgeShortHold
{
    constexpr float Release=.105f,Put=.355f,Pick=.446f,Seat=.69f;
    inline bool InHand(const FRidgePose& Pose)
    {
        const float T=Pose.PistolReload;
        return (Pose.ExchangeOld>=0&&T>=Release&&T<Put)||(T>=Pick&&T<Seat);
    }

    inline float Close(float T)
    {
        return FMath::SmoothStep(.0f,Release,T)*(1.f-FMath::SmoothStep(Seat,.88f,T));
    }

    // Attachment pivot for the existing inventory mesh in the same 06 glove
    // bind frame as the weapon. No re-scaling of the wrist or finger chains.
    inline FTransform MagazineGrip(float Side)
    {
        const auto Palm=FRidgePose::SideGrip(Side);
        return FTransform(FQuat::Identity,FVector(-5.55,0,1.75),FVector(.68,.68,.49))*Palm;
    }
}
