#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Engine/World.h"

float AFogRun::ReportAge()const
{
    return BookStart<0.?0.f:FMath::Max(0.f,float(GetWorld()->GetRealTimeSeconds()-BookStart));
}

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
    const int Fine=!S.bPractice&&L.Expeditions>0&&L.Cabin.LastInspection==L.Expeditions?L.Cabin.LastFine:0;
    const int Profit=S.Bonus-S.Paid-Fine+S.MarketIncome;
    const float Age=Run->ReportAge();
    const auto Reveal=[Age](float Start){return FMath::SmoothStep(Start,Start+.14f,Age);};
    const float X=(Width-1254)*.5f,Y=(Height-698)*.5f,A=X+31,B=X+629;
    const auto Accent=Won?Moss:W.Outcome==EFogOutcome::Abandoned?Warm:Alert;
    const FString Title=Won?TEXT("成功撤离"):W.Outcome==EFogOutcome::Expired?TEXT("行动超时"):
        W.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("阵亡报告");
    PaperWindow(X,Y,1254,698,Title,S.bPractice?TEXT("演练报告    /    储物柜不变"):
        !S.bSaved?TEXT("结算    /    等待保存"):TEXT("行动报告    /    已保存"));
    Type(S.bFromHall?TEXT("主楼   /   实验室"):Fog::FieldName(S.MapId),B+230,Y+39,229,19,Paper,Heavy,1);
    Glyph(Icon::Clock,B+484,Y+27,23,Ash);
    const float Duration=S.bFromHall?FMath::Max(S.Elapsed,float(W.Condition.Sim.S.Clock)):S.Elapsed;
    Type(Fog::Time(Duration),B+519,Y+39,74,24,Ivory,Dial,1);
    Glyph(Won?Icon::Gate:Icon::Flag,A,Y+101,26,Accent);
    FString Reason=Won?Run->PlaceName(S.ExitUsed):FString(TEXT("未完成撤离"));
    if(W.Outcome==EFogOutcome::Lost)
    {
        const auto& Cause=W.Condition.Sim.S.Cause;
        if(S.LastOpponent>0)
            Reason=(Cause==TEXT("失血过多")?TEXT("失血过多   /   "):TEXT("击败者    "))+S.NameOf(S.LastOpponent);
        else Reason=Cause.IsEmpty()?FString(TEXT("阵亡")):Cause;
    }
    Type(Reason,A+36,Y+114,246,21,Accent,Heavy);
    const FString Findings[]={FString::Printf(TEXT("%.0f m"),S.Trip),FString::Printf(TEXT("%d 区"),W.CountAreas()),
        FString::Printf(TEXT("%d 次淘汰"),W.Tags)};
    for(int I=0;I<3;++I)
    {
        const float In=Reveal(I*.092f);
        const float InfoX=A+282.f+I*94.f;
        if(I)Panel(InfoX-8,Y+108,1,13,Opacity(Ash,.45f*In));
        Type(Findings[I],InfoX,Y+114+6*(1-In),87,16,Opacity(Paper,In),Heavy,.5f);
    }
    const int Val=Won||!Paid?W.Value():W.SavedValue();
    for(int I=0;I<2;++I)
    {
        const float P=A+I*284;
        const auto Tone=I?(Profit<0?Alert:Accent):Steel;
        LedgerLeaf(P,Y+145,273,88,Shade,Tone,.102f);
        Glyph(I?Icon::Wallet:Icon::Crate,P+13,Y+156,20,Tone);
        const FString LabelText=I?(S.bPractice?TEXT("演练净额"):!S.bSaved?TEXT("待到账净额"):TEXT("净收入")):
            Paid?FString::Printf(TEXT("入库 %d 件  ·  估值"),Saved):FString(TEXT("随身物资估值"));
        Type(LabelText,P+42,Y+167,213,16,Paper);
        const float In=Reveal(I?.36f:.25f);
        Type(I?(Profit>0?TEXT("+ "):TEXT(""))+Credit(Profit):Credit(Val),P+16,Y+207+4*(1-In),242,31,
            Opacity(I?Profit<0?Alert:Accent:Ivory,In),Dial);
    }
    int N=0;
    for(int I=0;I<Fog::Slots;++I)
    {
        const int Count=W.Count(I);
        if(!Count)continue;
        const float At=A+N++*70;
        Wash(At,Y+242,63,85,SteelPlate,Carbon,true);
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
        const float In=Reveal(.42f+I*.11f);
        const float Sweep=4.f*In*(1.f-In);
        if(Sweep>0.f)Panel(A,TopY+1,557,35,Opacity(Accent,.085f*Sweep));
        Type(Name,A+2+10*(1-In),TopY+18,363,16,Opacity(Paper,In));
        Type(Credit(Amount),A+375,TopY+18,181,21,Opacity(Tint,In),Dial,1);
    };
    const int Fee=S.Line.Credit+S.Line.SpeedPay;
    Line(0,Won&&Paid&&W.MarkedTags?FString::Printf(TEXT("撤离与探索    含留声 +%d CR"),90*W.MarkedTags):
        FString(TEXT("撤离、联运与探索")),S.Bonus-S.TaskReward-Fee,Paper);
    const int Gift=Paid&&Job?Fog::EarnedAmmo(S):INDEX_NONE;
    FString JobLine=Fog::ContractInfo(S.Contract,S.Chapter).Name;
    if(S.Contract>=0)
    {
        JobLine+=TEXT(" · ");
        JobLine+=Fog::Sponsor(S.Contract);
        JobLine+=!Job?TEXT(" 未完成"):S.bPractice?TEXT(" 演练达标"):Paid?TEXT(" 已结算"):TEXT(" 待保存");
    }
    if(Gift!=INDEX_NONE)JobLine+=TEXT("    + ")+FogStore::Label(Gift);
    Line(1,JobLine,S.TaskReward,Job?Moss:Ash);
    Line(2,Forward?TEXT("复线交件"):W.bMail&&S.Line.bVerified&&Won?TEXT("本地加单"):Won&&W.bMail?TEXT("提前交件"):TEXT("未交件"),S.Line.Credit,Fee?Warm:Ash);
    Line(3,S.Line.SpeedPay?TEXT("限时加奖"):TEXT("速递奖金"),S.Line.SpeedPay,S.Line.SpeedPay?Warm:Ash);
    if(Fine)
    {
        const FString Income=S.MarketIncome?FString::Printf(TEXT("寄售 +%d   /   "),S.MarketIncome):FString();
        Line(4,Income+FString::Printf(TEXT("携行费 −%d   /   存弹罚金 −%d"),S.Paid,Fine),S.MarketIncome-S.Paid-Fine,Warm);
    }
    else if(S.MarketIncome)
        Line(4,FString::Printf(TEXT("寄售 +%d   /   携行费 −%d"),S.MarketIncome,S.Paid),S.MarketIncome-S.Paid,Warm);
    else Line(4,TEXT("携行费"),-S.Paid,S.Paid?Warm:Ash);
    Panel(A,Y+519,557,1,Rule);
    Type(!S.bSaved?PC->Voyage()->Report:S.bPractice?TEXT("演练结束，物资与收益均不计入储物柜。"):
        S.Watch.bCopied&&Won?FString(FogWatch::Note(S.MapId))+
            (L.HasNote(FogWatch::Both)?TEXT("已归档    /    泊灯号对照两份记录"):
            S.MapId?TEXT("已归档    /    北调度查找原频段"):
            L.HasNote(FogWatch::Radio)?TEXT("已归档    /    个人机已接通"):
            L.Count(FogWatch::Cell)?TEXT("已归档    /    泊灯号可修个人机"):TEXT("已归档    /    修复收音机还缺 1 枚旧式电芯")):
        S.Watch.bCopied&&!Won&&!Saved?TEXT("本局笔记未带回，下次可回窗台重新记录。"):
        Forward?L.LineRuns<=3?TEXT("已解锁    /    ")+FString(Fog::LineJob(S.Line.Leg).Unlock):TEXT("复线交件已记入履历"):
        !Won?Saved?FString::Printf(TEXT("已保管 %d 件物资，其余随身物资丢失。"),Saved):FString(TEXT("本次没有带回物资，可回基地重新配装。")):
        !Job&&S.Contract>=0?TEXT("下次委托    /    ")+FString(Fog::ContractInfo(S.Contract,S.Chapter).Name):
        TEXT("物资已存入储物柜，穿戴装备随身保留。"),A,Y+546,557,17,!S.bSaved?Alert:Accent,Heavy);
    Type(FString::Printf(TEXT("余额   %s     连续撤离  %d     最佳  %d     声望  %d"),*Credit(L.Credits),L.Streak,L.HighStreak,L.Standing()),A,Y+583,557,16,Ash);
    ActionButton(A,Y+617,S.bSaved?356:556,56,S.bSaved?TEXT("Enter  返回基地"):TEXT("Enter  重试保存"),EKeys::Enter);
    if(S.bSaved)Box(A+370,Y+617,187,56,TEXT("F6  训练场"),EKeys::F6);
    Panel(B-23,Y+97,1,577,Rule);
    FogMap(PC,Run,B,Y+100,590,420,true);
    Glyph(Icon::File,B,Y+542,22,Brass);
    Type(TEXT("现场记录"),B+31,Y+554,91,17,Paper,Heavy);
    const bool HasReserveGun=W.Worn.Rank[FogStore::OtherPrimary]!=0;
    const bool ShowKit=HasReserveGun||W.Worn.Wardrobe()!=0;
    if(ShowKit)
    {
        Type(!Paid?TEXT("行动配装"):Won?TEXT("带回装备"):TEXT("装备去向"),B,Y+632,99,17,Paper,Heavy);
        const int CoreSlots=FogStore::Slots+int(HasReserveGun);
        const int VisibleSlots=CoreSlots+int(W.Worn.Rank[FogStore::SideSlot]>0);
        const float Cell=480.f/VisibleSlots;
        for(int J=0;J<VisibleSlots;++J)
        {
            const int I=J==CoreSlots?FogStore::SideSlot:HasReserveGun&&J>0?(J==1?FogStore::OtherPrimary:J-1):J;
            const int Kind=I==FogStore::OtherPrimary?FogStore::Primary:I;
            const int Q=W.Worn.Rank[I];
            const float At=B+112+Cell*J;
            Panel(At,Y+601,Cell-4,56,Q?TabFill:Shade);
            if(!Q)continue;
            const bool Kept=Won||I==FogStore::Safe;
            const auto Tone=!Paid||Q<0?Ash:Kept?Accent:Alert;
            const auto& Item=W.Worn.Details[I];
            Model(FogStore::OutfitModel(Kind,Q,Item.Mod,Item.Sight),At+1,Y+601+(60-Cell)*.5f,Cell-6);
            Panel(At,Y+656,Cell-4,2,Tone);
            const TCHAR* Caption=Kind==FogStore::Vest?TEXT("背心"):Kind==FogStore::Rig?TEXT("胸挂"):FogStore::Name(Kind);
            Type(!Paid?Caption:Q<0?TEXT("归还"):Kept?TEXT("保留"):TEXT("损失"),
                At,Y+669,Cell-4,14,Tone,Body,.5f);
        }
    }
    for(int I=0;I<FMath::Min(S.Events.Num(),ShowKit?2:4);++I)
    {
        const float T=Y+554+I*32;
        const float In=Reveal(.47f+I*.125f);
        Panel(B+136,T-3,6,6,Opacity(I?Ash:Accent,In));
        Type(S.Events[I],B+158,T+5*(1-In),434,16,Opacity(I==0?Accent:Paper,In));
    }
}
