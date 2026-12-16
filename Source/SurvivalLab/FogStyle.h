#pragma once
#include "CoreMinimal.h"

namespace FogStyle
{
    // Cream lettering on ink, amber for delivery and jade for safe travel.
    inline const FLinearColor Ivory(.93f,.905f,.818f),Ash(.506f,.56f,.523f),Rule(.121f,.15f,.145f),
        Carbon(.0055f,.0095f,.011f,.98f),Shade(.015f,.024f,.026f,.94f),Veil(.002f,.005f,.007f,.73f),
        Paper(.694f,.726f,.673f),Brass(.993f,.47f,.105f),Warm(1.f,.627f,.244f),Moss(.414f,.833f,.586f),
        Steel(.345f,.612f,.74f),RareTint(.877f,.577f,.322f),Dark(.006f,.009f,.009f),Alert(1.f,.191f,.103f),
        Faint(.16f,.199f,.179f,.49f),TabFill(.075f,.127f,.128f,.91f),SelectedInk(.092f,.048f,.018f,.98f);
    inline FString Format(int32 Q)
    {
        // Group the digits only. A leading '-' is not part of a thousands group.
        FString Digits=LexToString(Q);
        for(int I=Digits.Len()-3;I>(Q<0?1:0);I-=3)Digits.InsertAt(I,TCHAR(','));
        return Digits;
    }
    inline FString Credit(int32 Q){return Format(Q)+TEXT(" CR");}
    inline FString Loadout(int32 I){return I==0?TEXT("轻装巡查"):I==1?TEXT("修复支援"):TEXT("护盾套装");}
    inline FString Track(int32 I)
    {
        static const TCHAR* Texts[]={TEXT("附近物资"),TEXT("就近撤离"),TEXT("北线中继"),TEXT("南线联运"),TEXT("回声档案"),TEXT("到站补给"),TEXT("当前委托"),TEXT("复线接力")};
        return Texts[FMath::Clamp(I,0,7)];
    }
}
