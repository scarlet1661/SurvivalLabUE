#include "FogBulletin.h"
#include "FogShore.h"
#include "RidgeController.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"

namespace
{
    using C=FLinearColor;
    using P=FVector2D;
    C Fade(C Color,float A){Color.A=FMath::Clamp(A,0.f,1.f);return Color;}
    C Tone(uint32 Rgb,float A=1.f)
    {
        return Fade(C::FromSRGBColor(FColor(uint8(Rgb>>16),uint8(Rgb>>8),uint8(Rgb))),A);
    }
    // Paint the harbor in one batch. The broadcast is a flat animated print,
    // unaffected by the level's exposure or by a missing video decoder.
    struct FPress
    {
        TArray<FCanvasUVTri> Paper;
        FVector2D Start;
        float Pixel;
        FPress(FVector2D InStart,float InPixel):Start(InStart),Pixel(InPixel){Paper.Reserve(7600);}
        void Tri(P A,P B,P D,C Color)
        {
            FCanvasUVTri& V=Paper.AddDefaulted_GetRef();
            V.V0_Pos=Start+A*Pixel;V.V1_Pos=Start+B*Pixel;V.V2_Pos=Start+D*Pixel;
            V.V0_Color=V.V1_Color=V.V2_Color=Color;
            V.V0_UV=V.V1_UV=V.V2_UV=P::ZeroVector;
        }
        void Quad(P A,P B,P D,P E,C Color){Tri(A,B,D,Color);Tri(A,D,E,Color);}
        void R(double X,double Y,double W,double H,C Color){Quad({X,Y},{X+W,Y},{X+W,Y+H},{X,Y+H},Color);}
        void L(double X,double Y,double A,double B,double Wide,C Color)
        {
            const P V=P(Y-B,A-X).GetSafeNormal()*(.5*Wide);
            Quad(P(X,Y)+V,P(A,B)+V,P(A,B)-V,P(X,Y)-V,Color);
        }
        void Disc(double X,double Y,double Radius,C Color,int Steps=24)
        {
            P At(X,Y),Last(X+Radius,Y);
            for(int J=1;J<=Steps;++J)
            {
                const float Arc=2*PI*J/Steps;
                P To=At+P(FMath::Cos(Arc),FMath::Sin(Arc))*Radius;
                Tri(At,Last,To,Color);Last=To;
            }
        }
        void Halo(double X,double Y,double Radius,C Color)
        {
            for(int J=6;J>0;--J)Disc(X,Y,Radius*J/6.,Fade(Color,.25f/J),14);
        }
        void Draw(UCanvas* Surface)
        {
            FCanvasTriangleItem Batch(Paper,GWhiteTexture);
            Batch.BlendMode=SE_BLEND_Translucent;
            Surface->DrawItem(Batch);
        }
    };

