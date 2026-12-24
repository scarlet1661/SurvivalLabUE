#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogSun.h"
#include "FogCabin.h"
#include "FogCabinStores.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Misc/App.h"
#include "Misc/EngineVersion.h"

void ARidgeHUD::BeginPlay()
{
    Super::BeginPlay();
    SetupArtwork();
    if(GetNetMode()==NM_Standalone&&FApp::CanEverRender()&&!IsRunningCommandlet())BuildDisplays();
}
void ARidgeHUD::Departure(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const auto& S=V->Round;
    const bool Saved=V->Suspended();
    const int Map=Saved?S.MapId:V->MapId;
    const int Rank=Saved?S.Level:V->Level;
    const int Guild=Saved?S.Contract:V->Contract;
    const int Chapter=Saved?S.Chapter:Guild>=0?L.Completed[Guild]:0;
    const auto& Job=Fog::ContractInfo(Guild,Chapter);
    const int Kit=Saved?S.Kit:V->Kit;
    const int Device=Saved?S.Outfit:V->Module;
    const bool Practice=Saved?S.bPractice:V->bPractice;
    const bool Silver=PC->Runner()->IsSilver();
    const int Leg=Saved?S.Line.Leg:Fog::LineLeg(L,Map);
    const auto& Task=Fog::LineJob(Leg);
    const float Mid=Width*.5f, X=Mid-648.f, Y=(Height-768.f)*.5f;
    const float B=Mid+280.f, W=368.f;
    const auto Due=Saved?S.Paid:V->Fee();
    if(PC->bFitDrag&&CursorPos.X>=0&&CursorPos.Y>=0)PC->MoveFitDrag(CursorPos);
    // The fixed cabin view uses the real floor, lighting and shadows. Only
    // a blocked training-ground preview needs the offscreen subject.
    const auto* Ch=PC->Runner();
    const auto Focus=Ch->FootPoint()+FVector(0,0,96);
    bShelteredFit|=(!PC->Quarters||!PC->Quarters->Inside())&&FVector::DistSquared(Ch->LastCam,Focus)<FMath::Square(403.);
    if(bShelteredFit)
    {
        Panel(0,0,Width,Height,Dark);
        Wash(0,0,Width,Y+505,Dark,SteelPlate,true);
        Wash(0,Y+505,Width,Height-Y-505,SteelPlate,Carbon,true);
        for(int J=0;J<22;++J)
        {
            const float A=J/22.f;
            const float Half=104.f*FMath::Sqrt(1.f-A*A);
            Panel(Mid-Half,Y+652-J*.55f,2*Half,1.1f,Opacity(Dark,.52f*(1-A)));
            Panel(Mid-Half,Y+652+J*.55f,2*Half,1.1f,Opacity(Dark,.52f*(1-A)));
        }
        FVector2D Pins[FogStore::Slots]{};
        OutfitSubject(PC,Mid,Y+376,600,Pins);
    }
    // The ordinary training court retains its real shadow and orbit.
    Wash(0,0,X+364,Height,FogBlack,Opacity(Carbon,.95f));
    Wash(X+364,0,232,Height,Opacity(Carbon,.95f),Ghost);
    Wash(B-206,0,242,Height,Ghost,Opacity(Carbon,.95f));
    Wash(B+36,0,Width-B-36,Height,Opacity(Carbon,.95f),FogBlack);
    Wash(0,0,Width,Y+186,Carbon,Ghost,true);
    Wash(0,Y+563,Width,Height-Y-563,Ghost,FogBlack,true);
    NavBar(PC,X,0,1296);

    const float T=Y+104;
    // Destination, risk, and the return rule are a single decision.
    const bool City=Fog::DistrictRaid(Map);
    // Keep the horizon and approach route clear. The three actions live in
    // their own strip so changing watches cannot cover the time or the name.
    const float Photo=Saved?233.f:186.f;
    if(City)StreetCard(Map,X,T,W,Photo);
    else Scenic(Map,X,T,W,Photo,Map?.61f:.57f);
    const float Hour=V->CoastHour();
    const bool Evening=Hour<5.25f||Hour>=18.75f;
    if(Evening)Panel(X,T,W,Photo,FLinearColor(.011f,.034f,.078f,City?.32f:.49f));
    Wash(X,T,W,City?65:82,Opacity(Carbon,.98f),Ghost,true);
    Wash(X,T+Photo-93,W,93,Ghost,FogBlack,true);
    const float Reveal=FMath::SmoothStep(0.f,1.f,OpenPaper);
    Panel(X,T,W,1,Faint);
    Panel(X,T,52+92*Reveal,2,Brass);
    Plate(X+14,T+14,43,29,Brass,6);
    Type(FString::Printf(TEXT("%02d"),Map+1),X+14,T+28,41,22,Dark,Dial,.5f);
    Type(Fog::FieldCode(Map),X+68,T+28,159,18,Ivory,Dial);
    Plate(X+W-130,T+13,130,30,Opacity(Carbon,.95f),6);
    Type(FFogSun::Readout(Hour),X+W-126,T+28,116,16,Evening?Steel:Ivory,Heavy,1);
    Type(Fog::FieldName(Map),X+16,T+Photo-32,W-31,36,Ivory,Heavy);
    if(!Saved)
    {
        const int Street=City?(Map+1<Fog::FieldCount?Map+1:0):Fog::Tiger;
        const auto Next=V->Shift==EFogShift::Live?TEXT("T  转夜班"):V->Shift==EFogShift::Night?TEXT("T  转日班"):TEXT("T  同步");
        Box(X,T+187,90,40,TEXT("D  换区"),EKeys::D);
        Box(X+94,T+187,162,40,FString(TEXT("PgDn  "))+Fog::FieldName(Street),EKeys::PageDown,City);
        Box(X+260,T+187,108,40,Next,EKeys::T,V->Shift!=EFogShift::Live);
    }
    const auto Risk=Rank==0?Moss:Rank==1?Warm:Alert;
    LedgerLeaf(X,T+233,W,118,SeaInk,Risk,.066f);
    Glyph(Rank==0?Icon::Shield:Rank==1?Icon::Alert:Icon::Rain,X+16,T+249,28,Risk);
    Type(Fog::Grade(Rank),X+54,T+263,72,23,Ivory,Heavy);
    Meter(X+128,T+259,73,8,(Rank+1)/3.f,Risk,3);
    if(!Saved)
    {
        Box(X+W-112,T+244,44,38,TEXT("<"),EKeys::Left);
        Box(X+W-60,T+244,44,38,TEXT(">"),EKeys::Right);
    }
    else Type(S.bIncoming?TEXT("转场中"):TEXT("暂存中"),X+255,T+264,118,17,Warm,Heavy,1);
    Panel(X+16,T+294,W-32,1,Rule);
    const EFogGlyph Stats[]={Icon::Clock,Icon::People,Icon::Visitor};
    const TCHAR* Names[]={Saved?TEXT("剩余"):TEXT("时限"),TEXT("对手"),TEXT("夜渡")};
    const FString Readings[] = {Fog::Time(Saved?S.Limit-S.Elapsed:Fog::RaidLimit(Map)),
        FString::FromInt(Fog::Skill(Rank).Count),FString::Printf(TEXT("%d%%"),Fog::VisitorChance(Rank))};
    for(int I=0;I<3;++I)
    {
        const float A=X+17+I*116;
        Glyph(Stats[I],A,T+314,21,I==2?Risk:Ash);
        Type(Names[I],A+26,T+325,37,15,Paper);
        Type(Readings[I],A+65,T+324,51,21,I==2?Risk:Ivory,Dial);
    }
    const float Tasks=T+375;
    for(int I=0;I<2;++I)
    {
        const float Y0=Tasks+I*71;
        if(City)
        {
            LedgerLeaf(X,Y0,W,68,Shade,I?Warm:Moss,.04f);
            Glyph(Icon::Gate,X+15,Y0+22,24,I?Warm:Moss);
            Type(Fog::FStreet::Exit(Map,I!=0),X+55,Y0+19,W-139,17,Ivory,Heavy);
            Type(I?TEXT("4 秒"):TEXT("7 秒"),X+W-84,Y0+19,65,17,I?Warm:Moss,Heavy,1);
            Type(Fog::FStreet::Advice(Map,I!=0),X+55,Y0+46,W-67,15,Paper);
            continue;
        }
        // Read-only itinerary. Navigation lives in the same top strip as every other desk.
        const auto Tag=I&&V->bTrackLine?Warm:I?Steel:SeaGlass;
        if(!I)
        {
            Type(TEXT("本次目标"),X+1,Tasks+10,106,17,Paper,Heavy);
            Panel(X+96,Tasks+10,W-96,1,Rule);
        }
        const float Base=Tasks+50+54*I;
        Glyph(I?Icon::Route:Icon::File,X+2,Base-11,22,Tag);
        Type(I?Task.Title:Job.Name,X+37,Base,!I&&Job.Ammo!=INDEX_NONE&&!Practice?109:198,20,Ivory,Heavy);
        if(I||Guild>=0)
            Type(TEXT("+ ")+Credit(I?Task.Price+Rank*320:Job.Reward+Rank*240),X+250,Base,116,19,Tag,Dial,1);
        if(!I&&Job.Ammo!=INDEX_NONE&&!Practice)
            Type(TEXT("+ ")+FogStore::Label(Job.Ammo),X+150,Base,98,15,Moss,Body,1);
        if(!I)Panel(X+35,Base+27,W-36,1,Faint);
        if(!Saved&&Over(X,Base-24,W,48))Type(I?Task.Unlock:Job.Text,X+1,Tasks+163,W,15,Paper);
    }
    const auto* Me=Saved&&!S.Runners.IsEmpty()?&S.Runners[0]:nullptr;
    const auto& Gear=Me?Me->Worn:Saved?S.Fitted:V->Selected;
    const bool HaveBag=Gear.Rank[1]!=0,HaveLink=Gear.Rank[0]!=0;
    const float G=Y+177;
    int Ammo=Me?Me->Charge+FogStore::Rounds(Me->OtherMagazine):Gear.Borrowed()?6:Gear.LoadedRounds();
    bool Clip=Me?(Me->bMagazine||Me->OtherMagazine>=0):Gear.Borrowed()||Gear.HasMountedMagazine();
    for(int K:Gear.Pouches){Ammo+=FogStore::Rounds(K);Clip|=FogStore::IsMag(K);}
    const bool Short=HaveLink&&(!Ammo||!Clip);
    if(!Saved)
    {
        const bool MessageReady=L.HasNote(FogWatch::Both)&&!L.HasNote(FogWatch::Reply);
        const bool Tune=L.HasNote(FogWatch::North)&&!L.HasNote(FogWatch::Radio);
        for(int Row=0;Row<2;++Row)
        {
            const float RowY=Y+346+Row*86;
            const bool Hover=Over(B,RowY,W,76),Lit=Row?L.Recipe>=0:MessageReady||Tune;
            const float FocusLight=Highlight(B,RowY,Hover);
            const auto Tag=Lit?Brass:SeaGlass;
            LedgerLeaf(B,RowY,W,76,Shade,Tag,.03f+FocusLight*.18f);
            if(!Row)
            {
                ChartPrint(B+3,RowY+1,W-3,75,.85f,.50f,1.f);
                Wash(B+3,RowY+1,W-3,75,Opacity(SeaInk,.74f),Opacity(Carbon,.29f));
            }
            Panel(B,RowY,3,76,Opacity(Tag,Lit?1.f:.55f+FocusLight*.45f));
            const FString Detail=Row?(L.Recipe>=0?FogWorks::ShortGoal(L):FString()):
                MessageReady?TEXT("公用机有一条未接回电"):Tune?TEXT("个人机可维修    /    旧式电芯 × 1"):
                L.HasNote(FogWatch::Both)?TEXT("回电已收录"):L.HasNote(FogWatch::North)?TEXT("待收交班回执"):
                L.HasNote(FogWatch::East)?TEXT("待收北调度频段"):TEXT("");
            const float TitleY=RowY+(Detail.IsEmpty()?38:24);
            KeyTag(B+15,TitleY,24,Row?TEXT("N"):TEXT("J"),Hover);
            Type(Row?TEXT("制造与回收"):TEXT("值班角"),B+53,TitleY,228,19,Hover?Warm:Ivory,Heavy);
            if(!Row)Type(TEXT("17:40"),B+255,TitleY,74,21,Lit?Brass:Ash,Dial,1);
            Glyph(Icon::Next,B+W-32+4*FocusLight,TitleY-7,17,Hover?Brass:Paper);
            if(!Detail.IsEmpty())Type(Detail,B+16,RowY+54,W-32,16,Lit?Warm:Paper);
            Buttons.Add({{B,RowY},{W,76},Row?EKeys::N:EKeys::J});
        }
    }
    const auto StateInk=Short?Warm:HaveLink&&HaveBag?Moss:Ash;
    const float GearY=Y+104;
    LedgerLeaf(B,GearY,W,228,SeaInk,StateInk,.054f);
    const bool Refused=!PC->DepartureReason.IsEmpty();
    const bool Register=V->NeedsReport();
    const FString Reason=Refused?PC->DepartureReason:Register?FString(TEXT("领取出击配给")):V->DepartureBlock(false);
    const FString Weapon=Gear.Borrowed()?FString(TEXT("救济套装")):
        Gear.Rank[FogStore::Primary]>0?FogStore::Label(FogStore::Kind(FogStore::Primary,Gear.Rank[FogStore::Primary])):
        Gear.Rank[FogStore::SideSlot]>0?FString(TEXT("手枪")):
        Gear.Empty()?FString(!Saved&&Reason.IsEmpty()?TEXT("可空手出发"):TEXT("空手")):FString(TEXT("无主武器"));
    const bool EmptyPlan=!Saved&&Gear.Empty();
    const bool Offer=EmptyPlan&&V->CanBorrow();
    const float HeadY=GearY+(EmptyPlan&&!Offer?43:31);
    Glyph(Short?Icon::Alert:Icon::Kit,B+15,HeadY-12,24,StateInk);
    Type(Weapon,B+52,HeadY,171,22,Ivory,Heavy);
    if(HaveLink)
        Type(Short?(Clip?FString(TEXT("缺弹药")):FString(TEXT("缺弹匣"))):FString::Printf(TEXT("%d 发"),Ammo),
            B+224,HeadY,W-240,17,Short?Warm:Paper,Heavy,1);
    const FString KitState=Gear.Borrowed()?(Practice?FString(TEXT("借用旧步枪和小背包")):FString(TEXT("撤离时归还装备，保留战利品"))):
        Saved?FString(TEXT("配装已锁定")):EmptyPlan?FString(Offer?TEXT("配装页可借救济装"):TEXT("")):
        HaveBag?FogStore::Label(FogStore::Kind(FogStore::Pack,Gear.Rank[FogStore::Pack])):FString(TEXT("未带背包"));
    if(!KitState.IsEmpty())Type(KitState,B+52,GearY+62,W-68,16,Gear.Borrowed()?Warm:Paper);
    Panel(B+16,G+13,W-32,1,Rule);
    Glyph(Icon::Bag,B+15,G+33,24,HaveBag?SeaGlass:Ash);
    const bool Deferred=!Saved&&!HaveBag;
    if(Deferred||Saved)Type(Saved?TEXT("出发时补给"):TEXT("首次装备背包时发放"),B+52,G+40,201,15,Ash);
    Type(Loadout(Kit),B+52,G+(Deferred||Saved?68:55),198,20,Ivory,Heavy);
    if(!Saved&&!Gear.Borrowed())
    {
        Box(B+261,G+39,42,42,TEXT("<"),EKeys::Up);
        Box(B+310,G+39,42,42,TEXT(">"),EKeys::Down);
    }
    Panel(B+16,G+95,W-32,1,Rule);
    if(Device>=0)GearArt(Device,B+10,G+105,41);
    else Glyph(Icon::Module,B+16,G+113,23,Ash);
    Type(Device>=0?Fog::Recipe(Device).Name:TEXT("无组件"),B+52,G+125,W-68,17,Device>=0?Moss:Ash);
    const float PayY=Y+528;
    if(!Saved)Box(B,PayY,156,43,Practice?TEXT("G  无损演练"):TEXT("G  正式行动"),EKeys::G,Practice);
    else Type(Practice?TEXT("演练暂存"):TEXT("行动暂存"),B,PayY+21,150,19,Warm,Heavy);
    Type(Saved?TEXT("已付"):TEXT("携行费"),B+190,PayY+21,68,16,Ash,Body,1);
    Type(Credit(Due),B+262,PayY+21,106,22,!Saved&&L.Credits<Due?Alert:Paper,Dial,1);
    // Exclude exact cells already assigned to the departure. The carry
    // fee comes out first and an inspection can only use the balance left.
    const int StoredRounds=Saved||Practice?0:CabinStock::Contraband(L,V->LockerItems());
    if(StoredRounds)Type(TEXT("储物柜抽查 25%    ")+CabinStock::RiskText(StoredRounds,L.Credits-Due),B,PayY+79,W,15,Warm,Heavy,1);
    FString Note;
    if(Saved)Note=S.bIncoming&&!Practice?TEXT("随身物资已封存，抵达前可重试"):TEXT("退出游戏将丢失暂存");
    else if(Practice)Note=TEXT("演练不计进度，不保留战利品");
    else if(Device>=0||Kit||L.Duty.ExtraKit()||Over(B,G+13,W,80))
    {
        Note=FString::Printf(TEXT("急救包 ×%d"),L.IssuePatches(Kit,Device)+int(L.Duty.ExtraKit()));
        const int Plates=int(Kit==2)+int(Device==Fog::Spare);
        if(Plates)Note+=FString::Printf(TEXT("    插板 ×%d"),Plates);
        if(Device>=0)Note+=TEXT("    出发消耗 1 组件");
    }
    if(!Note.IsEmpty())Type(Note,B,PayY+57,W,16,Paper,Body,1);
    if(!Reason.IsEmpty())
    {
        const bool Detail=PC->bDepartureHints||Register||Over(B,Y+620,W,32);
        Glyph(Icon::Alert,B,Y+624,20,Warm);
        Type(Detail?Reason:FString(TEXT("查看出击条件")),B+29,Y+634,W-29,17,Warm,Heavy);
    }
    ActionButton(B,Y+655,W,62,S.bIncoming?TEXT("Enter  继续前往实验室"):Saved?TEXT("Enter  继续行动"):Practice?TEXT("Enter  开始演练"):Register?TEXT("Enter  去枪匠报到"):TEXT("Enter  出击"),EKeys::Enter);
    if(!V->Report.IsEmpty())StatusBand(Mid-226,Y+87,452,V->Report,Warm);
    const bool InCabin=PC->Quarters&&PC->Quarters->Inside();
    const float Bottom=InCabin?Y+594:Y+668;
    Buttons.Add({{Mid-223.,Y+92.},{446.,Bottom-Y-92.},EKeys::F12});
    const float Card=InCabin?Y+603:Y+675;
    if(InCabin)PC->Quarters->DrawDestinations(*this,Mid-246,Y+655,492);
    else if(!Saved&&!PC->bFitDrag)Box(Mid+108,Card,150,42,TEXT("I  局域网"),EKeys::I);
    if(PC->bFitDrag||Over(Mid-223,Y+92,446,Bottom-Y-92))
    {
        const float Tip=InCabin?Card-44:Saved||PC->bFitDrag?Card:Card-43;
        Glyph(Icon::Mouse,Mid+110,Tip+11,19,PC->bFitDrag?Warm:Paper);
        Type(TEXT("拖动旋转"),Mid+137,Tip+22,94,15,Paper);
    }
    if(!Saved)Box(InCabin?Mid-246:Mid-240,Card,InCabin?164:132,42,PC->bDepartureHints?
        TEXT("H  隐藏提示"):TEXT("H  恢复提示"),EKeys::H);
    const float ActorX=InCabin?Mid+82:Mid-98,ActorW=InCabin?164:196;
    if(PC->PersonalStory&&PC->PersonalStory->Fixed())
        Type(TEXT("面容已固定"),ActorX,Card+21,ActorW,17,Paper,Heavy,.5f);
    else
    {
        Box(ActorX,Card,ActorW,42,Silver?TEXT("V  Silver H"):TEXT("V  06  行动员"),EKeys::V);
        Glyph(Icon::Next,ActorX+ActorW-31,Card+12,18,Ash);
    }
}

