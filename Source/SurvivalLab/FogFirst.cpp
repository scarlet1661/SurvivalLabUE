#include "FogFirst.h"
#include "RidgeController.h"
#include "FogRun.h"
#include "FogStyle.h"

void FFogFirst::Learn(ARidgeController& PC,int32 Steps)
{
    if((Learned&Steps)==Steps)return;
    Learned|=Steps;
    PC.SaveDisplay();
}

void FFogFirst::Departure(ARidgeHUD& H,ARidgeController& PC,bool Short,bool Clip,bool Register)
{
    LastLine.Reset();
    const auto* V=PC.Voyage();
    if(V->Suspended())return;
    const auto& L=V->Ledger;
    const bool Device=!V->bPractice&&L.Modules.IsValidIndex(V->Module)&&L.Modules[V->Module]<1;
    bMissing=Device||Short;
    bHadMissing|=bMissing;
    if(!PC.bDepartureHints||!V->Report.IsEmpty()||PC.bFitDrag)return;
    if(bMissing)
    {
        if(Learned&Repair)return;
        LastLine=Device?TEXT("R  在预设中卸下缺少的组件"):
            Clip?TEXT("E  配装时带上弹药"):TEXT("E  配装时装上可用弹匣");
        if(Register)LastLine+=TEXT("    /    再按 Enter 去报到");
    }
    else if(!(Learned&Prepare)&&!L.Expeditions)
    {
        LastLine=Register?TEXT("Enter  去枪匠处按 4 领取配给"):TEXT("E  检查配装    /    O  选择起点");
    }
    if(!LastLine.IsEmpty())H.StatusBand(H.Width*.5f-226,(H.Height-768)*.5f+87,452,LastLine,FogStyle::Moss);
}

void FFogFirst::Field(ARidgeHUD& H,ARidgeController& PC,AFogRun& Run,bool InLink,float Top)
{
    using namespace FogStyle;
    LastLine.Reset();
    const auto& Me=Run.Player();
    if(!PC.bDepartureHints||Me.Activity!=EFogActivity::None||Me.Exit>=0||Run.bLabChoice||
       !Me.IsActive()||Run.Sighting()||Run.SharedRound||PC.RemedyOpen()||!Run.BoardingInterruption().IsEmpty())return;
    if(!InLink||(Learned&Cross))return;
    LastLine=PC.KeyName(EKeys::M)+TEXT("  查看路线，换区保留物资和剩余时间");
    const float X=H.Width*.5f-224;
    H.Plate(X,Top,448,34,Opacity(Carbon,.94f),5);
    H.Panel(X,Top,3,34,Moss);
    H.Type(LastLine,X+13,Top+17,341,16,Ivory,Heavy);
    H.Type(TEXT("F1  指南"),X+356,Top+17,77,15,Moss,Heavy,1);
}

void FFogFirst::Guide(ARidgeHUD& H,ARidgeController& PC)const
{
    using namespace FogStyle;
    const float X=(H.Width-826)*.5f,Y=(H.Height-502)*.5f;
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.PaperWindow(X,Y,826,502,TEXT("行动提示"),TEXT("随时回看"));
    const auto* V=PC.Voyage();
    const int32 Done=Learned|(V->Ledger.Expeditions?Prepare:0)|(V->Ledger.Returns?Exit:0);
    struct FTip{int32 Flag;const TCHAR* Title;FString Control,Action;};
    const FTip Tips[]={
        {Prepare,TEXT("整备"),TEXT("E   /   O"),TEXT("在行动台检查配装、选择起点。按 Enter 出发。")},
        {Repair,TEXT("缺件"),TEXT("E   /   R"),TEXT("配装里补弹匣。缺组件时，在预设中卸下它。")},
        {Cross,TEXT("过区"),PC.KeyName(EKeys::M),TEXT("看路线，沿通道前往邻区。计时和物资延续。")},
        {Exit,TEXT("撤离"),PC.KeyName(EKeys::F),TEXT("在开放的撤离口交互，留在范围内等候。")}
    };
    for(int I=0;I<4;++I)
    {
        const auto& Row=Tips[I];
        const float B=Y+93+I*77;
        H.Panel(X+30,B,766,68,Shade);
        H.Panel(X+30,B,3,68,Done&Row.Flag?Moss:Rule);
        H.Type(Row.Title,X+49,B+34,72,20,Ivory,Heavy);
        H.Type(Row.Control,X+125,B+34,112,17,Warm,Heavy);
        H.Type(Row.Action,X+242,B+34,536,18,Paper);
    }
    H.Box(X+30,Y+422,262,50,PC.bDepartureHints?TEXT("Home  隐藏提示"):TEXT("Home  恢复提示"),EKeys::Home);
    H.Type(TEXT("已学会的操作不再提醒"),X+310,Y+447,266,16,Moss);
    H.ActionButton(X+587,Y+422,209,50,PC.KeyName(EKeys::Escape)+TEXT("  返回"),EKeys::Escape);
}
