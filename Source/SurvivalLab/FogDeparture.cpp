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
#include "Engine/Texture2D.h"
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
    if(PC->FirstSteps.bGuide){PC->FirstSteps.Guide(*this,*PC);return;}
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
    // Keep one starting-point action with the photo and the watch with its clock.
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
        const auto Next=V->Shift==EFogShift::Live?TEXT("T  转夜班"):V->Shift==EFogShift::Night?TEXT("T  转日班"):TEXT("T  同步");
        Box(X+W-130,T+46,130,36,Next,EKeys::T,V->Shift!=EFogShift::Live);
        const float Row=T+186;
        const bool Hot=Over(X,Row,W,42);
        const float Light=Highlight(X,Row,Hot);
        LedgerLeaf(X,Row,W,42,FMath::Lerp(SeaInk,SelectedInk,Light),SeaGlass,.09f+.14f*Light);
        KeyTag(X+14,Row+21,32,TEXT("O"),Hot);
        Type(TEXT("选择起点"),X+61,Row+21,W-112,21,Hot?Warm:Ivory,Heavy);
        Glyph(Icon::Next,X+W-34,Row+12,18,Hot?Warm:SeaGlass);
        Buttons.Add({{X,Row},{W,42},EKeys::O});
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
            Type(Practice?TEXT("演练不计进度"):Guild>=0?TEXT("委托与复线可同局完成"):TEXT("自由行动 · 复线可选"),X+114,Tasks+10,W-114,15,Ash,Body,1);
        }
        const float Base=Tasks+45+67*I;
        Glyph(I?Icon::Route:Icon::File,X+2,Base-11,22,Tag);
        const bool AmmoBonus=!I&&Job.Ammo!=INDEX_NONE&&!Practice;
        Type(I?Task.Title:Job.Name,X+37,Base,AmmoBonus?109:198,20,Ivory,Heavy);
        if(I||Guild>=0)
        {
            const FString Payout=TEXT("+ ")+Credit(I?Task.Price+Rank*320:Job.Reward+Rank*240);
            const float AmountWidth=AmmoBonus?FMath::Min(116.f,FMath::CeilToFloat(TypeWidth(Payout,19,Dial))+2.f):116.f;
            Type(Payout,X+366-AmountWidth,Base,AmountWidth,19,Tag,Dial,1);
            if(AmmoBonus)Type(TEXT("+ ")+FogStore::Label(Job.Ammo),X+150,Base,210-AmountWidth,15,Moss,Body,1);
        }
        else if(AmmoBonus)Type(TEXT("+ ")+FogStore::Label(Job.Ammo),X+150,Base,216,15,Moss,Body,1);
        const bool Scheduled=Saved?S.Line.bScheduled:Leg==L.LineRuns%3;
        const auto About=I?(Scheduled?TEXT("复线   /   取橙箱 · 到站核验 · 撤离"):TEXT("复线   /   本区加单 · 只结酬金")):
            Guild<0?TEXT("未接委托 · 自选撤离口"):TEXT("委托   /   达标后撤离交付");
        Type(!Saved&&Over(X,Base-18,W,60)?(I?Task.Unlock:Job.Text):About,X+37,Base+25,W-38,15,Tag);
        if(!I)Panel(X+35,Base+45,W-36,1,Faint);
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

    PC->FirstSteps.Departure(*this,*PC,Short,Clip,Register);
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
    Box(InCabin?Mid-70:Mid-124,Card,InCabin?140:91,42,TEXT("F1  指南"),EKeys::F1);
    if(!Saved)Box(InCabin?Mid-246:Mid-258,Card,InCabin?164:128,42,PC->bDepartureHints?
        TEXT("H  隐藏提示"):TEXT("H  恢复提示"),EKeys::H);
    const float ActorX=InCabin?Mid+82:Mid-26,ActorW=InCabin?164:127;
    if(PC->PersonalStory&&PC->PersonalStory->Fixed())
        Type(TEXT("面容已固定"),ActorX,Card+21,ActorW,17,Paper,Heavy,.5f);
    else
    {
        Box(ActorX,Card,ActorW,42,Silver?TEXT("V  Silver H"):TEXT("V  06  行动员"),EKeys::V);
        Glyph(Icon::Next,ActorX+ActorW-31,Card+12,18,Ash);
    }
}

