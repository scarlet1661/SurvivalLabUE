#include "FogReach.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "RidgeController.h"

void FFogReach::TransitView(ARidgeHUD& H,const AFogCabin& Cabin)const
{
    using namespace FogStyle;
    const auto& L=Cabin.PC->Voyage()->Ledger;
    const auto& T=L.Transfer;
    const bool Fresh=L.Revision==Rev;
    const bool Self=L.Duty.Way==FogDuty::Buried;
    const bool Moving=T.Flying();
    const bool Allowed=T.Issued()&&!Self&&L.Duty.CanShip();
    const int N=!Fresh?0:Moving?T.Freight.Num():Manifest.Num();
    const int64 Remaining=Moving?FMath::Max<int64>(0,T.Due-FDateTime::UtcNow().ToUnixTimestamp()):0;
    const float X=(H.Width-1366)*.5f,Y=(H.Height-768)*.5f;
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.Plate(X+142,Y+77,1082,614,Shade,14);
    H.Panel(X+142,Y+77,1082,3,Brass);
    const auto Lot=FogReach::Name(Here(Cabin));
    H.Type(Self?TEXT("搬家    /    自行安家"):TEXT("搬家    /    转运牌"),X+174,Y+130,500,28,Ivory,Heavy);
    H.Type(TEXT("泊灯号     →     ")+Lot+TEXT("  主箱"),X+754,Y+130,438,19,Paper,Heavy,1);
    H.Panel(X+174,Y+164,1018,1,Rule);
    H.Panel(X+174,Y+193,606,352,Carbon);
    const auto A=X+204,B=X+817;
    H.Type(Self?TEXT("埋藏凭据"):Moving?TEXT("已封存货单"):TEXT("装运预览"),A,Y+225,350,21,Ivory,Heavy);
    if(N)
    {
        H.Type(FString::Printf(TEXT("%d – %d   /   %d 件"),Row+1,FMath::Min(N,Row+Rows),N),
            A+342,Y+225,205,16,Paper,Body,1);
        for(int I=Row;I<FMath::Min(N,Row+Rows);++I)
        {
            const auto& Tile=Moving?T.Freight[I]:L.Shelves[Manifest[I]];
            const auto Top=Y+272+(I-Row)*44;
            H.Panel(A,Top-22,546,1,Rule);
            H.Type(FString::Printf(TEXT("%02d"),I+1),A,Top,40,15,Ash);
            H.Type(FogStore::Label(Tile.Kind),A+48,Top,325,18,Paper,Heavy);
            H.Type(Tile.State.Layers?TEXT("混装"):Tile.State.Sight?TEXT("带镜"):Tile.State.Loaded()?TEXT("含插板"):
                Tile.State.Plain()?TEXT(""):TEXT("原状"),A+383,Top,78,15,Moss);
            H.Type(FString::Printf(TEXT("%d 格"),FogStore::Area(Tile.Kind)),A+468,Top,77,16,Paper,Body,1);
        }
    }
    else
    {
        auto Line=[&](float V,const TCHAR* Message){H.Type(Message,A,Y+V,544,18,Paper);};
        if(!Fresh)Line(316,TEXT("清单已变化，请返回主箱再打开。"));
        else if(Self)
        {
            Line(299,T.Delivered?TEXT("已安家 · 可在主箱扩建"):
                T.Issued()?TEXT("帐篷已建好 · 确认不扣款"):TEXT("值班角 · 找班长核对埋藏凭据"));
            Line(348,TEXT("舰上储物柜和装备保留"));
            Line(397,TEXT("此路线不提供空运 · 在主箱逐件搬运"));
        }
        else if(!Allowed)
        {
            Line(299,!L.Duty.Met()?TEXT("值班角 · 找班长登记"):
                !L.Duty.Way?TEXT("值班角 · 找班长按 T 查看离舰条件"):
                !L.Duty.CanShip()?TEXT("值班角 · 与班长再核回执"):TEXT("值班角 · 找班长按 T 领转运牌"));
        }
        else
        {
            Line(299,L.Shelves.IsEmpty()?TEXT("舰上没有上架物资"):TEXT("主箱剩余空间放不下货物"));
            if(!L.Shelves.IsEmpty())Line(348,TEXT("返回主箱腾出空间，或按 U 扩建"));
        }
    }
    const auto Heading=!Fresh?FString(TEXT("已过期")):Self?(T.Delivered?FString(TEXT("自建完成")):FString(TEXT("自行安家"))):
        !T.Issued()?FString(TEXT("尚未领牌")):Moving?(Remaining?FString::Printf(TEXT("预计 %lld 秒抵达"),Remaining):FString(TEXT("已到达 · 待签收"))):
        Allowed&&N?FString::Printf(TEXT("本次可运 %d 件"),N):FString::Printf(TEXT("已交付 %d 件"),T.Delivered);
    H.Type(Heading,B,Y+228,374,24,Warm,Heavy);
    H.Panel(B,Y+267,374,1,Rule);
    if(!Self&&Fresh)
    {
        H.Type(Moving?TEXT("已装运 · 签收后存入主箱"):TEXT("装备、寄售和待入库物品留在舰上"),B,Y+307,374,18,Paper);
        if(Moving)
        {
            H.Type(TEXT("可先离开 · 回主箱按 P 继续"),B,Y+358,374,18,Moss);
            H.Box(B,Y+469,261,48,TEXT("R  退回整批货物"),EKeys::R);
        }
        else if(Allowed&&N)
            H.Type(TEXT("按货架顺序装货 · 确认后启运"),B,Y+358,374,18,Moss);
    }
    else if(Self&&Fresh)H.Type(TEXT("个人地契    /    ")+Lot,B,Y+307,374,18,Moss);
    H.Type(Cabin.Hint,X+174,Y+571,1018,17,Warm);
    H.Panel(X+174,Y+595,1018,1,Rule);
    H.Box(X+174,Y+614,169,48,TEXT("Esc  返回主箱"),EKeys::Escape);
    if(N>Rows)
    {
        H.Box(X+370,Y+614,66,48,TEXT("↑"),EKeys::Up);
        H.Box(X+448,Y+614,66,48,TEXT("↓"),EKeys::Down);
    }
    if(Fresh&&Self&&T.Issued()&&!T.Delivered)H.Box(B,Y+614,374,48,TEXT("Enter  在此安家"),EKeys::Enter,true);
    if(Allowed&&Fresh&&N&&!Remaining)
        H.Box(B,Y+614,374,48,Moving?TEXT("Enter  签收本批"):TEXT("Enter  呼叫空运艇"),EKeys::Enter,true);
}
