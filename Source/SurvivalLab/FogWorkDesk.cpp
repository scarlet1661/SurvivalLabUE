#include "RidgeController.h"
#include "FogWorkshop.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "FogStockSites.h"
#include "Engine/Texture2D.h"

// Printed before departure. No match state, randomised stops or rival visits.
void ARidgeHUD::SupplyPlates(int Item,int Have,int Need,float X,float Y,float W,float AreaX,float AreaY,float AreaWidth)
{
    using namespace FogStyle;
    using namespace FogWorks;
    static_assert(UE_ARRAY_COUNT(FogStock::Sites[0])==Fog::Relay);
    if(Item<0||Item>=6)
    {
        if(Item==6||Item==7)
        {
            Type(Supply(Item,Fog::Lab),X+6,Y+16,W-10,16,Paper,Heavy);
            Type(Supply(Item,0),X+6,Y+42,W-10,16,Ash);
        }
        else Type(Supply(Item,0),X+6,Y+29,W-10,16,Paper,Heavy);
        return;
    }
    auto Print=[&](int Region,float L,float T,float H,bool Full)
    {
        const auto& Spots=FogStock::Sites[Region];
        const float Span=H*11420.f/8340.f;
        auto* Sheet=Region?BasinPlan.Get():RidgePlan.Get();
        if(Sheet)DrawTexture(Sheet,Left+L*Scale,Top+T*Scale,Span*Scale,H*Scale,0,0,
            Region?1.f:11420.f/18260.f,1,FLinearColor(.74f,.83f,.82f));
        Panel(L,T,Span,H,Opacity(SeaInk,Full?.13f:.21f));
        for(int I=0;I<Fog::Relay;++I)
        {
            if(Rotating(I)||Specialty(I)!=Item)continue;
            const float A=L+Span*.5f+H*Spots[I].X/8340.f;
            const float B=T+H*.5f+H*Spots[I].Y/8340.f;
            const float D=Full?9:5;
            Panel(A-D*.5f-1,B-D*.5f-1,D+2,D+2,Carbon);
            Panel(A-D*.5f,B-D*.5f,D,D,Brass);
            if(!Full)continue;
            // B25 and B26 stand alongside one another. Put the label
            // outside such a pair, leaving room at the edge of the sheet.
            bool LeftOfSpot=A+53>L+Span;
            for(int J=0;J<Fog::Relay&&!LeftOfSpot;++J)
            {
                if(Rotating(J)||Specialty(J)!=Item)continue;
                const float DX=H*(Spots[J].X-Spots[I].X)/8340.f;
                const float DY=H*(Spots[J].Y-Spots[I].Y)/8340.f;
                LeftOfSpot=DX>0&&DX<61&&FMath::Abs(DY)<23;
            }
            const float TagX=A+(LeftOfSpot?-49:11);
            Panel(TagX,B-11,38,22,Carbon);
            Type(FString::Printf(TEXT("%s%02d"),Region?TEXT("B"):TEXT("C"),I+1),TagX,B,38,15,Warm,Dial,.5f);
        }
    };
    FString Markers;
    int Hover=INDEX_NONE;
    const float Slot=W*.5f;
    for(int Map=0;Map<2;++Map)
    {
        const float U=X+Slot*Map;
        const bool Hot=Over(U,Y,Slot-4,58);
        if(Hot)Hover=Map;
        const float Light=Highlight(U,Y,Hot);
        Wash(U,Y,Slot-4,58,SteelPlate,FMath::Lerp(Shade,TabFill,Light));
        Print(Map,U+4,Y+4,50,false);
        const auto Index=SiteCodes(Item,Map);
        Type(Map?TEXT("沉泵湾"):TEXT("北岭"),U+83,Y+16,Slot-122,16,Hot?Warm:Ivory,Heavy);
        Glyph(Icon::Eye,U+Slot-32,Y+7,18,Hot?Warm:Ash);
        if(Hot)Markers=Index;
        Type(Index,U+83,Y+40,Slot-93,16,Hot?Ivory:Paper,Dial);
        if(Hot)Panel(U,Y+56,Slot-4,2,Brass);
    }
    // Keep all cursor targets in place. The larger map is transient and
    // never covers the source strip or takes focus away from the recipe.
    if(Hover>=0)
    {
        // Replace the whole diagram while the pointer is on the source.
        // Cropping across an ingredient name made it look like missing text.
        Panel(AreaX,AreaY,AreaWidth,270,Carbon);
        ChartPrint(AreaX,AreaY,AreaWidth-368,270,.37f,.64f);
        Wash(AreaX,AreaY,AreaWidth-368,270,SteelPlate,Opacity(SeaInk,.41f));
        Panel(AreaX,AreaY,AreaWidth,2,Brass);
        const float Border=AreaX+AreaWidth-368;
        Panel(Border,AreaY+13,1,244,Rule);
        Print(Hover,Border+14,AreaY+11,248,true);
        Glyph(Icon::Pin,AreaX+24,AreaY+23,21,Brass);
        Type(Hover?TEXT("沉泵湾    /    补给箱"):TEXT("北岭    /    补给箱"),AreaX+55,AreaY+34,349,17,Warm,Heavy);
        Vignette(AreaX+86,AreaY+121,77,65,Opacity(SeaGlass,.19f));
        Model(FogStore::Model(Item),AreaX+33,AreaY+68,106);
        Type(Fog::Goods(Item).Title,AreaX+161,AreaY+97,267,31,Ivory,Heavy);
        Type(Markers,AreaX+162,AreaY+144,268,22,Warm,Dial);
        Panel(AreaX+24,AreaY+189,AreaWidth-417,1,Rule);
        Type(FString::Printf(TEXT("持有 %d     /     需要 %d"),Have,Need),AreaX+24,AreaY+222,221,18,Paper);
        const int Missing=FMath::Max(0,Need-Have);
        Type(Missing?FString::Printf(TEXT("还缺 %d 件"),Missing):FString(TEXT("已备齐")),
            AreaX+258,AreaY+222,AreaWidth-652,19,Missing?Warm:Moss,Heavy,1);
    }
}

