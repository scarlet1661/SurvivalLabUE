#pragma once
#include "RidgeController.h"
#include "FogStyle.h"
#include "FogDistrict.h"

// A solid pointer is the player. A diamond connects spaces. Only the
// open-bottom arch ends a raid. Outline, cross and timer survive grayscale.
namespace FogMarks
{
    inline bool Below(int Map,const FVector& P)
    {
        return Map==Fog::Hall&&Fog::FStreet::InWell(P)&&P.Z< -140.;
    }

    inline void Passage(ARidgeHUD& H,FVector2D P,bool Closed,bool Full,bool West=false)
    {
        using namespace FogStyle;
        const float R=Full?16:6,D=Full?5:2;
        H.Plate(P.X-R,P.Y-R,R*2,R*2,Carbon,R);
        const auto C=Closed?Paper:Warm;
        for(int SX:{-1,1})for(int SY:{-1,1})
            H.Ink(P.X+R*SX,P.Y,P.X,P.Y+R*SY,C,Full?2.5f:1.5f);
        for(int S:{-1,1})
        {
            if(Closed)H.Ink(P.X-D,P.Y-D*S,P.X+D,P.Y+D*S,C,Full?2.2f:1.4f);
            else
            {
                const float Tip=West?-D*.6f:D*.6f;
                H.Ink(P.X-Tip,P.Y-D*S,P.X+Tip,P.Y,C,Full?2.2f:1.4f);
            }
        }
    }

    inline void Exit(ARidgeHUD& H,FVector2D P,const TCHAR* Code,FLinearColor C,bool Closed,bool Waiting,bool Full)
    {
        using namespace FogStyle;
        const float R=Full?14:4,Thick=Full?3.f:1.7f;
        H.Panel(P.X-R-3,P.Y-R-3,R*2+6,R*2+6,Dark);
        if(!Closed)H.Panel(P.X-R,P.Y-R,R*2,R*2,C);
        H.Ink(P.X-R,P.Y-R,P.X+R,P.Y-R,C,Thick);
        for(int S:{-1,1})H.Ink(P.X+S*R,P.Y-R,P.X+S*R,P.Y+R,C,Thick);
        H.Panel(P.X-R+Thick,P.Y+R*.51f,2*(R-Thick),R*.52f,Dark);
        if(Full)H.Type(Code,P.X-R,P.Y-3,R*2,16,Closed?Ivory:Dark,Heavy,.5f);
        if(Closed)
        {
            H.Ink(P.X-R*.5f,P.Y+R*.5f,P.X+R*.5f,P.Y+R,C,Thick);
            H.Ink(P.X-R*.5f,P.Y+R,P.X+R*.5f,P.Y+R*.5f,C,Thick);
        }
        if(Waiting&&Full)H.Glyph(Icon::Clock,P.X+R-4,P.Y-R-8,17,Ivory);
    }

    inline void Legend(ARidgeHUD& H,float X,float Y,bool Street)
    {
        using namespace FogStyle;
        H.ChartArrow({X+12,Y},-90,true,false);
        H.Type(TEXT("当前位置"),X+33,Y,91,16,Ivory,Heavy);
        Passage(H,{X+145,Y},false,true);
        H.Type(TEXT("通道"),X+171,Y,61,16,Paper);
        Exit(H,{X+245,Y},Street?TEXT("A"):TEXT("01"),Moss,false,false,true);
        H.Type(TEXT("撤离"),X+269,Y,57,16,Paper);
        Passage(H,{X+342,Y},true,true);
        H.Type(TEXT("未通"),X+365,Y,54,16,Paper);
        Exit(H,{X+439,Y},Street?TEXT("B"):TEXT("03"),Paper,true,false,true);
        H.Type(TEXT("未开放"),X+463,Y,77,16,Paper);
    }
}
