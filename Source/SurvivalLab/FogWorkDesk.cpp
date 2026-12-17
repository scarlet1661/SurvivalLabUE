#include "RidgeController.h"
#include "FogWorkshop.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::WorkDesk(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogWorks;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const auto List=PC->WorkOrders();
    const int Group=PC->WorkGroup,Pick=PC->Choice;
    const auto Standard=Plan(L,List.IsValidIndex(Pick)?List[Pick]:INDEX_NONE);
    const auto Combined=Combine(L,Standard);
    const bool Expanded=PC->bProcessMissing&&Combined.Usable();
    const auto& Job=Expanded?Combined:Standard;
    const bool Review=PC->WorkPending==Job.Id&&Job.Usable();
    const float X=(Width-1296)*.5f,Y=(Height-768)*.5f,A=X+452,T=Y+161;
    Panel(0,0,Width,Height,Opacity(FogBlack,.929f));
    Wash(0,0,Width,Height,Opacity(SteelPlate,.41f),Ghost,true);
    NavBar(PC,X,0,1296);
    Type(TEXT("泊灯号制造间"),X,Y+114,216,32,Ivory,Heavy);
    if(L.Recipe>=0)
    {
        const bool Bright=Over(X+238,Y+91,455,44);
        Panel(X+238,Y+91,455,44,Bright?TabFill:Shade);
        KeyTag(X+250,Y+113,27,TEXT("V"),Bright);
        Type(FogWorks::ShortGoal(L),X+289,Y+113,367,16,Warm,Heavy);
        Glyph(Icon::Next,X+662,Y+105,16,Ash);
        Buttons.Add({{X+238,Y+91},{455,44},EKeys::V});
    }
    else Type(TEXT("Z   固定工单，行动中核对缺件"),X+238,Y+114,450,17,Ash);
    Box(X+716,Y+91,134,44,TEXT("K  穿戴升级"),EKeys::K);
    Box(X+860,Y+91,134,44,TEXT("R  组件"),EKeys::R);
    Box(X+1004,Y+91,134,44,TEXT("Tab  仓库"),EKeys::Tab);
    Box(X+1148,Y+91,148,44,Review?TEXT("Esc  取消"):TEXT("Esc  返回"),EKeys::Escape);

    const FKey Tabs[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
    const TCHAR* Titles[]={TEXT("1  加工"),TEXT("2  制造"),TEXT("3  船舱"),TEXT("4  回收")};
    for(int I=0;I<4;++I)Box(X+I*108,T,102,44,Titles[I],Tabs[I],I==Group);
    const int Start=FMath::Clamp(Pick-2,0,FMath::Max(0,List.Num()-5));
    for(int I=Start;I<FMath::Min(List.Num(),Start+5);++I)
    {
        const FJob Entry=I==Pick?Job:Plan(L,List[I]);
        const float R=T+59+(I-Start)*89;
        const bool Built=!!(Entry.Improvement&L.Workshop),Marked=L.Recipe==Entry.Id;
        const FString Short=Entry.Missing(L);
        Panel(X,R,425,84,Shade);
        SelectRow(X,R,425,84,I,Pick);
        Model(Entry.Model(),X+9,R+2,80);
        Type(Entry.Name,X+104,R+27,242,20,I==Pick?Ivory:Paper,Heavy);
        const FString Detail=Entry.IsSalvage()?FString::Printf(TEXT("拆得  %s × %d"),*FogStore::Label(Entry.Output),Entry.Amount):
            Built?FString(TEXT("已安装")):Short.IsEmpty()?FString(TEXT("材料齐备")):Short;
        Type(Detail,X+104,R+58,287,15,Short.IsEmpty()||Built?Moss:Ash);
        if(Marked)Type(TEXT("备料中"),X+335,R+27,72,15,Warm,Heavy,1);
        else if(!Entry.Improvement)Type(FString::Printf(TEXT("× %d"),L.Count(Entry.IsSalvage()?Entry.Inputs[0].Kind:Entry.Output)),X+323,R+27,83,16,Ash,Body,1);
    }
    if(List.Num()>5)
    {
        Box(X,T+517,88,41,TEXT("<"),EKeys::Up);
        Type(FString::Printf(TEXT("%02d   /   %02d"),Pick+1,List.Num()),X+103,T+538,213,20,Paper,Dial,.5f);
        Box(X+335,T+517,90,41,TEXT(">"),EKeys::Down);
    }
    else Type(Group==3?TEXT("只回收库存装备，救济品不入库"):TEXT("方向键或滚轮选取    /    单击查看"),
        X,T+536,425,16,Ash);

    Plate(A,T,844,561,Shade,14);
    if(!Job.Usable())
    {
        Glyph(Icon::Bag,A+389,T+159,66,Ash);
        Type(TEXT("没有可拆解的库存装备"),A+90,T+279,664,27,Ivory,Heavy,.5f);
        Type(TEXT("带回多余的护具或背包，可拆成下次制造用的材料。"),A+84,T+321,676,17,Paper,Body,.5f);
        Box(A+322,T+380,200,46,TEXT("Tab   打开仓库"),EKeys::Tab);
        if(!V->Report.IsEmpty())Type(V->Report,A,T+530,844,17,Warm,Heavy,.5f);
        return;
    }
    FFogLedger Next;
    FString Block;
    const bool Ready=Preview(*V,Job,Next,Block);
    const bool Install=Job.Improvement!=0,Done=!!(L.Workshop&Job.Improvement);
    const bool Scrap=Job.IsSalvage(),Pinned=L.Recipe==Job.Id;
    Wash(A,T,844,182,SteelPlate,Ghost);
    Model(Job.Model(),A+11,T+2,174);
    Type(Install?TEXT("永久设施"):Scrap?TEXT("拆解原件"):Group?TEXT("成品装备"):TEXT("加工件"),A+205,T+32,427,15,Brass,Heavy);
    Type(Job.Name,A+203,T+77,405,32,Ivory,Heavy);
    Type(Job.Effect,A+205,T+122,Combined.Usable()?421:597,17,Paper);
    if(Combined.Usable())
    {
        Box(A+645,T+81,173,41,Expanded?TEXT("C  分步加工"):TEXT("C  合并加工"),EKeys::C,Expanded);
        Type(Expanded?TEXT("已有零件优先，其余随单加工"):TEXT("可用原料补齐缺件"),A+205,T+155,422,15,Ash);
    }
    if(!Scrap&&!Done)Box(A+645,T+21,173,41,Pinned?TEXT("Z  取消备料"):TEXT("Z  固定备料"),EKeys::Z,Pinned);
    else if(Done)Type(TEXT("已安装"),A+620,T+45,188,19,Moss,Heavy,1);
    Type(Scrap?TEXT("拆解所得"):Expanded?TEXT("合并用料"):TEXT("需要材料"),A+24,T+189,115,17,Paper,Heavy);
    Panel(A+120,T+188,471,1,Rule);
    Type(Scrap?TEXT("回收数量"):TEXT("仓库持有  /  需要"),A+605,T+188,212,15,Ash,Body,1);
    const int Size=Scrap?1:Job.Inputs.Num();
    const float Pitch=797.f/Size;
    for(int I=0;I<Size;++I)
    {
        const int Item=Scrap?Job.Output:Job.Inputs[I].Kind;
        const int Count=Scrap?Job.Amount:Job.Inputs[I].Count;
        const int Have=L.Count(Item);
        const bool Enough=Have>=Count||Scrap,Part=FogStore::IsPart(Item);
        const float P=A+24+I*Pitch;
        Panel(P,T+211,Pitch-6,136,SteelPlate);
        if(Size>3)
        {
            Model(FogStore::Model(Item),P+Pitch*.5f-37,T+210,68);
            Type(FogStore::Label(Item),P+3,T+291,Pitch-12,16,Ivory,Heavy,.5f);
            Type(FString::Printf(TEXT("%d  /  %d"),Have,Count),P+3,T+323,Pitch-12,18,Enough?Moss:Warm,Heavy,.5f);
            continue;
        }
        Model(FogStore::Model(Item),P+5,T+212,85);
        Type(FogStore::Label(Item),P+100,T+239,Pitch-117,18,Ivory,Heavy);
        Type(Scrap?FString::Printf(TEXT("+ %d    /    现有 %d"),Count,Have):FString::Printf(TEXT("%d  /  %d"),Have,Count),
            P+100,T+276,Pitch-117,19,Enough?Moss:Warm,Heavy);
        if(Part&&!Scrap&&!Expanded)
        {
            const FKey Keys[]={EKeys::F,EKeys::G,EKeys::H};
            Box(P+8,T+300,Pitch-22,39,FString::Printf(TEXT("%c  查看加工"),TCHAR('F'+I)),Keys[I]);
        }
        else Type(Scrap?Uses(Item):Supply(Item,V->MapId),P+12,T+320,Pitch-27,15,Ash);
    }
    auto Space=[](const FFogLedger& Stash)
    {
        int Used=0;
        for(const auto& Tile:Stash.Shelves)Used+=FogStore::Area(Tile.Kind);
        return FString::Printf(TEXT("%d/%d"),Used,Stash.Capacity());
    };
    Type(Scrap?TEXT("原件售价"):TEXT("原料售价"),A+25,T+374,147,15,Ash);
    Type(Credit(Job.ValueIn()-Job.Cost),A+25,T+405,148,20,Paper,Dial);
    Type(Scrap&&Job.Cost?(Job.Output==0?TEXT("拆线费"):Job.Output==FogStore::Regulator?TEXT("校准费"):TEXT("研磨费")):Expanded?TEXT("工费合计"):TEXT("工费"),A+193,T+374,120,15,Ash);
    Type(Credit(Job.Cost),A+193,T+405,130,20,L.Credits>=Job.Cost?Paper:Warm,Dial);
    Type(Install?TEXT("设施"):Scrap?TEXT("材料售价"):TEXT("成品售价"),A+335,T+374,142,15,Ash);
    Type(Install?FString(TEXT("永久")):Credit(Job.ValueOut()),A+335,T+405,151,19,Paper,Install?Body:Dial);
    Type(TEXT("占用格数"),A+497,T+374,275,15,Ash);
    Type(Space(L)+(Ready?TEXT("    >    ")+Space(Next):FString()),A+497,T+405,306,20,Paper,Dial);
    Panel(A+24,T+433,796,1,Rule);
    const FString Balance=Ready?Credit(Next.Credits):Credit(L.Credits);
    Type(!Ready?Block:Review?(Scrap?TEXT("确认拆毁原件，无法还原"):Install?TEXT("消耗所列材料并永久安装"):Expanded?TEXT("含缺件加工费，所列材料只扣一次，制成后不可撤销"):TEXT("消耗所列材料，制成后不可撤销")):
         !V->Report.IsEmpty()?V->Report:Scrap?TEXT("拆解后材料入库，不获得现金"):TEXT("制造后入库，标价仅作比较"),
         A+24,T+462,797,17,Review||!Ready?Warm:Paper,Heavy);
    Type(Ready?TEXT("完成后余额"):TEXT("可用余额"),A+25,T+496,265,14,Ash);
    Type(Balance,A+25,T+524,251,23,Ivory,Dial);
    if(Review&&Ready)
    {
        Box(A+286,T+487,197,54,TEXT("Esc  取消"),EKeys::Escape);
        ActionButton(A+496,T+487,320,54,Scrap?TEXT("Enter   确认拆解"):Install?TEXT("Enter   安装"):TEXT("Enter   确认制作"),EKeys::Enter);
    }
    else if(Ready)ActionButton(A+486,T+487,330,54,Scrap?TEXT("X    核对拆解"):TEXT("X    核对工单"),EKeys::X);
    else if(!Done&&!Scrap&&!Pinned)Box(A+486,T+487,330,54,TEXT("Z    固定所需材料"),EKeys::Z,true);
    else Box(A+486,T+487,330,54,TEXT("Tab    查看仓库"),EKeys::Tab);
    if(!V->Report.IsEmpty()&&(!Ready||Review)&&Block!=V->Report)Type(V->Report,A,Y+745,842,16,Warm);
}
