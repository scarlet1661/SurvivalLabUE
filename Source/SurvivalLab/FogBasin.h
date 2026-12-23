#pragma once
#include "CoreMinimal.h"
#include "FogDistrict.h"

namespace Fog
{
    inline int32 FieldId(const FString& Level)
    {
        if(Level.EndsWith(TEXT("NorthRidge")))return 0;
        if(Level.EndsWith(TEXT("TidalBasin")))return 1;
        if(Level.EndsWith(TEXT("TigerMouth")))return Tiger;
        if(Level.EndsWith(TEXT("MainHall")))return Hall;
        if(Level.EndsWith(TEXT("CoreLab")))return Lab;
        if(Level.EndsWith(TEXT("Campus")))return Campus;
        return INDEX_NONE;
    }
    inline const TCHAR* FieldLevel(int32 Id)
    {
        if(Id==Hall)return TEXT("/Game/Ridge/Maps/MainHall");
        if(Id==Lab)return TEXT("/Game/Ridge/Maps/CoreLab");
        if(Id==Campus)return TEXT("/Game/Ridge/Maps/Campus");
        if(Id==Tiger)return TEXT("/Game/Ridge/Maps/TigerMouth");
        return Id==1 ? TEXT("/Game/Ridge/Maps/TidalBasin") : TEXT("/Game/Ridge/Maps/NorthRidge");
    }

    // Shared by the level, the route cost grid and the HUD. Dimensions are
    // centimetres in the same world coordinates as the two pump channels.
    namespace Basin
    {
        constexpr float Centre=1800.f, HalfWidth=260.f, HalfLength=2750.f;
        constexpr float OuterDeck=1630.f, Board=332.f;
        constexpr float HalfDeck(int Side){return Side==0?161.f:112.f;}
        constexpr float X(int Index){return Index==0?-Centre:Centre;}

        // 0 for a dry cell, 1 for west, 2 for east.
        inline uint8 Channel(const FVector& Foot)
        {
            const double Y=FMath::Abs(Foot.Y);
            if(Y>HalfLength||FMath::Abs(FMath::Abs(Foot.X)-Centre)>HalfWidth||
                Y<=HalfDeck(0)||FMath::Abs(Y-OuterDeck)<=HalfDeck(1))return 0;
            return Foot.X<0?1:2;
        }
        // Derive the entire cycle from the expedition clock. No new random
        // draw, timer or accumulated drift when a suspended world reopens.
        inline float Flow(int Index,float Elapsed)
        {
            const float T=FMath::Fmod(Elapsed,84.f);
            const float EastFlow=FMath::SmoothStep(28.f,42.f,T)-FMath::SmoothStep(70.f,84.f,T);
            return Index==0?1.f-EastFlow:EastFlow;
        }
        inline float Height(float Flow){return .7f+15.3f*Flow;}
        inline float Drag(float Flow){return .44f*Flow;}
        inline FString State(float Elapsed)
        {
            const float T=FMath::Fmod(Elapsed,84.f);
            const float Next=T<28?28.f:T<42?42.f:T<70?70.f:84.f;
            const auto* Now=T<28?TEXT("西渠高水位"):T<42?TEXT("东渠进水"):T<70?TEXT("东渠高水位"):TEXT("西渠进水");
            return FString::Printf(TEXT("%s    %02d s"),Now,FMath::CeilToInt(Next-T));
        }
    }
}
