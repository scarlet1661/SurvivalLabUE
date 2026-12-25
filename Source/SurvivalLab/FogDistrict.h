#pragma once
#include "CoreMinimal.h"

namespace Fog
{
    inline constexpr int32 Tiger=2,Hall=3,Lab=4,Campus=5,FieldCount=6;
    inline bool DistrictRaid(int32 Map){return Map>=Tiger&&Map<FieldCount;}
    inline const TCHAR* FieldName(int32 Id)
    {
        switch(Id)
        {
            case Hall:return TEXT("主楼");
            case Lab:return TEXT("实验室");
            case Campus:return TEXT("校区");
            case Tiger:return TEXT("虎口");
            case 1:return TEXT("沉泵湾");
            default:return TEXT("北岭转运站");
        }
    }
    inline const TCHAR* FieldCode(int32 Id)
    {
        if(Id==Hall)return TEXT("MAIN HALL");
        if(Id==Lab)return TEXT("LABORATORY");
        if(Id==Campus)return TEXT("CAMPUS");
        return Id==Tiger?TEXT("TIGER MOUTH"):Id==1?TEXT("TIDAL BASIN"):TEXT("NORTH RIDGE");
    }
    // Navigation anchors are not loot containers or extraction gates.
    // IDs 52 and 53 are the two radio desks. Dynamic loot starts at 60.
    inline constexpr int32 LabAccess=54;
    inline constexpr int32 AccessDesk=5,RecordsCase=9,CoreCase=17;
    inline constexpr int32 AidHall=5,LostAndFound=7,Maize=17;
    struct FStreet
    {
        static FVector Leaf(int I,float Open)
        {
            return FVector(320.,(I?1.:-1.)*(62.+132.*FMath::SmoothStep(0.f,1.f,Open)),107.);
        }
        static FVector Lower(){return FVector(4890,0,-320);}
        static bool InsideLabDoor(const FVector& P)
        {
            return FMath::Abs(P.Z+320)<45&&FVector::Dist2D(P,Lower())<211;
        }
        static bool WestFlight(const FVector& P)
        {
            return P.X>=-845&&P.X< -386&&P.Y>=-1700&&P.Y<=-575;
        }
        static bool UpperHall(const FVector& P)
        {
            return P.Z>431&&P.X>=-388&&P.X<5290&&FMath::Abs(P.Y)<1830;
        }
        static bool InWell(const FVector& P)
        {
            return P.Z<390&&P.X>=2500&&P.X<5170&&FMath::Abs(P.Y)<235;
        }
        static double Floor(const FVector& P)
        {
            return InWell(P)?-16.*FMath::Clamp(FMath::FloorToInt((P.X-2500.)/38.)+1,1,20):0.;
        }
        // Keep the public number and sign in the name, even before a case
        // has been opened. Private contents never supply a destination.
        static const TCHAR* Landmark(int Map,int Id)
        {
            if(Map==Hall&&Id==LabAccess)return TEXT("B1  实验室入口");
            if(Map==Campus)
            {
                if(Id==AidHall)return TEXT("06  救济点");
                if(Id==LostAndFound)return TEXT("08  失物招领");
                if(Id==Maize)return TEXT("18  远岬站玉米货柜");
            }
            if(Map==Lab)
            {
                if(Id==AccessDesk)return TEXT("06  门禁台");
                if(Id==RecordsCase)return TEXT("10  档案机房");
                if(Id==CoreCase)return TEXT("18  核心机柜");
            }
            return nullptr;
        }
        static bool BeyondQuay(int Map,const FVector& P)
        {
            return (Map==Tiger&&P.Y>3630.)||(Map==Hall&&P.Y< -3630.);
        }
        static FVector QuayDelta(int Map){return FVector(0,Map==Hall?10800.:0.,0);}
        static FVector CourtDelta(int Map){return Map==Campus?FVector(-2600,10300,0):FVector::ZeroVector;}
        static bool BeyondCourt(int Map,const FVector& P)
        {
            return (Map==Hall&&P.Y>3630.)||(Map==Campus&&P.X> -5100.&&P.Y< -3630.);
        }
        static const TCHAR* Sector(int Map,const FVector& P)
        {
            if(BeyondCourt(Map,P))
            {
                const FVector Q=P+CourtDelta(Map);
                if(Q.Y<3630.)return Sector(Hall,Q);
                if(Q.Y>6670.)return Sector(Campus,Q-CourtDelta(Campus));
                return TEXT("后院校道");
            }
            if(BeyondQuay(Map,P))
            {
                const FVector Q=P+QuayDelta(Map);
                if(Q.Y<3630.)return Sector(Tiger,Q);
                if(Q.Y>7170.)return Sector(Hall,Q-QuayDelta(Hall));
                return TEXT("西堤步道");
            }
            if(Map==Campus)
            {
                if(P.X>=4230)
                {
                    if(P.X>=6347&&P.X<6953&&FMath::Abs(P.Y+1420)<122)return Landmark(Campus,Maize);
                    if(P.X>8500&&P.Y>1700)return Exit(Campus,true);
                    return P.Y<0?TEXT("远岬站北货场"):TEXT("远岬站南货场");
                }
                if(P.X< -2260)return P.Y< -1650&&P.X< -3650?Exit(Campus,false):TEXT("校区西门");
                if(P.Y< -510&&P.X<1530)return P.X< -80?Landmark(Campus,AidHall):Landmark(Campus,LostAndFound);
                if(P.X>=1550&&P.X<=4010&&P.Y<= -930&&P.Y>= -2600)
                {
                    if(P.X<2150&&P.Y< -1680)return TEXT("东楼楼梯");
                    if(P.Z>350)return P.Y< -1600&&P.X>2350?TEXT("二楼课室"):TEXT("二楼连廊");
                    return P.Y< -1600&&P.X>2700?TEXT("校区物资库"):TEXT("东楼一层");
                }
                return P.Y>520?TEXT("操场"):TEXT("校园大道");
            }
            if(Map==Lab)
            {
                if(P.X<320)return P.Y< -570?(P.X< -3600?Exit(Lab,false):TEXT("返回通道")):
                    P.X< -2340?TEXT("更衣室"):TEXT("06 号门外");
                if(P.X<5580)return FMath::Abs(P.Y)<570?TEXT("档案走廊"):P.Y<0?TEXT("档案机房"):TEXT("资料室");
                if(P.X>8100&&P.Y>1480)return Exit(Lab,true);
                return P.Y>570?TEXT("货运通道"):TEXT("核心区");
            }
            if(Map==Hall)
            {
                if(WestFlight(P))return TEXT("1F / 2F  西梯");
                if(UpperHall(P))return TEXT("2F  调度室");
                if(InWell(P))return InsideLabDoor(P)?Landmark(Hall,LabAccess):P.X<3260?TEXT("1F / B1  楼梯"):TEXT("B1  地下连廊");
                if(P.X< -370)return P.Y< -1800&&P.X< -3400?Exit(Hall,false):TEXT("主楼前街");
                if(P.X>5260)return P.X>8500&&P.Y>1700?Exit(Hall,true):TEXT("后院车道");
                if(FMath::Abs(P.Y)>1800)return P.Y<0?TEXT("北通道"):TEXT("南通道");
                if(P.Y< -560)return TEXT("1F  值班室");
                if(P.Y>560)return TEXT("1F  档案室");
                return TEXT("1F  值班厅");
            }
            if(P.X>8250&&P.Y>950)return Exit(Tiger,true);
            if(P.X>4780)return TEXT("货运站");
            if(P.X<-3380&&P.Y< -1410)return Exit(Tiger,false);
            if(P.X<0)return P.Y<385?TEXT("海关钟楼街"):TEXT("接头窗口");
            if(P.Y>570)return TEXT("二号站台");
            return P.Y< -1890?TEXT("海关后街"):TEXT("监管仓库外街");
        }
        static const TCHAR* Exit(int Map,bool East)
        {
            if(Map==Campus)return East?TEXT("B   装卸站"):TEXT("A   校区西门");
            if(Map==Lab)return East?TEXT("B   货运井"):TEXT("A   后勤出口");
            if(Map==Hall)return East?TEXT("B   后院车道"):TEXT("A   主楼渡口");
            return East?TEXT("B   南线接驳"):TEXT("A   货站栈桥");
        }
        static const TCHAR* Advice(int Map,bool East)
        {
            // The short English words are painted on the physical gates.
            if(Map==Campus)return East?TEXT("DOCK · 沿远岬站南货场向东"):TEXT("SCHOOL · 从救济点向西北");
            if(Map==Lab)return East?TEXT("FREIGHT · 带黑匣从核心区往东南"):TEXT("RETURN · 走 06 号门外的返回通道");
            if(Map==Hall)return East?TEXT("COURT · 绕过档案室沿南街向东"):TEXT("FERRY · 值班厅西北的主楼渡口");
            return East?TEXT("RAIL · 穿过货运站往东南"):TEXT("PIER · 海关钟楼西北的货站栈桥");
        }
        static FVector Entry(int32 Map,int32 Id)
        {
            if(Map==Campus)
            {
                static const FVector YardStarts[]={{8430,2770,93},{9380,-2970,93},{7200,2350,93},{5050,-1950,93},
                    {3440,2780,93},{9530,400,93},{4030,-1860,93},{9050,-1260,93}};
                check(Id>0&&Id<=UE_ARRAY_COUNT(YardStarts));
                return YardStarts[Id-1];
            }
            if(Map==Lab)
            {
                // Intake and washroom, archive and core. Additional pairs
                // enter from different rooms as the difficulty rises.
                static const FVector LabStarts[]={{-950,2050,93},{-1820,-2110,93},{3760,1800,93},{8920,-1870,93},
                    {-4250,1870,93},{1100,-1710,93},{-3090,-2010,93},{7170,2160,93}};
                check(Id>0&&Id<=UE_ARRAY_COUNT(LabStarts));
                return LabStarts[Id-1];
            }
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
