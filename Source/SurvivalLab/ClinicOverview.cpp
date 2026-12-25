#include "ClinicCanvas.h"
#include "FogAmounts.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Engine/World.h"
#include "Engine/TextureRenderTarget2D.h"

void FClinicCanvas::Tabs()const
{
    Box(0,0,1366,768,.091f);
    Box(0,0,1366,72,.151f);
    Box(0,71,1366,1,.296f);
    Box(0,0,6,71,.87f);
    Box(34,16,39,39,.912f);
    Box(40,32,27,7,.118f);Box(50,22,7,27,.118f);
    Box(199,23,1,25,.38f);
    Text(TEXT("训练医疗"),85,35,168,26,.98f,0,true);
    const bool Personal=Control.Page==Page::Self;
    const bool Storage=Control.Page==Page::Gear||Control.Page==Page::Course;
    Text(Personal?TEXT("本人 · 仅检查"):Storage?TEXT("独立训练物资"):TEXT("目标 · 人偶"),212,36,130,15,.82f,0,true);
    SetPage(350,18,120,TEXT("训练背包"),Page::Gear);
    SetPage(477,18,136,TEXT("本人检查"),Page::Self);
    SetPage(620,18,161,TEXT("B    人偶用药"),Page::Care);
    Button(788,18,170,36,TEXT("F7   医疗实验"),Act::Page,int(Page::Range),0,
        Control.Page==Page::Range||Control.Page==Page::Armor||Control.Page==Page::Recovery||Control.Page==Page::Lab||Control.Page==Page::History);
    SetPage(965,18,122,TEXT("C   课程道具"),Page::Course);
    SetPage(1200,18,132,TEXT("Tab    关闭"),Page::Closed);
    const bool Desk=Control.Page!=Page::Self&&Control.Page!=Page::Gear&&Control.Page!=Page::Course;
    if(Desk)
    {
        SetPage(34,88,131,TEXT("命中模拟"),Page::Range);
        SetPage(171,88,120,TEXT("防具与弹种"),Page::Armor);
        SetPage(297,88,142,TEXT("输注与撤离"),Page::Recovery);
        SetPage(445,88,120,TEXT("诊疗"),Page::Supply);
        SetPage(571,88,110,TEXT("事件记录"),Page::History);
        SetPage(687,88,109,TEXT("实验与重置"),Page::Lab);
        Text(S.Status(),824,106,87,17,.89f,1,true);
        Text(Clinic::Time(S.Clock),927,106,89,18,.8f,.5f);
        Button(1024,88,80,36,S.bPaused?TEXT("开始"):TEXT("暂停"),Act::Pause,0,0,!S.bPaused,{},S.Alive());
        const int Rate[]={1,5,20,60};
        for(int I=0;I<4;I++)Button(1109+I*43,88,40,36,FString::Printf(TEXT("%d×"),Rate[I]),Act::Speed,Rate[I],0,S.Speed==Rate[I],{},S.Alive());
        Button(1282,88,50,36,TEXT("+5秒"),Act::Step,0,0,false,TEXT("单独推进人偶五秒"),S.Alive());
    }
    Box(34,704,1298,1,.25f);
}

void FClinicCanvas::Render()
{
    Tabs();
    switch(Control.Page)
    {
    case Page::Gear:Gear();break;
    case Page::Self:Body();Personal();break;
    case Page::Care:Body();Live();Therapy(true);break;
    case Page::Range:Body();Live();Patient();break;
    case Page::Recovery:Body();Live();Recovery();break;
    case Page::Supply:Body();Therapy(false);break;
    case Page::Lab:Body();Live();Experiment();break;
    case Page::History:Body();History();break;
    case Page::Armor:ArmorView();break;
    case Page::Course:Course();break;
    default:break;
    }
    Overlay();
}

