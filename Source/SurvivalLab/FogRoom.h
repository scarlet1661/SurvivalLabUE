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
    inline constexpr int32 YardCount=4, FreightCount=1, ArmCount=3, VacantCases=7;
    inline constexpr int32 WorksiteCount(int Map){return Map==0?4:(Map==1?2:0);}
    inline constexpr int32 Stocked(int Map){return (Map==0?9:6)+YardCount+FreightCount+ArmCount+WorksiteCount(Map);}
    bool ArrangeCases(AFogRun& Run,bool Restore);
    int Width(int Slot);
    const TCHAR* Source(int Slot);
    bool Fit(int Slot,int Kind,const FFogSpec& State,UStaticMeshComponent* Part=nullptr);
    bool Target(const FFogRunner& Who,const AFogPoint& Point,const FFogCache& Cache,
                const FVector& Feet,const FRotator& View,bool Looking,double& Score);
    TArray<FVector> Route(const AFogRun& Run,const FVector& Start,int Id,bool CanClimb);
    FTransform LockupFrame(int Map);
    FTransform FreightFrame(int Map);
    FTransform MapFrame(int Map);
    FVector StandAt(int Map,int Slot);
    bool CheckMap(AFogRun& Run);
}
