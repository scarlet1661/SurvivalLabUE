#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Engine/World.h"

// Capture one bill before commit consumes the listings. A retry reuses it.
void FFogReceipt::Bill(const FFogRound& S,const FFogRunner& W,const FFogLedger& L)
{
    Cash.Reset();Net=0;
    Opening=L.Credits;
    if(S.bPractice)return;
    auto Post=[this](const FString& Label,int Amount)
    {
        if(Amount){Cash.Add(FCash{Label,Amount});Net+=Amount;}
    };
    const int Base=S.Bonus-S.TaskReward-S.Line.Credit-S.Line.SpeedPay;
    Post(W.MarkedTags?FString::Printf(TEXT("撤离与探索 · 含留声 %d CR"),90*W.MarkedTags):
        FString(TEXT("撤离与探索")),Base);
    if(S.TaskReward)
        Post(FString(TEXT("委托 · "))+Fog::ContractInfo(S.Contract,S.Chapter).Name,S.TaskReward);
    Post(S.Line.bScheduled?TEXT("复线交件"):S.Line.bVerified?TEXT("本地加单"):TEXT("提前交件"),S.Line.Credit);
    Post(TEXT("速递奖金"),S.Line.SpeedPay);
    for(const auto& Item:L.Listings)
        Post(FString(TEXT("寄售 · "))+FogStore::Label(Item.Kind),FogStore::ConsignValue(Item.Kind,Item.State));
    const int Fine=L.Expeditions>0&&L.Cabin.LastInspection==L.Expeditions?L.Cabin.LastFine:0;
    Opening+=S.Paid+Fine;
    Post(TEXT("携行费"),-S.Paid);
    Post(TEXT("存弹罚金"),-Fine);
}

void FFogReceipt::Begin(const FFogLedger& L)
{
    Before.SetNumUninitialized(FogStore::Owned);
    for(int K=0;K<Before.Num();++K)Before[K]=L.Count(K);
}

