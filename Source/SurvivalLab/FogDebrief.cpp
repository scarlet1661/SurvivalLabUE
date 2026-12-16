#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::ReturnBook(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    const auto& L=PC->Voyage()->Ledger;
    const bool Won=W.Outcome==EFogOutcome::Evacuated;
    const bool Paid=S.bSaved&&!S.bPractice;
    const bool Job=Won&&Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,S.ExitUsed);
    const bool Forward=Won&&W.bMail&&S.Line.bVerified&&S.Line.bScheduled;
    const int Saved=Paid?(Won?W.Cargo.Num():W.Protected>=0&&W.Count(W.Protected)?1:0):0;
    const int Profit=S.Bonus-S.Paid;
    const float X=(Width-1236)*.5f,Y=(Height-698)*.5f;
    const float A=X+35,B=X+614;
    const auto Accent=Won?Moss:Warm;
    const FString Title=Won?TEXT("成功撤离"):W.Outcome==EFogOutcome::Expired?TEXT("行动超时"):
        W.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("连接中断");
    PaperWindow(X,Y,1236,698,Title,S.bPractice?TEXT("演练报告    /    仓库不变"):
        !S.bSaved?TEXT("等待写入"):TEXT("行动结算     /     已保存"));
    Label((S.MapId?TEXT("沉泵湾     "):TEXT("北岭转运站     "))+Fog::Time(S.Elapsed),X+960,Y+32,17,Paper);
    Label(Won?Fog::Site(S.ExitUsed):S.LastOpponent>0&&W.Outcome==EFogOutcome::Lost?
        TEXT("最后干扰   /    ")+S.NameOf(S.LastOpponent):FString(TEXT("未完成撤离")),A,Y+105,23,Accent);
    Label(FString::Printf(TEXT("%.0f m    /    %d 区    /    %d 次淘汰"),S.Trip,W.CountAreas(),W.Tags),A+259,Y+113,16,Ash);
    Label(Paid?FString::Printf(TEXT("入库 %d 件"),Saved):TEXT("本局携带"),A,Y+160,16,Paper);
    const int Val=Won||!Paid?W.Value():Saved?Fog::Goods(W.Protected).Value:0;
    Label(Credit(Val),A,Y+185,30,Ivory);
    Label(!S.bSaved?TEXT("待到账净额"):TEXT("净收入"),A+276,Y+160,16,Paper);
    Label((Profit>0?TEXT("+ "):TEXT(""))+Credit(Profit),A+276,Y+185,30,Profit<0?Alert:Accent);
    int N=0;
    for(int I=0;I<Fog::Slots;++I)
    {
        const int Count=W.Count(I);
        if(!Count)continue;
        const float At=A+N++*65;
        StockArt(I,At,Y+235,58);
        if(!Won&&Paid&&W.Protected!=I)Panel(At,Y+235,58,58,Veil);
        const int Remain=!Won&&Paid?int(W.Protected==I):Count;
        Label(FString::Printf(TEXT("×%d"),Remain),At+29,Y+296,15,Remain?Paper:Alert,true);
    }
    if(!N)Label(TEXT("没有普通物资"),A,Y+255,17,Ash);
    Ink(A,Y+332,A+526,Y+332,Rule);
    auto Line=[&](int I,const FString& Name,int Amount,FLinearColor Tint)
    {
        Label(Name,A,Y+349+I*36,17,Paper);
        Label(Credit(Amount),A+384,Y+349+I*36,17,Tint);
    };
    const int Fee=S.Line.Credit+S.Line.SpeedPay;
    Line(0,TEXT("撤离、联运与探索"),S.Bonus-S.TaskReward-Fee,Paper);
    Line(1,FString(Fog::ContractInfo(S.Contract,S.Chapter).Name)+(Job?TEXT("    已完成"):S.Contract<0?TEXT(""):TEXT("    未完成")),S.TaskReward,Job?Moss:Ash);
    Line(2,Forward?TEXT("复线交件"):W.bMail&&S.Line.bVerified&&Won?TEXT("本地加单"):Won&&W.bMail?TEXT("提前交件"):TEXT("未交件"),S.Line.Credit,Fee?Warm:Ash);
    Line(3,S.Line.SpeedPay?TEXT("限时加奖"):TEXT("速递奖金"),S.Line.SpeedPay,S.Line.SpeedPay?Warm:Ash);
    Line(4,TEXT("携行费"),-S.Paid,Ash);
    Ink(A,Y+533,A+526,Y+533,Rule);
    Label(!S.bSaved?PC->Voyage()->Report:S.bPractice?TEXT("本次为演练，退出后不保留收益。"):
        Forward?L.LineRuns<=3?TEXT("已解锁    /    ")+FString(Fog::LineJob(S.Line.Leg).Unlock):TEXT("本次复线交件已记入履历"):
        !Won?Saved?TEXT("保险仓保留了一件物资。"):TEXT("没有物资入库，可用免费轻装再出发。"):
        !Job&&S.Contract>=0?TEXT("下次委托    /    ")+FString(Fog::ContractInfo(S.Contract,S.Chapter).Name):
        TEXT("物资已入库，可交付订单或制作组件。"),A,Y+554,17,!S.bSaved?Alert:Accent);
    Label(FString::Printf(TEXT("余额   %s     连续撤离  %d     最佳  %d     声望  %d"),*Credit(L.Credits),L.Streak,L.HighStreak,L.Standing()),A,Y+588,16,Ash);
    ActionButton(A,Y+627,325,49,S.bSaved?TEXT("Enter    返回基地"):TEXT("Enter    重试保存"),EKeys::Enter);
    if(S.bSaved)Box(A+339,Y+627,185,49,TEXT("F6    训练场"),EKeys::F6);
    FogMap(PC,Run,B,Y+103,587,415,true);
    Label(TEXT("现场记录"),B,Y+542,17,Paper);
    for(int I=0;I<FMath::Min(S.Events.Num(),4);++I)
        Label(S.Events[I],B+128,Y+542+I*32,16,I==0?Accent:Paper);
}
