#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::FogMenu(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& Who=Run->Player();
    if(PC->Page==EFogPage::Resolve)
    {
        const float X=(Width-1190)*.5f,Y=(Height-674)*.5f;
        const bool Win=Who.Outcome==EFogOutcome::Evacuated;
        const auto Accent=Win?Moss:Warm;
        const auto& L=PC->Voyage()->Ledger;
        const bool Earned=Win&&Fog::Fulfilled(S.Contract,S.Chapter,Who,S.Level,S.ExitUsed);
        const bool Paid=S.bSaved&&!S.bPractice;
        const int32 Kept=Paid?(Win?Who.Cargo.Num():Who.Protected>=0&&Who.Count(Who.Protected)?1:0):0;
        PaperWindow(X,Y,1190,674,Win?TEXT("成功撤离"):Who.Outcome==EFogOutcome::Expired?TEXT("行动超时"):
            Who.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("连接中断"),S.bPractice?TEXT("DEBRIEF     /     演练报告"):TEXT("DEBRIEF     /     行动结算"));
        const float A=X+36,B=X+563;
        Label(Win?Fog::Site(S.ExitUsed):TEXT("未能撤离"),A,Y+111,23,Accent);
        Label(FString::Printf(TEXT("用时  %s      移动  %.0f m      淘汰  %d"),*Fog::Time(S.Elapsed),S.Trip,Who.Tags),A,Y+156,18,Ash);
        Label(FString::Printf(TEXT("到访取货  %d 区     带回仓库  %d 件"),Who.CountAreas(),Kept),A,Y+196,18,Ivory);
        Ink(A,Y+239,A+466,Y+239,Rule);
        Label(Fog::ContractInfo(S.Contract,S.Chapter).Name,A,Y+267,21,Ivory);
        Label(S.Contract<0?TEXT("无委托"):Earned?TEXT("完成"):TEXT("未完成"),A+360,Y+266,20,Earned?Moss:Ash);
        Label(Fog::Status(S,Who),A,Y+304,17,Ash);
        auto Line=[&](int Index,const FString& Title,int N,FLinearColor Tint)
        {
            const float T=Y+356+Index*35;
            Label(Title,A,T,17,Paper);Label(Credit(N),A+290,T,18,Tint);
        };
        Line(0,TEXT("现场物资估值"),Who.Value(),Ivory);
        Line(1,TEXT("撤离及联运奖励"),S.Bonus-S.TaskReward-S.TravelReward,Paper);
        Line(2,TEXT("委托与探索奖励"),S.TaskReward+S.TravelReward,Warm);
        Line(3,TEXT("本次入场扣款"),-S.Paid,Ash);
        Line(4,TEXT("当前余额"),L.Credits,Accent);
        Label(!S.bSaved?PC->Voyage()->Report:S.bPractice?TEXT("演练不结算，仓库与余额保持不变。"):
            FString::Printf(TEXT("已保存     连续撤离  %d      最佳  %d      声望  %d"),L.Streak,L.HighStreak,L.Standing()),A,Y+553,16,S.bSaved?Ash:Alert);
        ActionButton(A,Y+598,289,49,S.bSaved?TEXT("Enter    返回基地"):TEXT("Enter    重试保存"),EKeys::Enter);
        if(S.bSaved)Box(A+303,Y+598,157,49,TEXT("F6    训练场"),EKeys::F6);
        FogMap(PC,Run,B,Y+114,591,417,true);
        Label(TEXT("现场记录"),B,Y+553,16,Ash);
        for(int I=0;I<FMath::Min(S.Events.Num(),3);++I)
            Label(S.Events[I],B+113,Y+553+I*32,16,I==0?Accent:Ivory);
        return;
    }
    Panel(0,0,Width,Height,Veil);
    const float X=(Width-780)*.5f,Y=(Height-626)*.5f;
    Panel(X,Y,780,626,Carbon);Panel(X,Y,780,3,Brass);
    if(PC->Page==EFogPage::Confirm)
    {
        Label(TEXT("放弃这次行动？"),X+43,Y+74,32,Brass);
        Label(S.bPractice?TEXT("练习进度会结束。"):TEXT("本局会按失败结算，只保留保险仓的物资。"),X+43,Y+170,19,Ivory);
        Label(TEXT("也可返回菜单，按 F6 暂存并回训练场。"),X+43,Y+218,17,Ash);
        Box(X+43,Y+371,694,52,TEXT("Esc    返回暂停菜单"),EKeys::Escape,true);
        Box(X+43,Y+449,694,52,TEXT("Enter    确认放弃"),EKeys::Enter);
    }
    else if(PC->Page==EFogPage::Instructions)
    {
        Label(TEXT("行动指南"),X+36,Y+27,29,Ivory);
        const TCHAR* Keys[]={TEXT("WASD  /  Caps"),TEXT("Shift  /  Z  /  空格"),TEXT("Q  E  /  Alt + A  D"),TEXT("按住中键  /  Alt + H"),TEXT("L  /  N  /  方向键"),TEXT("左键 或 J  /  右键 或 K"),TEXT("R  /  H  /  T"),TEXT("F  /  Y"),TEXT("G  /  X"),TEXT("M + 7"),TEXT("Tab  /  M  /  P"),TEXT("F6")};
        const TCHAR* Tasks[]={TEXT("移动、冲刺，也可双击 W"),TEXT("蹲伏或滑行、趴下、跳跃或长按翻越"),TEXT("探身、跨步，趴下时探身加空格侧闪"),TEXT("自由观察、交换持用手"),TEXT("锁定或释放视角、切换镜头、转向"),TEXT("发射信号、聚焦"),TEXT("补充电量、恢复连接、喝水"),TEXT("搜索后再按一次收取、扫描物资"),TEXT("开箱后挑选物资、在背包制作修复贴"),TEXT("追踪委托。跳起后再次按住空格可抓边"),TEXT("背包、路线地图、暂停"),TEXT("暂存并返回训练场，本次运行内有效")};
        for(int I=0;I<12;++I)
        {
            Label(Keys[I],X+37,Y+89+I*37,17,Moss);Label(Tasks[I],X+319,Y+89+I*37,17,Ivory);
        }
        Box(X+36,Y+553,708,46,TEXT("Enter    返回行动"),EKeys::Enter,true);
    }
    else
    {
        Label(TEXT("行动暂停"),X+38,Y+34,31,Ivory);
        Label(TEXT("剩余   ")+Fog::Time(Run->TimeLeft()),X+600,Y+45,17,Ash);
        ActionButton(X+38,Y+106,704,56,TEXT("Enter    继续行动"),EKeys::Enter);
        Box(X+38,Y+178,704,47,TEXT("F6    暂存本局并回训练场"),EKeys::F6,true);
        Box(X+38,Y+240,704,47,TEXT("F1    操作指南"),EKeys::F1);
        Label(FString::Printf(TEXT("视角灵敏度     %.1f"),PC->Sensitivity),X+47,Y+329,19,Ivory);
        Label(FString::Printf(TEXT("音量             %.0f %%"),PC->Volume*100),X+47,Y+391,19,Ivory);
        Box(X+550,Y+318,83,44,TEXT("-"),EKeys::Left);Box(X+652,Y+318,83,44,TEXT("+"),EKeys::Right);
        Box(X+550,Y+378,83,44,TEXT("-"),EKeys::Down);Box(X+652,Y+378,83,44,TEXT("+"),EKeys::Up);
        Box(X+38,Y+479,704,48,TEXT("Home    放弃行动…"),EKeys::Home);
    }
}
