#include "FogReach.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogPitch.h"
#include "RidgeController.h"

namespace FogCampLayout
{
    constexpr float Start=174,Stride=521,Span=497,ListTop=234,Line=49,Card=72;
    int UsedCells(const TArray<FFogTile>& Items)
    {
        int N=0;
        for(const auto& T:Items)N+=FogStore::Area(T.Kind);
        return N;
    }
}

void FFogReach::Prompt(ARidgeHUD& H,const AFogCabin& Cabin)const
{
    using namespace FogStyle;
    const int At=Nearby(Cabin);
    const auto* Hint=At==Clearing?TEXT("F  扎营"):At==Chest?TEXT("F  主箱与扩建"):At==Bench?
        TEXT("F  加工台"):At==Beacon?TEXT("F  潮标"):TEXT("靠近帐内主箱");
    const float X=H.Width-484,Y=H.Height-82;
    H.Plate(X,Y,452,47,Opacity(Carbon,.88f));
    H.Type(FString(Hint)+TEXT("      M  地图      G  回舰"),X+10,Y+23,432,18,At>=0?Warm:Ivory,Heavy,.5f);
}

bool FFogReach::SelectCampRow(const AFogCabin& Cabin,float X,float Y)
{
    using namespace FogCampLayout;
    if(Page==Transit||Y<ListTop||X<Start||X>=Start+Stride+Span)return false;
    if(Page==Chest)
    {
        const int Lane=X>=Start+Stride;
        const int Index=int((Y-ListTop)/Line);
        if(X>=Start+Lane*Stride+Span||Index>=Rows)return false;
        const auto& D=Cabin.PC->Voyage()->Ledger;
        const auto& Storage=Lane?D.Camp.Cargo:D.Shelves;
        const int SelectedRow=FirstRow(Lane,Storage.Num())+Index;
        if(!Storage.IsValidIndex(SelectedRow))return false;
        Column=Lane;
        Row=SelectedRow;
    }
    else
    {
        const int Index=int((Y-ListTop)/Card);
        if(Index>=(Page==Upgrades?4:Page==Clearing?1:2))return false;
        Row=Index;
    }
    return true;
}