void ARidgeHUD::RecipeLink(float X,float Y,float W,int32 Id,const FString& Name)
{
    using namespace FogStyle;
    const bool Hover=Over(X,Y,W,36);
    Panel(X,Y,W,36,Hover?SelectedInk:SteelPlate);
    Type(Name,X+10,Y+18,W-40,16,Hover?Warm:Paper,Heavy);
    Glyph(Icon::Next,X+W-24,Y+11,14,Hover?Warm:Ash);
    Buttons.Add({{X,Y},{W,36},EKeys::F11,Id});
}

void ARidgeHUD::MaterialUses(ARidgeController* PC,float X,float Y,int32 Material,int32 Current)
{
    using namespace FogStyle;
    using namespace FogWorks;
    const auto& L=PC->Voyage()->Ledger;
    const auto More=Destinations(L,Material,Current);
    const int Offset=More.IsValidIndex(PC->WorkMore)?PC->WorkMore:0;
    Type(TEXT("其他用途"),X,Y+18,100,16,Ash);
    if(More.IsEmpty())Type(Uses(Material),X+108,Y+18,685,16,Paper);
    for(int I=0;I<3&&More.IsValidIndex(I+Offset);++I)
    {
        const int To=More[I+Offset];
        RecipeLink(X+107+I*205,Y,198,To,Plan(L,To).Name);
    }
    if(More.Num()>3)
    {
        const bool MoreLit=Over(X+722,Y,82,36);
        Panel(X+722,Y,82,36,MoreLit?TabFill:SteelPlate);
        Type(FString::Printf(TEXT("%d / %d"),1+Offset/3,(More.Num()+2)/3),X+727,Y+18,52,16,Paper,Heavy,.5f);
        Glyph(Icon::Next,X+782,Y+11,14,Ash);
        Buttons.Add({{X+722,Y},{82,36},EKeys::F8,More.IsValidIndex(Offset+3)?Offset+3:0});
    }
}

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
    if(!Review&&!PC->WorkTrail.IsEmpty())
    {
        const auto Prev=Plan(L,PC->WorkTrail.Last());
        Box(X+238,Y+91,455,44,FString(TEXT("返回   /   "))+Prev.Name+TEXT("      Backspace"),EKeys::BackSpace);
    }
    else if(L.Recipe>=0)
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
    Box(X+1004,Y+91,134,44,TEXT("Tab  储物柜"),EKeys::Tab);
    Box(X+1148,Y+91,148,44,Review?TEXT("Esc  取消"):TEXT("Esc  返回"),EKeys::Escape);

    const FKey Tabs[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    const TCHAR* Titles[]={TEXT("1  加工"),TEXT("2  制造"),TEXT("3  船舱"),TEXT("4  回收"),TEXT("5  医疗")};
    for(int I=0;I<5;++I)Box(X+I*86,T,81,44,Titles[I],Tabs[I],I==Group);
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
        Box(A+322,T+380,200,46,TEXT("Tab   储物柜"),EKeys::Tab);
        if(!V->Report.IsEmpty())Type(V->Report,A,T+530,844,17,Warm,Heavy,.5f);
        return;
    }
    FFogLedger Next;
    FString Block;
    const bool Ready=Preview(*V,Job,Next,Block);
    const bool Install=Job.Improvement!=0,Done=!!(L.Workshop&Job.Improvement);
    const bool Scrap=Job.IsSalvage(),Pinned=L.Recipe==Job.Id;
    if(!Review&&!Scrap)
    {
        // The same input can feed several components. Show its net cost once.
        const auto Raw=Materials(L,Standard);
        const auto& Steps=Standard.Inputs;
        int Active=PC->WorkMaterial;
        if(!Raw.ContainsByPredicate([&](const auto& M){return M.Kind==Active;})&&
            !Steps.ContainsByPredicate([&](const auto& M){return M.Kind==Active;}))
        {
            const int Missing=Raw.IndexOfByPredicate([&](const auto& M){return M.Used>L.Count(M.Kind);});
            Active=Missing!=INDEX_NONE?Raw[Missing].Kind:Steps[0].Kind;
        }
        const auto* Chosen=Raw.FindByPredicate([&](const auto& M){return M.Kind==Active;});
        const int Step=Steps.IndexOfByPredicate([&](const auto& M){return M.Kind==Active;});
        const bool Part=FogStore::IsPart(Active);
        const int NeedNow=Chosen?Chosen->Used:Steps[Step].Count;
        const int Short=FMath::Max(0,NeedNow-L.Count(Active));
        const bool Direct=!Steps.ContainsByPredicate([](const auto& M){return FogStore::IsPart(M.Kind);});
        const float RawX=A+18,StepX=A+304,EndX=Direct?StepX:A+590;
        auto Row=[&](int N,int I){return T+145.f+(I-.5f*(N-1))*FMath::Min(72.f,216.f/N);};
        auto Wire=[&](float Start,float From,float At,float To,bool Lit,float Bend)
        {
            const FLinearColor Color=Lit?Opacity(Brass,.89f):Opacity(Ash,.36f);
            const float Wide=Lit?1.9f:1.f;
            Ink(Start,From,Start+Bend,From,Color,Wide);
            Ink(Start+Bend,From,At-11,To,Color,Wide);
            Ink(At-11,To,At,To,Color,Wide);
            Panel(At-3,To-2,4,4,Color);
        };
        auto Card=[&](float P,float Q,float H,int K,int Qty,int I)
        {
            const float W=228;
            const bool Hover=Over(P,Q-H*.5f,W,H),Focus=K==Active;
            const bool Make=I>=0&&FogStore::IsPart(K);
            const int Have=L.Count(K);
            const bool Enough=Have>=Qty;
            Panel(P,Q-H*.5f,W,H,Hover?TabFill:Focus?SelectedInk:SteelPlate);
            Panel(P,Q-H*.5f,3,H,Focus?Brass:Enough?Moss:Rule);
            const float Side=FMath::Min(H-4,56.f);
            Model(FogStore::Model(K),P+30-Side*.5f,Q-Side*.5f,Side);
            Type(FogStore::Label(K),P+61,Q-10,158,17,Focus?Warm:Ivory,Heavy);
            Type(Qty?FString::Printf(TEXT("%d / %d"),Have,Qty):TEXT("已备件"),P+61,Q+11,65,16,Enough?Moss:Warm,Heavy);
            if(I>=0)
            {
                const FString Action=!Make?TEXT("直接投入"):Expanded?(Enough?TEXT("库存"):TEXT("随单补齐")):
                    FString::Printf(TEXT("%c  加工"),TCHAR('F'+I));
                Type(Action,P+126,Q+11,91,15,Make?Paper:Ash,Body,1);
            }
            else if(!Enough)Type(FString::Printf(TEXT("缺 %d"),Qty-Have),P+133,Q+10,82,15,Warm,Body,1);
            Buttons.Add({{P,Q-H*.5f},{W,H},EKeys::F10,K});
            if(Make&&!Expanded)
            {
                const FKey Keys[]={EKeys::F,EKeys::G,EKeys::H};
                if(Over(P+135,Q-4,92,32))Panel(P+150,Q+25,67,1,Brass);
                Buttons.Add({{P+135,Q-4},{92,32},Keys[I]});
            }
        };
        Type(TEXT("原料"),RawX,T+20,76,17,Ivory,Heavy);
        Type(TEXT("库存 / 净需"),RawX+79,T+20,149,15,Ash,Body,1);
        if(!Direct)
        {
            Type(TEXT("加工件"),StepX,T+20,76,17,Ivory,Heavy);
            Type(TEXT("库存 / 所需"),StepX+79,T+20,149,15,Ash,Body,1);
        }
        for(int Layer=0;Layer<2;++Layer)
        {
            for(int I=0;I<Raw.Num();++I)
                for(const int To:Raw[I].Feeds)
                {
                    const bool Lit=Active==Raw[I].Kind||Step==To;
                    if(int(Lit)==Layer)Wire(RawX+228,Row(Raw.Num(),I),StepX,
                        Direct?T+124.f+To*11:Row(Steps.Num(),To),Lit,9+To*5);
                }
            if(Direct)continue;
            for(int I=0;I<Steps.Num();++I)
            {
                const bool Lit=Step==I||(Chosen&&Chosen->Feeds.Contains(I));
                if(int(Lit)==Layer)Wire(StepX+228,Row(Steps.Num(),I),EndX,T+124.f+I*11,Lit,9+I*5);
            }
        }
        for(int I=0;I<Raw.Num();++I)
            Card(RawX,Row(Raw.Num(),I),FMath::Min(64.f,216.f/Raw.Num()-5),Raw[I].Kind,Raw[I].Used,-1);
        if(!Direct)for(int I=0;I<Steps.Num();++I)
        {
            const float Q=Row(Steps.Num(),I);
            if(FogStore::IsPart(Steps[I].Kind))Card(StepX,Q,64,Steps[I].Kind,Steps[I].Count,I);
            else
            {
                const bool On=Step==I;
                const auto Tone=On?Brass:Ash;
                Ink(StepX,Q,StepX+43,Q,Tone,On?1.9f:1.f);
                Ink(StepX+185,Q,StepX+228,Q,Tone,On?1.9f:1.f);
                Panel(StepX+43,Q-16,142,32,Over(StepX+43,Q-16,142,32)?TabFill:Shade);
                Type(FString::Printf(TEXT("直接投入  × %d"),Steps[I].Count),StepX+43,Q,142,16,Tone,Heavy,.5f);
                Buttons.Add({{StepX+43,Q-16},{142,32},EKeys::F10,Steps[I].Kind});
            }
        }
        Wash(EndX,T+8,236,248,SteelPlate,Ghost);
        const bool Upgrade=FogStore::IsGear(Job.Output)&&FogStore::GradeOf(Job.Output)<3&&FogWatch::IsRecipe(Job.Output+1);
        Type(Install?TEXT("设施"):Group==4?TEXT("医疗"):Group?TEXT("成品"):TEXT("加工件"),EndX+13,T+27,94,15,Brass,Heavy);
        Type(Done?FString(TEXT("已安装")):FString::Printf(TEXT("× %d"),Job.Amount),EndX+118,T+27,105,17,Paper,Heavy,1);
        Model(Job.Model(),EndX+62,T+27,112);
        Type(Job.Name,EndX+7,T+147,222,22,Ivory,Heavy,.5f);
        FString Effect,Limit;
        if(FogStore::IsCare(Job.Output)&&Job.Effect.Split(TEXT("。"),&Effect,&Limit)&&!Limit.IsEmpty())
        {
            Type(Effect+TEXT("。"),EndX+5,T+173,226,15,Paper,Body,.5f);
            Type(Limit,EndX+5,T+194,226,15,Paper,Body,.5f);
        }
        else Type(Job.Effect,EndX+9,T+177,218,15,Paper,Body,.5f);
        if(Direct&&FogStore::IsPart(Job.Output))
        {
            const auto NextJobs=Destinations(L,Job.Output,Job.Id);
            Type(TEXT("可用于制作"),A+590,T+20,232,17,Ivory,Heavy);
            for(int I=0;I<FMath::Min(NextJobs.Num(),6);++I)
            {
                const float Q=T+55+I*37.f;
                const int Id=NextJobs[I];
                const auto To=Plan(L,Id);
                const bool Hover=Over(A+590,Q-17,236,34);
                Wire(EndX+236,T+117+I*7,A+590,Q,Hover,9+I*2);
                Panel(A+590,Q-17,236,34,Hover?SelectedInk:SteelPlate);
                Model(To.Model(),A+597,Q-16,32);
                Type(To.Name,A+637,Q,160,16,Hover?Warm:Paper,Heavy);
                Glyph(Icon::Next,A+803,Q-7,14,Hover?Warm:Ash);
                Buttons.Add({{A+590,Q-17},{236,34},EKeys::F11,Id});
            }
        }
        else if(Direct&&FogStore::IsCare(Job.Output))
        {
            const auto& Med=FogStore::Product(Job.Output);
            Type(TEXT("单件信息"),A+590,T+20,225,17,Ivory,Heavy);
            auto Fact=[&](int I,const TCHAR* Name,const FString& Value)
            {
                const float Q=T+65+I*49;
                Type(Name,A+590,Q,92,16,Ash);
                Type(Value,A+685,Q,137,18,Paper,Heavy,1);
                Panel(A+590,Q+23,232,1,Rule);
            };
            Fact(0,TEXT("用途"),Med.Action);
            Fact(1,TEXT("使用时间"),FString::Printf(TEXT("%.1f 秒"),Med.Time));
            Fact(2,TEXT("重量"),FString::Printf(TEXT("%.2f kg"),Med.Weight));
            Fact(3,TEXT("占用格数"),FString::Printf(TEXT("%d × %d"),Med.Size.X,Med.Size.Y));
        }
        if(Upgrade)RecipeLink(EndX+6,T+211,224,Job.Output+1,FString(TEXT("升级   "))+FogStore::Label(Job.Output+1));
        else if(Install)Type(TEXT("安装于船舱"),EndX+10,T+222,216,16,Moss,Heavy,.5f);
        else Type(FString::Printf(TEXT("储物柜已有  %d"),L.Count(Job.Output)),EndX+10,T+222,216,16,Moss,Heavy,.5f);
        Panel(A+18,T+270,808,1,Rule);
        Model(FogStore::Model(Active),A+18,T+278,60);
        Type(FogStore::Label(Active),A+88,T+294,165,20,Ivory,Heavy);
        const bool HasMap=Active>=0&&Active<6;
        const FString Availability=Short?FString::Printf(TEXT("缺 %d 件"),Short):FString(TEXT("已备齐"));
        Type(HasMap?FString(TEXT("可能出产   "))+Availability:Availability,A+88,T+322,140,15,Short?Warm:Moss,Heavy);
        Panel(A+230,T+285,1,47,Rule);
        if(Part)
        {
            const int MakeId=ComponentJob(Active);
            const auto Piece=Plan(L,MakeId);
            RecipeLink(A+249,T+290,208,MakeId,TEXT("查看加工配方"));
            const FString Fee=FString::Printf(TEXT("单件工费   %s"),*Credit(Piece.Cost));
            Type(Fee,A+477,T+296,321,16,Paper);
            Type(TEXT("也可拆解相应库存装备"),A+477,T+321,330,15,Ash);
        }
        else
        {
            SupplyPlates(Active,L.Count(Active),NeedNow,A+241,T+278,585,A+12,T,820);
        }
        MaterialUses(PC,A+21,T+346,Active,Job.Id);
        Type(Expanded?TEXT("合并工费"):TEXT("工费"),A+21,T+410,81,15,Ash);
        Type(Credit(Job.Cost),A+106,T+410,133,20,L.Credits<Job.Cost?Warm:Ivory,Dial);
        if(Combined.Usable())
        {
            Type(Expanded?TEXT("先用库存件，只加工缺件"):TEXT("缺件可和成品一并制作"),A+248,T+410,337,16,Ash);
            Box(A+600,T+391,225,37,Expanded?TEXT("C  分步加工"):TEXT("C  合并加工"),EKeys::C,Expanded);
        }
        else Type(TEXT("单击材料查看来源和用途"),A+277,T+410,537,16,Ash,Body,1);
        if(!Done)Box(A+277,T+487,189,54,Pinned?TEXT("Z  取消备料"):TEXT("Z  固定备料"),EKeys::Z,Pinned);
    }
    else
    {
        Wash(A,T,844,182,SteelPlate,Ghost);
        Model(Job.Model(),A+11,T+2,174);
        Type(Install?TEXT("船舱设施"):Scrap?TEXT("拆解原件"):Group?TEXT("成品装备"):TEXT("加工件"),A+205,T+32,427,15,Brass,Heavy);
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
        Type(Scrap?TEXT("回收数量"):TEXT("储物柜  /  所需"),A+605,T+188,212,15,Ash,Body,1);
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
            if(Part&&!Review&&!Scrap&&!Expanded)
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
        Type(Install?TEXT("安装数量"):Scrap?TEXT("材料售价"):TEXT("成品售价"),A+335,T+374,142,15,Ash);
        Type(Install?FString(TEXT("1 件")):Credit(Job.ValueOut()),A+335,T+405,151,19,Paper,Install?Body:Dial);
        Type(TEXT("占用格数"),A+497,T+374,275,15,Ash);
        Type(Space(L)+(Ready?TEXT("    >    ")+Space(Next):FString()),A+497,T+405,306,20,Paper,Dial);
    }
    Panel(A+24,T+433,796,1,Rule);
    const FString Balance=Ready?Credit(Next.Credits):Credit(L.Credits);
    Type(!Ready?Block:Review?(Scrap?TEXT("拆解会销毁原件，无法撤销"):Install?TEXT("扣除所列材料并永久安装，无法撤销"):Expanded?TEXT("含缺件加工费，扣除所列材料，制作不可撤销"):TEXT("消耗所列材料，制成后不可撤销")):
         !V->Report.IsEmpty()?V->Report:Install?TEXT("安装后永久生效"):Scrap?TEXT("拆解后材料入库，不获得现金"):TEXT("制造后入库，标价仅作比较"),
         A+24,T+462,797,17,Review||!Ready?Warm:Paper,Heavy);
    Type(Ready?TEXT("完成后余额"):TEXT("可用余额"),A+25,T+496,265,14,Ash);
    Type(Balance,A+25,T+524,251,23,Ivory,Dial);
    if(!Review&&!Scrap)Box(A+282,T+487,193,54,TEXT("F2  查来源"),EKeys::F2);
    if(Review&&Ready)
    {
        Box(A+286,T+487,197,54,TEXT("Esc  取消加工"),EKeys::Escape);
        ActionButton(A+496,T+487,320,54,Scrap?TEXT("Enter   确认拆解"):Install?TEXT("Enter   确认安装"):TEXT("Enter   确认制作"),EKeys::Enter);
    }
    else if(Ready)ActionButton(A+486,T+487,330,54,Scrap?TEXT("X    核对拆解"):TEXT("X    核对工单"),EKeys::X);
    else Box(A+486,T+487,330,54,TEXT("Tab    储物柜"),EKeys::Tab);
    if(!V->Report.IsEmpty()&&(!Ready||Review)&&Block!=V->Report)Type(V->Report,A,Y+745,842,16,Warm);
}
