#include "ClinicCanvas.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Engine/World.h"

void FClinicCanvas::Icon(int Item,float X,float Y,float Span,float Ink)const
{
    const float D=Span/30.f;
    auto Rect=[&](float A,float B,float W,float H,float Tone){Box(X+A*D,Y+B*D,W*D,H*D,Tone);};
    auto Stroke=[&](float A,float B,float W,float H){Edge(X+A*D,Y+B*D,W*D,H*D,Ink,1.5f);};
    if(Item==Clinic::Splint)
    {
        for(int I:{7,17}){Stroke(I,1,6,28);Rect(I+2,4,2,22,.55f);}
        for(int J:{7,21})Rect(4,J,22,3,Ink);
    }
    else if(Item==Clinic::Bandage||Item==Clinic::ClampWrap)
    {
        Stroke(3,6,24,18);Stroke(6,9,9,12);
        for(int I=17;I<25;I+=3)Rect(I,7,1,16,.48f);
        if(Item==Clinic::ClampWrap){Rect(0,13,30,4,Ink);Rect(8,11,5,8,.27f);}
    }
    else if(Item==Clinic::Food||Item==Clinic::Tobacco)
    {
        Stroke(2,4,26,22);Rect(4,6,22,3,Ink);Rect(4,22,22,2,.44f);
        if(Item==Clinic::Food){Rect(9,12,12,6,Ink);Rect(13,12,3,6,.23f);}
        else for(int I=7;I<26;I+=4)Rect(I,12,1,8,Ink);
    }
    else if(Item==Clinic::Relief||Item==Clinic::Cleanse)
    {
        Stroke(5,1,20,28);
        for(int I:{9,17})for(int J:{5,13,21})Rect(I,J,4,4,Ink);
        if(Item==Clinic::Cleanse)Rect(5,13,20,4,Ink);
    }
    else if(Item==Clinic::Booster)
    {
        Stroke(10,7,10,16);Rect(13,11,4,10,Ink);Rect(7,6,16,2,Ink);
        Rect(14,1,2,6,Ink);Rect(11,1,8,2,Ink);Rect(14,23,2,7,Ink);
    }
    else
    {
        Stroke(7,8,16,21);Stroke(11,2,8,6);
        Rect(7,14,16,8,Ink);
        if(Item==Clinic::Water)Rect(10,16,10,4,.19f);
        if(Item==Clinic::Splash){Rect(10,17,10,2,.19f);Rect(14,14,2,8,.19f);}
    }
}
void FClinicCanvas::Piece(const FClinicStack& Unit,float X,float Y,float W,float H,bool Carry)const
{
    const bool Selected=UI.Item==Unit.Serial;
    const auto& Row=Tables.Remedies[Unit.Kind];
    Box(X,Y,W,H,Carry?.39f:Selected?.31f:.221f,.98f);
    Edge(X,Y,W,H,Selected||Carry?.99f:Unit.bReserved?.79f:.41f,Selected?1.9f:1.f);
    const float D=FMath::Min(32.f,FMath::Min(W-12,H-16));
    Icon(Unit.Kind,X+(W-D)*.5f,Y+(H-D)*.5f-3,D,.864f);
    Number(FString::FromInt(Unit.Count),X+W-21,Y+H-10,16,15);
    if(Unit.bReserved)Text(TEXT("预留"),X+3,Y+10,W-6,13,.99f,0,true);
    if(!Carry)Register(X,Y,W,H,Tap::Item,Act::None,Unit.Serial,Unit.CaseId,Unit.Cell,0,
        FString::Printf(TEXT("%s    %d×%d   /   %d g   /   %s"),*Row.Label,Row.CellsX,Row.CellsY,Row.Grams*Unit.Count,
            Unit.bReserved?TEXT("处置中，不可移动"):TEXT("右键操作")),!Unit.bReserved);
}
void FClinicCanvas::Container(int CaseId,float X,float Y,float Side)const
{
    const auto Size=Bag.Size(CaseId);
    if(!Size.X)return;
    for(int I=0;I<Size.X*Size.Y;I++)
    {
        const float L=X+I%Size.X*Side,T=Y+I/Size.X*Side;
        Box(L,T,Side-2,Side-2,Over(L,T,Side,Side)?.244f:.146f);
        Register(L,T,Side,Side,Tap::Grid,Act::None,CaseId,I);
    }
    for(const auto& Stack:Bag.Items)
    {
        if(Stack.CaseId!=CaseId)continue;
        const auto Span=Stack.Span(Tables);
        const float L=X+Stack.Cell%Size.X*Side,T=Y+Stack.Cell/Size.X*Side;
        if(UI.bDragging&&UI.Start.Tap==Tap::Item&&UI.Start.A==Stack.Serial&&!UI.bSplit)continue;
        Piece(Stack,L,T,Span.X*Side-2,Span.Y*Side-2);
    }
}
void FClinicCanvas::Gear()const
{
    auto ContainerLabel=[&](int CaseId)
    {
        const auto Size=Bag.Size(CaseId);
        return Size.X?FString::Printf(TEXT("%d × %d"),Size.X,Size.Y):FString(TEXT("未穿戴"));
    };
    Group(34,102,312,TEXT("训练场装备"),FString::Printf(TEXT("%.2f kg 药品"),.001*Bag.Grams(Tables)));
    for(int I=-1;I<3;I++)
    {
        const float X=34+((I+1)%2)*159,Y=146+((I+1)/2)*51;
        Button(X,Y,153,44,I<0?FString(TEXT("空手")):FString::Printf(TEXT("%s   %d"),*Bag.Profiles[I].Label,Bag.Loaded[I]),
            Act::Slot,I,0,Bag.Slot==I);
    }
    Text(TEXT("插板"),34,272,216,17,.82f,0,true);
    const TCHAR* Ranks[]={TEXT("取下"),TEXT("标准  Ⅲ"),TEXT("岩灰  Ⅳ")};
    for(int I=0;I<3;I++)Button(34+I*106,297,101,37,Ranks[I],Act::CharacterPlate,I,0,Bag.Plate==I);
    Group(34,366,312,TEXT("收纳装备"));
    const TCHAR* Label[]={TEXT("口袋"),TEXT("背包"),TEXT("胸挂"),TEXT("保险箱")};
    for(int J=1;J<=3;J++)
    {
        const float Y=409+(J-1)*82;
        Text(Label[J],34,Y,145,17,.86f,0,true);Text(ContainerLabel(J),180,Y,166,16,.68f,1);
        int Current=J==1?Bag.Pack:J==2?Bag.Rig:Bag.CaseGrade;
        const int Count=J==3?2:4;
        for(int I=0;I<Count;I++)
        {
            const FString Name=!I?FString(TEXT("卸下")):J==3?FString(TEXT("2×2")):J==2?
                FString::Printf(TEXT("4×%d"),I+1):FString::Printf(TEXT("6×%d"),I+4);
            const float Step=318.f/Count;
            Button(34+I*Step,Y+18,Step-6,37,Name,Act::Resize,J,I,I==Current);
        }
    }
    SetPage(34,655,312,TEXT("查看课程道具"),Page::Course);
    Group(380,102,304,TEXT("背包"),ContainerLabel(1));
    Container(1,380,146,51);
    if(!Bag.Pack)
    {
        Box(380,146,304,348,.126f);
        Icon(Clinic::Splint,515,262,32,.46f);
        Text(TEXT("选择左侧背包容量"),380,329,304,16,.71f,.5f);
    }
    Group(380,526,304,TEXT("衣物口袋"),ContainerLabel(0));
    Container(0,380,573,51);
    Group(712,102,206,TEXT("胸挂"),ContainerLabel(2));
    Container(2,712,146,51);
    Group(712,380,206,TEXT("保险箱"),ContainerLabel(3));
    Container(3,712,426,51);
    Group(948,102,384,TEXT("训练补给架"),TEXT("每种一份"));
    for(int I=0;I<Clinic::ItemCount;I++)
    {
        const auto& Row=Tables.Remedies[I];
        const float Y=143+I*45;
        const bool Ready=Bag.OnShelf.IsValidIndex(I)&&Bag.OnShelf[I];
        Box(948,Y,384,41,.135f);
        Icon(I,958,Y+7,26,Ready?.92f:.49f);
        Text(Row.Label,995,Y+20,102,16,Ready?.93f:.6f);
        Text(FString::Printf(TEXT("%d×%d   %d g"),Row.CellsX,Row.CellsY,Row.Grams),1095,Y+20,108,14,.68f);
        Button(1212,Y+4,69,33,Ready?TEXT("领取"):TEXT("已领"),Act::Pickup,I,0,false,
            Ready?TEXT("从补给架取一份放入可用空间"):TEXT("完整训练重置后补充"),Ready);
        Button(1286,Y+4,42,33,TEXT("+"),Act::Extra,I,0,false,TEXT("测试专用    额外添加一份"));
    }
    SetPage(948,654,384,TEXT("B    使用背包药品治疗人偶"),Page::Care);
    if(const auto* Unit=Bag.Find(UI.Item))
    {
        const auto& Row=Tables.Remedies[Unit->Kind];
        Text(Row.Label,380,660,148,18,.97f,0,true);
        Text(FString::Printf(TEXT("× %d    ·    %d g"),Unit->Count,Row.Grams*Unit->Count),380,683,152,15,.69f);
        Button(559,649,103,42,TEXT("转移"),Act::Transfer,Unit->Serial,0,false,{},!Unit->bReserved);
        Button(669,649,103,42,TEXT("拆分"),Act::Split,Unit->Serial,0,false,{},!Unit->bReserved&&Unit->Count>1);
        Button(779,649,139,42,TEXT("治疗人偶"),Act::Packed,Unit->Serial,S.Selection,false,{},!Unit->bReserved,Tap::Order,S.WoundId);
    }
}
void FClinicCanvas::Course()const
{
    auto* PC=CastChecked<ARidgeController>(Control.GetOwner());
    auto* Actor=PC->Runner();
    auto* Pack=Actor->Pack();
    Group(34,109,697,TEXT("障碍课程"),FString::Printf(TEXT("%d / %d 格     %.1f kg"),Pack->Occupied(),Pack->Capacity,Pack->Kg()));
    for(int I=0;I<int(ERidgeItem::Count);I++)
    {
        const auto Key=ERidgeItem(I);
        const int N=Pack->Pieces(Key);
        const float Y=161+I*74;
        Box(34,Y,697,65,PC->Selected==I?.249f:.141f);
        Text(Pack->Label(Key),54,Y+32,155,19,.94f,0,true);
        Text(FString::Printf(TEXT("× %d   /   %.2f kg"),N,N*Pack->Mass(Key)),221,Y+32,198,16,.73f);
        Register(34,Y,697,65,Tap::Course,Act::None,I);
        Button(489,Y+11,107,43,TEXT("使用"),Act::None,I,1,false,{},N>0,Tap::Course);
        Button(607,Y+11,109,43,TEXT("放下"),Act::None,I,2,false,{},N>0,Tap::Course);
    }
    Group(789,109,543,TEXT("基础包扎练习"),TEXT("独立课程"));
    const auto* Dummy=Actor->Partner();
    if(Dummy)
    {
        const TCHAR* Zones[]={TEXT("手臂识别带"),TEXT("小腿识别带")};
        for(int I=0;I<2;I++)
        {
            const float Y=196+I*72;
            Text(Zones[I],789,Y,196,18,.96f);
            Text((Dummy->LastDrillMask&(1<<I))?TEXT("待修复"):TEXT("完成"),1103,Y,228,18,.81f,1);
            Meter(789,Y+23,543,Dummy->LastDrillMask&(1<<I)?0.f:1.f);
        }
    }
    Text(TEXT("靠近课程人偶，用训练绷带和修复贴处理识别带。"),789,352,543,17,.76f);
    SetPage(789,425,543,TEXT("返回训练背包"),Page::Gear);
    SetPage(789,473,543,TEXT("检查人偶实际伤情"),Page::Care);
}
