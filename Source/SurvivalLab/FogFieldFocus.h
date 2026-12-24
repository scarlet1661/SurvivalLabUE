#pragma once
#include "CoreMinimal.h"

class AFogRun;
class ARidgeCharacter;

// Candidates must already pass reach and collision tests. Lower scores win.
// A deliberate downward look can recover a target right at the player's feet.
namespace FogFieldFocus
{
    inline double Rank(const FVector& Feet,const FRotator& View,const FVector& At)
    {
        const auto Delta=At-Feet;
        const auto Facing=FRotator(0,View.Yaw,0).Vector();
        const double Range=Delta.Size2D();
        const double Alignment=Delta.Dot(Facing)/FMath::Max(Range,1.);
        const double Underfoot=FMath::SmoothStep(46.,69.,-double(View.Pitch))*(1.-FMath::SmoothStep(16.,64.,Range));
        return Range+181.*FMath::SmoothStep(0.,.95,.95-Alignment)*(1.-Underfoot)-38.*Underfoot;
    }

    struct FFocus
    {
        int32 Mate=INDEX_NONE;
        int32 Crate=INDEX_NONE;
        bool bDesk=false;
    };
    FFocus Crew(const AFogRun& Run,ARidgeCharacter& Body);
}
