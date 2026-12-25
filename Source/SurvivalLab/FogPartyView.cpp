#include "FogParty.h"
#include "FogCabin.h"
#include "FogBuddy.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogStyle.h"
#include "HAL/PlatformApplicationMisc.h"

bool UFogParty::Input(ARidgeController& PC,FKey K)
{
    if(!bChoose&&!Active())
    {
        if(PC.Page!=EFogPage::Depot||PC.GetNetMode()!=NM_Standalone||K!=EKeys::I||
            !PC.Voyage()||PC.Voyage()->Suspended())return false;
        PC.bFitDrag=false;
        Clear();Loot.Read(PC);Brief.Load(PC);
        Field=PC.Voyage()->MapId==1?1:0;bChoose=true;
        return true;
    }
    if(PC.bChangingWorld||bClosing)return true;
    if((bChoose||bLive)&&!PC.bLeaveCrew)
    {
        if(bLive&&PC.Runner())
        {
            auto& Aid=*PC.Runner()->Buddy;
            if(Aid.Cargo.Copy>0&&Aid.Cargo.Copy<100)
            {
                if(K==EKeys::X){Aid.Trade(EFogTrade::CancelCopy,0,Aid.Cargo.Visit);return true;}
                if(K==EKeys::U||K==EKeys::Tab||K==EKeys::F)return true;
            }
        }
        if(Brief.Input(PC,K)||Loot.Input(PC,K))return true;
    }
    if(!bChoose&&bLive&&!PC.bLeaveCrew&&K!=EKeys::Escape)return false;
    if(K==EKeys::LeftMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&PC.PointerDownAt.X>=0)
            H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
        return true;
    }
    if(bChoose)
    {
        if(K==EKeys::Escape||K==EKeys::RightMouseButton||K==EKeys::I)Clear();
        else if(K==EKeys::V)
        {
            FString Paste;FPlatformApplicationMisc::ClipboardPaste(Paste);
            Preview(Paste);
        }
        else if(K==EKeys::H){Card={};bPasted=false;Hint.Reset();}
        else if(K==EKeys::D&&!bPasted)Field=1-Field;
        else if(K==EKeys::T&&!bPasted)bOpposed=!bOpposed;
        else if(K==EKeys::Enter)Open(PC);
        if(!bChoose&&!Active()&&!PC.bChangingWorld&&PC.Quarters&&PC.Quarters->bPartyFromCabin)
        {
            PC.Quarters->bPartyFromCabin=false;
            PC.ViewPage(EFogPage::Field);
        }
        return true;
    }
    if(K==EKeys::Escape)
    {
        PC.ResetHeld();
        PC.bLeaveCrew=!PC.bLeaveCrew;
        PC.SetCapture(bLive&&!PC.bLeaveCrew);
        return true;
    }
    if(PC.bLeaveCrew)
    {
        if(K==EKeys::Enter)Depart(PC);
        return true;
    }
    if(!PC.Runner()||!PC.Runner()->Buddy||PC.Runner()->Buddy->Mark.Id<0)return true;
    if(Role==Guest)
    {
        if(K==EKeys::Y)PC.Runner()->Buddy->Ready(!PC.Runner()->Buddy->Mark.bReady);
        return true;
    }
    if(K==EKeys::Y)Start(PC);
    if(K==EKeys::R)Renew();
    if(K==EKeys::T&&Addresses.Num()>1){Adapter=(Adapter+1)%Addresses.Num();Renew();}
    if(K==EKeys::C&&Card.Token.IsValid()&&FPlatformTime::Seconds()<Expires)
    {
        FPlatformApplicationMisc::ClipboardCopy(*Encode());
        Hint=TEXT("已复制组队邀请 · 队友在出击页按 I 再按 V");
    }
    return true;
}

