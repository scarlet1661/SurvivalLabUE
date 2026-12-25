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
    // Preserve the previous grid centre and all western sample positions.
    static constexpr int32 OriginX=109,Height=159,Pitch=48;
    int32 Width=219;
    TArray<uint8> Cells,Channels;
    bool bDistrict=false;
    float Cost[3]={1.f,1.f,1.f};
    float Travel(int32 I)const{return Channels.IsEmpty()?1.f:Cost[Channels[I]];}
    bool Valid(int32 X,int32 Y)const{return X>=0&&Y>=0&&X<Width&&Y<Height;}
    int32 Key(int32 X,int32 Y)const{return X+Y*Width;}
    FVector Position(int32 I)const{return FVector((I%Width-OriginX)*Pitch,(I/Width-Height/2)*Pitch,0);}
    int32 Nearby(const FVector& P,float Min,float Max,const FVector& From)const;
    bool Direct(int32 A,int32 B,bool bCanClimb,float Budget=0.f)const;
public:
    TArray<FFogObstacle> Blocks;
    FVector Datum=FVector::ZeroVector;
    void Gather(UWorld* World,bool bBasin);
    void SetWater(float WestDrag,float EastDrag)
    {
        Cost[1]=1.f/(1.f-WestDrag);
        Cost[2]=1.f/(1.f-EastDrag);
    }
    TArray<FVector> To(const FVector& P,const FVector& Target,bool bStopNear,bool bCanClimb)const;
};
