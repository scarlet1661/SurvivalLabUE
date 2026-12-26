#include "FogService.h"
#include "FogExitRows.h"
#include "RidgeController.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogGoal.h"
#include "FogWatch.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "FogStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Engine/World.h"
#include "FogInk.h"

void ARidgeHUD::KitTabs(ARidgeController* PC,float X,float Y)
{
    const bool Kit=PC->Page==EFogPage::Inventory;
    const bool Body=PC->Page==EFogPage::Health;
    const bool Orders=PC->Page==EFogPage::FieldOrders;
    Box(X+490,Y+18,114,42,TEXT("F2  图鉴"),EKeys::F2);
    if(Kit)Box(X+612,Y+18,106,42,TEXT("E  配装"),EKeys::E);
    if(!Orders)Box(X+726,Y+18,108,42,TEXT("L  防具"),EKeys::L);
    Box(X+842,Y+18,130,42,PC->KeyName(EKeys::Tab)+TEXT("  背包"),EKeys::Tab,Kit);
    const auto* Run=PC->Fog();
    const auto* Patient=Run&&Run->bReady&&!Run->R().Runners.IsEmpty()?&Run->Player().Condition:nullptr;
    if(Patient)
    {
        const FString Risk=FFogFieldFeed::Danger(Run->Player());
        Type((Risk.IsEmpty()?FString(Fog::FieldName(Run->R().MapId)):Risk)+TEXT("    /    ")+Fog::Time(Run->TimeLeft()),
            X+248,Y+41,225,16,Risk.IsEmpty()?FogStyle::Ash:FogStyle::Alert,FogStyle::Heavy,1);
    }
    const bool Pending=Patient&&Patient->Obscured();
    Box(X+980,Y+18,151,42,Pending&&!Body?PC->KeyName(EKeys::B)+TEXT("  检查伤势"):PC->KeyName(EKeys::B)+TEXT("  健康"),EKeys::B,Body);
    if(Pending||(!Body&&Patient&&Patient->Sim.S.Bleeding()))
        Panel(X+980,Y+58,151,2,Pending?FogStyle::Brass:FogStyle::Alert);
    Box(X+1139,Y+18,135,42,PC->KeyName(EKeys::U)+TEXT("  任务"),EKeys::U,Orders);
    // The hit rectangles and key labels never travel with the accent.
    if(Kit||Body||Orders)
    {
        const float Span=Kit?130.f:Body?151.f:135.f;
        const float Start=X+(Kit?842:Body?980:1139);
        const float Shown=Span*(.22f+.78f*FMath::SmoothStep(0.f,1.f,OpenPaper));
        Panel(Start+(Span-Shown)*.5f,Y+18,Shown,3,FogStyle::Brass);
    }
}

