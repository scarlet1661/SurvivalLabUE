#include "FogVisit.h"
#include "FogCabin.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"

namespace
{
    void Sheet(ARidgeHUD& H,const FString& Title,const FString& Detail)
    {
        using namespace FogStyle;
        const float X=(H.Width-860)*.5f,Y=(H.Height-490)*.5f;
        H.Panel(0,0,H.Width,H.Height,Veil);
        H.Plate(X,Y,860,490,Shade,14);
        H.Panel(X,Y,860,3,Brass);
        H.Type(Title,X+35,Y+52,495,28,Ivory,Heavy);
        H.Type(Detail,X+495,Y+52,330,17,Moss,Heavy,1);
        H.Panel(X+35,Y+91,790,1,Rule);
        H.Panel(X+35,Y+392,790,1,Rule);
    }
}

void UFogVisit::DrawOffer(ARidgeHUD& H,const AFogCabin& Cabin)const
{
    using namespace FogStyle;
    const float X=(H.Width-860)*.5f,Y=(H.Height-490)*.5f;
    const auto& Camp=Cabin.PC->Voyage()->Ledger.Camp;
    const bool Ready=Camp.Home(FogReach::Member(*Cabin.PC),Camp.Lot);
    const bool Joining=Card.Token.IsValid();
    Sheet(H,TEXT("营地来访"),TEXT("可信局域网 · 仅 1 名访客 · 主人须在线"));
    H.Box(X+35,Y+120,383,59,TEXT("H  邀请队友"),EKeys::H,bHostChoice);
    H.Box(X+442,Y+120,383,59,TEXT("V  粘贴营地邀请"),EKeys::V,Joining);
    H.Type(Ready?TEXT("我的营地   /   ")+FogReach::Name(Camp.Lot):FString(TEXT("扎营后可邀请队友。")),X+36,Y+211,380,18,Moss);
    H.Type(Joining?Card.Address:FString(TEXT("未扎营也可以去做客。")),X+443,Y+211,381,18,Joining?Warm:Moss);
    H.Type(TEXT("来访期间仅可参观 · 主箱、物资和设施上锁"),X+35,Y+273,788,18,Paper);
    H.Type(TEXT("个人档案、委托、回执和储物柜互不可见"),X+35,Y+305,788,18,Paper);
    H.Type(Notice,X+35,Y+352,788,19,Warm,Heavy);
    H.Box(X+35,Y+415,190,49,TEXT("Esc  返回地图"),EKeys::Escape);
    if(Joining||bHostChoice)
        H.Box(X+517,Y+415,308,49,Joining?TEXT("Enter  请求来访"):TEXT("Enter  开启来访"),EKeys::Enter,true);
}

