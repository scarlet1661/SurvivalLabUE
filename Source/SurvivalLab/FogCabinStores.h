#pragma once
#include "FogRecord.h"

// Cabin sites use the interaction order exported by Tools/Cabin. Cell numbers
// are local to the open cabinet. The two long racks share ten serialized slots.
namespace CabinStock
{
    inline constexpr int TravelBag=-2,Depot=-1,Case=2,RackA=5,RackB=6,Wardrobe=7,Locker=8;
    inline constexpr int PageRows=15;
    inline bool Shared(int Area){return Area==Depot||Area==Locker;}
    inline bool Rack(int Area){return Area==RackA||Area==RackB;}
    inline bool IsShelf(int Area){return Area==Case||Rack(Area);}
    inline bool IsStore(int Area){return IsShelf(Area)||Area==Wardrobe||Area==Locker;}
    inline int Rows(int Area,const FFogLedger& L){return Shared(Area)?L.Capacity()/FogStore::DepotWidth:70;}
    inline int Cols(int Area){return Area==TravelBag?FogStore::BagWidth:Shared(Area)?FogStore::DepotWidth:16;}
    TArray<FFogTile> Items(const FFogLedger& L,int Area);
    int Find(const TArray<FFogTile>& Items,int Area,int Cell);
    bool Accepts(int Area,int K);
    struct FMove
    {
        int Revision=INDEX_NONE,From=Depot,To=Depot;
        FFogTile Item;
        int Cell=INDEX_NONE;
        bool Turn=false;
        bool Wear=false;
        int Mount=INDEX_NONE;
    };
    bool Transfer(UFogVoyage& V,const FMove& Request);
    int Contraband(const FFogLedger& L,const TArray<FFogTile>& Items);
    int AtRisk(const FFogLedger& L,const FFogTile& Item);
    int Fine(int Rounds,int Credits);
    FString RiskText(int Rounds,int Credits);
    bool Inspect(FFogLedger& Next,int PreviousTrips,int Roll);
    int ShortCount(const FFogCabinSave& C,int Area,int K);
}
