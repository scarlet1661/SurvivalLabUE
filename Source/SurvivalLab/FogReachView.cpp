#include "FogReach.h"
#include "FogCabin.h"
#include "FogVisit.h"
#include "RidgeController.h"
#include "FogRecord.h"

void FFogReach::Draw(ARidgeHUD& H,const AFogCabin& Cabin)const
{
    using namespace FogStyle;
    if(Page>=0){CampView(H,Cabin);return;}
    if(auto* Call=UFogVisit::Get(Cabin.GetWorld());Call&&Call->bOffer){Call->DrawOffer(H,Cabin);return;}
    const auto P=Local(Cabin);
    const int Id=FogReach::Locate(P);
    const auto Who=FogReach::Member(*Cabin.PC);
    const int My=bValid?Book.Mine(Who):INDEX_NONE;
    const bool River=P.X>9070;
    const float X=(H.Width-1366)*.5f,Y=(H.Height-768)*.5f;
    auto Status=[&](int I)->FString
    {
        if(!bValid)return TEXT("待核对");
        if(I<0)return TEXT("界外");
        if(My==I)return TEXT("我的地");
        if(Book.Owners[I].IsValid())return TEXT("已登记");
        if(!Book.Free(I))return TEXT("邻地");
        return TEXT("空地");
    };
    const FString Zone=River?TEXT("干河床"):P.X<6560?TEXT("旧加油站"):TEXT("南侧便道");
    const bool Ready=Id>=0&&My<0&&bValid&&Book.Free(Id)&&Who.IsValid()&&!Cabin.PC->Voyage()->bWriteBlocked;
    if(!bMap)
    {
        H.Plate(28,25,346,72,Opacity(Carbon,.86f));
        H.Panel(28,25,3,72,Brass);
        H.Type(TEXT("荒地    /    ")+Zone,46,48,300,17,Paper);
        H.Type(Id<0?FString(TEXT("沿白色地标进入地块")):FogReach::Name(Id)+TEXT("     ")+Status(Id),
            46,77,300,21,Id==My&&My>=0?Moss:Warm,Heavy);
        const float A=H.Height-82;
        if(My==Id&&My>=0)Prompt(H,Cabin);
        else
        {
            H.Plate(H.Width-422,A,390,47,Opacity(Carbon,.84f));
            H.Type(Ready?TEXT("F  选址      M  地图      G  回舰"):TEXT("F  地界      M  地图      G  回舰"),
                H.Width-408,A+23,356,18,Ivory,Heavy,.5f);
        }
        if(My>=0&&My!=Id)
        {
            const FVector D=FogReach::Center(My)-P;
            const float Turn=FRotator::NormalizeAxis(D.Rotation().Yaw-Cabin.PC->GetControlRotation().Yaw);
            const auto* Bearing=FMath::Abs(Turn)<18?TEXT("前方"):FMath::Abs(Turn)>152?TEXT("身后"):Turn>0?TEXT("右侧"):TEXT("左侧");
            H.Plate(H.Width-320,25,288,47,Shade);
            H.Type(FString::Printf(TEXT("住地  %s    %s  %.0f 米"),*FogReach::Name(My),Bearing,D.Size2D()*.01),
                H.Width-300,49,246,17,Moss,Heavy,.5f);
        }
        if(!Cabin.Hint.IsEmpty())
        {
            H.Plate(X+416,A-57,534,51,Shade);
            H.Type(Cabin.Hint,X+430,A-32,506,19,Warm,Heavy,.5f);
        }
        return;
    }
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.Plate(X+82,Y+52,1202,664,Shade,14);
    H.Panel(X+82,Y+52,1202,3,Brass);
    H.Type(TEXT("荒地    /    地块登记"),X+116,Y+98,668,28,Ivory,Heavy);
    H.Type(TEXT("地块边长 16 米    ·    登记地四周及对角须留空"),X+668,Y+99,573,17,Paper,Body,1);
    const float A=X+116,B=Y+142;
    H.Panel(A,B,785,449,Carbon);
    const float U=A+62,V=B+165;
    auto PX=[&](double CM){return U+CM*.041f;};
    auto PY=[&](double CM){return V+CM*.041f;};
    H.Panel(PX(6870),PY(-1630),89,304,SteelPlate);
    for(int I=0;I<20;++I)
        H.Ink(PX(6870),PY(-1470)+I*14,PX(8910),PY(-1190)+I*14,Rule,1.f);
    H.Type(TEXT("高坎"),PX(6870),PY(1910),89,18,Paper,Heavy,.5f);
    const FVector2D Trail[]={{-600,0},{5540,0},{6210,-630},{6220,-1940},{6830,-2660},{8100,-2750},
        {9150,-2610},{9820,-1720},{9940,-596},{10590,-60},{15420,5}};
    for(int J=1;J<UE_ARRAY_COUNT(Trail);++J)
        H.Ink(PX(Trail[J-1].X),PY(Trail[J-1].Y),PX(Trail[J].X),PY(Trail[J].Y),Ash,3);
    H.Type(TEXT("公路入口"),A+16,V-40,99,15,Paper);
    H.Type(TEXT("A    旧加油站"),PX(1200),PY(-1450),251,22,Warm,Heavy);
    H.Type(TEXT("B    干河床"),PX(10800),PY(-1450),208,22,Steel,Heavy);
    H.Type(TEXT("南侧便道"),PX(6840),PY(-3390),107,15,Ash,Body,.5f);
    for(int I=0;I<FogReach::Plots;++I)
    {
        const auto C=FogReach::Center(I);
        const float L=PX(C.X)-31,T=PY(C.Y)-31;
        const bool Available=bValid&&Book.Free(I);
        const auto Tint=I==My?Moss:I==Id?Warm:Available?Paper:Ash;
        H.Panel(L,T,62,62,I==Id?SelectedInk:Available?SteelPlate:Shade);
        H.Type(FogReach::Name(I),L,T+19,62,19,Tint,Heavy,.5f);
        H.Type(Status(I),L+3,T+43,56,14,Tint,Body,.5f);
        if(I==Id||I==My)H.Panel(L,T+60,62,2,Tint);
    }
    const float AX=PX(P.X),AY=PY(P.Y);
    const auto D=Cabin.PC->GetControlRotation().Vector().GetSafeNormal2D();
    H.Ink(AX,AY,AX+16*D.X,AY+16*D.Y,Warm,3);
    H.Panel(AX-6,AY-6,12,12,Carbon);H.Panel(AX-4,AY-4,8,8,Warm);
    H.Type(TEXT("金点为当前位置，短线为朝向"),A+18,B+420,520,15,Ash);
    H.Type(Zone,X+944,B+26,291,24,Ivory,Heavy);
    H.Type(Id<0?TEXT("目前在地界外"):FogReach::Name(Id)+TEXT("   /   ")+Status(Id),X+944,B+69,300,21,Warm,Heavy);
    H.Panel(X+944,B+106,290,1,Rule);
    const bool Confirm=Ready&&Selected==Id;
    const bool Taken=Id>=0&&Book.Owners[Id].IsValid();
    const bool NextTo=Id>=0&&bValid&&!Taken&&!Book.Free(Id);
    const auto* Tip=!bValid?TEXT("地契无法核对 · 暂停登记"):!Who.IsValid()?TEXT("回舱按 K 登记身份"):
        My>=0?Id!=My?TEXT("按方位提示返回住地"):Cabin.PC->Voyage()->Ledger.Camp.Pitched()?
            TEXT("到帐内按 F 打开主箱"):TEXT("关闭地图，按 F 查看扎营"):
        Id<0?TEXT("走进白色地标内"):Taken?TEXT("已有人登记 · 另选空地"):
        NextTo?TEXT("邻地不可登记 · 另选空地"):!Ready?TEXT("存档只读 · 不能登记"):
        Confirm?TEXT("确认后不能改选"):TEXT("关图后按 F 选址");
    H.Type(My>=0?TEXT("我的住地    ")+FogReach::Name(My):FString(TEXT("每人限一块地")),X+944,B+143,296,19,Moss,Heavy);
    H.Type(Tip,X+944,B+187,304,17,NextTo||(Taken&&My!=Id)||!bValid?Warm:Paper,Heavy);
    H.Type(TEXT("旧站沿路可达"),X+944,B+262,295,16,Ash);
    H.Type(TEXT("去干河床需向南绕行"),X+944,B+293,295,16,Ash);
    if(Confirm)H.Box(X+944,B+349,294,56,TEXT("Enter  确认登记 ")+FogReach::Name(Id),EKeys::Enter,true);
    H.Box(X+116,Y+624,201,51,TEXT("Esc  继续查看现场"),EKeys::Escape);
    if(Selected<0)H.Box(X+363,Y+624,222,51,TEXT("I  邀请与回访"),EKeys::I);
    H.Box(X+1050,Y+624,187,51,bFromDepot?TEXT("G  返回行动台"):TEXT("G  返回泊灯号"),EKeys::G);
}
