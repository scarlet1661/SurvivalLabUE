#pragma once
#include "CoreMinimal.h"

class ARidgeHUD;
class ARidgeController;
class AFogRun;

// Profile-local accomplishments. Opening the guide does not acknowledge a step.
struct FFogFirst
{
    enum : int32 { Prepare=1, Repair=2, Cross=4, Exit=8, All=15 };
    int32 Learned=0;
    bool bGuide=false;
    bool bMissing=false,bHadMissing=false;
    FString LastLine;

    void Learn(ARidgeController& PC,int32 Steps);
    void Departure(ARidgeHUD& H,ARidgeController& PC,bool Short,bool Clip,bool Register);
    void Field(ARidgeHUD& H,ARidgeController& PC,AFogRun& Run,bool InLink,float Top);
    void Guide(ARidgeHUD& H,ARidgeController& PC)const;
};