void ARidgeHUD::FieldOrders(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f;
    const float L=X+26,A=X+839;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    if(S.City()){StreetMap(PC,Run);return;}
    const auto& Book=PC->Voyage()->Ledger;
    const auto& Desk=FogWatch::Desk(S.MapId);
    const bool Filed=Book.HasNote(FogWatch::Site(S.MapId));
    const bool Note=FogWatch::CanMark(S,Book);
    const bool Signed=FogGoal::Contract(S);
    const bool OnJob=FogGoal::Following(S,6),OnLine=FogGoal::Following(S,7);
    PaperWindow(X,Y,1298,706,TEXT("任务"),FString());
    KitTabs(PC,X,Y);
    auto Row=[&](int Index,EFogGlyph Pic,const FString& Category,const FString& Title,const FString& Detail,
        const FString& Action,const FKey& Key)
    {
        const float H=Y+101+Index*143;
        const bool Active=Key!=EKeys::Invalid;
        const bool Lit=(Index==0&&OnJob)||(Index==1&&OnLine);
        const auto Tint=Index==0?SeaGlass:Index==1?Brass:Index==2?Steel:Moss;
        LedgerLeaf(L,H,784,129,Lit?SelectedInk:Shade,Tint,Lit?.14f:Active?.065f:.033f);
        Glyph(Pic,L+22,H+21,24,Tint);
        Type(Category,L+60,H+33,496,17,Index<2?Tint:Paper,Heavy);
        Type(Title,L+22,H+67,539,23,Ivory,Heavy);
        Type(Detail,L+22,H+103,539,17,Paper);
        if(Active)Box(L+574,H+42,188,47,Action,Key,Lit);
        else Type(Action,L+566,H+65,185,16,Ash,Heavy,1);
    };
    const int Gate=Signed&&W.Body.IsValid()&&W.IsActive()?Run->ParcelGate(W):INDEX_NONE;
    const bool Ready=Signed&&Gate>=0&&Run->Open(Gate,W)&&Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,Gate);
    const FString Status=S.bPractice?TEXT("演练不计进度"):Ready?TEXT("可以撤离交付"):TEXT("达标后撤离交付");
    Row(0,Icon::File,Signed?FString(TEXT("行动委托   /   "))+Status:FString(TEXT("行动委托   /   未接取")),
        Signed?FString(Fog::ContractInfo(S.Contract,S.Chapter).Name):FString(TEXT("自由行动")),
        Signed?Run->OrderBrief():Run->HasLoad(W)?FString(TEXT("携带物资撤离")):FString(TEXT("收集物资，选择撤离口")),
        Signed?PC->KeyName(EKeys::Seven)+(OnJob?TEXT("  追踪中"):TEXT("  追踪委托")):PC->KeyName(EKeys::Two)+TEXT("  撤离口"),Signed?EKeys::Seven:EKeys::Two);
    Row(1,Icon::Route,FString(TEXT("复线行动   /   "))+FogGoal::Relay(S),Fog::LineJob(S.Line.Leg).Title,Run->ParcelBrief(),
        S.Line.bGone?FString(TEXT("已结束")):PC->KeyName(EKeys::Eight)+(OnLine?TEXT("  追踪中"):TEXT("  追踪复线")),S.Line.bGone?EKeys::Invalid:EKeys::Eight);
    Row(2,Icon::Radio,TEXT("泊灯号   /   17:40"),
        Filed?FString(TEXT("档案已收录")):S.Watch.bCopied?FString(TEXT("笔记已收好")):FString(Desk.Name),
        S.Watch.bCalled?FString(Desk.Recording):Filed?FString(FogWatch::Note(S.MapId)):FString(TEXT("等待船上联络")),
        Note?TEXT("J  追踪记录"):S.Watch.bCopied?TEXT("待带回"):Filed?TEXT("已归档"):TEXT("可选"),Note?EKeys::J:EKeys::Invalid);
    const auto Goal=FogWorks::ShortGoal(Book,&W,INDEX_NONE,S.bPractice);
    const auto Next=FogWorks::NextLead(Book,S,W,W.Body->FootPoint());
    Row(3,Icon::Module,TEXT("船上制造"),Goal.IsEmpty()?FString(TEXT("未指定备料")):Goal,
        Next>=0?FString::Printf(TEXT("候选位置    %02d 号箱    /    数量未知"),Next+1):FString(TEXT("回舰后可调整制造目标")),
        Next>=0?TEXT("V  标记材料"):TEXT("备料单"),Next>=0?EKeys::V:EKeys::Invalid);
    Wash(A,Y+101,433,557,SeaInk,Shade,true);
    ChartPrint(A,Y+101,433,63,.61f,.71f);
    Panel(A,Y+101,121,2,SeaGlass);
    Type(S.bRouteMuted?TEXT("已取消追踪"):OnJob?TEXT("委托路线"):OnLine?TEXT("复线接力"):S.MarkNode>=0?TEXT("地图标记"):TEXT("行动路线"),A+23,Y+137,192,21,Ivory,Heavy);
    Box(A+222,Y+115,197,40,S.bRouteMuted?TEXT("Backspace  恢复追踪"):TEXT("Backspace  取消追踪"),EKeys::BackSpace);
    FogMap(PC,Run,A+17,Y+173,399,292,false);
    const int Target=Run->Objective();
    const auto* Bin=S.Cache(Target);
    Glyph(Icon::Pin,A+22,Y+499,20,Moss);
    Type(S.bRouteMuted?FString(TEXT("选择任务可重新追踪")):Bin&&Bin->bSupply?FString(TEXT("到站补给")):Run->PlaceName(Target),A+59,Y+509,224,19,Moss,Heavy);
    if(!S.bRouteMuted)Type(FString::Printf(TEXT("%.0f 米"),.01*FVector::Dist2D(W.Body->FootPoint(),Run->Spot(Target))),A+285,Y+509,121,16,Paper,Heavy,1);
    Type(OnLine?Fog::LineDetail(S,W):OnJob?FString(Fog::ContractInfo(S.Contract,S.Chapter).Text):
        Signed?FString(TEXT("委托和复线可在同一局完成")):Fog::Condition(S),A+24,Y+552,386,17,Paper);
    Box(A+22,Y+587,389,49,PC->KeyName(EKeys::M)+TEXT("  查看地图与撤离条件"),EKeys::M,true);
}

