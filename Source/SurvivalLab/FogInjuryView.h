#pragma once
#include "CoreMinimal.h"

class AFogRun;
class ARidgeHUD;
class UCanvas;
struct FFogRunner;

// Derived at draw time from the same patient as B. No extra gameplay timer,
// saved data or attacker position. Clinical readings remain gated by inspection.
struct FFogInjuryView
{
    float Impact=0,Strain=0,Flow=0,Pulse=0;
    static FFogInjuryView Read(const FFogRunner& Who,float Time);
    static FFogInjuryView Local(const AFogRun* Match);
    float Edge(bool InMenu)const;
    void Draw(ARidgeHUD& HUD,UCanvas& Screen,bool InMenu)const;
};
