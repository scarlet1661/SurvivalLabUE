#include "RidgeController.h"
#include "FogStyle.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"

void ARidgeHUD::Wash(float X,float Y,float W,float H,FLinearColor A,FLinearColor B,bool Vertical)
{
    if(W<=0||H<=0||!Canvas||!GWhiteTexture)return;
    FCanvasUVTri Upper{},Lower{};
    const FVector2D TL(Left+X*Scale,Top+Y*Scale),BR=TL+FVector2D(W*Scale,H*Scale);
    const FVector2D BL(TL.X,BR.Y),TR(BR.X,TL.Y);
    Upper.V0_Pos=TL; Upper.V1_Pos=TR; Upper.V2_Pos=BR;
    Lower.V0_Pos=TL; Lower.V1_Pos=BR; Lower.V2_Pos=BL;
    Upper.V0_Color=Lower.V0_Color=A;Upper.V2_Color=Lower.V1_Color=B;
    Upper.V1_Color=Vertical?A:B;Lower.V2_Color=Vertical?B:A;
    FCanvasTriangleItem Fade(Upper,GWhiteTexture);
    Fade.TriangleList.Add(Lower);
    Fade.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Fade);
}

void ARidgeHUD::Mark(float X,float Y,float D,FLinearColor Tint)
{
    // Original folded ridge / outbound track insignia.
    const float U=D/40.f;
    auto Stroke=[&](float L,float T,float R,float B,float W)
    { Ink(X+L*U,Y+T*U,X+R*U,Y+B*U,Tint,U*W); };
    Stroke(1,30,14,6,4);Stroke(14,6,22,20,4);Stroke(9,32,29,8,4);
    Stroke(29,8,39,28,4);Stroke(18,32,39,32,4);
}

void ARidgeHUD::CargoIcon(int32 Id,float X,float Y,float D,FLinearColor C)
{
    const float U=D/32;
    auto Edge=[&](float A,float B,float P,float Q,float Z=1.85f)
    {Ink(X+A*U,Y+B*U,X+P*U,Y+Q*U,C,FMath::Max(1.15f,Z*U));};
    auto Frame=[&](float L,float T,float R,float B)
    { Edge(L,T,R,T);Edge(R,T,R,B);Edge(R,B,L,B);Edge(L,B,L,T); };
    auto Ring=[&](float A,float B,float R,float S)
    {
        for(int I=0;I<20;++I)
        {
            const float Arc=I*PI*.1f,Next=(I+1)*PI*.1f;
            Edge(A+R*FMath::Cos(Arc),B+S*FMath::Sin(Arc),A+R*FMath::Cos(Next),B+S*FMath::Sin(Next));
        }
    };
    switch(Id)
    {
        case 0:
            Ring(15,6,10,3);Edge(7,9,7,25);Edge(23,9,23,25);
            for(int I=0;I<4;++I)Edge(7,11+I*4,23,14+I*4,1.25f);
            Edge(4,25,7,28);Edge(7,28,23,28);Edge(23,28,26,25);break;
        case 1:
            Frame(5,3,27,29);Ring(16,13,6,6);Edge(8,21,24,21);Edge(11,25,21,25);break;
        case 2:
            Frame(6,7,26,28);Edge(8,4,13,4,3);Edge(19,4,24,4,3);
            Edge(11,16,17,16);Edge(14,13,14,19);Edge(20,16,24,16);break;
        case 3:
            Ring(15,16,12,12);Ring(15,16,8,8);Edge(11,15,14,11);Edge(13,17,17,12);break;
        case 4:
            Frame(4,4,28,28);Ring(16,15,8,8);Edge(16,15,21,11);Edge(13,25,19,25);break;
        case 5:
            Edge(2,16,6,16);Edge(26,16,30,16);
            for(int I=0;I<5;++I)Ring(8+I*4,16,3,9);break;
        case 6:
            Edge(6,11,13,3);Edge(13,3,25,10);Edge(25,10,22,25);
            Edge(22,25,11,29);Edge(11,29,6,11);Edge(13,3,11,29);Edge(6,11,25,10);Edge(11,11,22,25);break;
        default:
            Frame(2,8,30,26);Edge(2,15,30,15);Edge(10,5,22,5,3);Frame(6,13,10,18);Frame(22,13,26,18);break;
    }
}
void ARidgeHUD::SelectRow(float X,float Y,float W,float H,int32 Item,int32 ChoiceIndex)
{
    using namespace FogStyle;
    const bool Hover=CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<X+W&&CursorPos.Y<Y+H;
    const bool Current=Item==ChoiceIndex;
    if(Hover||Current)
    {
        Wash(X,Y,W,H,Current?SelectedInk:TabFill,Shade);
        Panel(X,Y,3,H,Current?Brass:Paper);
    }
    Ink(X,Y+H,X+W,Y+H,Faint);
    Buttons.Add({{X,Y},{W,H},EKeys::F9,Item});
}
void ARidgeHUD::ActionButton(float X,float Y,float W,float H,const FString& Text,FKey Key)
{
    using namespace FogStyle;
    const bool Hover=CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<=X+W&&CursorPos.Y<=Y+H;
    Panel(X,Y,W,H,Hover?Warm:Brass);
    Label(Text,X+19,Y+(H-24)*.5f,22,Dark);
    const float A=X+W-29,B=Y+H*.5f;
    Ink(A-15,B,A+6,B,Dark,2); Ink(A-1,B-7,A+6,B,Dark,2);Ink(A-1,B+7,A+6,B,Dark,2);
    Buttons.Add({{X,Y},{W,H},Key});
}
void ARidgeHUD::PaperWindow(float X,float Y,float W,float H,const FString& Name,const FString& Code)
{
    using namespace FogStyle;
    Panel(0,0,Width,Height,Veil);
    Panel(X,Y,W,H,Carbon);
    Mark(X+28,Y+22,35,Brass);
    Label(Name,X+84,Y+19,35,Ivory);
    Label(Code,X+380,Y+32,16,Ash);
    Ink(X+26,Y+79,X+W-26,Y+79,Rule);
}