    void Coast(FPress& B,float T,bool Night)
    {
        const C Steel=Tone(Night?0x142332:0x495358),Black=Tone(Night?0x0a1623:0x24373b);
        const C Lamp=Tone(0xffcf77),Ice=Tone(0xcdede6);
        const float Pan=Night?-(T-23)*2.2f:-T*3.6f;
        FRandomStream Dice(1740);
        auto U=[&](){return Dice.FRand();};
        const double Sun=Night?1012.:952.+Pan;
        B.Halo(Sun,260,185,Fade(Night?Ice:Lamp,.3f));
        B.Disc(Sun,260,Night?32:82,Tone(Night?0x9fbfbf:0xffebbb),54);
        for(int I=0;I<44;++I)
        {
            const float X=U()*1590-160+Pan*1.5f;
            B.R(X,118+U()*220,30+U()*260,1+U()*7,Fade(Ice,.055f+U()*.12f));
        }
        for(int K=0;K<3;++K)
        {
            const C Ridge=Fade(Steel,.2f+.13f*K);
            P Last(-105,412);
            for(int I=0;I<84;++I)
            {
                const double X=-95+21*I+Pan*(K+1)*.38;
                const double Y=303+K*40+39*FMath::Sin(X*.009+K)+19*FMath::Sin(X*.021+K)+U()*14;
                B.Quad(Last,{X,Y},{X,475},{Last.X,475},Ridge);Last=P(X,Y);
            }
        }
        // Independent districts leave the grid in order, including the wake reflections.
        for(int I=0;I<66;++I)
        {
            const float X=I*24+Pan-40,H=25+80*U(),W=22+35*U(),Y=480-H;
            const int Bank=FMath::Clamp(int(X/215),0,5);
            const bool On=!Night||T<27.53f+.81f*Bank;
            const C Wall=FMath::Lerp(Steel,Black,U());
            B.R(X,Y,W,H,Wall);
            B.R(X+3,Y-4,6+9*U(),6,Wall);
            for(int A=0;A<4;++A)for(int J=0;J<7;++J)
            {
                const float Light=U();
                if(J*10+16<H&&A*8+8<W&&Light<.44f&&On)
                    B.R(X+4+A*8,Y+6+J*10,4,3,Fade((A+I)%3?Lamp:Ice,.4f+Light));
            }
        }
        for(int I=0;I<5;++I)
        {
            const float X=75+I*300+Pan;
            const float Y=280+46*U();
            const float S=I%2?1:-1;
            B.L(X-20,482,X,Y,9,Black);B.L(X+23,482,X,Y+68,8,Black);
            B.R(X-28,Y+39,52,23,Black);
            B.L(X-49*S,Y+84,X+155*S,Y-7,11,Black);
            B.L(X,Y,X+155*S,Y-7,2,Black);B.L(X,Y,X-49*S,Y+84,2,Black);
            B.L(X+144*S,Y,X+144*S,Y+65,1.2,Black);
            B.R(X+144*S-4,Y+65,8,7,Black);
            if(!Night||T<27.53f+I*.81f)
            {
                B.Halo(X,Y-3,14,Lamp);B.R(X-2,Y-5,4,4,Lamp);
                B.R(X-22,Y+44,14,5,Lamp);B.R(X-5,Y+44,5,5,Lamp);
            }
        }
        B.R(-100,467,1650,33,Black);
    }

    void Sea(FPress& B,float T,bool Night)
    {
        FRandomStream Dice(2240);
        auto U=[&](){return Dice.FRand();};
        const float Pan=Night?-(T-23)*2.2f:-T*3.6f;
        for(int I=0;I<860;++I)
        {
            float X=U()*1440-26,D=U(),Y=502+D*195;
            B.R(X+FMath::Sin(5*T+I)*(1+9*D),Y,U()*(16+52*D),.7f+D,Fade(Tone(0xd5f8f2),.01f+U()*(Night?.08f:.25f)));
        }
        for(int N=0;N<24;++N)
        {
            const int Bank=FMath::Clamp(int((N*60+Pan)/215),0,5);
            const bool On=!Night||T<27.53f+.81f*Bank;
            const float X=N*60+Pan,Depth=52+124*U();
            for(int K=0;K<24;++K)
            {
                const float D=K/24.f;
                const double A=X+(U()-.5f)*40*D+FMath::Sin(T*4+N+K)*(2+10*D);
                const float Glow=.18f+U()*.32f;
                if(On)B.R(A,500+Depth*D,6+D*17,2,Tone(N%3?0xffce84:0xecffea,Glow*(1-D)));
            }
        }
    }

