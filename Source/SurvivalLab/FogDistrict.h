#pragma once
#include "CoreMinimal.h"

namespace Fog
{
    inline constexpr int32 Tiger=2,FieldCount=3;
    inline bool DistrictRaid(int32 Map){return Map>=Tiger&&Map<FieldCount;}
    inline const TCHAR* FieldName(int32 Id)
    {
        switch(Id)
        {
            case Tiger:return TEXT("虎口");
            case 1:return TEXT("沉泵湾");
            default:return TEXT("北岭转运站");
        }
    }
    inline const TCHAR* FieldCode(int32 Id)
    {
        return Id==Tiger?TEXT("TIGER MOUTH"):Id==1?TEXT("TIDAL BASIN"):TEXT("NORTH RIDGE");
    }
    struct FStreet
    {
        static const TCHAR* Sector(int Map,const FVector& P)
        {
            if(P.X>8250&&P.Y>950)return TEXT("南线接驳");
            if(P.X>4780)return TEXT("货运站");
            if(P.X<-3380&&P.Y< -1410)return TEXT("西堤渡口");
            if(P.X<0)return P.Y<385?TEXT("钟楼街"):TEXT("接头窗口");
            if(P.Y>570)return TEXT("二号栈台");
            return P.Y< -1890?TEXT("海关后街"):TEXT("封存库外街");
        }
        static const TCHAR* Exit(int Map,bool East){return East?TEXT("B   南线接驳"):TEXT("A   西堤渡口");}
        static const TCHAR* Advice(int Map,bool East)
        {
            return East?TEXT("穿过货运站，沿橙线走到铁道口。"):TEXT("钟楼背面有绿线，两侧有挡墙。");
        }
        static FVector Entry(int32 Map,int32 Id)
        {
            // Each point is on a distinct public approach, never inside the closed yard.
            static const FVector Starts[]={{7500,2400,93},{5900,-2480,93},{4090,2520,93},{3320,-2590,93},
                {9320,-1910,93},{5170,3150,93},{1420,2200,93},{7830,-2780,93}};
            check(Id>0&&Id<=UE_ARRAY_COUNT(Starts));
            return Starts[Id-1];
        }
    };
}