void ARidgeHUD::FieldOverview(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    const float A=32,T=34,Span=366;
    const float Remaining=Run->TimeLeft();
    const float End=FMath::Clamp(float(PC->OverviewEnd-GetWorld()->GetRealTimeSeconds()),0.f,6.f);
    const bool HasForecast=FogWatch::Early(S);
    Wash(A,T,Span,HasForecast?331:298,Opacity(Carbon,.94f),Opacity(Carbon,.76f));
    Panel(A,T,Span*End/6,2,Paper);
    Glyph(Icon::Clock,A+17,T+17,21,Paper);
    Type(Fog::FieldName(S.MapId),A+49,T+28,164,22,Ivory,Heavy);
    Type(Fog::Time(Remaining),A+225,T+28,Span-242,26,Remaining<60?Alert:Ivory,Dial,1);
    Type(Fog::DistrictAt(W.Body->FootPoint(),S.MapId),A+17,T+60,155,16,Paper);
    Type(S.bPractice?FString(TEXT("无损演练")):Fog::Grade(S.Level),A+171,T+60,Span-189,15,Ash,Body,1);
    Panel(A+17,T+79,Span-34,1,Rule);
    FFogExitRows ExitRows;
    for(int I=0;I<(S.City()?2:5);++I)
    {
        const int Gate=I+Fog::West;
        const bool Open=Run->Open(Gate,W);
        const auto Color=Run->GateReady(Gate,W)?Moss:Open?Brass:Ash;
        const float H=T+101+I*31;
        Glyph(Open?Icon::Gate:Icon::BoxLock,A+18,H-8,16,Color);
        Type(Run->PlaceName(Gate),A+42,H,116,17,Color,Heavy);
        ExitRows.Rows.Add({Run->GateNote(Gate,W),Color});
    }
    ExitRows.Draw(*this,A+168,T+101,Span-183,31);
    Panel(A+17,T+246,Span-34,1,Rule);
    Type(Fog::Quiet(S)?FString(TEXT("静默中")):S.MapId==1?Fog::Basin::State(S.Elapsed):FString(TEXT("距浓雾")),
        A+17,T+271,216,16,Steel);
    Type(Fog::Time(Fog::WeatherChange(S)),A+237,T+271,Span-255,18,Steel,Dial,1);
    if(HasForecast)Type(FogWatch::Forecast(S),A+17,T+306,Span-34,16,Warm);
}

