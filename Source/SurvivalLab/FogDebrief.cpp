#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogWatch.h"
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
    const int Saved=Paid?(Won?W.Cargo.Num():W.SafeCount()):0;
    const int Profit=S.Bonus-S.Paid+S.MarketIncome;
    const float X=(Width-1254)*.5f,Y=(Height-698)*.5f,A=X+31,B=X+629;
    const auto Accent=Won?Moss:W.Outcome==EFogOutcome::Abandoned?Warm:Alert;
    const FString Title=Won?TEXT("成功撤离"):W.Outcome==EFogOutcome::Expired?TEXT("行动超时"):
        W.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("阵亡报告");
    PaperWindow(X,Y,1254,698,Title,S.bPractice?TEXT("演练报告    /    仓库不变"):
        !S.bSaved?TEXT("结算    /    等待保存"):TEXT("行动报告    /    已保存"));
    Type(S.MapId?TEXT("沉泵湾"):TEXT("北岭转运站"),B+230,Y+39,229,19,Paper,Heavy,1);
    Glyph(Icon::Clock,B+484,Y+27,23,Ash);
    Type(Fog::Time(S.Elapsed),B+519,Y+39,74,24,Ivory,Dial,1);
    Glyph(Won?Icon::Gate:Icon::Flag,A,Y+101,26,Accent);
    Type(Won?Fog::Site(S.ExitUsed):S.LastOpponent>0&&W.Outcome==EFogOutcome::Lost?
        TEXT("击败者    ")+S.NameOf(S.LastOpponent):FString(TEXT("未完成撤离")),A+36,Y+114,246,21,Accent,Heavy);
    Type(FString::Printf(TEXT("%.0f m    /    %d 区    /    %d 次淘汰"),S.Trip,W.CountAreas(),W.Tags),
        A+277,Y+114,281,16,Paper,Body,1);
    const int Val=Won||!Paid?W.Value():W.SavedValue();
    for(int I=0;I<2;++I)
    {
        const float P=A+I*284;
        Panel(P,Y+145,273,88,Shade);
        Glyph(I?Icon::Wallet:Icon::Crate,P+13,Y+156,20,Ash);
        const FString LabelText=I?(S.bPractice?TEXT("演练净额"):!S.bSaved?TEXT("待到账净额"):TEXT("净收入")):
            Paid?FString::Printf(TEXT("入库 %d 件  ·  估值"),Saved):FString(TEXT("随身物资估值"));
        Type(LabelText,P+42,Y+167,213,16,Paper);
        Type(I?(Profit>0?TEXT("+ "):TEXT(""))+Credit(Profit):Credit(Val),P+16,Y+207,242,31,I?Profit<0?Alert:Accent:Ivory,Dial);
    }
    int N=0;
    for(int I=0;I<Fog::Slots;++I)
    {
        const int Count=W.Count(I);
        if(!Count)continue;
        const float At=A+N++*70;
        StockArt(I,At,Y+242,63);
        const int Remain=!Won&&Paid?W.ProtectedCount(I):Count;
        if(!Remain)Panel(At,Y+242,63,63,Veil);
        Type(Remain?FString::Printf(TEXT("×%d"),Remain):FString(TEXT("丢失")),At,Y+319,63,15,Remain?Paper:Alert,Body,.5f);
        if(Remain&&Paid&&W.ProtectedCount(I)>0)Glyph(Icon::BoxLock,At+45,Y+245,16,Warm);
    }
    if(!N)
    {
        Glyph(Icon::Bag,A+14,Y+266,26,Ash);
        Type(TEXT("未携带普通物资"),A+50,Y+279,472,17,Ash);
    }
    auto Line=[&](int I,const FString& Name,int Amount,FLinearColor Tint)
    {
        const float TopY=Y+339+I*36;
        Panel(A,TopY,557,1,Rule);
        Type(Name,A+2,TopY+18,363,16,Paper);
        Type(Credit(Amount),A+375,TopY+18,181,21,Tint,Dial,1);
    };
    const int Fee=S.Line.Credit+S.Line.SpeedPay;
    Line(0,Won&&Paid&&W.MarkedTags?FString::Printf(TEXT("撤离与探索    含留声 +%d CR"),90*W.MarkedTags):
        FString(TEXT("撤离、联运与探索")),S.Bonus-S.TaskReward-Fee,Paper);
    Line(1,FString(Fog::ContractInfo(S.Contract,S.Chapter).Name)+(Job?TEXT("    已完成"):S.Contract<0?TEXT(""):TEXT("    未完成")),S.TaskReward,Job?Moss:Ash);
    Line(2,Forward?TEXT("复线交件"):W.bMail&&S.Line.bVerified&&Won?TEXT("本地加单"):Won&&W.bMail?TEXT("提前交件"):TEXT("未交件"),S.Line.Credit,Fee?Warm:Ash);
    Line(3,S.Line.SpeedPay?TEXT("限时加奖"):TEXT("速递奖金"),S.Line.SpeedPay,S.Line.SpeedPay?Warm:Ash);
    if(S.MarketIncome)
        Line(4,FString::Printf(TEXT("寄售 +%d   /   携行费 −%d"),S.MarketIncome,S.Paid),S.MarketIncome-S.Paid,Warm);
    else Line(4,TEXT("携行费"),-S.Paid,S.Paid?Warm:Ash);
    Panel(A,Y+519,557,1,Rule);
    Type(!S.bSaved?PC->Voyage()->Report:S.bPractice?TEXT("演练结束，物资与收益均不计入仓库。"):
        S.Watch.bCopied&&Won?FString(FogWatch::Note(S.MapId))+
            (L.HasNote(FogWatch::Both)?TEXT("已归档    /    泊灯号对照两份记录"):
            S.MapId?TEXT("已归档    /    北调度查找原频段"):
            L.HasNote(FogWatch::Radio)?TEXT("已归档    /    个人机已接通"):
            L.Count(FogWatch::Cell)?TEXT("已归档    /    泊灯号可修个人机"):TEXT("已归档    /    修复收音机还缺 1 枚旧式电芯")):
        S.Watch.bCopied&&!Won&&!Saved?TEXT("本局笔记未带回，下次可回窗台重新记录。"):
        Forward?L.LineRuns<=3?TEXT("已解锁    /    ")+FString(Fog::LineJob(S.Line.Leg).Unlock):TEXT("复线交件已记入履历"):
        !Won?Saved?FString::Printf(TEXT("已保管 %d 件物资，其余随身物资丢失。"),Saved):FString(TEXT("本次没有带回物资，可回基地重新配装。")):
        !Job&&S.Contract>=0?TEXT("下次委托    /    ")+FString(Fog::ContractInfo(S.Contract,S.Chapter).Name):
        TEXT("物资已入库，可交付订单或制作组件。"),A,Y+546,557,17,!S.bSaved?Alert:Accent,Heavy);
    Type(FString::Printf(TEXT("余额   %s     连续撤离  %d     最佳  %d     声望  %d"),*Credit(L.Credits),L.Streak,L.HighStreak,L.Standing()),A,Y+583,557,16,Ash);
    ActionButton(A,Y+617,S.bSaved?356:556,56,S.bSaved?TEXT("Enter  返回基地"):TEXT("Enter  重试保存"),EKeys::Enter);
    if(S.bSaved)Box(A+370,Y+617,187,56,TEXT("F6  训练场"),EKeys::F6);
    Panel(B-23,Y+97,1,577,Rule);
    FogMap(PC,Run,B,Y+100,590,420,true);
    Glyph(Icon::File,B,Y+542,22,Brass);
    Type(TEXT("现场记录"),B+31,Y+554,91,17,Paper,Heavy);
    const bool ShowKit=W.Worn.Wardrobe()!=0;
    if(ShowKit)
    {
        Type(!Paid?TEXT("行动配装"):Won?TEXT("带回装备"):TEXT("装备去向"),B,Y+632,99,17,Paper,Heavy);
        for(int I=0;I<FogStore::Slots;++I)
        {
            const int Q=W.Worn.Rank[I];
            const float At=B+112+60*I;
            Panel(At,Y+601,56,56,Q?TabFill:Shade);
            if(!Q)continue;
            const bool Kept=Won||I==FogStore::Safe;
            const auto Tone=!Paid||Q<0?Ash:Kept?Accent:Alert;
            Model(FogStore::OutfitModel(I,Q,W.Worn.RifleStyle(),W.Worn.ViewStyle()),At+1,Y+601,54);
            Panel(At,Y+656,56,2,Tone);
            Type(!Paid?FogStore::Name(I):Q<0?TEXT("归还"):Kept?I==FogStore::Safe?TEXT("保留"):TEXT("入库"):TEXT("损失"),
                At,Y+669,56,13,Tone,Body,.5f);
        }
    }
    for(int I=0;I<FMath::Min(S.Events.Num(),ShowKit?2:4);++I)
    {
        const float T=Y+554+I*32;
        Panel(B+136,T-3,6,6,I?Ash:Accent);
        Type(S.Events[I],B+158,T,434,16,I==0?Accent:Paper);
    }
}