void ARidgeHUD::Itinerary(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const int Map=PC->PreviewField;
    const bool Street=Fog::DistrictRaid(Map);
    const int Guild=PC->PanelReturn==EFogPage::Contracts?PC->Choice:V->Contract;
    const bool Commission=Guild>=0&&Guild<Fog::Guilds;
    const auto& Job=Fog::ContractInfo(Guild,Commission?V->Ledger.Completed[Guild]:0);
    // West arrival, nearest return and a named next stop on each survey.
    // A landmark is a direction, never a path through a wall.
    struct FLeg { FVector2D Gate;const TCHAR* First;const TCHAR* Beyond; };
    static const FLeg Legs[]={
        {{-5010,0},TEXT("向东到中庭"),TEXT("沿东街去市场与货场")},
        {{-5010,0},TEXT("向东到闸心"),TEXT("沿南堤岸去东泵房")},
        {{-4530,-2360},TEXT("向东到监管仓库外街"),TEXT("穿过货运站去南线接驳")},
        {{-4590,-2280},TEXT("向东进 1F 值班厅"),TEXT("从楼梯下到 B1 可进实验室")},
        {{-4590,-2080},TEXT("向东到 06 门禁台"),TEXT("过档案机房去核心区")},
        {{-4570,-2210},TEXT("沿校园大道去救济点"),TEXT("过失物招领去远岬站")}
    };
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    static_assert(UE_ARRAY_COUNT(Legs)==Fog::FieldCount&&UE_ARRAY_COUNT(Keys)==Fog::FieldCount);
    const auto& Leg=Legs[Map];
    const FVector Start(Street?-4640:-4820,0,0);
    const TCHAR* Place=Fog::DistrictAt(Start,Map);
    const TCHAR* Gate=Street?Fog::FStreet::Exit(Map,false):TEXT("01  西门");
    const float X=(Width-1296)*.5f,Y=(Height-768)*.5f;
    Panel(0,0,Width,Height,FogBlack);
    Wash(0,0,Width,Height,SeaInk,Carbon,true);
    Glyph(Icon::Route,X,Y+43,35,Brass);
    Type(TEXT("行程图"),X+50,Y+60,161,35,Ivory,Heavy);
    Type(FString(TEXT("当前起点    /    "))+Fog::FieldName(V->MapId),X+209,Y+64,437,18,Paper);
    Type(TEXT("1 - 6    /    左右预览"),X+954,Y+63,342,17,Paper,Body,1);
    for(int I=0;I<Fog::FieldCount;++I)
    {
        const float A=X+I*218;
        const bool Hot=Over(A,Y+108,206,56);
        LedgerLeaf(A,Y+108,206,56,Map==I?SelectedInk:Shade,Map==I?Warm:Ash,Hot?.26f:.08f);
        KeyTag(A+13,Y+136,27,FString::FromInt(I+1),Hot||Map==I);
        const bool Current=I==V->MapId;
        Type(Fog::FieldName(I),A+53,Y+136,Current?109:145,21,Map==I?Warm:Ivory,Heavy);
        if(Current)Type(TEXT("当前"),A+163,Y+136,36,15,SeaGlass,Heavy,.5f);
        if(Map==I)Panel(A,Y+161,206,3,Brass);
        Buttons.Add({{A,Y+108},{206,56},Keys[I]});
    }
    const float A=X+872,T=Y+188,W=848,H=454;
    const float Span=Street?16000.f:Map==1?11420.f:18260.f,High=Street?8100.f:8340.f;
    const float K=FMath::Min(W/Span,H/High),L=X+(W-Span*K)*.5f,B=T+(H-High*K)*.5f;
    auto At=[&](FVector2D P){return FVector2D(L+K*((Street?5500:5710)+P.X),T+H*.5f+K*P.Y);};
    Panel(X,T,W,H,Shade);
    auto* Survey=Street?SiteImage(Map,true):Map==1?BasinPlan.Get():RidgePlan.Get();
    if(Survey)DrawTexture(Survey,Left+L*Scale,Top+B*Scale,Span*K*Scale,High*K*Scale,
        0,0,1,1,FLinearColor(.45f,.62f,.65f),BLEND_Opaque);
    Panel(X,T,W,H,Opacity(Carbon,.18f));
    auto Flag=[&](FVector2D P,EFogGlyph IconId,FString Name,FLinearColor Color,float Dy)
    {
        const float Base=P.Y+Dy;
        Ink(P.X,P.Y,P.X,Base,Dark,4);
        Ink(P.X,P.Y,P.X,Base,Color,2);
        Plate(P.X-13,P.Y-13,26,26,Carbon,6);
        Glyph(IconId,P.X-10,P.Y-10,20,Color);
        Plate(P.X-7,Base-18,198,36,Carbon,5);
        Panel(P.X-7,Base-17,4,34,Color);
        Type(Name,P.X+10,Base,172,17,Color,Heavy);
    };
    // North Ridge and the basin start less than two metres east of the west gate.
    // Offset the label instead of covering both symbols at survey scale.
    if(Street)Flag(At(Leg.Gate),Icon::Gate,Gate,SeaGlass,-47);
    else
    {
        const auto P=At(Leg.Gate);
        Ink(P.X,P.Y,P.X,P.Y-51,SeaGlass,2);
        Plate(P.X-8,P.Y-69,135,36,Carbon,5);
        Glyph(Icon::Gate,P.X+2,P.Y-61,20,SeaGlass);
        Type(Gate,P.X+34,P.Y-51,92,17,SeaGlass,Heavy);
    }
    Flag(At(FVector2D(Start)),Icon::Compass,FString(TEXT("起点    "))+Place,Warm,53);
    if(Map==Fog::Hall)Flag(At(FVector2D(Fog::FStreet::Lower())),Icon::Route,TEXT("B1    去实验室"),Ivory,-47);
    Plate(X+W-71,T+10,59,59,Carbon,6);
    Type(TEXT("N"),X+W-68,T+27,53,16,Ivory,Heavy,.5f);
    Ink(X+W-49,T+54,X+W-41,T+39,Brass,3);
    Ink(X+W-41,T+39,X+W-33,T+54,Brass,3);
    LedgerLeaf(A,T,424,H,Shade,SeaGlass,.045f);
    Type(Fog::FieldName(Map),A+20,T+38,274,29,Ivory,Heavy);
    const bool Chosen=Map==V->MapId;
    Plate(A+304,T+21,100,34,Chosen?SeaGlass:Brass,5);
    Type(Chosen?TEXT("当前起点"):TEXT("预览"),A+304,T+38,100,17,Dark,Heavy,.5f);
    Panel(A+20,T+70,384,1,Rule);
    Glyph(Icon::Compass,A+21,T+89,23,Brass);
    Type(Place,A+58,T+100,334,21,Warm,Heavy);
    Type(Leg.First,A+58,T+134,334,20,Ivory,Heavy);
    Type(Leg.Beyond,A+58,T+166,344,17,Paper);
    Panel(A+20,T+197,384,1,Rule);
    Glyph(Icon::Gate,A+21,T+220,23,SeaGlass);
    Type(FString(TEXT("最近返航    /    "))+Gate,A+58,T+232,354,20,SeaGlass,Heavy);
    Type(Street?TEXT("向北走，带物资停留 7 秒"):TEXT("向西走，带物资停留 7 秒"),A+58,T+265,355,17,Paper);
    Type(Street?Fog::FStreet::Advice(Map,false):TEXT("首次、最后 90 秒或达成货运条件开放"),A+58,T+296,348,16,Paper);
    Panel(A+20,T+325,384,1,Rule);
    Glyph(Icon::File,A+21,T+352,23,Ash);
    Type(Job.Name,A+58,T+364,344,21,Ivory,Heavy);
    Type(Street&&Commission?TEXT("本区自由行动，保留原委托"):Job.Text,A+58,T+404,346,17,Street&&Commission?Warm:Paper);
    // A second tap must hit empty space on the underlying departure screen.
    Box(X,Y+669,122,52,TEXT("Esc  返回"),EKeys::Escape);
    ActionButton(X+134,Y+665,234,60,TEXT("Enter  选为起点"),EKeys::Enter);
    Type(TEXT("仅选择起点，回到整备后出击"),X+398,Y+695,550,17,Paper);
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
    Type(TEXT("橙箱接力 · 可与委托同局完成"),X+652,Y+121,375,17,SeaGlass);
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
        Type(Current?V->bTrackLine?TEXT("已追踪"):TEXT("当前一段"):Done?TEXT("已送达"):TEXT("待接力"),A+283,B+171,115,17,Tint,Heavy,1);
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
    Type(FString(TEXT("装备背包，按 "))+PC->KeyName(EKeys::F)+TEXT(" 搜橙箱，再按 ")+PC->KeyName(EKeys::Eight)+TEXT(" 接单。每 12 秒广播位置，失联掉箱。"),X+127,Y+637,678,17,Ivory);
    Type(TEXT("按当前路线核验并撤离才推进复线。未核验带箱撤离只领 280 CR。"),X+127,Y+674,663,16,Paper);
    Type(V->bPractice?TEXT("演练不保存进度"):TEXT("按顺序完成三段任务后可再次接力，解锁效果只生效一次。"),X+127,Y+707,672,15,V->bPractice?Warm:Ash);
    ActionButton(X+876,Y+644,420,70,Active.Field==0?TEXT("Enter  追踪北岭中转箱"):
        Active.Field==1?TEXT("Enter  追踪沉泵湾中转箱"):TEXT("Enter  追踪当前区中转箱"),EKeys::Enter);
}
