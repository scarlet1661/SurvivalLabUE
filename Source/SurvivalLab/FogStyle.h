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
    inline const FLinearColor Ivory(.926f,.906f,.848f),Ash(.41f,.496f,.494f),Rule(.064f,.109f,.115f),
        Carbon(.004f,.0105f,.014f,.985f),Shade(.010f,.024f,.030f,.97f),Veil(.0016f,.0044f,.006f,.79f),
        Paper(.654f,.737f,.716f),Brass(.915f,.553f,.184f),Warm(.963f,.687f,.344f),Moss(.225f,.728f,.578f),
        Steel(.299f,.59f,.745f),RareTint(.802f,.355f,.159f),Dark(.003f,.007f,.009f),Alert(.978f,.248f,.139f),
        Faint(.244f,.347f,.357f,.36f),TabFill(.042f,.115f,.124f,.975f),SelectedInk(.136f,.084f,.038f,.986f),
        Ghost(.004f,.0105f,.014f,0.f),FogBlack(.0025f,.0056f,.008f,.998f),SteelPlate(.018f,.048f,.058f,.98f);
    // Seawater for information, amber for a committed selection or action.
    inline const FLinearColor SeaGlass(.176f,.646f,.588f),SeaInk(.009f,.033f,.039f),ChannelBlue(.015f,.095f,.099f);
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
        static const TCHAR* Texts[]={TEXT("附近物资"),TEXT("就近撤离"),TEXT("北线中继"),TEXT("南线联运"),TEXT("回声档案"),TEXT("到站补给"),TEXT("行动委托"),TEXT("复线行动")};
        return Texts[FMath::Clamp(I,0,7)];
    }
}