void FClinicCanvas::Body()const
{
    const bool Self=Control.Page==Page::Self;
    const auto& Data=Self?Player:S;
    const int Pick=Self?Control.FocusedPart:S.Selection;
    // Monochrome training sheet. Keep the diagram, camera and treatment
    // columns separate, including when no injury is disclosed yet.
    Box(20,137,386,562,.117f);
    Box(34,136,358,1,.237f);
    if(!Self && (Control.Page==Page::Care || Control.Page==Page::Range ||
        Control.Page==Page::Recovery || Control.Page==Page::Lab))
    {
        Box(409,137,414,562,.119f);
        Box(420,136,392,1,.237f);
        Box(829,137,517,562,.112f);
        Box(844,136,488,1,.237f);
    }
    Group(34,149,358,Self?TEXT("行动员   /   本人"):TEXT("训练人偶"),Data.bUnknown?TEXT("伤情未知"):FString::Printf(TEXT("生命  %.0f  /  100"),Data.HP));
    Box(34,183,358,405,.092f);
    // The lit centre is one Slate batch, not a tiled pattern of widgets.
    const V Field[]={{126,183},{213,183},{300,183},{126,588},{213,588},{300,588}};
    const int32 Cells[]={0,1,4,0,4,3,1,2,5,1,5,4};
    const auto EdgeTone=Gray(.092f).ToFColorSRGB();
    const FColor Values[]={EdgeTone,Gray(.21f).ToFColorSRGB(),EdgeTone,
        EdgeTone,Gray(.134f).ToFColorSRGB(),EdgeTone};
    Vertices(Field,Cells,Values);
    for(int Row=0;Row<7;++Row)Box(132,199+Row*60,162,1,.39f,.09f);
    if(!Data.bUnknown)Meter(34,178,358,FMath::Clamp(float(Data.HP)*.01f,0.f,1.f),.81f,2.5f,10);
    for(int J=0;J<=18;J++)
    {
        const float Y=199+J*20;
        Box(39,Y,J%3?3:7,1,.31f);Box(387-(J%3?3:7),Y,J%3?3:7,1,.31f);
    }
    const float X=213,Y=197;
    for(int I=0;I<2;I++)Text(I?TEXT("左侧"):TEXT("右侧"),I?306:46,201,74,13,.59f,I?1:0,true);
    // Slice-shaped silhouettes retain the joint gaps and anatomical sides. A
    // region can be selected on the body or its adjacent readout.
    FString Info[9];
    for(int I=0;I<9;++I)
    {
        const auto& Part=Data.Parts[I];
        Info[I]=Tables.Regions[I].Label+TEXT("    ");
        if(Data.bUnknown){Info[I]+=Data.bInspecting?TEXT("检查中 · 未知"):TEXT("未知");continue;}
        const FString HP=Part.bLost?TEXT("×  缺失"):FString::Printf(TEXT("%.0f / %.0f"),Part.Health,Part.Maximum);
        Info[I]+=FString::Printf(TEXT("%s   功能 %.0f   疼痛 %.0f   创伤 %.0f   %s"),*HP,Data.Function(I),Data.Pain(I),Part.Trauma,*Data.Flags(I));
        const auto Code=Data.Flags(I);
        if(Code.Contains(TEXT("H")))Info[I]+=TEXT("  H 重出血");
        if(Code.Contains(TEXT("B")))Info[I]+=TEXT("  B 轻出血");
        if(Code.Contains(TEXT("F")))Info[I]+=TEXT("  F 骨折");
        if(Code.Contains(TEXT("S")))Info[I]+=TEXT("  S 肿胀");
    }
    struct FSlice{float H,Inner,Outer;};
    auto Strip=[&](int Region,int Dir,std::initializer_list<FSlice> Shape)
    {
        const auto& Part=Data.Parts[Region];
        const bool Lit=Region==Pick;
        const bool Hover=UI.Tip==Region;
        const float Tone=Data.bUnknown?.48f:Part.bLost?.145f:Lit?.96f:Part.Health<=0?.235f:Part.Rate()>0?.78f:.53f;
        TArray<V> L,R;
        for(auto Cut:Shape)
        {
            const V A(X+Dir*Cut.Inner,Y+Cut.H),B(X+Dir*Cut.Outer,Y+Cut.H);
            if(!L.IsEmpty())
            {
                // Relief across the silhouette, with a constant transfer
                // for unknown parts. Hatching stays above this neutral pass.
                const V Ribbon[]={L.Last(),L.Last()*.55+R.Last()*.45,R.Last(),A,A*.55+B*.45,B};
                const auto SideA=Gray(Tone*.795f).ToFColorSRGB();
                const auto Ridge=Gray(Tone*1.07f).ToFColorSRGB();
                const auto SideB=Gray(Tone*.679f).ToFColorSRGB();
                const FColor Wash[]={SideA,Ridge,SideB,SideA,Ridge,SideB};
                Vertices(Ribbon,Cells,Wash);
                const double Low=FMath::Min(FMath::Min(A.X,B.X),FMath::Min(L.Last().X,R.Last().X));
                const double High=FMath::Max(FMath::Max(A.X,B.X),FMath::Max(L.Last().X,R.Last().X));
                Register(Low,L.Last().Y,High-Low+1.,A.Y-L.Last().Y,Tap::Part,Act::SelectPart,Region,0,0,0,Info[Region]);
                if(!Data.bUnknown&&(Part.bLocked||Part.bLost||Part.Rate()>0.))
                    for(double P=L.Last().Y+2.;P<A.Y;P+=5.)
                    {
                        const double T=(P-L.Last().Y)/(A.Y-L.Last().Y);
                        Line(FMath::Lerp(L.Last().X,A.X,T),P,FMath::Lerp(R.Last().X,B.X,T),P-1,.132f,1.4f);
                    }
            }
            L.Add(A);R.Add(B);
        }
        const float Rim=Hover||Lit?.99f:.69f;
        Path(R,Rim,Hover?2:1);Path(L,Rim,Hover?2:1);
        if(L.Num())Line(L.Last().X,L.Last().Y,R.Last().X,R.Last().Y,Rim);
    };
    Strip(0,1,{{3,-7,7},{7,-14,14},{15,-17,17},{29,-16,16},{37,-12,12},{42,-8,8},{48,-8,8}});
    Strip(1,1,{{51,-10,10},{56,-28,28},{63,-35,35},{77,-33,33},{91,-30,30},{110,-27,27}});
    Strip(2,1,{{114,-26,26},{134,-22,22},{150,-25,25},{166,-30,30},{175,-28,28},{187,-3,3}});
    for(int Dir:{-1,1})
    {
        const int Side=Dir<0?1:0;
        Strip(3+Side,Dir,{{60,35,42},{65,37,48},{77,36,53},{93,34,56},{113,40,59},{127,45,61},
            {138,47,66},{157,54,70},{174,62,73},{178,63,76},{184,60,78},{195,62,78},{207,69,76}});
        Strip(5+Side,Dir,{{180,24,30},{188,4,32},{199,3,32},{217,4,31},{235,9,30},{254,11,27},{266,11,27}});
        Strip(7+Side,Dir,{{270,11,27},{282,10,30},{303,12,30},{324,17,28},{347,18,28},{355,18,29},
            {363,17,34},{371,17,38},{374,18,37}});
    }
    for(int Dir:{-1,1})
    {
        Path({V(X+Dir*3,Y+62),V(X+Dir*12,Y+59),V(X+Dir*28,Y+61)},.215f,1.4f);
        Path({V(X+Dir*4,Y+92),V(X+Dir*15,Y+95),V(X+Dir*29,Y+85)},.215f,1.6f);
        Path({V(X+Dir*7,Y+122),V(X+Dir*14,Y+145),V(X+Dir*23,Y+159)},.257f,1.3f);
        Line(X+Dir*9,Y+24,X+Dir*4,Y+25,.18f,1.5f);
    }
    Line(X,Y+66,X,Y+90,.17f,1.3f);
    struct Tag{int Side,Mid,DX,DY;};
    // Reserve a separate line for stacked region flags, even at the three
    // close upper readouts. The buttons use exactly the same positions.
    static const Tag Tags[]={{-1,236,-14,18},{1,236,28,76},{-1,371,-24,130},{1,314,56,104},{-1,303,-51,91},
        {1,441,28,224},{-1,441,-28,224},{1,522,28,314},{-1,522,-28,314}};
    for(int I=0;I<9;I++)
    {
        const auto& Tag=Tags[I];const int Side=Tag.Side;
        const float At=Side<0?46:299,Mid=Tag.Mid;
        const auto& Part=Data.Parts[I];
        const bool Focus=Pick==I||UI.Tip==I||Over(At,Mid-22,82,46);
        const float Alpha=Focus?.99f:.54f;
        const auto Flags=Data.Flags(I);
        const FString Health=Data.bUnknown?TEXT("未知"):Part.bLost?TEXT("×  缺失"):FString::Printf(TEXT("%.0f / %.0f"),Part.Health,Part.Maximum);
        const float End=Side<0?At+82:At;
        Path({V(End,Mid),V(End-Side*8,Mid),V(X+Tag.DX,Y+Tag.DY)},Alpha,Focus?1.8f:1.f);
        Box(X+Tag.DX-2,Y+Tag.DY-2,4,4,Focus?.15f:.8f);
        Box(At-1,Mid-21,84,44,Focus?.223f:.123f);
        if(!Data.bUnknown)
        {
            const float Ratio=Part.Maximum>0?FMath::Clamp(float(Part.Health)/float(Part.Maximum),0.f,1.f):0.f;
            Box(At+4,Mid+19,74,2,.26f);
            Box(At+4+(Side<0?0:74*(1-Ratio)),Mid+19,74*Ratio,2,Focus?.945f:.583f);
        }
        if(Focus)Edge(At-2,Mid-22,86,47,UI.Tip==I?1.f:.76f);
        if(UI.Tip==I)Box(At+(Side<0?-4:82),Mid-22,4,47,1.f);
        Text(Tables.Regions[I].Label,At+4,Mid-10,74,15,.98f,Side<0?0:1,true);
        Text(Health,At+4,Mid+8,74,14,Focus?.98f:.858f,Side<0?0:1);
        if(!Data.bUnknown&&!Flags.IsEmpty())
        {
            // The body map names the most urgent condition. Hover retains every code and count.
            TArray<FString> Marks;
            Flags.ParseIntoArrayWS(Marks);
            Marks.Remove(TEXT("×"));Marks.Remove(TEXT("0"));
            if(!Marks.IsEmpty())
            {
                FString Badge=Marks[0];
                Badge.ReplaceInline(TEXT("H"),TEXT("重出血"));
                Badge.ReplaceInline(TEXT("B"),TEXT("轻出血"));
                Badge.ReplaceInline(TEXT("F"),TEXT("骨折"));
                Badge.ReplaceInline(TEXT("S"),TEXT("肿胀"));
                if(Marks.Num()>1)Badge+=FString::Printf(TEXT(" +%d"),Marks.Num()-1);
                Text(Badge,At,Mid+31,82,13,.96f,Side<0?0:1,true);
            }
        }
        Register(At,Mid-22,82,46,Tap::Part,Act::SelectPart,I,0,0,0,Info[I]);
    }
    Details(34,607,358);
}
void FClinicCanvas::Details(float X,float Y,float W)const
{
    const bool Self=Control.Page==Page::Self;
    const auto& Data=Self?Player:S;
    const int Index=UI.Tip>=0?UI.Tip:Self?Control.FocusedPart:S.Selection;
    if(!Data.Parts.IsValidIndex(Index))return;
    const auto& Part=Data.Parts[Index];
    Group(X,Y,W,Tables.Regions[Index].Label,Data.bUnknown?TEXT("未知"):Part.bLost?TEXT("缺失"):Part.Fracture==2?TEXT("断裂"):Part.Fracture?TEXT("骨折"):Part.bLocked?TEXT("恢复锁定"):Part.Rate()>0?TEXT("出血"):Part.Health<Part.Maximum?TEXT("受伤"):TEXT("完整"));
    if(Data.bUnknown){Text(Data.bInspecting?TEXT("检查中 · 暂无读数"):TEXT("伤情未知 · 待检查"),X,Y+57,W,16,.71f);return;}
    Numeric(X,Y+46,106,TEXT("功能"),Data.Function(Index));
    Numeric(X+125,Y+46,106,TEXT("疼痛"),Data.Pain(Index));
    Numeric(X+252,Y+46,106,TEXT("创伤"),Part.Trauma,160);
}

