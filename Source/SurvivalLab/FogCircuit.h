#pragma once

#include "CoreMinimal.h"

class AFogRun;
class ULevelStreamingDynamic;

// A physical district and the round's departure district are distinct. The
// latter owns its ledger, spawn count and service schedule throughout a walk.
struct FFogCircuit
{
    static FVector Origin(int District);
    static int Region(FVector World);
    bool Requested=false,Ready=false,Failed=false;
    bool Needs(int Home,FVector Position)const;
    bool Advance(AFogRun& Run);
private:
    TArray<TWeakObjectPtr<ULevelStreamingDynamic>,TInlineAllocator<3>> Parts;
    double Started=0;
    bool Join(AFogRun& Run);
};