void FFogReceipt::Seal(const FFogLedger& L,const FFogRunner& W)
{
    // Count what was actually credited after the departure debit. Do not
    // attribute an old unit to this trip when identical items share a stack.
    if(Before.Num()!=FogStore::Owned)return;
    TArray<int32> Placed,Missing;
    Placed.Init(0,Before.Num());
    Missing.Init(0,Before.Num());
    for(const auto& T:L.Shelves)++Placed[T.Kind];
    const bool Failed=W.Outcome!=EFogOutcome::Evacuated;
    for(int I=0;I<FogStore::WearSlots;++I)
    {
        const int Rank=W.Worn.Rank[I];
        if(Rank<0)++Borrowed;
        else if(Failed&&Rank&&I!=FogStore::Safe)++Missing[FogStore::Kind(I,Rank)];
    }
    Borrowed+=int(W.bMagazine&&W.bLoanMagazine)+int(W.OtherMagazine>=0&&W.bOtherLoan);
    if(Failed)
    {
        for(int K=0;K<Fog::Slots;++K)Missing[K]=FMath::Max(0,W.Count(K)-W.ProtectedCount(K));
        for(const auto& T:W.Unissued)++Missing[T.Kind];
        for(const auto& T:W.Worn.PocketGrid().Tiles)++Missing[T.Kind];
        for(int K:{FogStore::Water,FogStore::Patch})Missing[K]+=W.BagPieces(K);
        for(int K:W.Spares)++Missing[K];
        if(W.bMagazine&&!W.bLoanMagazine)++Missing[W.MountedSupply(FogStore::Primary)];
        if(W.OtherMagazine>=0&&!W.bOtherLoan)++Missing[W.OtherMagazine];
    }
    const auto Storage=L.Contents();
    for(int K=0;K<Before.Num();++K)
    {
        const int All=L.Count(K);
        const int Incoming=All-Before[K],OnBody=All-Storage[K],Unplaced=Storage[K]-Placed[K];
        Received+=Incoming;Lost+=Missing[K];Worn+=OnBody;Shelf+=Placed[K];Waiting+=Unplaced;
        if(All||Missing[K])
            Rows.Add(FRow{K,Incoming,Missing[K],Placed[K],OnBody,Unplaced,K<Fog::Slots?W.ProtectedCount(K):0});
    }
    Rows.StableSort([](const FRow& A,const FRow& B)
    {
        auto Rank=[](const FRow& R){return R.Waiting?0:R.Safe?1:R.Lost?2:R.Received?3:R.Worn?4:5;};
        return Rank(A)<Rank(B);
    });
    Before.Empty();
}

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
    const auto& Receipt=S.Receipt;
    const int Saved=Receipt.Received;
    const int Profit=Receipt.Net;
    const float Age=Run->ReportAge();
    const auto Reveal=[Age](float Start){return FMath::SmoothStep(Start,Start+.14f,Age);};
    const float X=(Width-1254)*.5f,Y=(Height-698)*.5f,A=X+31,B=X+629;
    const auto Accent=Won?Moss:W.Outcome==EFogOutcome::Abandoned?Warm:Alert;
    const FString Title=Won?TEXT("成功撤离"):W.Outcome==EFogOutcome::Expired?TEXT("行动超时"):
        W.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("阵亡报告");
    PaperWindow(X,Y,1254,698,Title,S.bPractice?TEXT("演练"):
        !S.bSaved?TEXT("未保存 · 请重试"):TEXT("已保存"));
    Type(S.bFromHall?TEXT("主楼   /   实验室"):Fog::FieldName(S.MapId),B+230,Y+39,229,19,Paper,Heavy,1);
    Glyph(Icon::Clock,B+484,Y+27,23,Ash);
    const float Duration=S.bFromHall?FMath::Max(S.Elapsed,float(W.Condition.Sim.S.Clock)):S.Elapsed;
    Type(Fog::Time(Duration),B+519,Y+39,74,24,Ivory,Dial,1);
    Glyph(Won?Icon::Gate:Icon::Flag,A,Y+101,26,Accent);
    FString Reason=Won?Run->PlaceName(S.ExitUsed):W.Outcome==EFogOutcome::Expired?
        (S.ExitUsed>=0?TEXT("撤离未完成 · 时间已到"):TEXT("未在时限内撤离")):TEXT("主动离开战局");
    if(W.Outcome==EFogOutcome::Lost)
    {
        Reason=W.Condition.Sim.S.Cause;
        const FString Opponent=S.LastOpponent>0?S.NameOf(S.LastOpponent).TrimStartAndEnd():FString();
        if(!Opponent.IsEmpty())Reason+=(Reason.IsEmpty()?TEXT("击败者 · "):TEXT(" · "))+Opponent;
        if(Reason.IsEmpty())Reason=TEXT("伤势过重");
    }
    Type(Reason,A+36,Y+114,246,21,Accent,Heavy);
    const FString Findings[]={FString::Printf(TEXT("%.0f 米"),S.Trip),FString::Printf(TEXT("%d 区"),W.CountAreas()),
        FString::Printf(TEXT("%d 次淘汰"),W.Tags)};
    for(int I=0;I<3;++I)
    {
        const float In=Reveal(I*.092f);
        const float InfoX=A+282.f+I*94.f;
        if(I)Panel(InfoX-8,Y+108,1,13,Opacity(Ash,.45f*In));
        Type(Findings[I],InfoX,Y+114+6*(1-In),87,16,Opacity(Paper,In),Heavy,.5f);
    }
    const int Val=Won||!Paid?W.Value():W.SavedValue();
    auto Total=[&](float LeftX,float Span,const FString& TitleText,const FString& Value,FLinearColor Tone)
    {
        LedgerLeaf(LeftX,Y+145,Span,86,Shade,Tone,.102f);
        Type(TitleText,LeftX+13,Y+166,Span-26,16,Paper,Heavy);
        Type(Value,LeftX+13,Y+205,Span-26,30,Tone,Dial);
    };
    if(Paid)
    {
        Total(A,148,TEXT("本次带回 · 件"),FString::FromInt(Saved),Saved?Moss:Ash);
        Total(A+157,145,TEXT("已失去 · 件"),FString::FromInt(Receipt.Lost),Receipt.Lost?Alert:Ash);
    }
    else Total(A,302,S.bPractice?TEXT("演练估值"):TEXT("随身估值 · 未保存"),Credit(Val),Steel);
    Total(A+311,246,S.bPractice?TEXT("演练收益"):Paid?TEXT("本次净额"):TEXT("待保存净额"),
        (Profit>0?TEXT("+ "):TEXT(""))+Credit(Profit),Profit<0?Alert:Profit>0?Moss:Paper);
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
        const FString CountText=Remain!=Count?Remain?FString::Printf(TEXT("保 %d/%d"),Remain,Count):FString(TEXT("已失去")):
            FString::Printf(TEXT("×%d"),Remain);
        Type(CountText,At,Y+319,63,15,Remain?Paper:Alert,Body,.5f);
        if(Remain&&Paid&&W.ProtectedCount(I)>0)Glyph(Icon::BoxLock,At+45,Y+245,16,Warm);
    }
    if(!N)
    {
        Glyph(Icon::Bag,A+14,Y+266,26,Ash);
        Type(TEXT("未携带普通物资"),A+50,Y+279,472,17,Ash);
    }
    const int Lines=Receipt.Cash.Num();
    if(!Lines)
    {
        Panel(A,Y+345,557,1,Rule);
        Glyph(Icon::File,A+2,Y+363,19,Ash);
        Type(S.bPractice?TEXT("演练不计入余额"):TEXT("本局无收支"),A+31,Y+373,500,17,Ash);
    }
    // Three consignments and all six other charges still fit the first screen.
    const float Pitch=FMath::Min(39.f,178.f/FMath::Max(1,Lines));
    for(int I=0;I<Lines;++I)
    {
        const float TopY=Y+339+I*Pitch;
        const float In=Reveal(.25f+I*.055f);
        const auto& Entry=Receipt.Cash[I];
        const auto Tone=!Paid?Steel:Entry.Amount>0?Moss:Warm;
        Panel(A,TopY,557,1,Rule);
        Type(Entry.Label,A+2,TopY+Pitch*.5f,363,16,Opacity(Paper,In));
        Type((Entry.Amount>0?TEXT("+"):TEXT(""))+Credit(Entry.Amount),
            A+375,TopY+Pitch*.5f,181,Pitch<24?16:19,Opacity(Tone,In),Dial,1);
    }
    const int Gift=Paid&&Job?Fog::EarnedAmmo(S):INDEX_NONE;
    Panel(A,Y+519,557,1,Rule);
    FString Note;
    if(!S.bSaved)Note=PC->Voyage()->Report;
    else if(S.bPractice)Note=Job?TEXT("演练达标 · 储物柜不变"):TEXT("演练结束 · 储物柜不变");
    else if(S.Watch.bCopied&&Won)Note=FString(FogWatch::Note(S.MapId))+
        (L.HasNote(FogWatch::Both)?TEXT("已归档 · 泊灯号对照记录"):
        S.MapId?TEXT("已归档 · 北调度查找原频段"):
        L.HasNote(FogWatch::Radio)?TEXT("已归档 · 个人机已接通"):
        L.Count(FogWatch::Cell)?TEXT("已归档 · 泊灯号可修个人机"):TEXT("已归档 · 修复还缺 1 枚旧式电芯"));
    else if(S.Watch.bCopied)Note=TEXT("笔记未带回 · 可回窗台重记");
    else if(Forward)Note=L.LineRuns<=3?TEXT("已解锁 · ")+FString(Fog::LineJob(S.Line.Leg).Unlock):TEXT("复线交件已记入履历");
    else if(Gift!=INDEX_NONE)Note=TEXT("委托奖励 · ")+FogStore::Label(Gift);
    else if(!Job&&S.Contract>=0)Note=TEXT("委托未完成 · ")+FString(Fog::ContractInfo(S.Contract,S.Chapter).Name);
    else if(!Won)Note=TEXT("可重新配装");
    else if(!Saved)Note=TEXT("本次空手撤离");
    else Note=FString::Printf(TEXT("连续撤离 %d    最佳 %d    声望 %d"),L.Streak,L.HighStreak,L.Standing());
    if(!Note.IsEmpty())Type(Note,A,Y+545,557,17,!S.bSaved?Alert:Accent,Heavy);
    if(Paid)
    {
        Type(FString::Printf(TEXT("出发前  %s"),*Credit(Receipt.Opening)),A,Y+581,250,16,Paper);
        Type(FString::Printf(TEXT("现有余额  %s"),*Credit(L.Credits)),A+252,Y+581,305,18,Ivory,Heavy,1);
    }
    else Type(FString::Printf(TEXT("当前余额  %s"),*Credit(L.Credits)),A,Y+581,557,17,Paper);
    if(!S.bSaved)ActionButton(A,Y+617,556,56,TEXT("Enter  重试保存"),EKeys::Enter);
    else
    {
        const FString Home=Won?FString(TEXT("Enter   返回基地")):FString(TEXT("Enter   返回船舱"));
        if(Won&&!Receipt.Waiting)ActionButton(A,Y+617,218,56,Home,EKeys::Enter);
        else Box(A,Y+617,218,56,Home,EKeys::Enter);
        Box(A+227,Y+617,164,56,TEXT("F6  训练场"),EKeys::F6);
        Box(A+400,Y+617,157,56,TEXT("Q  委托"),EKeys::Q);
    }
    Panel(B-23,Y+97,1,577,Rule);
    if(Paid)
    {
        Glyph(Receipt.bMap?Icon::Gate:Icon::Crate,B,Y+101,24,Brass);
        Type(Receipt.bMap?TEXT("行动路线"):TEXT("物资去向"),B+36,Y+114,143,21,Ivory,Heavy);
        Box(B+424,Y+96,166,36,Receipt.bMap?TEXT("M   物资清单"):TEXT("M   现场地图"),EKeys::M);
        if(!Receipt.bMap)
        {
            if(Receipt.Pages()>1)
            {
                Box(B+187,Y+96,70,36,TEXT("上一页"),EKeys::Left);
                Type(FString::Printf(TEXT("%d / %d"),Receipt.Page+1,Receipt.Pages()),B+259,Y+114,74,18,Paper,Dial,.5f);
                Box(B+336,Y+96,70,36,TEXT("下一页"),EKeys::Right);
            }
            const int Offset=Receipt.Page*FFogReceipt::PageSize;
            // Keep current holdings distinct from this trip's gains and losses.
            Panel(B,Y+143,319,43,SteelPlate);
            Panel(B+321,Y+143,269,43,SeaInk);
            Type(TEXT("本局变化"),B+10,Y+164,145,16,Paper,Heavy);
            Type(TEXT("带回"),B+178,Y+164,68,15,Moss,Heavy,.5f);
            Type(TEXT("已失去"),B+244,Y+164,74,15,Warm,Heavy,.5f);
            Type(TEXT("柜内"),B+322,Y+164,84,15,Paper,Heavy,.5f);
            Type(TEXT("随身"),B+410,Y+164,84,15,Paper,Heavy,.5f);
            Type(TEXT("待转入"),B+500,Y+164,90,15,Brass,Heavy,.5f);
            for(int I=0;I<FFogReceipt::PageSize&&Receipt.Rows.IsValidIndex(Offset+I);++I)
            {
                const auto& Row=Receipt.Rows[Offset+I];
                const float TopY=Y+187+I*40;
                if(I%2==0)Panel(B,TopY,590,40,Opacity(TabFill,.52f));
                if(Row.Safe)Glyph(Icon::BoxLock,B+6,TopY+10,19,Warm);
                Type(FogStore::Label(Row.Kind),B+(Row.Safe?31:10),TopY+20,Row.Safe?141:162,16,Ivory,Heavy);
                auto CellValue=[&](int Amount,int Centre,FLinearColor Tone)
                {
                    Type(Amount?FString::FromInt(Amount):FString(TEXT("—")),B+Centre-34,TopY+20,68,18,
                        Amount?Tone:Ash,Amount?Dial:Body,.5f);
                };
                CellValue(Row.Received,212,Moss); CellValue(Row.Lost,283,Alert);
                CellValue(Row.Shelf,364,Paper); CellValue(Row.Worn,452,Paper); CellValue(Row.Waiting,545,Brass);
            }
            if(Receipt.Rows.IsEmpty())
            {
                Glyph(Icon::Bag,B+273,Y+266,44,Ash);
                Type(TEXT("暂无物资"),B,Y+340,590,19,Ash,Heavy,.5f);
            }
            Panel(B,Y+470,590,1,Rule);
            LedgerLeaf(B,Y+479,590,47,SeaInk,Receipt.Waiting?Warm:Moss,.1f);
            Type(FString::Printf(TEXT("已保管 %d 件 · 含原有"),Receipt.Shelf+Receipt.Worn),B+10,Y+502,302,16,Paper,Heavy);
            Type(FString::FromInt(Receipt.Shelf),B+324,Y+502,80,20,Ivory,Dial,.5f);
            Type(FString::FromInt(Receipt.Worn),B+412,Y+502,80,20,Ivory,Dial,.5f);
            Type(FString::FromInt(Receipt.Waiting),B+505,Y+502,80,20,Receipt.Waiting?Warm:Ash,Dial,.5f);
            const int Ask=Fog::Requested(L);
            const bool Offer=L.Delivery!=L.Returns&&L.Stock[Ask]>=2;
            FString State;
            if(Receipt.Waiting)State=FString::Printf(TEXT("另有 %d 件待转入 · 去储物柜腾出空间"),Receipt.Waiting);
            else if(W.SafeCount())State=FString::Printf(TEXT("保险保留 %d 件"),W.SafeCount());
            if(Receipt.Borrowed)State+=(State.IsEmpty()?TEXT(""):TEXT("    "))+FString::Printf(TEXT("借用归还 %d 件"),Receipt.Borrowed);
            if(State.IsEmpty()&&Val)State=FString::Printf(TEXT("普通物资估值 %s · 未出售"),*Credit(Val));
            if(!State.IsEmpty())Type(State,B,Y+551,590,16,Receipt.Waiting?Warm:Paper);
            if(Offer)Type(FString::Printf(TEXT("收购报价    %s ×2   %s · 待交付"),Fog::Goods(Ask).Title,*Credit(Fog::Offer(L))),
                B,Y+583,590,16,Paper,Heavy);
            else if(L.Delivery!=L.Returns)Type(FString::Printf(TEXT("本期收购    %s ×2 · 还缺 %d 件"),Fog::Goods(Ask).Title,2-L.Stock[Ask]),
                B,Y+583,590,16,Ash);
        }
        if(Receipt.Waiting)ActionButton(B,Y+617,204,56,TEXT("Tab   整理储物柜"),EKeys::Tab);
        else Box(B,Y+617,204,56,TEXT("Tab   储物柜"),EKeys::Tab);
        Box(B+213,Y+617,174,56,TEXT("B   收购交付"),EKeys::B);
        if(Won)Box(B+396,Y+617,194,56,TEXT("N   出发准备"),EKeys::N);
        else Box(B+396,Y+617,194,56,TEXT("E   重新配装"),EKeys::E);
        if(!Receipt.bMap)return;
    }
    FogMap(PC,Run,B,Y+(Paid?145:100),590,Paid?302:420,true);
    const float LogTop=Y-(Paid?76.f:0.f);
    Glyph(Icon::File,B,LogTop+542,22,Brass);
    Type(TEXT("现场记录"),B+31,LogTop+554,91,17,Paper,Heavy);
    const bool HasReserveGun=W.Worn.Rank[FogStore::OtherPrimary]!=0;
    const bool ShowKit=HasReserveGun||W.Worn.Wardrobe()!=0;
    if(ShowKit)
    {
        Type(!Paid?TEXT("行动配装"):Won?TEXT("带回装备"):TEXT("装备去向"),B,LogTop+632,99,17,Paper,Heavy);
        const int CoreSlots=FogStore::Slots+int(HasReserveGun);
        const int VisibleSlots=CoreSlots+int(W.Worn.Rank[FogStore::SideSlot]>0);
        const float Cell=480.f/VisibleSlots;
        for(int J=0;J<VisibleSlots;++J)
        {
            const int I=J==CoreSlots?FogStore::SideSlot:HasReserveGun&&J>0?(J==1?FogStore::OtherPrimary:J-1):J;
            const int Kind=I==FogStore::OtherPrimary?FogStore::Primary:I;
            const int Q=W.Worn.Rank[I];
            const float At=B+112+Cell*J;
            Panel(At,LogTop+601,Cell-4,56,Q?TabFill:Shade);
            if(!Q)continue;
            const bool Kept=Won||I==FogStore::Safe;
            const auto Tone=!Paid||Q<0?Ash:Kept?Moss:Alert;
            const auto& Item=W.Worn.Details[I];
            Model(FogStore::OutfitModel(Kind,Q,Item.Mod,Item.Sight),At+1,LogTop+601+(60-Cell)*.5f,Cell-6);
            Panel(At,LogTop+656,Cell-4,2,Tone);
            const TCHAR* Caption=Kind==FogStore::Vest?TEXT("背心"):Kind==FogStore::Rig?TEXT("胸挂"):FogStore::Name(Kind);
            Type(!Paid?Caption:Q<0?TEXT("归还"):Kept?TEXT("保留"):TEXT("失去"),
                At,LogTop+669,Cell-4,14,Tone,Body,.5f);
        }
    }
    for(int I=0;I<FMath::Min(S.Events.Num(),ShowKit?2:4);++I)
    {
        const float T=LogTop+554+I*32;
        const float In=Reveal(.47f+I*.125f);
        Panel(B+136,T-3,6,6,Opacity(I?Ash:Accent,In));
        Type(S.Events[I],B+158,T+5*(1-In),434,16,Opacity(I==0?Accent:Paper,In));
    }
}
