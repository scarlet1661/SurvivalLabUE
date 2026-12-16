#pragma once
#include "CoreMinimal.h"
#include "FogStorage.generated.h"

// A cell always means the upper-left corner. Kind is stable across save versions.
USTRUCT()
struct FFogTile
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Kind=-1;
    UPROPERTY(SaveGame) int32 Cell=-1;
    UPROPERTY(SaveGame) bool bTurned=false;
    FFogTile()=default;
    FFogTile(int32 K,int32 C,bool T=false):Kind(K),Cell(C),bTurned(T){}
    bool operator==(const FFogTile& B)const{return Kind==B.Kind&&Cell==B.Cell&&bTurned==B.bTurned;}
};

namespace FogStore
{
    inline constexpr int32 Device=8, Gear=12, Mag=36, Full=48, Ammo=49, Box=60;
    // 0..60 are frozen in existing warehouses. Field-only tokens are never saved.
    inline constexpr int32 Parts=61,Cloth=61,Clasps=62,Regulator=63,Optics=64,Owned=65;
    inline constexpr int32 Water=65, Patch=66, Belt=67, Echo=68, Mail=69, Kinds=70;
    constexpr bool IsPart(int32 Id){return Id>=Parts&&Id<Owned;}
    inline constexpr int32 Primary=0, Pack=1, Vest=2, Rig=3, Helmet=4, Headset=5, Mask=6, Safe=7, Slots=8;
    inline constexpr int32 DepotWidth=10,BagWidth=5;
    constexpr int32 Kind(int32 Slot,int32 Grade){return Gear+Slot*3+Grade-1;}
    constexpr int32 SlotOf(int32 Id){return (Id-Gear)/3;}
    constexpr int32 GradeOf(int32 Id){return (Id-Gear)%3+1;}
    constexpr bool IsGear(int32 Id){return Id>=Gear&&Id<Mag;}
    constexpr bool IsMag(int32 Id){return Id>=Mag&&Id<=Full;}
    constexpr bool IsBox(int32 Id){return Id>=Ammo&&Id<=Box;}
    constexpr int32 Rounds(int32 Id){return IsMag(Id)?Id-Mag:IsBox(Id)?Id-Ammo+1:0;}
    constexpr int32 RigCells(int32 Rank){return Rank>0?4+2*Rank:3;}
    constexpr int32 SafeWidth(int32 Rank){return Rank==3?3:2;}
    constexpr int32 SafeCells(int32 Rank){return 2*Rank;}
    FIntPoint Shape(int32 Id,bool Turned=false);
    int32 Area(int32 Id);
    FName HandlingSound(int32 Id);
    float Mass(int32 Id);
    int32 Model(int32 Id);
    int32 OutfitModel(int32 Slot,int32 Tier);
    FString Variant(int32 Slot,int32 Tier);
    const TCHAR* Name(int32 Slot);
    const TCHAR* Grade(int32 Rank);
    FString Label(int32 Id);
    FString Effect(int32 Slot,int32 Rank);
    int32 Price(int32 Slot);
    int32 ShopCost(int32 Id);
    int32 Resale(int32 Id);
    int32 PackSize(int32 Rank);
    int32 LoadKg(int32 Rank);
    struct FPattern {int32 A,Need,B,Cost;};
    const FPattern& Pattern(int32 Slot,int32 To);
}

// Rank -1 is borrowed, 0 empty, 1..3 owned. Borrowed gear never enters a ledger.
struct FFogEquipment
{
    int32 Rank[FogStore::Slots]={};
    TArray<int32> Pouches;
    bool Empty()const{for(int32 N:Rank)if(N)return false;return Pouches.IsEmpty();}
    int32 Used()const{int32 N=0;for(int32 K:Pouches)N+=FogStore::Area(K);return N;}
    int32 Wardrobe()const{int32 Bits=0;for(int I=0;I<FogStore::Slots;++I)if(Rank[I])Bits|=1<<I;return Bits;}
    int32 Appearance()const
    {
        int32 Bits=0;
        for(int I=0;I<FogStore::Slots;++I)Bits|=(Rank[I]<0?4:Rank[I])<<(3*I);
        return Bits;
    }
    float Load()const;
    bool Borrowed()const{return Rank[0]<0||Rank[1]<0;}
};

struct FFogGrid
{
    int32 Width,Capacity;
    TArray<FFogTile> Tiles;
    TArray<int32> Cells;
    FFogGrid(int32 Columns,int32 Limit);
    bool Fits(const FFogTile& T,int32 Skip=INDEX_NONE)const;
    int32 At(int32 Cell)const{return Cells.IsValidIndex(Cell)?Cells[Cell]:INDEX_NONE;}
    int32 Used()const;
    bool Place(const FFogTile& T);
    bool Move(int32 Index,int32 Cell,bool Turn);
    bool Insert(int32 Kind);
    bool Restore(const TArray<FFogTile>& Saved);
    // First keep surviving pieces in place. Only an explicit sort may move them.
    int32 Arrange(const TArray<int32>& Wanted,const TArray<FFogTile>& Saved);
private:
    void Paint(const FFogTile& T,int32 Index);
};
