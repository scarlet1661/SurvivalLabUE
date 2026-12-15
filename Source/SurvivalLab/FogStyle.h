#pragma once
#include "CoreMinimal.h"

namespace FogStyle
{
    // Weathered paper, graphite, field green, brass. Red is reserved for loss or interruption.
    inline const FLinearColor Ivory(.89f,.86f,.76f),Ash(.526f,.531f,.489f),Rule(.144f,.155f,.131f),
        Carbon(.0085f,.0105f,.009f,.975f),Shade(.023f,.0265f,.023f,.93f),Veil(.004f,.005f,.004f,.64f),
        Paper(.74f,.694f,.55f),Brass(.865f,.536f,.178f),Warm(.969f,.706f,.37f),Moss(.49f,.685f,.367f),
        Steel(.40f,.54f,.61f),RareTint(.9f,.647f,.4f),Dark(.007f,.009f,.008f),Alert(.96f,.227f,.123f),
        Faint(.16f,.164f,.142f,.52f),TabFill(.103f,.102f,.073f,.92f),SelectedInk(.32f,.251f,.12f,.68f);
    inline FString Format(int32 Q){return FString::FormatAsNumber(Q);}
    inline FString Credit(int32 Q){return Format(Q)+TEXT(" CR");}
    inline FString Loadout(int32 I){return I==0?TEXT("轻装巡查"):I==1?TEXT("修复支援"):TEXT("护盾套装");}
    inline FString Track(int32 I)
    {
        static const TCHAR* Texts[]={TEXT("附近物资"),TEXT("就近撤离"),TEXT("北线中继"),TEXT("南线联运"),TEXT("回声档案"),TEXT("到站补给"),TEXT("当前委托")};
        return Texts[FMath::Clamp(I,0,6)];
    }
}
