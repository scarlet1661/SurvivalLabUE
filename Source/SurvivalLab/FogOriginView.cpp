#include "FogOrigin.h"
#include "RidgeController.h"

void UFogOrigin::Draw(ARidgeHUD& H,ARidgeController& PC)
{
    using namespace FogStyle;
    using namespace FogOrigin;
    if(!H.DispatchFont)H.SetupArtwork();
    Targets.Reset();
    if(Enrolling()){DrawEnrollment(H,PC);return;}
    const bool Early=Beat==EBeat::Notice||Beat==EBeat::Home;
    const bool OnDuty=Beat==EBeat::Notice||Beat==EBeat::Shift;
    const bool OnHold=PC.bAway||bReading||bSettings;
    const float Pulse=.5f+.5f*FMath::Sin(Age*3.f);
    H.Left=H.Top=0;
    H.Wash(0,0,H.Width,H.Height,Early?FLinearColor(.061f,.072f,.062f):FLinearColor(.02f,.048f,.06f),Dark,true);
    TGuardValue<float> A(H.Left,(H.Width-1366)*.5f*H.Scale),B(H.Top,(H.Height-768)*.5f*H.Scale);
    const FLinearColor Pad(.735f,.697f,.567f),Black(.026f,.046f,.045f),Rust(.43f,.084f,.036f);
    const auto Gold=Warm;
    auto Point=[&](float X,float Y){return FVector2D(H.Left+X*H.Scale,H.Top+Y*H.Scale);};
    auto Act=[&](float X,float Y,float W,FKey K,FString Legend,FString Label,bool Important=false,bool Locked=false)
    {
        const auto Min=Point(X,Y),Max=Point(X+W,Y+48),Mouse=H.CursorPos*H.Scale;
        const bool Hot=!Locked&&Mouse.X>=Min.X&&Mouse.X<Max.X&&Mouse.Y>=Min.Y&&Mouse.Y<Max.Y;
        if(!Locked)Targets.Add({Min,Max,K});
        const auto L=Important?Gold:Paper;
        const auto TextTone=Locked?Ash:Hot?Ivory:L;
        H.Panel(X,Y,W,48,Hot?FLinearColor(.16f,.181f,.165f):Important?SelectedInk:SteelPlate);
        H.Panel(X,Y+46,W,2,Locked?Rule:Opacity(TextTone,Hot?1.f:.55f));
        const float D=Legend.Len()>3?78:49;
        H.Panel(X+11,Y+11,D,26,Opacity(TextTone,Locked?.55f:.95f));
        H.Type(Legend,X+12,Y+24,D-2,16,Dark,Heavy,.5f);
        H.Type(Label,X+24+D,Y+24,W-D-35,18,TextTone,Heavy);
    };
    // A window above the desk. Only its standby circuit survives the second evening.
    const float Night=Early?0:Beat==EBeat::Shift?FMath::SmoothStep(0.f,3.5f,Scene):1;
    H.Wash(0,0,1366,258,FMath::Lerp(FLinearColor(.07f,.171f,.18f),SteelPlate,Night),
        FMath::Lerp(FLinearColor(.434f,.29f,.142f),FLinearColor(.043f,.064f,.076f),Night),true);
    for(int I=0;I<26;++I)
    {
        float X=I*54-12,D=69+53*FMath::Sin(I*2.53f);
        H.Panel(X,259-D,57,D,Opacity(Black,.7f));
        for(int J=0;J<6;++J)
            if((I+2*J)%4!=0&&J*14<D-16&&Night<.95f)
                H.Panel(X+7+(I%3)*10,264-D+J*14,19,5,Opacity(Gold,.66f*(1-Night)));
    }
    for(int I=0;I<4;++I)H.Panel(200+I*322,0,16,259,Opacity(Dark,.79f));
    H.Wash(0,0,1366,260,Opacity(Dark,.91f),Opacity(Dark,.08f),true);
    H.Panel(0,256,1366,11,Dark);
    H.Type(TEXT("沉湾公司      /      值班室   06"),82,56,465,19,Paper,Heavy);
    H.Type(Early?TEXT("潮历 47 年    /    调查开始"):TEXT("潮历 48 年    /    停电当晚"),754,56,526,19,Ivory,Body,1);
    const float Lift=9*(1-FMath::SmoothStep(0.f,.3f,Age));
    H.Panel(83,121+Lift,1202,505,Opacity(Dark,.57f));
    H.Panel(78,113+Lift,1202,505,Carbon);
    H.Panel(78,113+Lift,1202,4,Early?Brass:Steel);
    H.Panel(108,145,616,441,Pad);
    H.Panel(111,148,610,435,Opacity(Black,.08f));
    H.Panel(139,215,551,3,Black);
    for(int I=0;I<9;++I)H.Panel(139,244+I*36,551,1,Opacity(Black,.13f));
    if(Beat==EBeat::Notice)
    {
        H.Type(TEXT("联合调查通知"),140,179,367,28,Black,Heavy);
        H.Type(TEXT("员工签收联"),478,181,210,17,Black,Body,1);
        H.Type(TEXT("事由    /    疲劳研究"),140,258,536,21,Black,Heavy);
        H.Type(TEXT("项目组已收到退出申请。"),140,318,533,23,Black);
        if(Scene>.85f)H.Type(TEXT("但那个人的工位还在上传记录。"),140,365,544,23,Black);
        if(Scene>1.65f)H.Type(TEXT("请你决定是否继续参加研究。"),140,429,526,22,Rust,Heavy);
        H.Panel(141,469,185,84,Black);
        H.Glyph(Icon::Person,153,481,47,Pad);
        H.Type(TEXT("沉湾"),215,492,87,19,Pad,Heavy);
        H.Type(TEXT("06  /  夜班"),215,526,104,15,Pad);
        H.Type(TEXT("离职请退回工牌"),347,516,308,18,Black,Body,1);
    }
    else if(Beat==EBeat::Home)
    {
        H.Type(TEXT("联港调查队   /   调令"),140,179,518,28,Black,Heavy);
        H.Type(TEXT("岗位             软件工程师    /    特遣"),140,271,538,22,Black);
        H.Type(TEXT("接收方          泊灯号    ·    技术组"),140,340,538,22,Black);
        H.Type(TEXT("母港"),140,440,134,22,Black);
        H.Type(Selected?Ports[Selected]:TEXT("待填"),289,440,344,30,Selected?Black:Rust,Heavy);
        H.Type(TEXT("仅决定任职分部，不影响初始装备。"),140,539,546,18,Black);
    }
    else if(Beat==EBeat::Outcome)
    {
        H.Type(TEXT("登舰登记    /    泊灯号"),140,179,536,28,Black,Heavy);
        H.Type(TEXT("当班经历"),140,270,530,19,Black);
        H.Type(Names[Proposed],140,336,526,45,Rust,Heavy);
        H.Type(Selected?FString(Ports[Selected])+TEXT("    /    技术组"):Proposed==Leaver?TEXT("疏散船    /    末班接应"):TEXT("苏醒后    /    新的工牌"),140,422,531,24,Black,Heavy);
        H.Type(TEXT("行李及装备保持原样"),140,537,520,19,Black);
    }
    else
    {
        H.Type(TEXT("夜班记录"),140,179,338,28,Black,Heavy);
        H.Type(TEXT("远岬站    /    归档联"),442,179,245,18,Black,Body,1);
        H.Type(TEXT("07.13    16:10     已签收退出申请"),140,260,540,21,Black,Heavy);
        if(Sheet)
        {
            const int Rows=Beat==EBeat::Late?FMath::Clamp(1+int(Age*1.6f),1,4):4;
            for(int I=0;I<Rows;++I)
            {
                H.Type(FString::Printf(TEXT("07.%d    23:45     工位自动上传"),I+14),140,319+I*47,440,21,Black);
                H.Type(TEXT("试验记录"),522,319+I*47,157,18,Rust,Heavy,1);
            }
            H.Type(TEXT("退出后还有四天的数据。"),140,532,531,23,Rust,Heavy);
        }
        else H.Type(TEXT("背面还有一页。"),140,363,524,23,Black);
    }

    const float X=766;
    if(OnDuty)
    {
        const int Seconds=FMath::CeilToInt(Remaining());
        H.Type(Beat==EBeat::Notice?TEXT("归帆节之后"):TEXT("最后一次下班打卡"),X,177,320,28,Ivory,Heavy);
        H.Type(Seconds?FString::Printf(TEXT("00 : %02d"),Seconds):TEXT("等你决定"),1081,177,161,Seconds?27:19,Seconds<6?Gold:Paper,Seconds?Dial:Heavy,1);
        H.Panel(X,211,476,3,Rule);
        H.Panel(X,211,476*(1.f-Remaining()/(Early?Decision:Watch)),3,Early?Gold:Steel);
    }
    if(Beat==EBeat::Notice)
    {
        H.Type(TEXT("如果现在离开，调查队愿意接收你。"),X,266,475,23,Ivory);
        H.Type(TEXT("留下的人要继续值夜班。"),X,313,475,22,Paper);
        if(Scene>8)H.Type(TEXT("签字栏还空着。"),X,379,475,18,Gold);
        Act(X,449,476,EKeys::F,TEXT("F"),TEXT("退回工牌，签署辞呈"),true,Scene<2);
        Act(X,517,476,EKeys::R,TEXT("R"),TEXT("签收留任，继续研究"),false,Scene<2);
    }
    else if(Beat==EBeat::Home)
    {
        H.Type(TEXT("填入你的母港"),X,182,472,30,Ivory,Heavy);
        H.Type(TEXT("调令从哪个分部寄出？"),X,238,470,20,Paper);
        for(int I=1;I<4;++I)Act(X,217+65*I,476,I==1?EKeys::One:I==2?EKeys::Two:EKeys::Three,
            FString::FromInt(I),FString(Ports[I])+(I==Selected?TEXT("     /    已选"):TEXT("")),I==Selected);
        Act(X,518,476,EKeys::Enter,TEXT("Enter"),TEXT("签收调令"),true,!Selected);
    }
    else if(Beat==EBeat::Shift)
    {
        H.Type(Scene<3.f?TEXT("岸灯熄灭，走廊里传来广播。"):TEXT("“末班接应在楼下，抓紧！”"),X,271,480,23,Ivory,Heavy);
        H.Type(Sheet?TEXT("桌上还有一份原始记录没有核对。"):TEXT("你翻到那个人签过字的退出申请。"),X,325,478,21,Paper);
        if(!Sheet)Act(X,517,476,EKeys::E,TEXT("E"),TEXT("翻到背面"),true);
        else
        {
            if(Remaining()<10)H.Type(TEXT("最后一班船即将离港"),X,385,470,18,Opacity(Gold,.75f+.25f*Pulse),Heavy);
            Act(X,449,476,EKeys::F,TEXT("F"),TEXT("放下记录，赶去接应"),true,Scene<3);
            Act(X,517,476,EKeys::R,TEXT("R"),TEXT("留下，再核一份记录"),false,Scene<3);
        }
    }
    else if(Beat==EBeat::LastCall)
    {
        H.Type(TEXT("最后一次接应"),X,184,478,31,Gold,Heavy);
        H.Type(TEXT("核对完成前，末班船就会开走。"),X,274,478,22,Ivory);
        H.Type(TEXT("现在离开还来得及。"),X,319,478,22,Ivory);
        Act(X,449,476,EKeys::F,TEXT("F"),TEXT("立刻下楼"),true);
        Act(X,517,476,EKeys::Enter,TEXT("Enter"),TEXT("确认留下核对"));
    }
    else if(Beat==EBeat::Late)
    {
        H.Type(Age>1.6f?TEXT("汽笛响了。"):TEXT("核对原始记录"),X,252,476,30,Gold,Heavy);
        if(Age>1.6f)H.Type(TEXT("你跑到门口时，走廊已经空了。"),X,327,472,21,Paper);
        H.Panel(X,428,476*FMath::Min(1.f,Age/3.2f),3,Gold);
    }
    else if(Beat==EBeat::Outcome)
    {
        H.Type(TEXT("确认这段经历"),X,178,475,30,Ivory,Heavy);
        H.Type(Proposed==Technician?TEXT("调令到了，技术组在船上等你。"):
            Proposed==Leaver?TEXT("你赶上了接应，工牌还挂在颈上。"):TEXT("错过接应后，你在病床上醒来。"),X,254,478,22,Ivory);
        H.Type(Proposed==Office?TEXT("此后使用固定面容和潮标呼号。"):TEXT("你将从泊灯号开始第一次行动。"),X,307,475,20,Paper);
        H.Type(TEXT("报到后经历将固定。"),X,374,474,19,Gold,Heavy);
        Act(X,516,476,EKeys::Enter,TEXT("Enter"),TEXT("确认报到"),true);
    }
    if(OnDuty)
    {
        Act(80,660,216,EKeys::Tab,TEXT("Tab"),TEXT("阅读原件"));
        Act(314,660,280,EKeys::SpaceBar,TEXT("空格"),TEXT("跳至决定"));
    }
    if(Beat==EBeat::Outcome||Beat==EBeat::Home||Beat==EBeat::LastCall)
        Act(80,660,256,EKeys::BackSpace,TEXT("退格"),Beat==EBeat::LastCall?TEXT("返回记录"):TEXT("重新考虑"));
    if(Beat==EBeat::Late)Act(80,660,250,EKeys::SpaceBar,TEXT("空格"),TEXT("跳过演出"));
    if(bOptional)Act(741,660,255,EKeys::End,TEXT("End"),TEXT("稍后补录"));
    Act(1014,660,266,EKeys::Escape,TEXT("Esc"),TEXT("暂停与音量"));
    if(!Trouble.IsEmpty())H.Type(Trouble,138,639,1060,18,Alert,Heavy,.5f);
    if(!OnHold)return;
    Targets.Reset();
    H.Panel(0,0,1366,768,Opacity(Dark,.88f));H.Panel(261,183,844,409,Shade);
    H.Panel(261,183,4,409,Gold);
    H.Type(PC.bAway?TEXT("窗口已切出"):bSettings?TEXT("已暂停"):TEXT("阅读原件    /    计时暂停"),309,243,735,25,Ivory,Heavy);
    if(PC.bAway)return;
    if(bSettings)
    {
        H.Type(FString::Printf(TEXT("总音量      %d %%"),FMath::RoundToInt(PC.Volume*100)),313,332,650,23,Ivory);
        Act(313,398,149,EKeys::Left,TEXT("左"),TEXT("降低"));
        Act(484,398,149,EKeys::Right,TEXT("右"),TEXT("提高"));
        Act(800,501,248,EKeys::Escape,TEXT("Esc"),TEXT("返回"),true);
    }
    else
    {
        H.Type(Early?TEXT("调查队需要了解值班人员是否自愿参加疲劳研究。"):TEXT("申请已经签收。后面四天，每晚都有自动上传记录。"),313,326,733,24,Ivory);
        H.Type(Early?TEXT("你可以退回工牌，或留下继续值班。"):TEXT("同事曾问你，他请了三天假，怎么欠了公司四天工时？"),313,386,735,22,Paper);
        Act(800,501,248,EKeys::Tab,TEXT("Tab"),TEXT("收起原件"),true);
    }
}