    void Homebound(FPress& B,float T)
    {
        const double X=235+T*43.,Y=529+3*FMath::Sin(T*1.9);
        const C Navy=Tone(0x15282e),Blue=Tone(0x3a5054),Light=Tone(0xefe1bd),Glow=Tone(0xffbb55),Red=Tone(0xc85436);
        B.Quad({X,Y-29},{X+444,Y-43},{X+403,Y+6},{X+21,Y+6},Navy);
        B.Quad({X+4,Y-21},{X+438,Y-33},{X+433,Y-27},{X+9,Y-15},Red);
        B.R(X+27,Y-69,343,36,Blue);
        B.R(X+41,Y-73,320,28,Light);
        B.R(X+36,Y-78,332,7,Navy);
        B.R(X+97,Y-110,232,32,Light);
        B.R(X+87,Y-115,254,6,Navy);
        B.Quad({X+243,Y-113},{X+243,Y-144},{X+318,Y-144},{X+314,Y-114},Blue);
        B.R(X+236,Y-150,91,7,Navy);
        B.R(X+114,Y-171,28,56,Red);B.R(X+114,Y-171,28,12,Navy);
        B.R(X+114,Y-143,28,6,Light);
        for(int I=0;I<19;++I)
        {
            B.R(X+47+I*16,Y-67,11,13,Navy);
            if(I%5!=0)B.R(X+48+I*16,Y-66,8,9,Glow);
            if(I<13)B.R(X+109+I*16,Y-105,10,16,Navy);
            if(I<5)B.R(X+249+I*13,Y-137,9,14,Glow);
        }
        B.R(X+185,Y-235,4,123,Navy);
        B.R(X+159,Y-204,61,4,Navy);
        B.L(X+187,Y-231,X+47,Y-77,1.7,Navy);B.L(X+187,Y-231,X+395,Y-41,1.3,Navy);
        B.L(X+185,Y-201,X+236,Y-149,2,Navy);
        B.Halo(X+187,Y-236,19,Glow);B.Disc(X+187,Y-236,3,Light);
        for(int I=0;I<13;++I)
        {
            double A=X+198+I*15,F=Y-221+I*13.7;
            B.Tri({A,F},{A+11,F+10},{A-2+FMath::Sin(T*4-I)*3,F+17},I%2?Red:Light);
        }
        for(int I=0;I<58;++I)
        {
            const double D=FMath::Fmod(T*.28+I/58.,1.);
            B.R(X+34-D*338,Y+2+D*(I%7)*5,13+30*D,2,Fade(Light,.52f*(1-D)));
            B.R(X+404-D*112,Y+6+D*(I%7)*5,10+17*D,1.4,Fade(Light,.58f*(1-D)));
            B.R(X+I*7+FMath::Sin(T*4+I)*8,Y+13+(I%11)*3,20,3,Fade(Navy,.5f));
        }
        // The first lamp is passed between the pilot boat and the returning crew.
        const double Shift=FMath::SmoothStep(4.3f,7.f,T);
        const double AX=X+405-Shift*56,AY=Y-88-Shift*10-13*FMath::Sin(PI*Shift);
        for(int I=0;I<2;++I)
        {
            double XX=X+(I?363:407);
            B.Disc(XX,Y-86,6,Navy,12);B.R(XX-6,Y-81,12,40,Navy);
            B.L(XX,Y-77,XX+(I?15-29*Shift:-2-16*FMath::Sin(PI*Shift)),Y-(I?75+23*Shift:88-24*Shift),5,Navy);
        }
        B.L(AX,AY,AX+2*FMath::Sin(3*T),AY+8,2,Navy);
        B.Halo(AX,AY+14,39,Glow);B.Disc(AX,AY+14,7,Glow);B.Disc(AX,AY+14,4,Light);
    }
}

