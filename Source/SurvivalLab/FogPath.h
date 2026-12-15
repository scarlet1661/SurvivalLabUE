#pragma once
#include "CoreMinimal.h"

// Rasterised once from the actual static scene. Both route hints and AI use the same footprint.
struct FFogObstacle
{
    FVector2D Centre,Half;
    bool bVault;
};
class FFogPath
{
    static constexpr int32 Width=219,Height=159,Pitch=48;
    TArray<uint8> Cells,Channels;
    float Cost[3]={1.f,1.f,1.f};
    float Travel(int32 I)const{return Channels.IsEmpty()?1.f:Cost[Channels[I]];}
    static bool Valid(int32 X,int32 Y){return X>=0&&Y>=0&&X<Width&&Y<Height;}
    static int32 Key(int32 X,int32 Y){return X+Y*Width;}
    static FVector Position(int32 I){return FVector((I%Width-Width/2)*Pitch,(I/Width-Height/2)*Pitch,0);}
    int32 Nearby(const FVector& P,float Min,float Max,const FVector& From)const;
    bool Direct(int32 A,int32 B,bool bCanClimb,float Budget=0.f)const;
public:
    TArray<FFogObstacle> Blocks;
    void Gather(UWorld* World,bool bBasin);
    void SetWater(float WestDrag,float EastDrag)
    {
        Cost[1]=1.f/(1.f-WestDrag);
        Cost[2]=1.f/(1.f-EastDrag);
    }
    TArray<FVector> To(const FVector& P,const FVector& Target,bool bStopNear,bool bCanClimb)const;
};
