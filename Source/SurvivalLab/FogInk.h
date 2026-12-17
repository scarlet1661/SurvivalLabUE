#pragma once
#include "RidgeController.h"
#include "FogStyle.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"

namespace FogInk
{
    // Screen-space strips with a one-pixel fringe. Batch the pulse and symbols
    // together to keep narrow angled strokes smooth below native 1080p.
    struct FFieldInk
    {
        ARidgeHUD& Hud;
        UCanvas& Out;
        TArray<FCanvasUVTri> Faces;
        FFieldInk(ARidgeHUD& In,UCanvas& Canvas):Hud(In),Out(Canvas){Faces.Reserve(1100);}
        void Quad(FVector2D A,FVector2D B,FVector2D C,FVector2D D,FLinearColor From,FLinearColor To)
        {
            FCanvasUVTri F{},G{};
            F.V0_Pos=G.V0_Pos=A;F.V1_Pos=B;F.V2_Pos=G.V1_Pos=C;G.V2_Pos=D;
            F.V0_Color=G.V0_Color=F.V1_Color=From;F.V2_Color=G.V1_Color=G.V2_Color=To;
            Faces.Add(F);Faces.Add(G);
        }
        void Line(double X,double Y,double XX,double YY,FLinearColor Tone,float Weight=1.4f)
        {
            const FVector2D Start=FVector2D(Hud.Left+X*Hud.Scale,Hud.Top+Y*Hud.Scale);
            const FVector2D End=FVector2D(Hud.Left+XX*Hud.Scale,Hud.Top+YY*Hud.Scale);
            const FVector2D Dir=(End-Start).GetSafeNormal(),Perp(-Dir.Y,Dir.X);
            const auto Core=Perp*FMath::Max(.08,Weight*Hud.Scale*.5-.41),Soft=Core+Perp*.91;
            const auto Edge=FogStyle::Opacity(Tone,0.f);
            Quad(Start-Core,End-Core,End+Core,Start+Core,Tone,Tone);
            Quad(Start+Core,End+Core,End+Soft,Start+Soft,Tone,Edge);
            Quad(Start-Soft,End-Soft,End-Core,Start-Core,Edge,Tone);
        }
        void Render()
        {
            if(!Faces.Num()||!GWhiteTexture)return;
            FCanvasTriangleItem Draw(Faces,GWhiteTexture);
            Draw.BlendMode=SE_BLEND_Translucent;
            Out.DrawItem(Draw);
        }
    };
}