void ARidgeHUD::DrawNews(ARidgeController* PC)
{
    using namespace FogStyle;
    if(!DispatchFont)SetupArtwork();
    const float T=PC->NewsAt;
    const bool Night=T>=22.65f;
    const bool Record=T>=12.97f&&!Night;
    const bool Static=T>=11.56f&&T<12.97f;
    const C Milk=Tone(0xfff6e4),InkBlue=Tone(0x1b333b),Coral=Tone(0xe66240),Gold=Tone(0xfbb760);
    Panel(0,0,Width,Height,Tone(0x080e14));
    TGuardValue<float> CX(Left,(Width-1366)*Scale*.5f),CY(Top,(Height-768)*Scale*.5f);
    if(Record)
    {
        Wash(0,69,1366,570,Tone(0x273d41),Tone(0x0f191e),true);
        for(int I=0;I<37;++I)Panel(I*40,70,1,574,Fade(Paper,.042f));
        for(int I=0;I<15;++I)Panel(0,74+I*40,1366,1,Fade(Paper,.045f));
        const float Reveal=FMath::SmoothStep(16.38f,17.64f,T);
        for(int I=0;I<2;++I)
        {
            if(I&&!Reveal)continue;
            float X=439+(I?263:-263)*Reveal;
            float Y=168+(I?14:-12)+86*(1-FMath::SmoothStep(13.f+I*3.38f,14.f+I*3.64f,T));
            Panel(X+11,Y+13,478,336,Fade(Dark,.5f));
            Panel(X-3,Y+4,481,336,Tone(0x948970));
            Panel(X,Y,478,336,Tone(I?0xd9d3ba:0xf1e6ce));
            Type(I?TEXT("十七码头   /   引航簿"):TEXT("榆灯港   /   靠泊册"),X+34,Y+46,290,25,InkBlue,Heavy);
            Type(TEXT("47   /   17"),X+327,Y+47,112,18,InkBlue,Body,1);
            for(int J=0;J<6;++J)Panel(X+33,Y+79+J*38,408,J?1:3,Fade(InkBlue,J?.36f:1.f));
            for(int J=0;J<4;++J)Panel(X+56+J*110,Y+81,1,187,Fade(InkBlue,.24f));
            for(int J=0;J<4;++J)
            {
                Type(FString::FromInt(17+J),X+32,Y+98+J*38,20,15,InkBlue,Dial);
                if(J!=1)for(int K=0;K<10;++K)
                    Ink(X+67+K*12,Y+100+J*38,X+73+K*12,Y+94+J*38,Fade(InkBlue,.24f),2);
            }
            Panel(X+58,Y+118,380,36,Fade(Gold,.33f));
            Type(TEXT("渡轮 17"),X+69,Y+136,95,22,InkBlue,Heavy);
            Type(TEXT("17 : 40"),X+184,Y+136,75,19,InkBlue,Dial);
            Type(TEXT("归帆节    /    当日复本"),X+34,Y+301,292,17,InkBlue);
            const float Since=T-(I?20.28f:18.f);
            if(Since>=0)
            {
                const C Stamp=I?Tone(0xa03321):Tone(0x135e5c);
                const float DY=Y+188-11*FMath::Exp(-Since*24);
                Panel(X+250,DY,180,60,Stamp);
                Panel(X+254,DY+4,172,52,Tone(I?0xd9d3ba:0xf1e6ce));
                Type(I?TEXT("仍在海上"):TEXT("已 进 港"),X+261,DY+30,158,28,Stamp,Heavy,.5f);
            }
        }
        Type(TEXT("总台调度中止"),0,557,1366,27,Milk,Heavy,.5f);
    }
    else if(Static)
    {
        FRandomStream Noise(int(T*22));
        for(int I=0;I<178;++I)
        {
            float A=Noise.FRand();
            Panel(0,69+I*3.2f,1366,3.f,Fade(Paper,.015f+A*(T<11.76f?.36f:.04f)));
            Panel(Noise.FRand()*1196,69+I*3.2f,170,1,Fade(Paper,.12f*A));
        }
    }
    else
    {
        Wash(0,69,1366,431,Tone(Night?0x14243c:0x527987),Tone(Night?0x627985:0xffb264),true);
        Wash(0,499,1366,163,Tone(Night?0x193443:0x9f9274),Tone(Night?0x080e18:0x203842),true);
        FPress Print({Left,Top},Scale);
        Coast(Print,T,Night);
        Sea(Print,T,Night);
        if(!Night)Homebound(Print,T);
        Print.Draw(Canvas);
        Wash(0,69,1366,180,Tone(0x0c151e,.68f),Ghost,true);
        Wash(0,512,1366,159,Ghost,Tone(0x080e14),true);
        if(T<5.1f)
        {
            float X=88+32*(1-FMath::SmoothStep(0.f,1.4f,T));
            Panel(X-20,196,5,91,Coral);
            Type(TEXT("归帆节"),X,222,410,58,Milk,Heavy);
            Type(TEXT("榆灯港     /     迎接首船"),X+2,275,410,24,Milk,Heavy);
        }
        if(Night&&T<33.35f)
        {
            Type(T<26.6f?TEXT("一年后"):TEXT("全湾停电"),82,240,550,58,Milk,Heavy);
            Type(T<26.6f?TEXT("雾季     /     榆灯港"):TEXT("各码头自行排班"),86,296,452,23,Milk,Heavy);
        }
        if(T>=23.4f&&T<27.48f)
        {
            Panel(899,504,396,62,Tone(0x0a111b,.9f));Panel(899,504,4,62,Gold);
            Type(TEXT("收到文件    /    引航   《0052》"),922,535,354,21,Milk,Heavy);
        }
        if(T>=33.35f)
        {
            const float Y=146+100*(1-FMath::SmoothStep(33.35f,34.6f,T));
            Panel(415,Y-90,4,90,InkBlue);Panel(940,Y-90,4,90,InkBlue);
            Panel(344,Y,676,318,Tone(0x475456));Panel(348,Y+4,668,310,Tone(0x101a1d));
            Type(TEXT("十七码头    /    末班船"),380,Y+46,602,28,Milk,Heavy,.5f);
            for(int J=0;J<4;++J)
            {
                float X=401+J*138+(J>1?28:0);
                Panel(X,Y+86,122,137,Tone(0x323936));
                int Value=T<34.85f+J*.16f?int(T*17+J)%10:(1740/(J==0?1000:J==1?100:J==2?10:1))%10;
                Type(FString::FromInt(Value),X,Y+154,122,112,Gold,Dial,.5f);
                Panel(X,Y+155,122,4,Tone(0x0b1113));
            }
            Type(TEXT(":"),646,Y+143,72,85,Gold,Dial,.5f);
            if(T>36.45f)Type(TEXT("它经常迟到，多等一会儿。"),383,Y+268,600,22,Fade(Milk,FMath::SmoothStep(36.45f,37.6f,T)),Body,.5f);
        }
    }

    if(T>9.58f&&T<12.97f)
    {
        Panel(73,500,346,61,Tone(0x131b23,.9f));Panel(73,500,6,61,Gold);
        Type(TEXT("下一首     /    《回家》"),98,530,310,24,Milk,Heavy);
    }
    Panel(0,0,1366,69,Tone(0x080e14));
    Panel(0,639,1366,129,Tone(0x080e14));
    Panel(44,29,10,10,Static?Ash:Coral);
    Type(Static?TEXT("信号中断"):Night?TEXT("汛声社    /    特别快讯"):Record?TEXT("汛声社    /    港务档案"):TEXT("汛声社    /    现场连线"),70,34,400,19,Milk,Heavy);
    Type(Night?TEXT("潮历四十八年    /    雾季"):TEXT("潮历四十七年    /    归帆节"),823,34,503,18,Paper,Body,1);
    for(const auto& Cue:FogBulletin::Script)
        if(T>=Cue.In&&T<Cue.Out)Type(Cue.Text,125,670,1116,26,Milk,Heavy,.5f);
    const float Dissolve=FMath::Max(1-FMath::SmoothStep(0.f,.48f,T),FMath::SmoothStep(39.75f,41.f,T));
    if(Dissolve>0)Panel(0,0,1366,704,Fade(Tone(0x080e14),Dissolve));
    Panel(45,704,1276,2,Rule);
    Panel(45,704,1276*T/FogBulletin::Length,2,Gold);
    Type(FString::Printf(TEXT("00:%02d    /    00:41"),int(T)),45,734,205,18,Paper,Dial);
    if(PC->bAway||PC->bNewsPaused)Type(TEXT("已暂停"),285,734,588,18,Gold,Heavy,.5f);
    Type(PC->bNewsPaused?TEXT("空格  继续"):TEXT("空格  暂停"),887,734,245,18,Paper,Body,1);
    Type(PC->bReplaying?TEXT("Esc   返回"):TEXT("Esc   跳过"),1140,734,180,18,Milk,Heavy,1);
    // Letterbox beyond 16:9 even as the ferry or mountain bands pan off-screen.
    if(Width>1366)
    {
        Panel(-Width,0,Width,768,Tone(0x080e14));Panel(1366,0,Width,768,Tone(0x080e14));
    }
}

