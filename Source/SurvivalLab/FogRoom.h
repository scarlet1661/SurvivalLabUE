#pragma once

#include "CoreMinimal.h"

class AFogPoint;
class AFogRun;
class UStaticMeshComponent;
struct FFogCache;
struct FFogRunner;
struct FFogSpec;

namespace FogRoom
{
    inline constexpr int32 Stocked(int Map){return Map==0?9:6;}
    int Width(int Slot);
    const TCHAR* Source(int Slot);
    bool Fit(int Slot,int Kind,const FFogSpec& State,UStaticMeshComponent* Part=nullptr);
    bool Target(const FFogRunner& Who,const AFogPoint& Point,const FFogCache& Cache,
                const FVector& Feet,const FRotator& View,bool Looking,double& Score);
    TArray<FVector> Route(const AFogRun& Run,const FVector& Start,int Id,bool CanClimb);
    FTransform MapFrame(int Map);
    FVector ReachAt(int Slot);
    bool CheckMap(AFogRun& Run);
}
