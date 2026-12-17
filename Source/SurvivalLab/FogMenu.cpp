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
    const auto& S=Run->R();
    const auto& W=Run->Player();
    const FString Location=(S.MapId?TEXT("沉泵湾     /     "):TEXT("北岭转运站     /     "))+Fog::Time(Run->TimeLeft());
    if(PC->Page==EFogPage::Confirm)
    {
        const float X=(Width-704)*.5f,Y=(Height-369)*.5f;
        PaperWindow(X,Y,704,369,TEXT("放弃行动？"),Location);
        const bool Safe=W.SafeCount()>0;
        Glyph(Icon::Alert,X+37,Y+114,47,Alert);
        Type(S.bPractice?TEXT("本次演练将结束，仓库保持原状。"):Safe?TEXT("放弃将损失身上的装备和未保管物资。"):
            TEXT("放弃将损失装备和物资，个人保险箱保留。"),X+106,Y+125,566,22,Ivory,Heavy);
        Type(!S.bPractice&&Safe?FString::Printf(TEXT("已保管   %d 件    /    估值 %d CR"),W.SafeCount(),W.SavedValue()):
            TEXT("按 F6 可暂存本局并回训练场，退出游戏后失效。"),X+106,Y+165,564,17,Paper);
        Panel(X+36,Y+208,632,1,Rule);
        Box(X+36,Y+234,311,54,TEXT("Esc  返回暂停菜单"),EKeys::Escape,true);
        Box(X+357,Y+234,311,54,TEXT("Enter  确认放弃"),EKeys::Enter);
        Panel(X+357,Y+286,311,2,Alert);
        Box(X+36,Y+302,632,41,TEXT("F6  暂存并回训练场"),EKeys::F6);
        return;
    }
    if(PC->Page==EFogPage::Instructions)
    {
        const float X=(Width-1152)*.5f,Y=(Height-652)*.5f;
        PaperWindow(X,Y,1152,652,TEXT("行动指南"),Location);
        const TCHAR* Keys[]={
            TEXT("WASD   /   Caps"),TEXT("Shift   /   Z"),TEXT("空格"),TEXT("Q   E   /   Alt + A  D"),
            TEXT("中键   /   H"),TEXT("L   /   N   /   方向键"),TEXT("左键 J   /   右键 K"),TEXT("R   /   4   /   T"),
            TEXT("F"),TEXT("G   /   1   /   2"),TEXT("Enter   /   Del"),TEXT("Y   /   X"),
            TEXT("Tab   /   B   /   U"),TEXT("M   /   2   7   8"),TEXT("8"),TEXT("P   /   F6")};
        const TCHAR* Tasks[]={
            TEXT("移动、冲刺，也可双击 W"),TEXT("蹲伏或滑行、趴下"),TEXT("跳跃，长按攀爬或翻越，趴地探身时侧闪"),TEXT("左右探身、左右跨步"),
            TEXT("自由观察，加右键单手瞄准 ／ 换手"),TEXT("锁定视角、动作镜头开关、转向"),TEXT("射击、瞄准"),TEXT("换弹、急救、喝水"),
            TEXT("先搜索，再按一次装备并收取"),TEXT("开箱挑选，1 装枪，2 背背包"),TEXT("箱内取放，背包内保护或丢弃"),TEXT("扫描、急行 2.4 秒（消耗 18 体力）"),
            TEXT("背包、健康、任务"),TEXT("查看地图、追踪撤离点或委托或橙箱"),TEXT("背上背包后，在已搜橙箱旁接单"),TEXT("暂停、暂存并回训练场")};
        for(int Side=0;Side<2;++Side)
        {
            const float A=X+34+Side*556;
            Glyph(Side?Icon::Crate:Icon::Person,A,Y+106,24,Brass);
            Type(Side?TEXT("搜取与撤离"):TEXT("移动与设备"),A+36,Y+118,331,21,Ivory,Heavy);
            for(int I=0;I<8;++I)
            {
                const int J=I+8*Side;
                const float Row=Y+153+48*I;
                if(!(I%2))Panel(A,Row,526,47,Shade);
                Type(Keys[J],A+12,Row+24,176,17,Warm,Heavy);
                Type(Tasks[J],A+196,Row+24,319,17,Paper);
            }
        }
        Panel(X+34,Y+557,1083,1,Rule);
        Glyph(Icon::Pin,X+37,Y+589,23,Moss);
        Type(TEXT("双击 O 查看区域与撤离口。背包内按 O 整理，按 I 补匣。"),X+72,Y+601,656,18,Ivory);
        ActionButton(X+791,Y+576,325,51,TEXT("Enter  返回行动"),EKeys::Enter);
        return;
    }
    const float X=(Width-756)*.5f,Y=(Height-590)*.5f;
    PaperWindow(X,Y,756,590,TEXT("行动暂停"),S.bPractice?TEXT("无损演练"):TEXT("正式行动"));
    Glyph(Icon::Clock,X+37,Y+107,23,Brass);
    Type(Location,X+74,Y+119,329,19,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d 件物资    /    %d 区"),W.Cargo.Num(),W.CountAreas()),X+422,Y+119,295,17,Paper,Body,1);
    ActionButton(X+37,Y+161,682,60,TEXT("Enter  继续行动"),EKeys::Enter);
    Box(X+37,Y+233,392,48,TEXT("F6  暂存本局并回训练场"),EKeys::F6);
    Box(X+441,Y+233,278,48,TEXT("F1  操作指南"),EKeys::F1);
    Type(TEXT("暂存只在本次运行中有效。"),X+40,Y+308,407,16,Ash);
    Box(X+476,Y+291,242,37,PC->bCompass?TEXT("O  指南针    开"):TEXT("O  指南针    关"),EKeys::O,PC->bCompass);
    Panel(X+37,Y+338,682,1,Rule);
    Controls(X+39,Y+354,678,PC);
    Panel(X+37,Y+487,682,1,Rule);
    Box(X+37,Y+510,682,51,TEXT("Home  放弃行动…"),EKeys::Home);
}