void ARidgeHUD::LinePlan(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const int Completed=V->Ledger.LineRuns,Now=Completed%3;
    const float X=(Width-1296)*.5f,Y=(Height-768)*.5f;
    Panel(0,0,Width,Height,Veil);
    Wash(0,Height*.33f,Width,Height*.67f,Ghost,Carbon,true);
    NavBar(PC,X,0,1296);
    ChartPrint(X,Y+88,1054,58,.55f,.55f,.46f);
    Wash(X,Y+88,1054,58,Opacity(Carbon,.77f),Ghost);
    Type(TEXT("复线行动"),X+9,Y+116,192,35,Ivory,Heavy);
    Type(FString::Printf(TEXT("正式交件 %d 次    /    完成 %d 轮"),Completed,Completed/3),X+208,Y+121,433,17,Paper);
    Box(X+1152,Y+96,144,42,TEXT("Esc  返回"),EKeys::Escape);
    for(int I=0;I<3;++I)
    {
        const auto& Task=Fog::LineJob(I);
        const bool Current=I==Now,Done=I<Now;
        const float A=X+438*I,B=Y+164,W=420;
        const auto Tint=Current?Brass:Done?Moss:Ash;
        Plate(A,B,W,418,Current?SteelPlate:Shade,15);
        Scenic(I,A,B,W,199,I==2?.23f:.53f);
        if(!Current)Panel(A,B,W,199,Opacity(Carbon,Done?.30f:.53f));
        Wash(A,B+78,W,122,Ghost,Current?SteelPlate:Shade,true);
        Panel(A,B,W,4,Current||Done?Tint:Rule);
        Plate(A+16,B+17,113,33,Current?Brass:Carbon,7);
        Type(I==0?TEXT("01   北岭"):I==1?TEXT("02   沉泵湾"):TEXT("03   两区"),A+21,B+33,101,16,Current?Dark:Ivory,Heavy,.5f);
        Type(Task.Title,A+19,B+169,235,32,Ivory,Heavy);
        Type(Current?TEXT("进行中"):Done?TEXT("已送达"):TEXT("待接力"),A+283,B+171,115,17,Tint,Heavy,1);
        Type(Task.Brief,A+20,B+222,W-40,17,Paper);
        const int BoxId=I==0?2:I==1?11:V->MapId?13:3;
        Type(FString::Printf(TEXT("%02d 号箱"),BoxId),A+20,B+266,97,18,Ivory,Heavy);
        Glyph(Icon::Choice,A+126,B+255,22,Tint);
        Type(I==0?TEXT("中继台"):I==1?TEXT("A 站 · B 站"):TEXT("回声舱"),A+150,B+266,126,18,Ivory,Heavy,.5f);
        Glyph(Icon::Choice,A+274,B+255,22,Tint);
        Type(TEXT("撤离"),A+303,B+266,95,18,Ivory,Heavy,.5f);
        Panel(A+20,B+295,380,1,Rule);
        Type(TEXT("+ ")+Credit(Task.Price+320*V->Level),A+20,B+323,164,25,Tint,Dial);
        Type(FString::Printf(TEXT("%d 秒内加 %d CR"),int(Task.Seconds),Task.Express),A+175,B+324,224,16,Paper,Body,1);
        Glyph(Completed>I?Icon::Check:Icon::Award,A+18,B+365,24,Completed>I?Moss:Warm);
        Type(Completed>I?TEXT("已解锁"):TEXT("首通"),A+52,B+377,84,16,Completed>I?Moss:Warm);
        Type(Task.Unlock,A+142,B+377,257,17,Ivory,Heavy,1);
    }
    const auto& Active=Fog::LineJob(Now);
    GearArt(7,X+5,Y+616,102);
    Type(TEXT("搜索橙箱、装备背包后按 8 接单，持箱期间每 12 秒广播位置，途中失联会掉箱。"),X+127,Y+637,678,17,Ivory);
    Type(TEXT("带箱直接撤离可领 280 CR。核验后撤离才推进复线。"),X+127,Y+674,663,16,Paper);
    Type(V->bPractice?TEXT("演练不保存进度"):TEXT("按顺序完成三段任务后可再次接力，解锁效果只生效一次。"),X+127,Y+707,672,15,V->bPractice?Warm:Ash);
    ActionButton(X+876,Y+644,420,70,Active.Field==0?TEXT("Enter  追踪北岭中转箱"):
        Active.Field==1?TEXT("Enter  追踪沉泵湾中转箱"):TEXT("Enter  追踪当前区中转箱"),EKeys::Enter);
}