void UFogVisit::Draw(ARidgeHUD& H,const ARidgeController& PC)const
{
    using namespace FogStyle;
    const float X=(H.Width-860)*.5f,Y=(H.Height-490)*.5f;
    const auto Now=FPlatformTime::Seconds();
    if(bLeaving||!bEntered)
    {
        H.Panel(0,0,H.Width,H.Height,Carbon);
        H.Type(bLeaving?TEXT("正在回舰"):Side==Visitor?TEXT("等候主人确认呼号"):TEXT("正在前往营地"),
            X+40,Y+146,780,31,Ivory,Heavy,.5f);
        if(Side==Visitor&&!bLeaving)
        {
            H.Type(TEXT("本次呼号    ")+Caller,X+40,Y+231,780,28,Moss,Heavy,.5f);
            H.Type(TEXT("请把本次呼号告诉主人。"),X+40,Y+293,780,19,Paper,Body,.5f);
            H.Box(X+324,Y+370,212,51,TEXT("G  取消并回舰"),EKeys::G);
        }
        return;
    }
    const FString Place=(Lot<9?FString(TEXT("旧加油站    ")):FString(TEXT("干河床    ")))+FogReach::Name(Lot);
    if(!bPanel)
    {
        H.Plate(28,25,365,76,Opacity(Carbon,.86f));
        H.Panel(28,25,3,76,Brass);
        H.Type(Side==Visitor?TEXT("队友营地    /    来访"):TEXT("我的营地    /    接待"),46,50,309,17,Paper);
        H.Type(Place,46,79,300,21,Moss,Heavy);
        H.Plate(H.Width-406,H.Height-82,376,47,Opacity(Carbon,.85f));
        H.Type(TEXT("I  来访管理       G  各自回舰"),H.Width-392,H.Height-59,348,18,Ivory,Heavy,.5f);
        if(Now<HintUntil)H.Type(Notice,X,Y+411,860,19,Warm,Heavy,.5f);
        return;
    }
    Sheet(H,Side==Visitor?TEXT("队友营地"):TEXT("来访管理"),Place);
    if(Side==Visitor)
    {
        H.Type(TEXT("本次来访    ")+Caller,X+35,Y+152,790,25,Moss,Heavy);
        H.Type(TEXT("你已抵达队友选定的地块，随时可以自行回舰。"),X+35,Y+219,790,19,Paper);
        H.Type(TEXT("不能查看主箱、领取物资、改动地契或使用营地设备。"),X+35,Y+275,790,19,Paper);
        H.Type(TEXT("下次来访需要主人重新邀请。"),X+35,Y+341,790,18,Warm);
    }
    else if(Guest.IsValid()&&!RefusedAt)
    {
        H.Type((bGranted?FString(TEXT("正在做客    ")):FString(TEXT("来访申请    ")))+Caller,X+35,Y+144,650,26,Ivory,Heavy);
        if(!bGranted)
            H.Type(FString::Printf(TEXT("剩余 %d 秒"),FMath::Max(0,FMath::CeilToInt32(RequestUntil-Now))),
                X+655,Y+144,170,19,Warm,Heavy,1);
        H.Type(bGranted?TEXT("对方仅可参观，无法操作主箱和设施。"):TEXT("只在呼号与队友一致时允许进入。"),X+35,Y+210,790,20,Paper);
        if(!bGranted)H.Box(X+35,Y+255,245,52,TEXT("Y  允许来访"),EKeys::Y,true);
        H.Box(X+312,Y+255,245,52,bGranted?TEXT("N  结束来访"):TEXT("N  拒绝"),EKeys::N);
        H.Type(Notice,X+35,Y+351,790,18,Warm);
    }
    else
    {
        const bool Valid=Card.Token.IsValid()&&Now<Expires;
        H.Type(Valid?Card.Address:FString(TEXT("邀请失效 · 按 R 换新")),X+35,Y+144,490,24,Ivory,Heavy);
        if(Valid)
            H.Type(FString::Printf(TEXT("邀请有效   %d 秒"),FMath::Max(0,FMath::CeilToInt32(Expires-Now))),
                X+555,Y+144,270,18,Moss,Heavy,1);
        H.Type(TEXT("只接待 1 名访客 · 核对呼号后再允许来访"),X+35,Y+205,790,18,Paper);
        if(!RefusedAt)
        {
            if(Valid)H.Box(X+35,Y+254,243,52,TEXT("C  复制营地邀请"),EKeys::C,true);
            H.Box(X+307,Y+254,243,52,TEXT("R  换新邀请"),EKeys::R);
            if(Addresses.Num()>1)H.Box(X+580,Y+254,245,52,TEXT("T  切换地址"),EKeys::T);
        }
        H.Type(Notice,X+35,Y+351,790,18,Warm);
    }
    if(!Guest.IsValid()||bGranted||RefusedAt)H.Box(X+35,Y+415,208,49,TEXT("Esc  继续走动"),EKeys::Escape);
    H.Box(X+565,Y+415,260,49,Side==Resident?TEXT("G  关闭来访并回舰"):TEXT("G  返回自己的船舱"),EKeys::G);
}