void FClinicCanvas::Live()const
{
    Group(420,149,392,TEXT("人偶观察"),S.bDead?TEXT("已倒地"):S.bHidden?TEXT("已隐藏"):TEXT("拖动旋转   /   滚轮缩放"));
    Box(420,183,392,422,.097f);
    if(UI.Scene&&!S.bHidden)
    {
        Image(420,170,392,448,UI.Scene);
        Register(420,178,392,440,Tap::Orbit,Act::PickImpact);
    }
    else Text(S.bHidden?TEXT("人偶已隐藏"):TEXT("等待训练人偶"),420,391,392,18,.71f,.5f);
    if(!S.bHidden)
    {
        for(int I:{0,1})
        {
            const float X=425+I*382;
            Line(X,185,X,199,.45f);Line(X,185,X+(I?-14:14),185,.45f);
            Line(X,613,X,599,.53f);Line(X,613,X+(I?-14:14),613,.53f);
            for(int Tick=-4;Tick<=4;++Tick)
            {
                const int Reach=Tick==0?10:(Tick%2==0?6:3);
                const float Centre=394+Tick*36;
                Line(X,Centre,X+(I?-Reach:Reach),Centre,Tick==0?.765f:.491f);
            }
        }
        if(S.bDead)
        {
            Box(440,566,350,32,.10f);
            Text(FString::Printf(TEXT("%s     存活 %s"),*S.Cause,*Clinic::Time(S.Clock)),449,582,331,16,.93f,.5f);
        }
        else if(!S.LastImpact.IsEmpty())
        {
            Box(426,581,380,30,.11f,.91f);
            Text(S.LastImpact,432,596,368,15,.93f,.5f);
        }
    }
    const int Turn[]={0,180,-90,90};
    const TCHAR* Heads[]={TEXT("正面"),TEXT("背面"),TEXT("左侧"),TEXT("右侧")};
    for(int I=0;I<4;I++)Button(420+I*65,629,60,32,Heads[I],Act::None,Turn[I],0,false,{},true,Tap::View);
    Button(681,629,131,32,S.bHidden?TEXT("显示人偶"):TEXT("隐藏人偶"),Act::Hide,0,0,false,{},S.Alive()&&!S.bCarried);
    if(S.bDead)Button(420,667,392,29,S.bAuto?FString::Printf(TEXT("立即复活    /   返回训练后 %.1f 秒自动复活"),FogAmount::Tenths(S.AutoRemaining)):TEXT("立即复活"),Act::Revive,0,0,true);
    else if(!S.bExtracted)
    {
        const int Stance[]={0,1,2,3};
        const TCHAR* Pose[]={TEXT("站立"),TEXT("蹲伏"),TEXT("趴下"),TEXT("坐下")};
        for(int I=0;I<4;I++)Button(420+I*65,667,60,29,Pose[I],Act::Pose,Stance[I],0,(S.bSeated?3:S.Stance)==I,{},!S.bCarried);
        Button(681,667,131,29,TEXT("移到我前面"),Act::Ahead,0,0,false,{},!S.bCarried);
    }
    else Button(420,667,392,29,TEXT("已撤离   /   重新训练"),Act::Reset,1);
}
