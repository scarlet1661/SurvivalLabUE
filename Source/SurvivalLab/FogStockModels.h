#pragma once
#include "CoreMinimal.h"

class UStaticMeshComponent;
class UMaterialInterface;
namespace Dispatch
{
    FString ExhibitPath(const TCHAR* Key);
    UMaterialInterface* StockMask();
    void StyleLayers(UStaticMeshComponent* Parent,int Code,TArray<TObjectPtr<UStaticMeshComponent>>& Layers,bool Exhibit);
    inline constexpr int32 Side=14;
    inline constexpr const TCHAR* Names[]={
        TEXT("WaxedFlax"), TEXT("PostSeal"), TEXT("DryCell"), TEXT("PrismCell"),
        TEXT("WindMeter"), TEXT("Porcelain"), TEXT("DawnQuartz"), TEXT("NorthRecorder"),
        TEXT("WebPouch"), TEXT("WaveProbe"), TEXT("FieldLiner"), TEXT("Coupler"),
        TEXT("RoadPack1"), TEXT("LineLink"), TEXT("NorthCase"), TEXT("PostPack"),
        TEXT("PatrolVest1"), TEXT("Rig1"), TEXT("Helmet1"), TEXT("EarSet1"), TEXT("Mask1"),
        TEXT("Vault1"), TEXT("Magazine"), TEXT("AmmoCarton"), TEXT("WaterBag"), TEXT("AidRoll"),
        TEXT("HillShade"),TEXT("RoadPack2"),TEXT("PatrolVest2"),TEXT("Rig2"),TEXT("Helmet2"),
        TEXT("EarSet2"),TEXT("Mask2"),TEXT("Vault2"),
        TEXT("TideStone"),TEXT("RoadPack3"),TEXT("PatrolVest3"),TEXT("Rig3"),TEXT("Helmet3"),
        TEXT("EarSet3"),TEXT("Mask3"),TEXT("Vault3"),TEXT("FieldLoan"),
        TEXT("WatchFabric"),TEXT("WatchBuckles"),TEXT("WatchRegulator"),TEXT("WatchOptics"),
        TEXT("WatchRack"),TEXT("WatchLoom"),
        TEXT("ShorePlate1"),TEXT("ShorePlate2"),TEXT("ShorePlate3"),
        TEXT("LineLinkFog"),TEXT("HillShadeFog"),TEXT("TideStoneFog"),
        TEXT("LineLinkEcho"),TEXT("HillShadeEcho"),TEXT("TideStoneEcho"),
        TEXT("MagazineBlue"),TEXT("AmmoCartonBlue"),TEXT("MagazineRed"),TEXT("AmmoCartonRed"),
        TEXT("VisorOpen"),TEXT("VisorWindow"),TEXT("VisorFar"),
        TEXT("LineLinkWindow"),TEXT("HillShadeWindow"),TEXT("TideStoneWindow"),
        TEXT("LineLinkWindowFog"),TEXT("HillShadeWindowFog"),TEXT("TideStoneWindowFog"),
        TEXT("LineLinkWindowEcho"),TEXT("HillShadeWindowEcho"),TEXT("TideStoneWindowEcho"),
        TEXT("LineLinkFar"),TEXT("HillShadeFar"),TEXT("TideStoneFar"),
        TEXT("LineLinkFarFog"),TEXT("HillShadeFarFog"),TEXT("TideStoneFarFog"),
        TEXT("LineLinkFarEcho"),TEXT("HillShadeFarEcho"),TEXT("TideStoneFarEcho"),
        TEXT("SailTail"),TEXT("BayTail"),TEXT("RopePalm"),TEXT("DeckPalm"),
        TEXT("GullGuard"),TEXT("WheelGuard"),TEXT("MistTrim"),TEXT("EchoTrim"),
        TEXT("LongCase"),TEXT("LongCaseBlue"),TEXT("LongCaseRed"),
        TEXT("BellShort"),TEXT("PierShort"),
        TEXT("SplintRoll"),TEXT("Gauze"),TEXT("StopCase"),TEXT("Lozenge"),TEXT("SeaRation"),TEXT("PaperPack"),TEXT("Spirits"),TEXT("VialSet"),TEXT("Ampoule"),TEXT("WashFlask"),TEXT("NavyFlask"),TEXT("FoldKit"),
        TEXT("WakeCast"),TEXT("WhiteCast"),
        TEXT("GaleL"),TEXT("GaleLWindow"),TEXT("GaleLFar"),
        TEXT("GaleH"),TEXT("GaleHWindow"),TEXT("GaleHFar"),TEXT("GaleCase")
    };
    inline constexpr int32 SourceCells=UE_ARRAY_COUNT(Names);
    inline constexpr int32 PrimaryCells[]={13,26,34,42,52,53,54,55,56,57,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,
        110,111,112,113,114,115};
    inline constexpr int32 RackCells=SourceCells+2*UE_ARRAY_COUNT(PrimaryCells);
    static_assert(RackCells<=Side*Side);
}
