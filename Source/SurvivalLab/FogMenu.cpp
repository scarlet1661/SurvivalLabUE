#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::FogMenu(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    if(PC->Page==EFogPage::Resolve){ReturnBook(PC,Run);return;}
    Panel(0,0,Width,Height,Veil);
    const float X=(Width-780)*.5f,Y=(Height-626)*.5f;
    Panel(X,Y,780,626,Carbon);Panel(X,Y,780,3,Brass);
    if(PC->Page==EFogPage::Confirm)
    {
        Label(TEXT("放弃这次行动？"),X+43,Y+74,32,Brass);
        Label(Run->R().bPractice?TEXT("练习进度会结束。"):TEXT("本局会按失败结算，只保留保险仓的物资。"),X+43,Y+170,19,Ivory);
        Label(TEXT("也可返回菜单，按 F6 暂存并回训练场。"),X+43,Y+218,17,Ash);
        Box(X+43,Y+371,694,52,TEXT("Esc    返回暂停菜单"),EKeys::Escape,true);
        Box(X+43,Y+449,694,52,TEXT("Enter    确认放弃"),EKeys::Enter);
    }
    else if(PC->Page==EFogPage::Instructions)
    {
        Label(TEXT("行动指南"),X+36,Y+27,29,Ivory);
        const TCHAR* Keys[]={TEXT("WASD  /  Caps"),TEXT("Shift  /  Z  /  空格"),TEXT("Q  E  /  Alt + A  D"),TEXT("按住中键  /  Alt + H"),TEXT("L  /  N  /  方向键"),TEXT("左键 或 J  /  右键 或 K"),TEXT("R  /  H  /  T"),TEXT("F  /  Y  /  X"),TEXT("G  /  背包内 X"),TEXT("2  /  7  /  8"),TEXT("Tab  /  M  /  P"),TEXT("F6")};
        const TCHAR* Tasks[]={TEXT("移动、冲刺，也可双击 W"),TEXT("蹲伏或滑行、趴下、跳跃或长按翻越"),TEXT("探身、跨步，趴下时探身加空格侧闪"),TEXT("自由观察、交换持用手"),TEXT("锁定或释放视角、切换镜头、转向"),TEXT("发射信号、聚焦"),TEXT("补充电量、恢复连接、喝水"),TEXT("搜索再收取、扫描、隔离 2.4 秒耗 3 格"),TEXT("开箱后挑选物资、在背包制作修复贴"),TEXT("追踪撤离、委托、橙箱。搜完按 8 接单"),TEXT("背包、路线地图、暂停"),TEXT("暂存并返回训练场，本次运行内有效")};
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