void FFogReach::CampView(ARidgeHUD& H,const AFogCabin& Cabin)const
{
    using namespace FogCampLayout;
    using namespace FogStyle;
    using namespace FogCamp;
    if(Page==Transit){TransitView(H,Cabin);return;}
    const auto& D=Cabin.PC->Voyage()->Ledger;
    const auto& C=D.Camp;
    const float X=(H.Width-1366)*.5f,Y=(H.Height-768)*.5f;
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.Plate(X+142,Y+77,1082,614,Shade,14);
    H.Panel(X+142,Y+77,1082,3,Brass);
    const TCHAR* PageTitle=Page==Chest?TEXT("带锁主箱"):Page==Upgrades?TEXT("营地扩建"):
        Page==Bench?TEXT("加工台"):Page==Beacon?TEXT("潮标"):TEXT("初次扎营");
    H.Type(FogReach::Name(Here(Cabin))+TEXT("    /    ")+PageTitle,X+Start,Y+131,598,28,Ivory,Heavy);
    H.Type(FString::Printf(TEXT("余额    %d CR"),D.Credits),X+907,Y+131,285,19,Warm,Heavy,1);
    H.Panel(X+Start,Y+162,1018,1,Rule);
    FString Button,Help;
    bool Enabled=true;
    const FString Missing=Page==Clearing?PitchBlock(D,FogReach::Member(*Cabin.PC)):FString();
    if(Page==Chest)
    {
        for(int I=0;I<2;++I)
        {
            const auto& Items=I?C.Cargo:D.Shelves;
            const float A=X+Start+Stride*I;
            const auto Cap=FString::Printf(TEXT("   %d / %d 格"),UsedCells(Items),I?C.Capacity():D.Capacity());
            H.Box(A,Y+179,Span,43,(I?TEXT("营地主箱"):TEXT("舰上储物柜"))+Cap,I?EKeys::Right:EKeys::Left,Column==I);
            const int From=FirstRow(I,Items.Num());
            if(Items.IsEmpty())H.Type(TEXT("暂无物品"),A,Y+352,Span,18,Ash,Body,.5f);
            for(int N=From;N<FMath::Min(Items.Num(),From+Rows);++N)
            {
                const auto& T=Items[N];
                const auto S=FogStore::Shape(T.Kind,T.bTurned);
                const float B=Y+ListTop+(N-From)*Line;
                const bool Chosen=Column==I&&N==Row;
                H.Panel(A,B,Span,Line-3,Chosen?SelectedInk:H.Over(A,B,Span,Line-3)?SteelPlate:Carbon);
                if(Chosen)H.Panel(A,B,3,Line-3,Brass);
                H.Type(FogStore::Label(T.Kind),A+15,B+23,286,18,Chosen?Warm:Ivory,Heavy);
                const TCHAR* Info=T.State.Layers?TEXT("混装"):T.State.Loaded()?TEXT("含插板"):T.State.Sight?
                    TEXT("带镜"):T.State.HasFittings()?TEXT("已改装"):T.State.Wear?TEXT("有磨损"):TEXT("");
                H.Type(Info,A+309,B+23,97,15,Moss);
                H.Type(FString::Printf(TEXT("%d × %d"),S.X,S.Y),A+404,B+23,75,16,Paper,Body,1);
            }
            if(Items.Num()>Rows)
            {
                const float Unit=Line*Rows/Items.Num();
                H.Panel(A+Span-3,Y+ListTop+From*Unit,3,Rows*Unit,Ash);
            }
        }
        Button=Column?TEXT("Enter  取回储物柜"):TEXT("Enter  存入主箱");
        Enabled=Column?!C.Cargo.IsEmpty():!D.Shelves.IsEmpty();
        Help=D.Transfer.Flying()?TEXT("主箱已预留货位 · P 查看货单"):
            TEXT("左右切换 · 上下选择 · 存入主箱的物品留在营地");
    }
    else
    {
        const Order First=Page==Upgrades?Order::Secure:Page==Bench?Order::Gauze:Page==Beacon?Order::Redeem:Order::Pitch;
        const int Count=Page==Upgrades?4:Page==Clearing?1:2;
        FString Status;
        if(Page==Beacon)
        {
            FFogCamp Now;
            Now.Built=C.Built;Now.LastRelay=C.LastRelay;Now.Power=C.Power;Now.Pending=C.Pending;
            const auto T=FDateTime::UtcNow().ToUnixTimestamp();
            Now.Receive(T);
            const auto More=!Now.Power?FString(TEXT("转递耗尽")):Now.Pending>=Now.Buffer()?FString(TEXT("报文已满")):
                FString::Printf(TEXT("下次转递  %lld 秒"),FMath::Max<int64>(0,Now.LastRelay+Interval-T));
            Status=FString::Printf(TEXT("待收报文   %d / %d       可领   %d CR       可用转递   %d / %d       %s"),
                Now.Pending,Now.Buffer(),Rate*Now.Pending,Now.Power,PowerMax,*More);
            Help=TEXT("每 15 分钟转递一次，报文积满会停止接收。修复前请先收完栈票。");
        }
        else if(Page==Bench)
        {
            Status=FString::Printf(TEXT("主箱已用   %d / %d 格     ·     请先把原料存入主箱"),UsedCells(C.Cargo),C.Capacity());
            Help=TEXT("原料和成品都在主箱内结算。空间不足时保留全部材料。");
        }
        else if(Page==Clearing)
        {
            const auto& Cost=Offer(Order::Pitch);
            const bool Self=D.Duty.Way==FogDuty::Buried;
            Status=D.Transfer.Fund?FString::Printf(TEXT("已封存 %d CR · 扎营不再扣款"),D.Transfer.Fund):
                Self?FString(TEXT("安家款未封存")):FString::Printf(TEXT("确认扎营扣 %d CR"),Cost.Fee);
            Help=Missing.IsEmpty()?TEXT("材料从舰上储物柜取用，其他物资留在舰上"):TEXT("离开后按 G 返回，可随时再来");
        }
        else
        {
            Status=TEXT("选择要增建的设施");
            Help=TEXT("面向帐篷入口，左边是潮标，右边是加工台。靠近设施按 F 使用。");
        }
        H.Type(Status,X+Start,Y+200,1018,19,Missing.IsEmpty()?Moss:Warm,Heavy);
        for(int I=0;I<Count;++I)
        {
            const auto Job=Order(int(First)+I);
            const auto& O=Offer(Job);
            const float B=Y+ListTop+I*Card,A=X+Start;
            const bool Done=(O.Add&C.Built)!=0;
            H.Panel(A,B,1018,Card-5,Row==I?SelectedInk:H.Over(A,B,1018,Card-5)?SteelPlate:Carbon);
            if(Row==I)H.Panel(A,B,3,Card-5,Brass);
            H.Type(O.Title,A+17,B+33,170,21,Done?Moss:Row==I?Warm:Ivory,Heavy);
            H.Type(O.Benefit,A+183,B+33,498,17,Paper);
            const bool Pitch=Job==Order::Pitch;
            H.Type(Pitch?FogStore::Label(O.Input)+TEXT(" ×1"):Done?FString(TEXT("已建好")):
                Job==Order::Redeem?FString(TEXT("结算全部")):Price(Job),
                A+688,B+33,310,17,Done?Moss:Pitch?(D.HasStored(O.Input,{})?Moss:Warm):D.Credits<O.Fee?Warm:Ivory,Heavy,1);
            if(Row==I){Button=FString(TEXT("Enter  "))+O.Title;Enabled=!Done&&Missing.IsEmpty();}
        }
        if(Page==Clearing)
        {
            H.Type(Missing.IsEmpty()?TEXT("已备齐"):*Missing,X+Start,Y+364,970,21,Missing.IsEmpty()?Moss:Warm,Heavy);
            H.Type(TEXT("地契已保留 · 再到荒地会回到这里"),X+Start,Y+410,992,17,Paper);
            H.Type(TEXT("扎营后在主箱存取物资或扩建"),X+Start,Y+447,992,17,Paper);
        }
    }
    const bool Hint=!Cabin.Hint.IsEmpty()&&Cabin.Hint!=Missing;
    H.Type(Hint?Cabin.Hint:Help,X+Start,Y+566,1018,17,Hint?Warm:Paper);
    H.Panel(X+Start,Y+595,1018,1,Rule);
    H.Box(X+Start,Y+614,165,48,Page==Upgrades?TEXT("Esc  返回主箱"):TEXT("Esc  离开"),EKeys::Escape);
    if(Page==Chest)
    {
        H.Box(X+353,Y+614,148,48,TEXT("U  扩建营地"),EKeys::U);
        H.Box(X+513,Y+614,138,48,D.Transfer.Flying()?TEXT("P  待签收"):TEXT("P  搬家"),EKeys::P,D.Transfer.Flying());
    }
    if(Page!=Clearing)
    {
        H.Box(X+664,Y+614,48,48,TEXT("↑"),EKeys::Up);
        H.Box(X+718,Y+614,48,48,TEXT("↓"),EKeys::Down);
    }
    if(Enabled)H.Box(X+803,Y+614,389,48,Button,EKeys::Enter,true);
    else H.Type(Page==Clearing?TEXT("暂不能扎营"):Page==Chest?TEXT("请先选择物品"):TEXT("已建好"),X+803,Y+638,389,18,Ash,Heavy,.5f);
}
