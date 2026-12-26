#include "FogLanding.h"
#include "RidgeController.h"
#include "FogGridLayers.h"

void FFogLanding::Next(double Time,bool Reduced,bool PageChanged)
{
    ++Frame;Now=Time;bReduced=Reduced;VisibleMarks=0;
    if(PageChanged)for(auto& Z:Zones){Z.Frame=0;Z.Marks.Reset();}
}

void FFogLanding::Observe(EArea Area,const FFogGrid& Grid,int32 Context,bool Reveal)
{
    auto& Z=Zones[Area];
    if(Z.Frame==Frame)return;
    const bool Same=Z.Frame!=0&&Z.Frame+1==Frame&&Z.Context==Context;
    Z.Frame=Frame;Z.Context=Context;
    if(!Same||Reveal||Now-Z.At>=.62)Z.Marks.Reset();
    if(Same&&Z.Previous==Grid.Tiles)return;
    Z.Marks.Reset();
    if(Same&&!Reveal)
    {
        // Compare actual committed cells, not cursor/drop predictions. A search
        // discovery is indicated separately and scrolling changes no cells.
        for(const auto& Item:Grid.Tiles)
        {
            if(Z.Previous.Contains(Item))continue;
            // Sorting a full inventory must not light up the whole board.
            if(Z.Marks.Num()==4){Z.Marks.Reset();break;}
            Z.Marks.Add(Item);
        }
        if(!Z.Marks.IsEmpty())Z.At=Now;
    }
    Z.Previous=Grid.Tiles;
}

float FFogLanding::Strength(EArea Area,const FFogTile& Item)const
{
    const auto& Z=Zones[Area];
    const float Age=float(Now-Z.At);
    if(Z.Frame!=Frame||Age<0.f||Age>=.62f||!Z.Marks.Contains(Item))return 0.f;
    return bReduced?1.f:1.f-FMath::SmoothStep(.18f,.62f,Age);
}

void ARidgeHUD::DrawArrivalMark(FFogLanding::EArea Area,const FFogTile& Item,float X,float Y,float W,float H)
{
    using namespace FogStyle;
    const float Strength=ItemSignals.Strength(Area,Item);
    if(Strength<=0.f||W<9.f||H<9.f)return;
    ++ItemSignals.VisibleMarks;
    FogSheet::FScope MarkLayer(Canvas,FogSheet::Reveal);
    const float D=ItemSignals.bReduced?0.f:3.f*(1.f-Strength);
    const auto Edge=Opacity(SeaGlass,Strength);
    const float Arm=FMath::Min(14.f,FMath::Min(W,H)*.40f);
    if(!ItemSignals.bReduced)Panel(X+1,Y+1,W-2,H-2,Opacity(Moss,.12f*Strength));
    // Inset corners stay inside the item. Never cover quantities at lower right.
    for(int I:{0,1})
    {
        Panel(I?X+W-Arm-D:X+D,Y+D,Arm,2.f,Edge);
        Panel(I?X+W-2-D:X+D,Y+D,2.f,Arm,Edge);
    }
    Panel(X+D,Y+H-2-D,Arm,2.f,Edge);
    Panel(X+D,Y+H-Arm-D,2.f,Arm,Edge);
}

void ARidgeHUD::ActionTrack(float X,float Y,float W,float H,float Progress,FLinearColor InkColor)
{
    using namespace FogStyle;
    const float Done=FMath::Clamp(Progress,0.f,1.f);
    Meter(X,Y,W,H,Done,InkColor);
    if(ItemSignals.bReduced)return;
    // Emphasise the live leading edge, without animating or predicting time.
    const float Kick=1.f-FMath::SmoothStep(0.f,.21f,Done);
    const float Tip=3.f+Kick*6.f;
    Panel(X+(W-Tip)*Done,Y-1,Tip,H+2,Ivory);
}
