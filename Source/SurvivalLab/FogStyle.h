#pragma once
#include "CoreMinimal.h"

// The UV order is shared with Tools/dispatch_marks.cjs.
enum class EFogGlyph : uint8
{
    Ridge, Crate, Kit, Map, Route, File, Bench, Wallet,
    Tune, Clock, People, Visitor, Gate, Train, Mail, Radio,
    Bag, Shield, Link, Bolt, Patch, Water, Scan, BoxLock,
    Pin, Choice, Check, Pause, Flag, Echo, Tower, Air,
    Sun, Cloud, Rain, Compass, Layers, Freight, Person, Award,
    Key, Weight, Music, Mouse, Close, Down, Up, Prev,
    Next, Target, Eye, Tide, Hill, Repair, Module, Alert,
    Return, Pulse, Grid, Battery, Training, Drop, Torch, Diamond
};
enum class EFogFace : uint8 { Text, Bold, Number, Watch };

namespace FogStyle
{
    using Icon=EFogGlyph;
    inline constexpr auto Body=EFogFace::Text, Heavy=EFogFace::Bold, Dial=EFogFace::Number;
    // Restrained metal, weathered fabric and paper. Critical states remain
    // legible without colour through shape, icon, text or a solid underline.
    inline const FLinearColor Ivory(.872f,.86f,.789f),Ash(.38f,.408f,.386f),Rule(.073f,.081f,.078f),
        Carbon(.006f,.008f,.008f,.985f),Shade(.014f,.018f,.018f,.975f),Veil(.004f,.0045f,.005f,.78f),
        Paper(.647f,.672f,.628f),Brass(.648f,.482f,.266f),Warm(.789f,.621f,.387f),Moss(.39f,.62f,.484f),
        Steel(.384f,.542f,.594f),RareTint(.71f,.391f,.236f),Dark(.004f,.006f,.005f),Alert(.875f,.267f,.166f),
        Faint(.281f,.315f,.298f,.39f),TabFill(.067f,.084f,.080f,.97f),SelectedInk(.089f,.073f,.047f,.98f),
        Ghost(.006f,.008f,.008f,0.f),FogBlack(.004f,.0055f,.0055f,.997f),SteelPlate(.031f,.039f,.038f,.979f);
    inline FLinearColor RoundTint(int32 Type)
    {
        return Type==2?FLinearColor(.895f,.132f,.069f):
            Type==1?FLinearColor(.079f,.40f,.88f):FLinearColor(.78f,.48f,.155f);
    }
    inline FLinearColor Opacity(FLinearColor C,float Alpha){C.A=FMath::Clamp(Alpha,0.f,1.f);return C;}
    inline FString Format(int32 Q)
    {
        // Group the digits only. A leading '-' is not part of a thousands group.
        FString Digits=LexToString(Q);
        for(int I=Digits.Len()-3;I>(Q<0?1:0);I-=3)Digits.InsertAt(I,TCHAR(','));
        return Digits;
    }
    inline FString Credit(int32 Q){return Format(Q)+TEXT(" CR");}
    inline FString Loadout(int32 I){return I==0?TEXT("基础补给"):I==1?TEXT("医疗支援"):TEXT("防护补给");}
    inline FString Track(int32 I)
    {
        static const TCHAR* Texts[]={TEXT("附近物资"),TEXT("就近撤离"),TEXT("北线中继"),TEXT("南线联运"),TEXT("回声档案"),TEXT("到站补给"),TEXT("当前委托"),TEXT("复线接力")};
        return Texts[FMath::Clamp(I,0,7)];
    }
}