bool UFogParty::Screen(ARidgeHUD& H,ARidgeController& PC)const
{
    if(!bChoose&&!Active())return false;
    if(!PC.bLeaveCrew&&!bClosing&&Brief.bOpen){Brief.View(H,PC);return true;}
    if(!PC.bLeaveCrew&&!bClosing&&Loot.Screen(H,PC))return true;
    if(bLive&&!PC.bLeaveCrew&&!bClosing)return false;
    using namespace FogStyle;
    const bool Join=bChoose&&bPasted;
    const bool Host=Role==Owner;
    const auto* Aid=PC.Runner()->Buddy.Get();
    const auto& Info=Aid->Info;
    const float X=(H.Width-836)*.5f,Y=(H.Height-466)*.5f;
    H.Panel(0,0,H.Width,H.Height,Veil);
    if(PC.bLeaveCrew)
    {
        H.Plate(X+122,Y+114,592,228,Shade,12);
        H.Type(Host?TEXT("关闭房间并回舰"):TEXT("离开行动"),X+154,Y+158,520,26,Ivory,Heavy);
        H.Type(Host?TEXT("全员将断开连接，已结算的记录保留。"):
            Aid->Mark.Outcome?TEXT("本次行动已结束。回舰不影响其他成员。"):
            bLive?TEXT("尚未撤出的物资会丢失，其他成员可继续行动。"):TEXT("退出后可以凭有效邀请再次加入。"),
            X+154,Y+203,524,18,Paper);
        H.Box(X+154,Y+256,232,53,TEXT("Esc  取消"),EKeys::Escape);
        H.Box(X+450,Y+256,232,53,TEXT("Enter  确认离开"),EKeys::Enter,true);
        return true;
    }
    H.Plate(X,Y,836,466,Shade,14);
    H.Panel(X,Y,836,3,Brass);
    const bool Connecting=!bChoose&&(PC.bChangingWorld||Aid->Mark.Id<0);
    H.Type(bChoose||Connecting?TEXT("局域网组队"):Host?TEXT("集结    /    房主"):TEXT("集结    /    成员"),
        X+34,Y+47,420,28,Ivory,Heavy);
    H.Type(TEXT("可信局域网 · 2 至 4 人 · 房主须在线"),X+433,Y+47,369,17,Moss,Heavy,1);
    H.Panel(X+34,Y+85,768,1,Rule);
    const bool Invalid=Join&&!Card.Token.IsValid();
    if(!Invalid)H.Type(Fog::FieldName(Field),X+34,Y+126,320,24,Paper,Heavy);
    if(!Invalid)H.Type(bOpposed?TEXT("自由对抗"):TEXT("同队行动"),X+426,Y+126,184,23,bOpposed?Warm:Moss,Heavy);
    if(bChoose)
    {
        if(!Join)
        {
            H.Box(X+226,Y+103,148,46,TEXT("D  切换地图"),EKeys::D);
            H.Box(X+652,Y+103,150,46,TEXT("T  切换玩法"),EKeys::T);
        }
        if(Invalid)H.Type(TEXT("等待组队邀请"),X+34,Y+126,768,24,Paper,Heavy);
        H.Type(Invalid?TEXT("按 V 重新粘贴，或按 H 自己开房。"):
            bOpposed?TEXT("分散入场，独立对抗。东、西出口均可单独撤离。"):
            TEXT("一起入场，可救治和转运队友。同队射击不造成伤害。"),X+34,Y+186,768,18,Paper);
        H.Type((Join&&!Invalid?Card.Address+TEXT("    /    "):FString())+TEXT("独立配发 · 正式存档不变"),
            X+34,Y+231,768,18,Moss,Heavy);
        H.Box(X+34,Y+270,244,47,TEXT("H  我要开房"),EKeys::H,!Join);
        H.Box(X+294,Y+270,244,47,TEXT("V  粘贴组队邀请"),EKeys::V,Join);
    }
    else
    {
        if(!Connecting)H.Type(FString::Printf(TEXT("已准备    %d / %d"),Info.ReadyCount,Info.Present),
            X+578,Y+126,224,18,Paper,Heavy,1);
        if(Connecting)
            H.Type(Host?TEXT("正在开启房间"):TEXT("正在连接房主 · 尚未加入"),X+34,Y+208,768,23,Ivory,Heavy);
        else if(Host)
        {
            const bool Valid=Card.Token.IsValid()&&FPlatformTime::Seconds()<Expires;
            H.Type(Valid?Card.Address:FString(TEXT("邀请失效 · 按 R 换新")),X+34,Y+193,460,21,Ivory,Heavy);
            if(Valid)
            {
                H.Type(FString::Printf(TEXT("还可邀请    %d 秒"),FMath::Max(0,FMath::CeilToInt32(Expires-FPlatformTime::Seconds()))),
                    X+522,Y+193,280,17,Moss,Heavy,1);
                H.Box(X+34,Y+256,227,49,TEXT("C  复制组队邀请"),EKeys::C,true);
            }
            H.Box(X+283,Y+256,227,49,TEXT("R  换新邀请"),EKeys::R);
            if(Addresses.Num()>1)H.Box(X+532,Y+256,270,49,TEXT("T  切换地址"),EKeys::T);
        }
        else
        {
            H.Type(Aid->Mark.bReady?TEXT("已准备，等候房主开始"):TEXT("山影步枪    30 发 + 2 个满匣    /    敷料 ×2    夹板 ×1"),
                X+34,Y+208,768,23,Ivory,Heavy);
            H.Type(TEXT("Esc 离开行动 · 房主关房后全员断开连接"),X+34,Y+276,768,18,Paper);
        }
    }
    H.Type(Connecting?FString():Hint,X+34,Y+346,bChoose?553:768,17,Warm,Heavy);
    if(bChoose)H.Box(X+608,Y+326,194,39,Brief.Log.Pending()?TEXT("U  待交证据"):Brief.Log.Step==4?TEXT("U  未接来电"):TEXT("U  个人任务"),EKeys::U,Brief.Log.Pending()||Brief.Log.Step==4);
    H.Panel(X+34,Y+374,768,1,Rule);
    H.Box(X+34,Y+393,170,48,bChoose?TEXT("Esc  返回"):TEXT("Esc  离开"),EKeys::Escape);
    if(bChoose)
    {
        if(Loot.Last.Trip.IsValid())H.Box(X+218,Y+393,274,48,TEXT("L  上次撤离清单"),EKeys::L);
        if(!Join||Card.Token.IsValid())
            H.Box(X+518,Y+393,284,48,Join?TEXT("Enter  连接房间"):TEXT("Enter  开启房间"),EKeys::Enter,true);
    }
    else if(!Connecting)H.Box(X+518,Y+393,284,48,Host?TEXT("Y  开始行动"):Aid->Mark.bReady?TEXT("Y  取消准备"):TEXT("Y  准备"),EKeys::Y,true);
    return true;
}
