#pragma once
#include "CoreMinimal.h"

namespace Fog
{
    inline constexpr int32 Tiger=2,Hall=3,FieldCount=4;
    inline bool DistrictRaid(int32 Map){return Map>=Tiger&&Map<FieldCount;}
    inline const TCHAR* FieldName(int32 Id)
    {
        switch(Id)
        {
            case Hall:return TEXT("主楼");
            case Tiger:return TEXT("虎口");
            case 1:return TEXT("沉泵湾");
            default:return TEXT("北岭转运站");
        }
    }
    inline const TCHAR* FieldCode(int32 Id)
    {
        if(Id==Hall)return TEXT("MAIN HALL");
        return Id==Tiger?TEXT("TIGER MOUTH"):Id==1?TEXT("TIDAL BASIN"):TEXT("NORTH RIDGE");
    }
    // Navigation anchors are not loot containers or extraction gates.
    // IDs 52 and 53 are the two radio desks. Dynamic loot starts at 60.
    inline constexpr int32 LabAccess=54;
    struct FStreet
    {
        static FVector Lower(){return FVector(4890,0,-320);}
        static bool InsideLabDoor(const FVector& P)
        {
            return FMath::Abs(P.Z+320)<45&&FVector::Dist2D(P,Lower())<211;
        }
        static bool InWell(const FVector& P)
        {
            return P.X>=2500&&P.X<5170&&FMath::Abs(P.Y)<235;
        }
        static double Floor(const FVector& P)
        {
            return InWell(P)?-16.*FMath::Clamp(FMath::FloorToInt((P.X-2500.)/38.)+1,1,20):0.;
        }
        static const TCHAR* Sector(int Map,const FVector& P)
        {
            if(Map==Hall)
            {
                if(InWell(P))return InsideLabDoor(P)?TEXT("B1  实验室入口"):P.X<3260?TEXT("1F / B1  楼梯"):TEXT("B1  地下连廊");
                if(P.X< -370)return P.Y< -1800?TEXT("西堤渡口"):TEXT("主楼前街");
                if(P.X>5260)return TEXT("后院车道");
                if(FMath::Abs(P.Y)>1800)return P.Y<0?TEXT("北通道"):TEXT("南通道");
                if(P.Y< -560)return TEXT("1F  值班室");
                if(P.Y>560)return TEXT("1F  档案室");
                return TEXT("1F  值班厅");
            }
            if(P.X>8250&&P.Y>950)return TEXT("南线接驳");
            if(P.X>4780)return TEXT("货运站");
            if(P.X<-3380&&P.Y< -1410)return TEXT("西堤渡口");
            if(P.X<0)return P.Y<385?TEXT("钟楼街"):TEXT("接头窗口");
            if(P.Y>570)return TEXT("二号栈台");
            return P.Y< -1890?TEXT("海关后街"):TEXT("封存库外街");
        }
        static const TCHAR* Exit(int Map,bool East)
        {
            if(Map==Hall)return East?TEXT("B   后院车道"):TEXT("A   西堤渡口");
            return East?TEXT("B   南线接驳"):TEXT("A   西堤渡口");
        }
        static const TCHAR* Advice(int Map,bool East)
        {
            if(Map==Hall)return East?TEXT("绕过档案室外墙，沿南街向东。"):TEXT("原路出大厅，沿绿线回西堤。");
            return East?TEXT("穿过货运站，沿橙线走到铁道口。"):TEXT("钟楼背面有绿线，两侧有挡墙。");
        }
        static FVector Entry(int32 Map,int32 Id)
        {
            // Each point is on a distinct public approach, never inside the closed yard.
            if(Map==Hall)
            {
                static const FVector Court[]={{7940,2320,93},{6170,-2530,93},{4070,2240,93},{3730,-2400,93},
                    {9070,-1390,93},{5030,2410,93},{1930,-2310,93},{7640,-2470,93}};
                check(Id>0&&Id<=UE_ARRAY_COUNT(Court));
                return Court[Id-1];
            }
            static const FVector Starts[]={{7500,2400,93},{5900,-2480,93},{4090,2520,93},{3320,-2590,93},
                {9320,-1910,93},{5170,3150,93},{1420,2200,93},{7830,-2780,93}};
            check(Id>0&&Id<=UE_ARRAY_COUNT(Starts));
            return Starts[Id-1];
        }
    };
}
