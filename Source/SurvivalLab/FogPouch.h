#pragma once
#include "FogStorage.h"

namespace FogStore
{
    // Origin is the chest joint at z=126.4 in Trail/rest.json. Pocket spacing
    // comes from trail_harness.pocket and trail_layers.organizer.
    inline FVector Pouch(int Rank,int Cell,bool Retainer,float Side)
    {
        if(!Rank)return FVector(12.6,-Side*(Retainer?19.:13.),Retainer?-27.:-23.);
        if(Retainer)return FVector(14.8,-Side*16.4,-6.);
        const float Across=Rank==1?(Cell-1)*8.54f:((Cell-(FogStore::DeepPockets(Rank)-1)*.5f)*6.64f);
        return FVector(19.1-.018*Across*Across,Across,Rank==3?-4.9:-1.6);
    }
}
