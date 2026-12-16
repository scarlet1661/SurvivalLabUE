#pragma once
#include "CoreMinimal.h"

namespace Dispatch
{
    inline constexpr int32 Side=10;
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
        TEXT("LineLinkFarEcho"),TEXT("HillShadeFarEcho"),TEXT("TideStoneFarEcho")
    };
    static_assert(UE_ARRAY_COUNT(Names)<=Side*Side);
}
