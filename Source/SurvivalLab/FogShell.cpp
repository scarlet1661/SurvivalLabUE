#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "Misc/EngineVersion.h"

// Navigation entries call the same page keys as the depot. They have no direct
// access to purchases, crafting or the round, and never appear over a modal.
void ARidgeHUD::NavBar(ARidgeController* PC,float X,float Y,float W)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const bool Locked=V->Suspended();
    const auto& L=V->Ledger;
    Panel(0,Y,Width,70,Carbon);
    Panel(0,Y+69,Width,1,Rule);
    Mark(X,Y+11,48,Brass);
    Type(TEXT("雾线撤离"),X+57,Y+26,125,24,Ivory,Heavy);
    if(PC->Page==EFogPage::Depot||PC->AtFittingDesk())
    {
        const bool Lit=Over(X+52,Y+35,126,31);
        Type(TEXT("F2   物品图鉴"),X+58,Y+50,121,15,Lit?Ivory:Brass,Heavy);
        Buttons.Add({{X+52,Y+35},{126,31},EKeys::F2});
    }
    else Type(TEXT("F O G L I N E"),X+58,Y+49,110,14,Brass,Dial);
    Panel(X+185,Y+19,1,32,Rule);
    struct FEntry {EFogPage Page;EFogGlyph Sign;const TCHAR* Name;const TCHAR* Shortcut;FKey Key;};
    const FEntry Links[]={
        {EFogPage::Depot,Icon::Compass,TEXT("整备"),TEXT(""),EKeys::Invalid},
        {EFogPage::Loadout,Icon::Kit,TEXT("配装"),TEXT("E"),EKeys::E},
        {EFogPage::Warehouse,Icon::Crate,TEXT("储物柜"),TEXT("Tab"),EKeys::Tab},
        {EFogPage::Market,Icon::Freight,TEXT("市场"),TEXT("B"),EKeys::B},
        {EFogPage::Presets,Icon::Module,TEXT("预设"),TEXT("R"),EKeys::R},
        {EFogPage::Contracts,Icon::File,TEXT("委托"),TEXT("Q"),EKeys::Q},
        {EFogPage::LinePlan,Icon::Route,TEXT("复线"),TEXT("M"),EKeys::M},
        {EFogPage::Field,Icon::Training,TEXT("训练场"),TEXT("F6"),EKeys::F6}};
    const float Step=(W-455)/8;
    for(int I=0;I<8;++I)
    {
        const auto& It=Links[I];
        const bool Seen=PC->Page==It.Page&&I!=2,Disabled=Locked&&I!=0&&I!=7;
        const float A=X+189+Step*I;
        const bool Hover=Over(A,Y,Step-2,69)&&!Disabled;
        const auto C=Disabled?Rule:Seen?Brass:Hover?Ivory:Paper;
        if(Seen||Hover)
        {
            Wash(A,Y,Step-2,69,Ghost,Seen?SelectedInk:TabFill,true);
            Panel(A,Y+66,Step-2,4,Seen?Brass:Ash);
        }
        const float Start=A+(Step-(I==2?90.f:I==7?101.f:I?92.f:65.f))*.5f;
        if(I!=2)Glyph(It.Sign,Start,Y+25,20,C);
        Type(It.Name,Start+(I==2?0:24),Y+35,I==2||I==7?48:36,16,C,Seen?Heavy:Body);
        if(I&&!Disabled)KeyTag(Start+(I==2?54:I==7?73:62),Y+35,I==2?36:24,It.Shortcut,Hover);
        if(!Seen&&!Disabled)Buttons.Add({{A,Y+1},{Step-2,67},It.Key,-1,true});
    }
    const float R=X+W;
    Panel(R-260,Y+19,1,32,Rule);
    Box(R-250,Y+13,86,44,TEXT("F3  个人"),EKeys::F3);
    Type(Credit(L.Credits),R-160,Y+35,90,19,Warm,Dial,.5f);
    const bool TuneHover=Over(R-66,Y+13,66,44);
    Plate(R-66,Y+13,66,44,TuneHover?TabFill:Shade,6);
    Glyph(Icon::Tune,R-60,Y+23,23,TuneHover?Brass:Paper);
    KeyTag(R-31,Y+35,22,TEXT("P"),TuneHover);
    Buttons.Add({{R-66,Y+13},{66,44},EKeys::P,-1,true});
}

void ARidgeHUD::StatusBand(float X,float Y,float W,const FString& Text,FLinearColor Color)
{
    using namespace FogStyle;
    Wash(X,Y,W,40,Opacity(Color,.17f),Ghost);
    Panel(X,Y,3,40,Color);
    Type(Text,X+16,Y+20,W-25,16,Color);
}

void ARidgeHUD::Controls(float X,float Y,float W,ARidgeController* PC)
{
    using namespace FogStyle;
    for(int I=0;I<2;++I)
    {
        const float T=Y+I*52;
        Glyph(I?Icon::Music:Icon::Mouse,X,T+13,25,Paper);
        Type(I?TEXT("游戏音量"):TEXT("视角灵敏度"),X+36,T+25,109,18,Ivory);
        const float Val=I?PC->Volume:(PC->Sensitivity-.2f)/1.8f;
        Meter(X+151,T+22,W-345,6,Val,I?Moss:Brass,I?10:18);
        Type(I?FString::Printf(TEXT("%d%%"),FMath::RoundToInt(PC->Volume*100)):
            FString::Printf(TEXT("%.1f"),PC->Sensitivity),X+W-180,T+25,65,22,Ivory,Dial,.5f);
        Box(X+W-104,T+3,47,44,TEXT("−"),I?EKeys::Down:EKeys::Left);
        Box(X+W-49,T+3,47,44,TEXT("+"),I?EKeys::Up:EKeys::Right);
    }
    const float A=X+151,T=Y+104,Span=W-345;
    Glyph(Icon::Eye,X,T+13,25,Paper);
    Type(TEXT("视野  FOV"),X+36,T+25,109,18,Ivory);
    const int32 Setting=(PC->ViewDegrees-70)/5;
    const float Step=Span/8.f;
    Panel(A,T+24,Span,2,Rule);
    if(Setting)Panel(A,T+24,Step*Setting,2,Brass);
    for(int32 I=0;I<=8;++I)
    {
        const float Mid=A+Step*I;
        const bool IsSet=Setting==I;
        const bool Hot=Over(Mid-Step*.5f,T+4,Step,42);
        const float H=IsSet?20.f:Hot?16.f:I==2?12.f:7.f;
        Panel(Mid-(IsSet?2.f:1.f),T+25-H*.5f,IsSet?4.f:2.f,H,IsSet?Brass:Hot?Ivory:I<=Setting?Warm:Ash);
        Buttons.Add({{Mid-Step*.5f,T+4},{Step,42},EKeys::Equals,70+I*5});
    }
    Type(FString::Printf(TEXT("%d°"),PC->ViewDegrees),X+W-180,T+25,65,22,Ivory,Dial,.5f);
    Box(X+W-104,T+3,47,44,TEXT("−"),EKeys::Hyphen);
    Box(X+W-49,T+3,47,44,TEXT("+"),EKeys::Equals);
}
