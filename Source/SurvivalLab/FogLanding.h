#pragma once
#include "FogStorage.h"

// Purely visual. No delayed action, inventory pointer, input capture or save data.
struct FFogLanding
{
    enum EArea { Bag, Secure, Quick, Locker, Container, AreaCount };
    struct FGrid
    {
        TArray<FFogTile> Previous;
        TArray<FFogTile,TInlineAllocator<4>> Marks;
        int32 Context=INDEX_NONE;
        uint64 Frame=0;
        double At=-1.;
    };
    FGrid Zones[AreaCount];
    uint64 Frame=0;
    double Now=0.;
    bool bReduced=false;
    int32 VisibleMarks=0;
    void Next(double Time,bool Reduced,bool PageChanged);
    void Observe(EArea Area,const FFogGrid& Grid,int32 Context=0,bool Reveal=false);
    float Strength(EArea Area,const FFogTile& Piece)const;
};
