#pragma once

#include "RidgeController.h"
#include "FogStorage.h"

namespace FogText
{
    inline FString CareLabel(int K)
    {
        using namespace FogStore;
        switch(K)
        {
            case Patch:return TEXT("急救包");
            case CareRelief:return TEXT("止痛片");
            case CareTonic:return TEXT("强化剂");
            case CareFlush:return TEXT("清洁液");
        // Selected supplies retain the full catalogue name above the small tiles.
        case CareBrace:return TEXT("夹板");
        case CareGauze:return TEXT("敷带");
        case CareSeal:return TEXT("绷带");
        case CareAntibiotic:return TEXT("抗菌药");
        case CareRation:return TEXT("口粮");
        case CareSpirit:return TEXT("烈饮");
        case CareTobacco:return TEXT("烟盒");
            default:return Label(K);
        }
    }

    // Keep ingredient counts, decimal values and their units together.
    // Prefer an actual sentence boundary. Never discard the rest of the text.
    inline TPair<FString,FString> Rows(const ARidgeHUD& HUD,const FString& Text,float Width,float Size,EFogFace Face)
    {
        if(HUD.TypeWidth(Text,Size,Face)<=Width)return {Text,FString()};
        TPair<FString,FString> Best(Text,FString());
        double Cost=DBL_MAX;
        for(int Cut=1;Cut<Text.Len();++Cut)
        {
            const TCHAR Before=Text[Cut-1];
            const bool Gap=Before==' '&&Cut>=2&&Text[Cut-2]==' '&&Text[Cut]!=' ';
            if(Before!=TEXT('。')&&Before!=TEXT('，')&&!Gap)continue;
            auto First=Text.Left(Cut).TrimEnd();
            auto Second=Text.Mid(Cut).TrimStart();
            if(First.IsEmpty()||Second.IsEmpty())continue;
            const double Longest=FMath::Max(HUD.TypeWidth(First,Size,Face),HUD.TypeWidth(Second,Size,Face));
            const double Score=Longest+(Longest>Width?Width:Before==TEXT('，')?Width*.12:0.);
            if(Score<Cost){Cost=Score;Best={MoveTemp(First),MoveTemp(Second)};}
        }
        return Best;
    }

    inline void Note(ARidgeHUD& HUD,const FString& Text,float X,float Mid,float Width,float Size,FLinearColor Ink,EFogFace Face)
    {
        const auto Parts=Rows(HUD,Text,Width,Size,Face);
        const float Half=Parts.Value.IsEmpty()?0.f:(Size+3)*.5f;
        HUD.Type(Parts.Key,X,Mid-Half,Width,Size,Ink,Face);
        if(Half>0.f)HUD.Type(Parts.Value,X,Mid+Half,Width,Size,Ink,Face);
    }
}
