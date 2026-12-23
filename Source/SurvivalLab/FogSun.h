#pragma once
#include "CoreMinimal.h"

// One coastal timezone independent of the Windows timezone, loading times and
// the suspended raid's game timer. A four-hour real cycle contains a full day.
struct FFogSun
{
    static float HourUTC(const FDateTime& UTC)
    {
        return float((UTC.GetTimeOfDay().GetTicks()/ETimespan::TicksPerSecond)%14400)/600.f;
    }
    static float Now(){return HourUTC(FDateTime::UtcNow());}
    static FString Readout(float H)
    {
        const int Minute=FMath::RoundToInt(H*600.f)/10%1440;
        return FString::Printf(TEXT("%s  %02d:%02d"),H<5.25f||H>=18.75f?TEXT("夜间"):
            H<7.f?TEXT("清晨"):H>=17.f?TEXT("日落"):TEXT("日间"),Minute/60,Minute%60);
    }

    float Day,Direct,Dusk;
    FVector Ray;
    explicit FFogSun(float H)
    {
        // Equinox at 37 N. Compass east is +X and map south is +Y.
        const double Angle=(H-12.)*(UE_DOUBLE_PI/12.);
        const double Elevation=FMath::Cos(Angle);
        Ray=FVector(-FMath::Sin(Angle),.601815023*Elevation,.798635510*Elevation);
        const float Z=float(Ray.Z);
        Day=FMath::SmoothStep(-.19f,.19f,Z);
        Direct=FMath::SmoothStep(0.f,.32f,Z)+.079f*FMath::SmoothStep(.0f,.18f,-Z);
        Dusk=1.f-FMath::SmoothStep(.015f,.34f,FMath::Abs(Z));
    }
    FRotator LightRotation()const{return (Ray.Z<0.?Ray:-Ray).Rotation();}
    FLinearColor Direction()const{return FLinearColor(float(Ray.X),float(Ray.Y),float(Ray.Z));}
    FLinearColor Lit(FLinearColor Night)const{return FMath::Lerp(Night,FLinearColor::White,Day);}
    FLinearColor Twilight(FLinearColor Dawn,FLinearColor Sunset)const
    {
        return FMath::Lerp(Dawn,Sunset,FMath::SmoothStep(-.82f,.82f,float(-Ray.X)));
    }
    FLinearColor SkyColor()const{return Lit({.033f,.056f,.101f});}
    FLinearColor LandColor()const
    {
        return Lit({.057f,.093f,.135f})*FMath::Lerp(FLinearColor(.82f,.92f,.99f),
            Twilight({.87f,.78f,.85f},{.91f,.59f,.56f}),Dusk);
    }
    FLinearColor MistColor()const
    {
        return Lit({.022f,.047f,.082f})*FMath::Lerp(FLinearColor::White,
            Twilight({1.17f,.93f,.87f},{1.44f,.62f,.42f}),Dusk);
    }
    FLinearColor KeyColor(FLinearColor Noon)const
    {
        return Ray.Z<0.?FLinearColor(.42f,.60f,1.f):FMath::Lerp(Noon,Twilight({1.f,.615f,.39f},{1.f,.36f,.14f}),Dusk);
    }
};
