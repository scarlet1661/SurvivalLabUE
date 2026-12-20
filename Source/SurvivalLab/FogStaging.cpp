#include "FogRecord.h"
#include "FogCareer.h"
#include "RidgeSession.h"

int32 FFogLedger::IssuePatches(int32 Kit,int32 Module)const
{
    return (Kit==1?3:1)+SparePatch()+(Module==Fog::Spare?1:0);
}

float FFogEquipment::PackedKg()const
{
    // Use the runner's rounding. Water and compact kits are physical pack
    // entries. Everything else contributes to the cargo measured in tenths.
    using namespace FogStore;
    float Loose=0,Stored=0;
    for(const auto& T:Packed)
    {
        if(T.Kind==Water||T.Kind==Patch)
            Loose+=URidgePack::Mass(T.Kind==Water?ERidgeItem::Canteen:ERidgeItem::Patch);
        else Stored+=Mass(T.Kind);
    }
    return Loose+FMath::RoundToInt((Stored+CarryMass(Packed))*10.f)*.1f;
}

bool FFogEquipment::CanPack(const FFogLedger& Ledger)const
{
    using namespace FogStore;
    if(Packed.IsEmpty())return true;
    const int Level=Rank[Pack];
    if(Level<1||Level>3||Borrowed())return false;
    FFogGrid Grid(BagWidth,Ledger.BagSpace(Level));
    if(Packed.Num()>Grid.Capacity)return false;
    for(const auto& T:Packed)
        if(T.Kind<Gear||T.Kind>=Owned||!T.State.Valid(T.Kind)||!Grid.Place(T))return false;
    return PackedKg()<=Ledger.BagKg(Level)+.0001f;
}

bool UFogVoyage::PackPiece(int32 Row,int32 Cell,bool Turned,bool FromPocket)
{
    using namespace FogStore;
    if(Suspended()||DeskPack.Goal||Cell<INDEX_NONE)return false;
    if(Selected.Borrowed()||Selected.Rank[Pack]<1)
    {Report=TEXT("请先穿上自己的背包。");return false;}
    auto Fit=Selected;
    FFogTile Item;
    if(FromPocket)
    {
        if(!Fit.Pouches.IsValidIndex(Row))return false;
        Item=FFogTile(Fit.Pouches[Row],INDEX_NONE,false,FFogSpec::Magazine(Fit.LayersAt(Row)));
        Fit.RemovePocket(Row);
    }
    else
    {
        if(!Ledger.Shelves.IsValidIndex(Row)||!LockerItems().Contains(Ledger.Shelves[Row]))return false;
        Item=Ledger.Shelves[Row];
    }
    Item.Cell=Cell;Item.bTurned=Turned;
    if(!Fit.PackTile(Ledger,Item,Report)||!SetFit(MoveTemp(Fit),FromPocket?INDEX_NONE:Row))return false;
    Report=TEXT("已放入背包    /    ")+Label(Item.Kind);
    return true;
}

bool FFogEquipment::PackTile(const FFogLedger& Ledger,FFogTile Item,FString& Report)
{
    using namespace FogStore;
    if(Borrowed()||Rank[Pack]<1)
    {Report=TEXT("请先穿上自己的背包。");return false;}
    if(Item.Kind<Gear||Item.Kind>=Owned||!Item.State.Valid(Item.Kind))
    {Report=TEXT("原料与预设组件留在舰上，请选随身物品。");return false;}
    FFogGrid Grid(BagWidth,Ledger.BagSpace(Rank[Pack]));
    if(!Grid.Restore(Packed))return false;
    if(!(Item.Cell==INDEX_NONE?Grid.Insert(Item.Kind):Grid.Place(Item)))
    {Report=TEXT("背包没有合适的空格，物品仍在原位。");return false;}
    Grid.Tiles.Last().State=Item.State;
    Swap(Packed,Grid.Tiles);
    if(PackedKg()>Ledger.BagKg(Rank[Pack])+.0001f)
    {
        Swap(Packed,Grid.Tiles);
        Report=TEXT("超出背包负重，物品仍在原位。");return false;
    }
    return true;
}

bool UFogVoyage::MovePacked(int32 Index,int32 Cell,bool Turned,bool ToPocket)
{
    using namespace FogStore;
    if(Suspended()||DeskPack.Goal||Selected.Borrowed()||!Selected.Packed.IsValidIndex(Index))return false;
    auto Fit=Selected;
    if(ToPocket)
    {
        const auto Item=Fit.Packed[Index];
        if(!PocketItem(Item.Kind)||!Fit.PutPocket(Item.Kind,Cell,Item.State.Layers))
        {Report=TEXT("快取袋位不合适，物品仍在背包。");return false;}
        Fit.Packed.RemoveAt(Index);
    }
    else
    {
        FFogGrid Grid(BagWidth,Ledger.BagSpace(Fit.Rank[Pack]));
        if(!Grid.Restore(Fit.Packed)||!Grid.Move(Index,Cell,Turned))
        {Report=TEXT("放不下，物品仍在原位。");return false;}
        Fit.Packed=MoveTemp(Grid.Tiles);
    }
    if(!SetFit(MoveTemp(Fit)))return false;
    Report=ToPocket?TEXT("已移至快取。"):TEXT("已调整背包位置。");
    return true;
}

bool UFogVoyage::WearPacked(int32 Index,int32 Mount)
{
    using namespace FogStore;
    if(Suspended()||DeskPack.Goal||Selected.Borrowed()||!Selected.Packed.IsValidIndex(Index)||
        !FMath::IsWithin(Mount,0,WearSlots))return false;
    auto Fit=Selected;
    const auto Item=Fit.Packed[Index];
    Fit.Packed.RemoveAt(Index);
    if(!Fit.WearTile(Item,Mount,Report)||!SetFit(MoveTemp(Fit)))return false;
    Report=TEXT("已穿戴    /    ")+Label(Item.Kind);
    return true;
}

bool FFogEquipment::WearTile(const FFogTile& Item,int Mount,FString& Report)
{
    using namespace FogStore;
    if(!FMath::IsWithin(Mount,0,WearSlots)||!IsWearable(Item.Kind)||SlotOf(Item.Kind)!=FamilySlot(Mount))return false;
    const int NewRank=GradeOf(Item.Kind);
    if(Mount==Rig&&!CanWearRig(NewRank))
    {Report=TEXT("快取空间不足，请先取下备用弹匣或弹药。");return false;}
    if(Mount==Rig&&Rank[Rig]!=NewRank)PocketCells.Reset();
    if(Mount==Primary){MainShell=AutoLoad;MainLayers=0;}
    if(Mount==OtherPrimary){ReserveShell=AutoLoad;ReserveLayers=0;}
    Rank[Mount]=NewRank;
    Details[Mount]=Item.State;
    if(!Rank[Primary]&&Rank[OtherPrimary])FlipPrimaries();
    return true;
}
