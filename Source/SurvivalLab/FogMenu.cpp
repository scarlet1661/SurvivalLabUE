#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::FogMenu(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    if(PC->EditingKeys()){KeyPanel(PC);return;}
    if(PC->Page==EFogPage::Resolve){ReturnBook(PC,Run);return;}
    const auto& S=Run->R();
    const auto& W=Run->Player();
    const FString Location=FString(Fog::FieldName(S.MapId))+TEXT("     /     ")+Fog::Time(Run->TimeLeft());
    if(PC->Page==EFogPage::Confirm)
    {
        const float X=(Width-704)*.5f,Y=(Height-369)*.5f;
        PaperWindow(X,Y,704,369,S.bPractice?TEXT("结束演练？"):TEXT("放弃行动？"),Location);
        Glyph(Icon::Alert,X+37,Y+114,47,Alert);
        Type(S.bPractice?TEXT("本次演练结束，储物柜不变"):TEXT("随身装备和未保管的物资将丢失"),X+106,Y+125,566,22,Ivory,Heavy);
        if(!S.bPractice&&W.SafeCount())
            Type(FString::Printf(TEXT("保留已保管的 %d 件物资   ·   %d CR"),W.SafeCount(),W.SavedValue()),X+106,Y+165,564,17,Paper);
        else Type(S.bPractice?TEXT("下次演练将重新开始"):TEXT("本局没有已保管的物资"),X+106,Y+165,564,17,Paper);
        Panel(X+36,Y+208,632,1,Rule);
        Box(X+36,Y+234,311,54,PC->KeyName(EKeys::Escape)+TEXT("  回暂停菜单"),EKeys::Escape,true);
        Box(X+357,Y+234,311,54,S.bPractice?TEXT("Enter  结束演练"):TEXT("Enter  确认放弃"),EKeys::Enter);
        Panel(X+357,Y+286,311,2,Alert);
        Box(X+36,Y+302,632,41,TEXT("F6  暂存并回训练场    ·    退出游戏后暂存失效"),EKeys::F6);
        return;
    }
    if(PC->Page==EFogPage::Instructions)
    {
        const float X=(Width-1152)*.5f,Y=(Height-652)*.5f;
        PaperWindow(X,Y,1152,652,TEXT("行动指南"),Location);
        struct FLine { FString Key,Task; };
        auto Keys=[PC](std::initializer_list<FKey> List)
        {
            FString Text;
            for(const FKey K:List){if(!Text.IsEmpty())Text+=TEXT(" / ");Text+=PC->KeyName(K);}
            if(Text.Len()>20)Text.ReplaceInline(TEXT(" / "),TEXT("/"));
            return Text;
        };
        const FLine Move[]={
            {Keys({EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::CapsLock}),TEXT("移动、冲刺    双击前进也可冲刺")},
            {Keys({EKeys::LeftShift,EKeys::Z}),TEXT("蹲伏或滑跪、卧倒")},
            {Keys({EKeys::SpaceBar}),TEXT("按下即跳，近障长按翻越或攀爬")},
            {Keys({EKeys::Q,EKeys::E}),TEXT("探身    Alt + 左右移动可跨步")},
            {Keys({EKeys::MiddleMouseButton}),TEXT("自由观察    配合瞄准可单手指向")},
            {Keys({EKeys::LeftMouseButton,EKeys::RightMouseButton}),TEXT("射击、瞄准")},
            {Keys({EKeys::H,EKeys::One,EKeys::Three,EKeys::Nine,EKeys::Zero}),TEXT("换手、射击模式、主武器、手枪、刀")},
            {Keys({EKeys::R}),TEXT("换匣    打空且无备用实弹匣时可逐发压弹")},
            {Keys({EKeys::Five,EKeys::Six}),TEXT("取出手雷或闪光弹    交互键收回")},
            {TEXT("按住射击"),TEXT("拔环，松开投出    按住瞄准低抛")}};
        const FLine Field[]={
            {Keys({EKeys::F,EKeys::G}),TEXT("交互、检查容器    物品逐件显现后可拖动")},
            {Keys({EKeys::V}),TEXT("按住拖动箱子或倒地行动员    松开停下")},
            {Keys({EKeys::Tab,EKeys::B,EKeys::U}),TEXT("背包、健康、任务    行动计时继续")},
            {TEXT("包内 V   /   I   /   O"),TEXT("移入或移出快取、压弹、整理")},
            {TEXT("拖动时 R   /   Del"),TEXT("旋转物品、放下选中物")},
            {Keys({EKeys::Four,EKeys::T}),TEXT("紧急处理一处伤、补水")},
            {Keys({EKeys::Y,EKeys::X}),TEXT("使用工具、急行")},
            {Keys({EKeys::M,EKeys::Two,EKeys::Seven,EKeys::Eight}),TEXT("地图、追踪撤离口或委托或橙箱")},
            {Keys({EKeys::Eight}),TEXT("背上背包，在已搜橙箱旁接单")},
            {Keys({EKeys::P})+TEXT(" / F6"),TEXT("暂停、暂存本局并回训练场")}};
        static_assert(UE_ARRAY_COUNT(Move)==UE_ARRAY_COUNT(Field));
        for(int Side=0;Side<2;++Side)
        {
            const float A=X+34+Side*556;
            Glyph(Side?Icon::Crate:Icon::Person,A,Y+99,24,Brass);
            Type(Side?TEXT("搜取与撤离"):TEXT("移动与武器"),A+36,Y+111,331,21,Ivory,Heavy);
            for(int I=0;I<UE_ARRAY_COUNT(Move);++I)
            {
                const auto& Entry=Side?Field[I]:Move[I];
                const float Row=Y+139+41*I;
                if(!(I%2))Panel(A,Row,526,40,Shade);
                Type(Entry.Key,A+12,Row+20,169,17,Warm,Heavy);
                Type(Entry.Task,A+189,Row+20,328,17,Paper);
            }
        }
        Panel(X+34,Y+557,1083,1,Rule);
        Glyph(Icon::Pin,X+37,Y+589,23,Moss);
        Type(TEXT("右键物品查看操作，Alt + 右键看图鉴。双击背包里的步枪或防弹衣改装。"),X+72,Y+585,700,17,Ivory);
        Type(TEXT("双击 ")+PC->KeyName(EKeys::O)+TEXT(" 查看撤离口    L 锁定视角    ")+PC->KeyName(EKeys::N)+TEXT(" 动作镜头"),X+72,Y+613,700,16,Paper);
        if(PC->PanelReturn==EFogPage::Pause)
            ActionButton(X+791,Y+576,325,51,PC->KeyName(EKeys::Escape)+TEXT("  返回暂停菜单"),EKeys::Escape);
        else ActionButton(X+791,Y+576,325,51,TEXT("Enter  返回行动"),EKeys::Enter);
        return;
    }
    const float X=(Width-756)*.5f,Y=(Height-590)*.5f;
    PaperWindow(X,Y,756,590,TEXT("行动暂停"),S.bPractice?TEXT("无损演练"):TEXT("正式行动"));
    Glyph(Icon::Clock,X+37,Y+107,23,Brass);
    Type(Location,X+74,Y+119,329,19,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d 件物资    /    %d 区"),W.Cargo.Num(),W.CountAreas()),X+422,Y+119,295,17,Paper,Body,1);
    ActionButton(X+37,Y+161,682,60,TEXT("Enter  继续行动"),EKeys::Enter);
    Box(X+37,Y+233,290,48,TEXT("F6  暂存本局并回训练场"),EKeys::F6);
    Box(X+338,Y+233,184,48,TEXT("F1  操作指南"),EKeys::F1);
    Box(X+533,Y+233,186,48,TEXT("K  按键设置"),EKeys::K);
    Type(TEXT("暂存只在本次运行中有效。"),X+40,Y+308,280,16,Ash);
    Box(X+322,Y+291,188,37,PC->bLargePrint?TEXT("T  文字    加大"):TEXT("T  文字    标准"),EKeys::T,PC->bLargePrint);
    Box(X+520,Y+291,198,37,PC->bCompass?TEXT("O  指南针    开"):TEXT("O  指南针    关"),EKeys::O,PC->bCompass);
    Panel(X+37,Y+338,682,1,Rule);
    Controls(X+39,Y+343,678,PC);
    Panel(X+37,Y+500,682,1,Rule);
    Box(X+37,Y+510,682,51,TEXT("Home  放弃行动…"),EKeys::Home);
}
