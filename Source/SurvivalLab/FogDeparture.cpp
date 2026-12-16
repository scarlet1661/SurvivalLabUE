#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Engine/Texture2D.h"
#include "Misc/EngineVersion.h"

void ARidgeHUD::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()!=NM_Standalone)return;
    Vistas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Line/T_Districts.T_Districts"));
    CargoSet=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Line/T_Cargo.T_Cargo"));
}
void ARidgeHUD::Vista(int32 Field,float X,float Y,float W,float H)
{
    if(!Vistas||W<=0||H<=0)return;
    const float Aspect=2.f*Vistas->GetSizeX()/FMath::Max(1,Vistas->GetSizeY());
    const float U=FMath::Min(.99f,W/H/Aspect*.99f),V=FMath::Min(.49f,H/W*Aspect*.49f);
    DrawTexture(Vistas,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,.5f-.5f*U,.25f+.5f*Field-.5f*V,U,V);
}
void ARidgeHUD::StockArt(int32 Id,float X,float Y,float D)
{
    if(!CargoSet){CargoIcon(Id,X,Y,D,FogStyle::Warm);return;}
    DrawTexture(CargoSet,Left+X*Scale,Top+Y*Scale,D*Scale,D*Scale,
        (Id%4)*.25f+.005f,(Id/4)*.5f+.01f,.24f,.48f);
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
    const bool Story=Leg==L.LineRuns%3;
    const float Y=(Height-700)*.5f;
    const float Pad=FMath::Clamp((Width-1280)*.5f,44.f,176.f);
    const float A=Pad,End=Width-Pad,B=End-385,Mid=Width*.5f;
    const FLinearColor E(.003f,.006f,.008f,.996f),Wall(.0035f,.008f,.009f,.937f),Clear(.004f,.008f,.007f,0);
    Wash(0,0,A+318,Height,E,Wall);
    Wash(A+318,0,Mid-A-318,Height,Wall,Clear);
    Wash(Mid,0,B-Mid+70,Height,Clear,Wall);
    Wash(B+70,0,Width-B-70,Height,Wall,E);
    Wash(0,0,Width,Height*.265f,Carbon,Clear,true);
    Wash(0,Height-198,Width,198,Clear,Carbon,true);
    Mark(A,Y+2,55,Brass);
    Label(TEXT("雾线撤离"),A+72,Y+2,39,Ivory);
    Label(TEXT("FOGLINE     /     07"),A+263,Y+19,16,Brass);
    Label(TEXT("UE ")+FEngineVersion::Current().ToString(EVersionComponent::Patch),A+263,Y+42,13,Ash);
    Label(Credit(L.Credits),B,Y+12,27,Ivory);
    if(!Saved)Box(B+173,Y+6,129,44,TEXT("Tab   仓库"),EKeys::Tab);
    Box(End-73,Y+6,73,44,TEXT("设置"),EKeys::P);
    Ink(A,Y+74,End,Y+74,Faint);
    Vista(Map,A,Y+101,385,163);
    Wash(A,Y+124,385,140,Clear,FLinearColor(.003f,.005f,.008f,.97f),true);
    Panel(A,Y+101,57,30,Brass);
    Label(Map?TEXT("02"):TEXT("01"),A+28,Y+104,19,Dark,true);
    Label(Map?TEXT("沉泵湾"):TEXT("北岭转运站"),A+17,Y+184,34,Ivory);
    Label(Map?TEXT("TIDAL BASIN    /    双渠泵站"):TEXT("NORTH RIDGE    /    铁路货场"),A+18,Y+229,15,Ivory);
    if(!Saved)Box(A+260,Y+208,110,40,TEXT("D   换区"),EKeys::D);
    Label(TEXT("环境"),A,Y+294,17,Ash);
    Label(Fog::Grade(Rank),A+68,Y+285,28,Rank==2?Warm:Ivory);
    if(!Saved)
    {
        Box(A+264,Y+280,55,43,TEXT("<"),EKeys::Left);
        Box(A+330,Y+280,55,43,TEXT(">"),EKeys::Right);
    }
    Label(FString::Printf(TEXT("%s       对手 %d 人      夜渡概率 %d%%"),
        *Fog::Time(Saved?S.Limit-S.Elapsed:540-Rank*60),Fog::Skill(Rank).Count,Fog::VisitorChance(Rank)),A,Y+339,18,Paper);
    const int N=Saved?S.Freight:L.Returns%3;
    const bool Intro=Saved?S.bIntroduction:Fog::Intro(L,Map);
    Label(Intro?TEXT("首次行动可从西门返回，东门常开。"):N==0?TEXT("西门需两区取货，东门常开。"):N==1?
        TEXT("西门需南线回执，东门常开。"):TEXT("西门需中继登记且货重不超 8 kg。"),A,Y+377,17,Intro?Moss:Ash);
    Ink(A,Y+427,A+385,Y+427,Rule);
    Label(Fog::Sponsor(Guild),A,Y+452,16,Ash);
    Label(Job.Name,A,Y+485,28,Ivory);
    if(Guild>=0)Label(TEXT("+ ")+Credit(Job.Reward+Rank*240),A+254,Y+494,19,Moss);
    Label(Job.Text,A,Y+532,17,Paper);
    if(!Saved)Box(A,Y+574,385,45,TEXT("Q      更换委托"),EKeys::Q);
    else Label(TEXT("继续时保留计时、对手和本局物资。"),A,Y+587,17,Paper);
    Box(A,Y+652,171,43,TEXT("F6    训练场"),EKeys::F6);
    Label(FString::Printf(TEXT("成功撤离    %d / %d"),L.Returns,L.Expeditions),A+200,Y+663,17,Paper);
    Label(Story?FString::Printf(TEXT("复线行动     %02d   /   03"),Leg+1):FString(TEXT("本地加单    /    非主线")),B,Y+106,17,Warm);
    if(!Saved)Box(End-132,Y+95,132,39,V->bTrackLine?TEXT("M    已追踪"):TEXT("M    路线图"),EKeys::M,V->bTrackLine);
    for(int I=0;I<3;++I)
    {
        const float T=B+I*131;
        Panel(T,Y+149,123,4,I<L.LineRuns%3?Moss:I==L.LineRuns%3?Brass:Rule);
    }
    Label(Task.Title,B,Y+175,29,Ivory);
    Label(TEXT("+ ")+Credit(Task.Price+Rank*320),B+252,Y+184,19,Warm);
    Label(Leg==0?TEXT("从 02 号箱接单，在中继台核验后撤离。"):Leg==1?
        TEXT("取 11 号箱，登记 A、签收 B 后撤离。"):Map?TEXT("取 13 号箱，到回声舱同步后撤离。"):
        TEXT("取 03 号箱，到回声舱同步后撤离。"),B,Y+221,17,Paper);
    Label(!Story?(Map?TEXT("D    前往北岭推进复线"):TEXT("D    前往沉泵湾推进复线")):
        L.LineRuns<3?FString(TEXT("首次完成   /   "))+Task.Unlock:
        FString::Printf(TEXT("线路全通    /    已交付 %d 次"),L.LineRuns),B,Y+259,16,Story?Moss:Warm);
    Ink(B,Y+307,End,Y+307,Rule);
    Label(TEXT("携行方案"),B,Y+337,16,Ash);
    Label(Loadout(Kit),B,Y+369,27,Ivory);
    if(!Saved)
    {
        Box(End-121,Y+360,55,43,TEXT("<"),EKeys::Up);
        Box(End-55,Y+360,55,43,TEXT(">"),EKeys::Down);
    }
    Label(FString::Printf(TEXT("修复贴 ×%d    护盾 %d    水袋 ×1    %d 格"),
        (Kit==1?3:1)+(Device==Fog::Spare?1:0)+L.SparePatch(),(Kit==2?40:0)+(Device==Fog::Spare?24:0),
        20+L.Tier*3+L.BonusSpace()+(Device==Fog::Carrier?5:0)),B,Y+419,17,Paper);
    if(!Saved)Box(B,Y+459,385,43,Device>=0?FString(TEXT("R    工坊     /    "))+Fog::Recipe(Device).Name:TEXT("R    工坊     /    未装配组件"),EKeys::R);
    else Label(TEXT("携行配置已锁定"),B,Y+473,18,Paper);
    if(!Saved)Box(B,Y+536,171,43,Practice?TEXT("G    无损演练"):TEXT("G    正式行动"),EKeys::G,Practice);
    else Label(Practice?TEXT("演练暂存"):TEXT("行动暂存"),B,Y+548,19,Warm);
    Label(Saved?TEXT("已付费"):TEXT("费用    ")+Credit(V->Fee()),B+226,Y+546,18,Ivory);
    Label(Saved?TEXT("关闭游戏后，本次暂存将失效。"):Practice?TEXT("练习不收费，物资和任务进度不保存。"):
        Device>=0?TEXT("出发消耗组件，失联会丢失未保护物资。"):TEXT("撤离后入库，失联会丢失未保护物资。"),B,Y+593,16,Ash);
    ActionButton(B,Y+635,385,63,Saved?TEXT("Enter     继续行动"):Practice?TEXT("Enter     开始演练"):TEXT("Enter     出击"),EKeys::Enter);
    Box(Mid-115,Y+651,230,44,Silver?TEXT("V    Silver H   /   外观"):TEXT("V    06 行动员   /   外观"),EKeys::V);
    if(!V->Report.IsEmpty())
    {
        Panel(Mid-300,Y+73,600,43,Carbon);
        Label(V->Report,Mid,Y+84,17,Warm,true);
    }
}

