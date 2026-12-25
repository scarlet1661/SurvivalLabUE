#pragma once
#include "CoreMinimal.h"

class ARidgeCharacter;

namespace FogDoorway
{
    inline const FName Panel(TEXT("FogMovingDoor"));

    // The 3D mix and the headset use one obstruction model, with no listener
    // position or information about the room provided to an opponent.
    struct FPath
    {
        FVector Origin;
        float Gain;
        float Cutoff;
    };
    FPath Listen(const ARidgeCharacter& Source,const ARidgeCharacter& Listener);
}
