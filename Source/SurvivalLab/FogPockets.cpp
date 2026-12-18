#include "FogStorage.h"

namespace
{
    FFogTile Vertical(int K,int Cell,int64 Layers=0)
    {
        return {K,Cell,FogStore::Shape(K).X>1,FFogSpec::Magazine(Layers)};
    }
    // Put small items into short pockets before splitting a free long pocket.
    // When a long pocket already holds a small item, use its remaining half first.
    int FreeCell(const FFogGrid& Grid,int K)
    {
        const int Deep=Grid.Capacity-Grid.Width;
        if(FogStore::Area(K)==1)
        {
            for(int X=Deep;X<Grid.Width;++X)if(Grid.At(X)<0)return X;
            for(int X=0;X<Deep;++X)
            {
                const int Y=X+Grid.Width;
                if((Grid.At(X)<0)!=(Grid.At(Y)<0))return Grid.At(X)<0?X:Y;
            }
        }
        for(int X=0;X<Deep;++X)if(Grid.Fits(Vertical(K,X)))return X;
        return INDEX_NONE;
    }
}

bool FFogEquipment::CanWearRig(int32 Level)const
{
    int Long=0;
    for(int K:Pouches)
    {
        if(!FogStore::PocketItem(K))return false;
        if(FogStore::Area(K)==2)++Long;
    }
    return Long<=FogStore::DeepPockets(Level)&&Used()<=FogStore::RigCells(Level);
}

FFogGrid FFogEquipment::PocketGrid()const
{
    using namespace FogStore;
    const int Level=Rank[Rig];
    const int Width=PocketWidth(Level),Space=RigCells(Level);
    FFogGrid Grid(Width,Space);
    if(PocketCells.Num()==Pouches.Num())
    {
        for(int I=0;I<Pouches.Num();++I)if(!Grid.Place(Vertical(Pouches[I],PocketCells[I],LayersAt(I))))break;
        if(Grid.Tiles.Num()==Pouches.Num())return Grid;
        Grid=FFogGrid(Width,Space);
    }
    // New outfits and changed carriers are packed long-first, then restored
    // in selection order. A player drag never goes through the auto-sort path.
    TArray<FFogTile,TInlineAllocator<10>> SlotsByItem;
    SlotsByItem.SetNum(Pouches.Num());
    for(int Size=2;Size>0;--Size)for(int I=0;I<Pouches.Num();++I)
    {
        const int K=Pouches[I];
        if(Area(K)!=Size)continue;
        SlotsByItem[I]=Vertical(K,FreeCell(Grid,K),LayersAt(I));
        if(!ensureMsgf(Grid.Place(SlotsByItem[I]),TEXT("Invalid pocket contents at %d for carrier %d"),I,Level))
            return FFogGrid(Width,Space);
    }
    FFogGrid Ordered(Width,Space);
    for(const auto& T:SlotsByItem)verify(Ordered.Place(T));
    return Ordered;
}

int32 FFogEquipment::PocketAnchor(int32 K,int32 Hover)const
{
    const int Width=FogStore::PocketWidth(Rank[FogStore::Rig]);
    if(Hover<0||Hover>=FogStore::RigCells(Rank[FogStore::Rig]))return INDEX_NONE;
    return FogStore::PocketItem(K)&&FogStore::Area(K)==2?Hover%Width:Hover;
}

bool FFogEquipment::PocketFits(int32 K,int32 Cell,int32 From)const
{
    if(!FogStore::PocketItem(K)||Cell<0)return false;
    if(From!=INDEX_NONE&&(!Pouches.IsValidIndex(From)||Pouches[From]!=K))return false;
    const auto Grid=PocketGrid();
    if(Grid.Fits(Vertical(K,Cell),From))return true;
    // A deliberate same-size swap between two mounted items is unambiguous.
    const int At=Grid.At(Cell);
    return From>=0&&Grid.Tiles.IsValidIndex(At)&&Grid.Tiles[At].Cell==Cell&&
        FogStore::Area(K)==FogStore::Area(Pouches[At]);
}

bool FFogEquipment::PutPocket(int32 K,int32 Cell,int64 Layers)
{
    using namespace FogStore;
    if(!PocketItem(K)||!ValidLayers(K,Layers))return false;
    const auto Grid=PocketGrid();
    if(Grid.Tiles.Num()!=Pouches.Num())return false;
    if(Cell==INDEX_NONE)Cell=FreeCell(Grid,K);
    if(!Grid.Fits(Vertical(K,Cell)))return false;
    PocketCells.Reset();
    for(const auto& T:Grid.Tiles)PocketCells.Add(T.Cell);
    PocketCells.Add(Cell);
    PocketLayers.SetNumZeroed(Pouches.Num());PocketLayers.Add(Layers);
    Pouches.Add(K);
    return true;
}

void FFogEquipment::RemovePocket(int32 Index)
{
    check(Pouches.IsValidIndex(Index));
    if(PocketCells.Num()==Pouches.Num())PocketCells.RemoveAt(Index);
    else PocketCells.Reset();
    if(PocketLayers.IsValidIndex(Index))PocketLayers.RemoveAt(Index);
    Pouches.RemoveAt(Index);
}

int32 FFogEquipment::ShiftPocket(int32 From,int32 Cell)
{
    if(!Pouches.IsValidIndex(From)||!PocketFits(Pouches[From],Cell,From))return INDEX_NONE;
    const auto Grid=PocketGrid();
    PocketCells.Reset();
    for(const auto& T:Grid.Tiles)PocketCells.Add(T.Cell);
    const int At=Grid.At(Cell);
    if(At>=0)
    {
        if(At!=From){PocketLayers.SetNumZeroed(Pouches.Num());PocketLayers.Swap(From,At);Pouches.Swap(From,At);}
        return At;
    }
    PocketCells[From]=Cell;
    return From;
}
