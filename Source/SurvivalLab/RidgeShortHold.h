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

    inline FTransform Support(float Side)
    {
        return FTransform(FRotator(1.13,-Side*7.57,Side*3.12),FVector(-.92,Side*1.45,-2.39));
    }

    // The left hand slides under the grip. The right opens out over it.
    // Both the skeletal solve and the carried object use this same frame.
    inline float Wrap(float Side,float Left)
    {
        return Side<0.f?FMath::SmoothStep(.28f,.73f,Left):1.f-FMath::SmoothStep(.34f,.79f,Left);
    }

    inline FTransform WristOffset(float Side,float Left)
    {
        const float Grip=Wrap(Side,Left);
        const float Reach=4.f*Grip*(1.f-Grip);
        FTransform Offset;
        Offset.Blend(Support(Side),FTransform::Identity,Grip);
        Offset.AddToTranslation((Side<0.f?FVector(-.1,-.3,-1.75):FVector(-.8,1.9,1.5))*Reach);
        return Offset;
    }

    // Attachment pivot for the existing inventory mesh in the same 06 glove
    // bind frame as the weapon. No re-scaling of the wrist or finger chains.
    inline FTransform MagazineGrip(float Side)
    {
        const auto Palm=FRidgePose::SideGrip(Side);
        return FTransform(FRotator(-16.69,-Side*15.35,Side*29.06),FVector(-4.17,Side*1.79,2.62),FVector(.68,.68,.49))*Palm;
    }

    // The support hand's own correction while the magazine is in it, in its SideGrip frame: NewOffset.Inverse()*OldOffset
    // in FTransform order, so the magazine meets the well and the pouch where it did (SL-SIDEHOLD-42).
    inline FTransform MagazineShift(float Side)
    {
        return FTransform(FRotator(21.756,Side*5.987,-Side*25.644),FVector(-.492,Side*.048,.382));
    }
}