void ARidgeHUD::LinePlan(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const int Completed=V->Ledger.LineRuns;
    const int Now=Completed%3;
    const float X=(Width-1230)*.5f,Y=(Height-674)*.5f;
    PaperWindow(X,Y,1230,674,TEXT("复线行动"),TEXT("RELAY   /   带着核验过的中转箱撤离"));
    Box(X+1044,Y+19,155,44,TEXT("Esc    返回"),EKeys::Escape);
    for(int I=0;I<3;++I)
    {
        const auto& Task=Fog::LineJob(I);
        const int Map=Task.Field<0?V->MapId:Task.Field;
        const bool Active=I==Now;
        const float A=X+31+397*I;
        const auto Color=Active?Warm:I<Now?Moss:Ash;
        const float B=Y+109;
        Vista(Map,A,B,374,143);
        if(!Active)Panel(A,B,374,143,FLinearColor(.005f,.007f,.008f,.47f));
        Panel(A,B,91,33,Active?Brass:Shade);
        Label(I==0?TEXT("01   北岭"):I==1?TEXT("02   泵湾"):TEXT("03   两区"),A+11,B+7,16,Active?Dark:Ivory);
        Panel(A,B+142,374,3,Active?Brass:Rule);
        Label(Task.Title,A,B+166,27,Ivory);
        Label(Active?TEXT("进行中"):I<Now?TEXT("已送达"):TEXT("待接力"),A+288,B+174,17,Color);
        Label(Task.Brief,A,B+216,16,Paper);
        Label(FString::Printf(TEXT("核验交件  %d CR       %d 秒内  +%d"),
              Task.Price+320*V->Level,int(Task.Seconds),Task.Express),A,B+256,16,Color);
        Ink(A,B+300,A+374,B+300,Rule);
        Label(Completed>I?TEXT("已解锁"):TEXT("首次交件"),A,B+321,16,Completed>I?Moss:Ash);
        Label(Task.Unlock,A+110,B+319,18,Ivory);
    }
    const auto& Active=Fog::LineJob(Now);
    Ink(X+30,Y+491,X+1199,Y+491,Rule);
    Label(TEXT("搜索橙箱后按 8 接单。每 12 秒广播一次位置，途中失联会掉箱。"),X+32,Y+517,18,Paper);
    Label(TEXT("可先带箱撤离，领取 280 CR 保底。只有核验后撤离才能推进复线。"),X+32,Y+552,17,Ash);
    Label(V->bPractice?TEXT("演练不会保存成果。"):FString::Printf(TEXT("正式交件    %d     /     完整复线    %d 轮"),Completed,Completed/3),
        X+31,Y+614,17,Brass);
    ActionButton(X+809,Y+575,387,66,Active.Field==0?TEXT("Enter    追踪北岭中转箱"):
        Active.Field==1?TEXT("Enter    追踪沉泵湾中转箱"):TEXT("Enter    在当前地图追踪中转箱"),EKeys::Enter);
}