// Both recorded visits use the same horizon and tide as the opening reel.
// Coordinates for buttons stay in the full cabin viewport, including on ultrawide.
void FFogShore::Draw(ARidgeHUD& H,UCanvas* Surface)const
{
    using namespace FogStyle;
    const float X=(H.Width-1366)*.5f,Y=(H.Height-768)*.5f;
    const bool Studio=Site==2;
    const auto NightInk=Tone(0x0c161b),Light=Tone(0xfff1d7),SeaGreen=Tone(0x9bd0c4),Honey=Tone(0xffc677);
    const auto Accent=Studio?SeaGreen:Honey;
    H.Panel(0,0,H.Width,H.Height,NightInk);
    H.Wash(X,Y+76,1366,424,Tone(Studio?0x14243c:0x527987),Tone(Studio?0x627985:0xffb264),true);
    H.Wash(X,Y+499,1366,155,Tone(Studio?0x193443:0x9f9274),NightInk,true);
    FPress B({X*H.Scale,Y*H.Scale},H.Scale);
    Coast(B,Time,Studio);
    Sea(B,Time,Studio);
    if(Studio)
    {
        // Window mullions and the tape deck in front of the port.
        for(int I=0;I<4;++I)B.R(20+I*445,60,19,530,NightInk);
        for(int I=0;I<6;++I)B.R(0,77+I*15,1366,7,Tone(0x081012,.84f));
        B.R(0,488,1366,12,Tone(0x213339));B.R(0,500,1366,90,NightInk);
        B.R(818,288,426,262,Tone(0x0c1319));B.R(830,301,402,250,Tone(0x33484d));
        B.R(842,314,378,147,Tone(0x192629));
        for(int I=0;I<2;++I)
        {
            const float U=935+191*I;
            B.Disc(U,387,66,Tone(0x758280),48);B.Disc(U,387,57,Tone(0xb4bcae),48);
            B.Disc(U,387,28,NightInk);B.Disc(U,387,10,SeaGreen);
            for(int J=0;J<3;++J)
            {
                float A=2*PI*J/3+Time*(1.6f+.19f*I);
                B.Disc(U+42*FMath::Cos(A),387+42*FMath::Sin(A),10,Tone(0x263336));
            }
        }
        B.R(842,475,378,34,NightInk);
        for(int I=0;I<35;++I)
        {
            const float VU=Complete()||bPaused?1.f:3.f+21.f*FMath::Abs(FMath::Sin(Time*3.7f+I*.3f)*FMath::Cos(I*1.83f));
            B.R(850+I*6,503-VU,4,VU,SeaGreen);
        }
    }
    else
    {
        Homebound(B,Time*.65f);
        B.R(0,81,1366,31,NightInk);B.R(0,112,1366,6,Tone(0x473e33));
        B.R(1168,112,31,435,NightInk);B.L(1040,111,1179,222,13,NightInk);
        B.R(946,119,5,60,NightInk);B.R(1080,119,5,60,NightInk);
        B.R(918,166,194,127,NightInk);B.R(925,173,180,113,Tone(0x21333b));
        B.R(925,173,180,6,Honey);
        for(int I=0;I<2;++I)
        {
            float U=106+I*216;
            B.R(U-23,456,46,133,NightInk);B.R(U-33,450,66,22,Tone(0x263535));
            B.R(U-33,448,66,4,Honey);
        }
        for(int I=0;I<26;++I)
        {
            const float D=I/26.f,E=(I+1)/26.f;
            B.L(106+216*D,476+116*D*(1-D),106+216*E,476+116*E*(1-E),6,Tone(0x644a31));
        }
    }
    B.Draw(Surface);
    if(!Studio)H.Type(TEXT("17"),X+926,Y+229,178,78,Honey,Heavy,.5f);
    else H.Type(FString::Printf(TEXT("00 : 00 : %02d"),int(Time)),X+1075,Y+491,135,17,SeaGreen,Heavy,.5f);
    H.Wash(X,Y+119,604,278,Tone(0x061213,.8f),Tone(0x061213,0));
    H.Wash(X,Y+456,1366,110,Tone(0x0c161b,0),NightInk,true);
    H.Panel(X,Y+555,1366,213,NightInk);
    H.Panel(X,Y,1366,82,NightInk);
    if(X>.1f){H.Panel(0,0,X,H.Height,NightInk);H.Panel(X+1366,0,X,H.Height,NightInk);}
    if(Y>.1f){H.Panel(0,0,H.Width,Y,NightInk);H.Panel(0,Y+768,H.Width,Y,NightInk);}
    H.Type(TEXT("泊灯号    /    安全访问"),X+44,Y+41,259,21,Light,Heavy);
    H.Box(X+320,Y+18,163,46,TEXT("1  十七码头"),EKeys::One,!Studio);
    H.Box(X+494,Y+18,163,46,TEXT("2  电视台"),EKeys::Two,Studio);
    H.Type(TEXT("无需出击    ·    不消耗物资"),X+776,Y+41,362,16,Ash,Body,1);
    H.Box(X+1160,Y+18,157,46,TEXT("Esc  返回甲板"),EKeys::Escape);
    H.Type(Studio?TEXT("电视台    /    晚班录音室"):TEXT("十七码头    /    候船室"),X+59,Y+223,485,18,Accent,Heavy);
    H.Type(Title(),X+57,Y+272,542,45,Light,Heavy);
    H.Type(bPersonal?TEXT("个人对话"):TEXT("公开记录"),X+59,Y+323,258,17,Light);
    H.Type(Line(),X+57,Y+578,1180,27,Light,Heavy);
    H.Type(FString::Printf(TEXT("%02d   /   04"),FMath::Min(4,1+int(Time/Sentence))),X+1201,Y+579,109,17,Accent,Heavy,1);
    for(int I=0;I<4;++I)
    {
        const float U=X+57+I*315;
        H.Panel(U,Y+617,308,3,Rule);
        H.Panel(U,Y+617,308*FMath::Clamp(Time/Sentence-I,0.f,1.f),3,Accent);
    }
    H.Box(X+57,Y+645,152,49,TEXT("3  公开记录"),EKeys::Three,!bPersonal);
    if(Open())H.Box(X+220,Y+645,172,49,Heard>=Site?TEXT("4  对话回放"):TEXT("4  个人对话"),EKeys::Four,bPersonal);
    else H.Type(Route?TEXT("先听完码头的个人对话"):TEXT("登记出身后开放个人对话"),X+231,Y+669,360,17,Ash);
    H.Box(X+967,Y+645,178,49,Complete()?TEXT("空格  重播"):bPaused?TEXT("空格  继续"):TEXT("空格  暂停"),EKeys::SpaceBar);
    H.Box(X+1156,Y+645,153,49,TEXT("R  从头播放"),EKeys::R);
    const TCHAR* Note=bFailed?TEXT("无法保存，原记录保留。请确认存档可写后重播。"):
        bReadOnly?TEXT("存档只读，本次到访不记进度。"):
        bPersonal&&Heard<Site?TEXT("听完自动记录进度。提前离开可从头再听。"):
        Heard==1?TEXT("码头对话已记录，按 2 去电视台找值班员。"):
        Heard==2?TEXT("两地对话已记录，随时可以回放。"):
        Open()?TEXT("按 4 与值班员交谈，沿个人线索继续。"):TEXT("公开记录可随时回放。");
    H.Type(Note,X+57,Y+729,1210,16,bFailed?Honey:Ash);
}
