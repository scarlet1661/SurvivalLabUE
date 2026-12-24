#pragma once

#include "RidgeController.h"
#include "FogStyle.h"
#include "FogFitNote.h"

namespace FogDrop
{
    // The footprint keeps physical coordinates. Explain the effect beside
    // the pointer, including on the bottom or right edge of the viewport.
    inline void Hint(ARidgeHUD& H,FVector2D P,bool Allowed,const FString& Action,const FString& Detail={})
    {
        using namespace FogStyle;
        const auto Color=Allowed?Moss:Alert;
        const float W=290.f,B=Detail.IsEmpty()?34.f:55.f;
        const float X=FMath::Clamp(float(P.X)-W*.5f,8.f,H.Width-W-8.f);
        const float Y=P.Y>B+42?float(P.Y)-B-31:float(P.Y)+32;
        H.Panel(X,Y,W,B,Carbon);H.Panel(X,Y,3,B,Color);
        H.Type(Action,X+13,Y+17,W-23,16,Color,Heavy);
        if(!Detail.IsEmpty())H.Type(Detail,X+13,Y+39,W-23,15,Paper,Body);
    }

    inline FString Route(int Old,const TCHAR* Where)
    {
        if(Old<0)return TEXT("空位    ·    松开装入");
        return FString::Printf(TEXT("换下 %s  →  %s"),*FogStore::Label(Old),Where);
    }

    inline void Tile(ARidgeHUD& H,FVector2D P,const FFogGrid& Grid,const FFogTile& Piece,int Skip,
        bool Fits,const TCHAR* Place,const FString& Reason={})
    {
        if(Fits)
        {
            Hint(H,P,true,FString::Printf(TEXT("放入%s    ·    第 %d 行 %d 列"),Place,
                Piece.Cell/Grid.Width+1,Piece.Cell%Grid.Width+1));
            return;
        }
        FString Why=Reason;
        if(Why.IsEmpty())
        {
            if(Piece.Cell<0||!FFogGrid(Grid.Width,Grid.Capacity).Fits(Piece))Why=TEXT("超出边界");
            else if(Skip>=0)Why=TEXT("格位已占用");
            else Why=FogFitNote::Space(Grid,Piece);
        }
        Hint(H,P,false,FString(Place)+TEXT("    ·    ")+Why,TEXT("松开不移动"));
    }

    inline void Target(ARidgeHUD& H,const ARidgeHUD::FHotspot& B,bool Allow)
    {
        using namespace FogStyle;
        const auto Ink=Allow?Moss:Alert;
        const auto P=B.P,S=B.Size;
        H.Panel(P.X,P.Y,S.X,S.Y,Opacity(Ink,.14f));
        H.Panel(P.X,P.Y,S.X,2,Ink);H.Panel(P.X,P.Y+S.Y-2,S.X,2,Ink);
        H.Panel(P.X,P.Y,2,S.Y,Ink);H.Panel(P.X+S.X-2,P.Y,2,S.Y,Ink);
    }

    inline FString Action(const FString& Dest,int New,int Previous)
    {
        return FString::Printf(TEXT("%s    ·    %s%s"),*Dest,Previous<0?TEXT("装入 "):TEXT("替换为 "),*FogStore::Label(New));
    }
}
