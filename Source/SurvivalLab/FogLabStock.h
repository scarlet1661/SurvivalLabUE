#pragma once

#include "CoreMinimal.h"
#include "FogDistrict.h"

// Coordinates in the B1 floor frame (District/lab.py). X points INTO the
// aisle. The interaction anchor stays on the floor, in front of the fixture.
namespace LabStock
{
    enum class ESurface : uint8 { Floor, Seat, Counter, Rack };
    struct FBay
    {
        int Id,X,Y,Yaw;
        ESurface Surface;
        double Setback()const
        {
            return Surface==ESurface::Floor?0.:Surface==ESurface::Counter?78.:63.;
        }
    };
    using enum ESurface;
    inline constexpr FBay Bays[]={
        {0,-4390,517,-90,Seat}, {1,-3930,-517,90,Seat},
        {2,-2284,-310,0,Rack}, {3,-3480,-875,-90,Floor},
        {4,-1505,1315,-90,Floor}, {6,760,-2570,90,Counter},
        {7,1740,970,0,Rack}, {8,1740,1360,0,Rack},
        {12,3690,1100,0,Rack}, {14,4379,1074,0,Rack},
        {16,6100,459,-90,Counter}, {18,6960,-2570,90,Counter},
        {20,7659,925,0,Rack}, {21,8410,-459,90,Counter},
        {22,8410,459,-90,Counter}, {23,8810,2570,-90,Counter},
        {24,4860,1230,0,Rack}, {25,2279,-1223,0,Rack},
        {27,1080,-2570,90,Counter}, {28,-1150,-2570,90,Counter},
        {30,-4780,-2570,90,Counter}, {31,-4780,2570,-90,Counter},
        {33,-1470,2570,-90,Counter}, {34,-1150,2570,-90,Counter}
    };
    inline constexpr FBay TigerBays[]={
        {5,-830,1710,90,Floor},
        {12,3200,1520,180,Floor},
        {16,6070,840,-90,Floor},
    };
    inline constexpr FBay HallBays[]={
        // Upper decks without the fixed cartons from District/decor.py.
        {10,3076,-873,0,Rack},
        {12,4546,-1167,0,Rack},
        {16,4546,-873,0,Rack},
        {17,4490,1167,180,Rack},
    };
    inline constexpr FBay CampusBays[]={
        {10,2370,-1730,-90,Seat},
        {29,2360,2560,-90,Seat},
        {30,460,2560,-90,Seat},
        {32,-2360,2560,-90,Seat},
    };
    inline const FBay* Find(int Id,int Map=Fog::Lab)
    {
        const auto Lookup=[Id](const auto& Row)->const FBay*
        {
            for(const auto& B:Row)if(B.Id==Id)return &B;
            return nullptr;
        };
        switch(Map)
        {
            case Fog::Tiger:return Lookup(TigerBays);
            case Fog::Hall:return Lookup(HallBays);
            case Fog::Lab:return Lookup(Bays);
            case Fog::Campus:return Lookup(CampusBays);
            default:return nullptr;
        }
    }
    struct FSlot
    {
        double X,Y,Z,Depth,Width;
    };
    // The three gaps on the seats, the clear portion of a repair top (avoid
    // its vice, folders and pens), or the *empty* top deck of a wall rack.
    // Heavy items rest on the floor. No supports in the centre of a doorway.
    // A single long piece uses the first three floor spaces. Reserve
    // that footprint even on the two sites with no raised surface.
    constexpr int Limit=19;
    constexpr int LongSlot=Limit;
    constexpr int MaxItems=Limit-3-2;
    inline FSlot Place(const FBay& B,int Cell)
    {
        const double Back=B.Setback();
        if(Cell<3)
        {
            if(B.Surface==Seat)return {4.-Back,(Cell-1)*59.,45,32,40};
            if(B.Surface==Counter)
            {
                constexpr FSlot Slots[]={{30,-35,90,14,22},{30,29,90,14,22},{8,63,90,42,24}};
                auto P=Slots[Cell];P.X-=Back;return P;
            }
            if(B.Surface==Rack)return {1.-Back,(Cell-1)*35.,146,39,32};
        }
        const int I=Cell-3;
        const double D=B.Surface==Floor?-48.:B.Surface==Counter?-16.:-17.;
        if(Cell==LongSlot)return {D,-21,1.,34,120};
        return {D+37*(I/4)+(I%2)*3,(I%4-1.5)*42.+(I/4%2)*4,1.,35,39};
    }
}
