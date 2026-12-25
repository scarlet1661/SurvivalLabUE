#pragma once
#include "CoreMinimal.h"

// Presentation only. Keep pickup tests, timesteps and currency arithmetic in the simulation.
namespace FogAmount
{
    inline double Tenths(float Left){return FMath::CeilToInt(FMath::Max(0.f,Left)*10.f)*.1;}
    inline int32 Pending(float Ratio){return FMath::FloorToInt(FMath::Clamp(Ratio,0.f,.9999f)*100.f);}
    inline FString Name(const FString& Value,const TCHAR* Fallback=TEXT("物资"))
    {
        const FString Clean=Value.TrimStartAndEnd();
        return Clean.IsEmpty()?FString(Fallback):Clean;
    }
    inline FString Load(float Used,float Limit)
    {
        // Show the same 0.0001 kg tolerance as a pickup. Avoid a "full" readout on an overload.
        const int Cap=FMath::RoundToInt(Limit*100);
        const int Value=FMath::Max(0,FMath::RoundToInt(Used*100));
        const FString Maximum=Cap%100?FString::Printf(TEXT("%.2f"),Cap*.01):LexToString(Cap/100);
        if(Used>Limit+.0001f&&Value<=Cap)return FString::Printf(TEXT("> %s kg"),*Maximum);
        return FString::Printf(TEXT("%.2f / %s kg"),Value*.01,*Maximum);
    }
    inline int32 Step(float Value,bool Decimal){return FMath::RoundToInt(Value*(Decimal?100:1));}
    inline FString Figure(int32 Steps,bool Decimal)
    {
        return Decimal?FString::Printf(TEXT("%.2f"),Steps*.01):LexToString(Steps);
    }
    inline FString Change(int32 Steps,bool Decimal)
    {
        if(!Steps)return {};
        return Decimal?FString::Printf(TEXT("%+.2f"),Steps*.01):FString::Printf(TEXT("%+d"),Steps);
    }
}
