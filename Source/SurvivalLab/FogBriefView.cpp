#include "FogBrief.h"
#include "FogBuddy.h"
#include "FogOrigin.h"
#include "FogParty.h"
#include "FogStyle.h"
#include "FogFieldFocus.h"
#include "FogWatch.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"

namespace
{
    FString Bearing(const ARidgeController& PC,int Map)
    {
        const auto D=FogWatch::Desk(Map).Point()-PC.Runner()->FootPoint();
        const auto A=FMath::FindDeltaAngleDegrees(PC.GetControlRotation().Yaw,D.Rotation().Yaw);
        const auto* Side=FMath::Abs(A)<16.?TEXT("前方"):FMath::Abs(A)>130.?TEXT("后方"):A<0.?TEXT("左侧"):TEXT("右侧");
        return FString::Printf(TEXT("%s   %d m"),Side,int32(FMath::CeilToInt(D.Size2D()*.01)));
    }
}

void FFogBrief::Field(ARidgeHUD& H,ARidgeController& PC,AFogRun& Run)const
{
    using namespace FogStyle;
    const auto& Ch=*PC.Runner();
    const auto& Aid=*Ch.Buddy;
    const int Target=Log.Target();
    const bool Active=CanFile()&&Target==Run.R().MapId&&!Log.Pending()&&Target>=0;
    const bool Near=Active&&FogFieldFocus::Crew(Run,*PC.Runner()).bDesk;
    const bool Progress=Aid.Cargo.Copy>0&&Aid.Cargo.Copy<100;
    const bool Done=Aid.Cargo.Copy==100;
    if(Aid.Mark.bAiming&&!Near)return;
    FString Tip=Log.Pending()?TEXT("待交证据"):Log.Step==4?TEXT("有一通来电"):TEXT("个人任务");
    if(Active)
    {
        const auto& Desk=FogWatch::Desk(Target);
        if(Done)Tip=TEXT("笔记已收好    /    请撤离");
        else if(Progress)Tip=FString::Printf(TEXT("%s    %d%%    X  中止"),Desk.Action,Aid.Cargo.Copy);
        else if(Near)Tip=FString::Printf(TEXT("F  %s    /    %s"),Desk.Action,Desk.Label);
        else Tip=FString(Desk.Label)+TEXT("    /    ")+Bearing(PC,Target);
    }
    H.Panel(32,79,302,39,Veil);
    H.Type(TEXT("U"),46,99,20,16,Steel,Heavy);
    H.Type(Tip,76,99,244,16,Near&&!Done?Warm:Moss,Heavy);
    if(Progress)H.Panel(32,115,3.02f*Aid.Cargo.Copy,3,Moss);
}

void FFogBrief::View(ARidgeHUD& H,ARidgeController& PC)const
{
    using namespace FogStyle;
    const auto* Room=UFogParty::Get(PC.GetWorld());
    const auto& Aid=*PC.Runner()->Buddy;
    const bool Live=Room->bLive&&!Aid.Mark.Outcome;
    const bool Signed=CanFile();
    const int Target=Log.Target();
    const float W=740,Y=(H.Height-436)*.5f,X=(H.Width-W)*.5f;
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.Plate(X,Y,W,436,Shade,14);H.Panel(X,Y,W,3,Brass);
    H.Type(TEXT("个人任务"),X+33,Y+44,255,25,Ivory,Heavy);
    H.Type(Signed?Tag+TEXT("    /    ")+FogOrigin::Names[Log.Path]:FString(TEXT("协助队友")),
        X+317,Y+44,392,18,Moss,Heavy,1);
    H.Panel(X+32,Y+81,W-64,1,Rule);
    FString Title,Line1,Line2,Action,Footer=TEXT("仅你可见    /    联机记录独立保存");
    if(!Signed)
    {
        Title=TEXT("协同行动");
        Line1=TEXT("你仍可以协助队友搜索、救援和撤离。");
        Line2=TEXT("回到船舱登记呼号和出身后，可以领取个人任务。");
    }
    else if(Log.Step>=4)
    {
        Title=Caller();
        Line1=bHearing?Message():Log.Step==4?TEXT("有一通未接来电。"):TEXT("来电已接听，可再次收听。");
        Line2=TEXT("北调度频段与东泵房回执均已交回。");
        Action=bHearing?TEXT("结束通话"):Log.Step==4?TEXT("接听"):TEXT("回放");
    }
    else
    {
        const auto& Desk=FogWatch::Desk(Target);
        Title=FString::Printf(TEXT("%02d   /   02      %s"),Log.Step/2+1,FogWatch::Note(Target));
        Line1=Log.Path==FogOrigin::Office?TEXT("核对工号，找出是谁在交班后继续值守。"):
            Log.Path==FogOrigin::Leaver?TEXT("替交班的人查一查，下一班有没有到。"):
            TEXT("校对两处记录的时间，确认信号从哪里发出。");
        if(Retry.IsValid())Action=TEXT("重试保存");
        else if(Log.Pending())
        {
            Line2=FString(TEXT("已带回    /    "))+FogWatch::Note(Target)+TEXT("。请亲自交给值班室。");
            Action=TEXT("提交证据");
        }
        else if(Live&&Room->Field==Target&&Aid.Cargo.Copy==100)
            Line2=TEXT("已记入本局笔记。请从东侧或西侧撤离，带回后再提交。");
        else
        {
            Line2=Fog::FieldName(Target)+FString(TEXT("    /    "))+Desk.Name+TEXT("    /    F  ")+Desk.Action;
            if(Live)Footer=Room->Field==Target?Bearing(PC,Target)+TEXT("    /    取证后安全撤离"):
                FString(TEXT("本场可协助队友。你的任务在"))+Fog::FieldName(Target)+TEXT("。");
        }
    }
    if(!Alert.IsEmpty())Line2=Alert;
    H.Type(Title,X+34,Y+132,W-68,25,Warm,Heavy);
    H.Type(Line1,X+34,Y+192,W-68,21,Paper,Heavy);
    H.Type(Line2,X+34,Y+240,W-68,18,Alert.IsEmpty()?Moss:FogStyle::Alert);
    H.Type(Footer,X+34,Y+311,W-68,16,Ash);
    H.Panel(X+32,Y+343,W-64,1,Rule);
    H.Box(X+32,Y+362,196,49,TEXT("Esc  返回"),EKeys::Escape);
    if(!Action.IsEmpty())H.ActionButton(X+435,Y+362,273,49,TEXT("Enter   ")+Action,EKeys::Enter);
}
