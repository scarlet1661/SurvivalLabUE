#include "FogRecord.h"

bool FFogCabinSave::Valid(int32 Trips)const
{
    using namespace FogStore;
    if(ShortA2<0||ShortB1<0||LastInspection<0||LastInspection>Trips||
       ShortA<0||ShortB<0||Shifts<0||Shifts>10000000||Stress<0||Stress>100||
       Fed<0||Fed>1||LastFine<0||LastFine>100000||Issued< -1||Issued>Trips||Cards<0||Cards>7)return false;
    auto Grid=[](const TArray<FFogTile>& Tiles,int Columns,int Rows,bool Clothes)
    {
        if(Tiles.IsEmpty())return true;
        if(Tiles.Num()>Columns*Rows)return false;
        for(const FFogTile& T:Tiles)
            if(T.Kind<0||T.Kind>=Owned||!T.State.Valid(T.Kind)||(Clothes&&(!IsGear(T.Kind)||SlotOf(T.Kind)==Primary)))return false;
        return FFogGrid(Columns,Columns*Rows).Restore(Tiles);
    };
    if(!Grid(Locker,16,80,false)||!Grid(Wardrobe,16,70,true))return false;
    auto SlotsValid=[](const TArray<FFogTile>& Tiles,int Limit,bool Long)
    {
        if(Tiles.Num()>Limit)return false;
        uint32 Used=0;
        for(const FFogTile& T:Tiles)
        {
            if(T.Cell<0||T.Cell>=Limit||T.bTurned||T.Kind<0||T.Kind>=Owned||!T.State.Valid(T.Kind)||
               (Long&&(!IsGear(T.Kind)||SlotOf(T.Kind)!=Primary))||(Used&(1u<<T.Cell)))return false;
            Used|=1u<<T.Cell;
        }
        return true;
    };
    return SlotsValid(Racks,10,true)&&SlotsValid(Showcase,6,false);
}

FString FFogCabinSave::Digest()const
{
    FString Out=FString::Printf(TEXT("|cabin|%d,%d,%d,%d,%d,%d,%d,%d"),ShortA,ShortB,Shifts,Stress,Fed,LastFine,Issued,Cards);
    for(const auto* Area:{&Locker,&Wardrobe,&Racks,&Showcase})
    {
        Out+=TEXT("|cab");
        for(const auto& T:*Area)
            Out+=FString::Printf(TEXT("|%d,%d,%d"),T.Kind,T.Cell,int(T.bTurned))+T.State.Digest();
    }
    if(ShortA2||ShortB1||LastInspection)
        Out+=FString::Printf(TEXT("|drawer|%d,%d,%d"),ShortA2,ShortB1,LastInspection);
    return Out;
}