void ARidgeHUD::FieldVitals(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    using B=FFogBodyState;
    const auto& Me=Run->Player();
    const auto& State=Me.Condition;
    const float A=44,H=Height-133,L=A+29,Span=214;
    const float Total=Me.Body->Vitals->Status.Stamina;
    const FLinearColor Pearl(.914f,.92f,.884f),Stone(.595f,.669f,.638f),Orange(.847f,.552f,.264f);
    const bool Hidden=State.Obscured();
    const FLinearColor Health=Hidden?Stone:Me.Link<30?Alert:Me.Link<60?Warm:Pearl;
    const FLinearColor Glass(.004f,.012f,.016f,.68f);
    const FLinearColor Hand=State.Hold<23?Orange:Steel,Move=Total<20?Orange:SeaGlass;
    FogInk::FFieldInk Lines(*this,*Canvas);
    // Both readouts share an unbroken, feathered lower exposure.
    Wash(0,Height-188,Width,188,Ghost,Opacity(Carbon,.455f),true);
    Vignette(A+101,H+57,391,155,Opacity(Carbon,.67f));
    auto Rail=[&](float Y,float Size,float Amount,FLinearColor Tint)
    {
        const float Reach=FMath::Clamp(Amount*.01f,0.f,1.f)*Span;
        // Place the dark lip beneath the painted segment so the reserve
        // remains readable against the open sky, sunlit roofs and sea foam.
        Panel(L-1,Y-1,Span+2,Size+2,Opacity(Dark,.62f));
        Panel(L,Y,Span,Size,Opacity(Pearl,.24f));
        if(Reach>.01f)Panel(L,Y,Reach,Size,Tint);
        if(Size>=6.f&&!Hidden)
            for(int I=1;I<4;++I)Panel(L+I*.25f*Span-.75f,Y,1.5f,Size,Opacity(Dark,.59f));
    };
    bool bHasCarePrompt=false;
    const auto Trace=Hidden?Stone:Me.Link<30?Alert:FLinearColor(.388f,.88f,.717f);
    if(PC->Page==EFogPage::Field&&!PC->RemedyOpen())
    {
        const FString Risk=FFogFieldFeed::Danger(Me);
        const FString Vision=State.VisionHint();
        const bool Warning=!Risk.IsEmpty();
        if(Warning)
        {
            bHasCarePrompt=true;
            const auto Tint=Hidden?Orange:Alert;
            Plate(A-3,H-41,245,34,Opacity(Carbon,.91f),5);
            Panel(A-3,H-41,3,34,Tint);
            Type(Risk,A+9,H-24,111,18,Tint,Heavy);
            KeyTag(A+123,H-24,36,PC->KeyName(EKeys::B));
            Type(Hidden?TEXT("检查伤势"):TEXT("处理伤势"),A+166,H-24,76,16,Pearl,Heavy);
        }
        if(!Vision.IsEmpty())
        {
            const float At=H-(Warning?78.f:38.f);
            Wash(A-3,At,224,31,Opacity(Carbon,.84f),Ghost);
            Panel(A-3,At+2,3,27,Orange);
            Type(Vision,A+7,At+15,210,17,Warm,Heavy);
        }
    }
    const float Centre=H+22;
    const int Begin=B::Points-State.Recorded;
    Type(Hidden?FString(TEXT("—")):FString::FromInt(FMath::CeilToInt(Me.Link)),A-4,H+16,71,46,Health,EFogFace::Watch);
    Panel(A+72,H+8,1,23,Opacity(Pearl,.31f));
    for(int I=1;!Hidden&&I<B::Points;++I)
    {
        const float X=A+85+84.f*I/(B::Points-1);
        Lines.Line(X-84.f/(B::Points-1),Centre-State.Sample(I-1)*15.5f,X,Centre-State.Sample(I)*15.5f,
            Opacity(Trace,I<Begin?.27f:.43f+.57f*I/B::Points),1.38f);
    }
    if(!Hidden&&State.Recorded)
    {
        const float Last=Centre-State.Sample(B::Points-1)*15.5f;
        Panel(A+166,Last-2,4,4,Trace);
    }
    if(Hidden)Type(bHasCarePrompt?FString(TEXT("暂无读数")):PC->KeyName(EKeys::B)+TEXT("    检查伤势"),A+87,H+18,172,18,Pearl,Heavy);
    else Type(FString::FromInt(FMath::RoundToInt(State.Beat)),A+170,H+18,40,24,Trace,EFogFace::Watch,1);
    if(!Hidden)Type(Run->Sighting()?TEXT("次/分"):TEXT("BPM"),A+216,H+20,40,15,Opacity(Trace,.95f),Run->Sighting()?Heavy:EFogFace::Watch);
    const float K0=A+2;
    Panel(K0,H+44,15,5,Health);Panel(K0+5,H+39,5,15,Health);
    Rail(H+43,7,Hidden?0.f:Me.Link,Health);
    Rail(H+67,4.f,Total,Move);
    Rail(H+87,4.f,State.Hold,Hand);
    // Wing and support symbols use a common 16-unit grid.
    Lines.Line(K0,H+65,K0+15,H+65,Move,1.75f);
    Lines.Line(K0+6,H+69,K0+13,H+69,Move,1.65f);
    Lines.Line(K0+7,H+73,K0+15,H+65,Move,1.75f);
    Lines.Line(K0+3,H+73,K0+8,H+73,Move,1.85f);
    Lines.Line(K0,H+86,K0+3,H+92,Hand,1.82f);
    Lines.Line(K0+3,H+92,K0+12,H+92,Hand,1.82f);
    Lines.Line(K0+12,H+92,K0+15,H+86,Hand,1.82f);
    Lines.Line(K0+3,H+85,K0+12,H+85,Hand,2.2f);
    int N=0;
    for(int I=0;!Hidden&&I<B::Count;++I)
    {
        const auto& Injury=State.Injuries[I];
        if(!Injury.Present())continue;
        const bool Off=Injury.Disabled(),Flow=Injury.Bleed>0.f;
        const auto Color=Off||Injury.Major>0?Alert:Orange;
        // Keep the site readable even when a fracture and bleeding coexist.
        // Two columns end before the central action prompt at 1366 logical px.
        const float X=A+254+(N%2)*80,Y=H+56-(N/2)*31;
        ++N;
        Wash(X,Y,76,27,Opacity(Glass,.57f),Opacity(Glass,.77f),true);
        Type(B::Name(I),X+23,Y+13,50,15,Pearl,Heavy,.5f);
        if(Off)
        {
            Lines.Line(X+7,Y+7,X+18,Y+19,Alert,2.3f);
            Lines.Line(X+18,Y+7,X+7,Y+19,Alert,2.3f);
        }
        else if(Injury.Breaks)
        {
            Lines.Line(X+15,Y+5,X+8,Y+13,Color,2.3f);
            Lines.Line(X+8,Y+13,X+16,Y+13,Color,2.f);
            Lines.Line(X+16,Y+13,X+9,Y+21,Color,2.3f);
        }
        else if(Flow)
        {
            const FVector2D Drop[]={{12,5},{17,14},{16,18},{12,20},{8,18},{7,14},{12,5}};
            for(int J=1;J<UE_ARRAY_COUNT(Drop);++J)
                Lines.Line(X+Drop[J-1].X,Y+Drop[J-1].Y,X+Drop[J].X,Y+Drop[J].Y,Color,1.86f);
        }
        else
        {
            Lines.Line(X+7,Y+13,X+18,Y+13,Color,2.2f);
            Lines.Line(X+12.5f,Y+7,X+12.5f,Y+19,Color,2.2f);
        }
        if(Flow)Panel(X,Y+25,76,2,Alert);
        else Panel(X,Y+26,76,1,Opacity(Color,.48f));
    }
    OnscreenCount=OnscreenModel=INDEX_NONE;
    OnscreenTicks=0;
    OnscreenFeed.Reset();
    // A sidearm may be the only weapon. Keep its binding visible even before
    // the first draw, when there are no rifle/ammo figures on screen.
    if(Me.Worn.Rank[FogStore::SideSlot]&&Me.Activity==EFogActivity::None)
    {
        const bool Out=Me.Body->bSideOut;
        const bool Safe=Me.Body->bRangeSafe&&!Out;
        const FString Key=PC->KeyName(EKeys::Nine);
        const FString Hint=Safe?TEXT("进入射区可拔枪"):Key+(Out?TEXT("   收起手枪"):TEXT("   取出手枪"));
        Vignette(Width-103,H+5,181,51,Opacity(Carbon,.56f));
        Type(Hint,Width-245,H+5,201,15,Safe?Stone:Paper,Heavy,1);
    }
    if(Me.Body->HandlingKnife())
    {
        const auto& P=Me.Body->Pose;
        const float X=Width-44;
        Vignette(X-44,H+85,184,100,Opacity(Carbon,.61f));
        Type(TEXT("船用刀"),X-119,H+27,119,24,Pearl,Heavy,1);
        Type(Me.Body->bKnifeOut?PC->KeyName(EKeys::Zero)+TEXT("  收刀"):FString(TEXT("收刀中")),X-121,H+56,121,16,Stone,Body,1);
        Panel(X-108,H+81,108,2,Opacity(Stone,.25f));
        Panel(X-108,H+81,108*(P.BladeSwing>=0.f?P.BladeSwing:P.Blade),2,Orange);
    }
    else if(Me.Activity==EFogActivity::Toss)
    {
        // The piece in hand is reserved in its pouch until release. Do not
        // add it twice or include matching supplies stored in the backpack.
        const auto& Job=Me.Toss;
        OnscreenModel=FogStore::Model(Job.Kind);
        OnscreenCount=0;
        for(int Id:Me.Worn.Pouches)OnscreenCount+=Id==Job.Kind;
        OnscreenFeed=Job.bFlying?TEXT("已投出"):Job.bLow?TEXT("低抛"):TEXT("高抛");
        const float X=Width-44,Row=H+52;
        Vignette(X-97,H+66,351,141,Opacity(Carbon,.70f));
        Type(FString::Printf(TEXT("%02d"),OnscreenCount),X-210,Row-4,73,69,
            OnscreenCount?Pearl:Stone,EFogFace::Watch);
        Type(FogStore::Label(Job.Kind),X-132,Row-14,133,20,Pearl,Heavy,1);
        Type(OnscreenFeed,X-72,Row+11,74,16,Job.bFlying?Stone:Orange,Heavy,1);
        const float Arc=Job.bLow?4.f:14.f;
        for(int I=0;I<12;++I)
        {
            const float U=I/12.f,V=(I+1)/12.f;
            Lines.Line(X-123+54*U,Row+17-Arc*4*U*(1-U),X-123+54*V,Row+17-Arc*4*V*(1-V),
                Job.bFlying?Stone:Orange,2.f);
        }
        Panel(X-206,Row+31,206,2,Opacity(Stone,.35f));
    }
    else if(Me.bEquipped||Me.Body->bSideOut)
    {
        const bool Short=Me.Body->bSideOut;
        const int Well=Me.Worn.Details[FogStore::SideSlot].Seated;
        const int RoundsLeft=Short?FogStore::Rounds(Well):Me.Charge;
        const int AmmoType=Short?FogStore::Family(Well):Me.LoadedType;
        const bool Seated=Short?Well>=0:Me.bMagazine;
        const bool Semi=Short||Me.bSemi;
        OnscreenModel=Short?FogStore::OutfitModel(FogStore::SideSlot,Me.Worn.Rank[FogStore::SideSlot]):FogStore::OutfitModel(FogStore::Primary,Me.Worn.Rank[0],Me.Worn.RifleStyle(),Me.Worn.ViewStyle());
        // A fresh magazine is seated visually before the swap can be committed.
        // Draw the pending stroke without advertising rounds as ready to fire.
        const bool Stroke=Short?Me.Body->Pose.PistolReload>=0.f:Me.Chambering();
        const bool Uncertain=!Short&&!Stroke&&Me.CountView.Unknown(Run->R().Elapsed,RoundsLeft);
        OnscreenCount=Stroke?INDEX_NONE:Uncertain?-2:RoundsLeft;
        const auto Font=EFogFace::Watch;
        const auto Active=Uncertain?Orange:RoundsLeft==0?Alert:RoundsLeft<=3?Warm:Pearl;
        const FString Current=Uncertain?FString(TEXT("?")):FString::Printf(TEXT("%02d"),RoundsLeft);
        const FString Title=Short?FogStore::Variant(FogStore::SideSlot,Me.Worn.Rank[FogStore::SideSlot]):Me.Worn.Rank[0]<0?FString(TEXT("借用步枪")):FogStore::Variant(FogStore::Primary,Me.Worn.Rank[0]);
        if(Stroke)OnscreenFeed=Short?TEXT("换匣中"):TEXT("上膛中");
        else if(!Seated)OnscreenFeed=TEXT("未装匣");
        else if(!RoundsLeft)OnscreenFeed=TEXT("空膛");
        else {OnscreenFeed=FogStore::Series(AmmoType).Name;OnscreenFeed+=TEXT("弹");}
        const float X=Width-44;
        Vignette(X-97,H+66,351,141,Opacity(Carbon,.70f));

        // Keep the digits legible over the rear sight on a narrow lens.
        if(PC->ViewDegrees<85)Vignette(X-175,H+49,104,75,Opacity(Carbon,(85-PC->ViewDegrees)*.032f));
        const float Row=H+52;
        const float Y=Row+33;
        const int CapacityTicks=Seated&&!Stroke?(Short?12:Me.ActiveCapacity):0;
        OnscreenTicks=Uncertain?0:CapacityTicks;
        const float SpanX=206.f;
        const float BeginX=X-SpanX;
        if(Stroke)
        {
            Panel(BeginX,Row+6,21,4,Orange);
            Panel(BeginX+26,Row+6,21,4,Orange);
        }
        else
    {
        Type(Current,BeginX-18,Row-4,73,69,Active,Font);
        if(Seated&&!Uncertain)Type(TEXT("发"),BeginX+56,Row+9,17,14,Pearl,Body);
    }
        Type(Title,X-132,Row-15,133,20,Pearl,Heavy,1);
        const auto FeedInk=Stroke?Warm:RoundsLeft?Pearl:Alert;
        Type(OnscreenFeed,X-61,Row+11,62,15,FeedInk,Body,1);
        Type(Semi?TEXT("单发"):TEXT("全自动"),X-109,Row+11,46,14,Orange,Body);
        if(Seated&&!Stroke&&RoundsLeft>0)
            Panel(X-54,Row+23,54,2,RoundTint(AmmoType));
        for(int I=0;I<(Semi?1:3);++I)
        {
            const float Px=X-128+I*5;
            Lines.Line(Px,Row+16,Px+3.4f,Row+6,Orange,2.6f);
        }
        if(Stroke)
        {
            Panel(BeginX,Y,SpanX,2,Opacity(Orange,.28f));
            Panel(BeginX,Y,SpanX*FMath::Clamp(Short?Me.Body->Pose.PistolReload:1.f-Me.ActivityLeft/Me.MagPass.RackTime(),0.f,1.f),2,Orange);
        }
        else if(Uncertain||!CapacityTicks)
        {
            Panel(BeginX,Y,SpanX,2,Uncertain?Opacity(Orange,.55f):Alert);
        }
        else
        {
            // Five-round groups on the long strip, groups of four on the
            // short strip. No tick count or last-round warning when unknown.
            const int Group=CapacityTicks>15?5:4;
            const float Gap=2.f,Extra=3.f;
            const float Unit=(SpanX+Gap-Extra*((CapacityTicks-1)/Group))/CapacityTicks;
            Panel(BeginX-1,Y-4,SpanX+2,9,Opacity(Dark,.54f));
            for(int I=0;I<CapacityTicks;++I)
            {
                const float X0=BeginX+Unit*I+Extra*(I/Group);
                const bool Loaded=I<RoundsLeft;
                Panel(X0,Y-(Loaded?3.f:1.f),Unit-Gap,Loaded?7.f:5.f,Loaded?I<3?Orange:Pearl:Opacity(Ash,.51f));
            }
        }
    }
    Lines.Render();
    if(PC->OverviewVisible())FieldOverview(PC,Run);
}
