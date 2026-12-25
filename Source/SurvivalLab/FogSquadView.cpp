#include "FogBuddy.h"
#include "FogAmounts.h"
#include "FogParty.h"
#include "FogRun.h"
#include "FogFieldFocus.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogStyle.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

bool ARidgeController::CrewKey(FKey K)
{
    if(K==EKeys::Escape)
    {
        ResetHeld();
        bLeaveCrew=!bLeaveCrew;
        SetCapture(!bLeaveCrew);
        return true;
    }
    if(bLeaveCrew)
    {
        if(K==EKeys::Enter)UGameplayStatics::OpenLevel(this,TEXT("/Game/Ridge/Maps/Fogline"));
        return true;
    }
    auto* Ch=Runner();
    auto* Aid=Ch->Buddy.Get();
    if(Aid->Mark.Id<0||Aid->Mark.Outcome)return true;
    if(Aid->Mark.bArmed)
    {
        if(!Aid->Info.bLive)return true;
        const bool Press=K==EKeys::LeftMouseButton||K==EKeys::J;
        const bool Aim=K==EKeys::RightMouseButton||K==EKeys::K;
        if(Press||Aim||K==EKeys::R)
        {
            if(!bCaptured&&!bTesting){SetCapture(true);return true;}
            if(!Held.Contains(K))
            {
                Held.Add(K);
                Aid->Control(Press?EFogFireKey::Press:Aim?EFogFireKey::Aim:EFogFireKey::Reload);
            }
            return true;
        }
    }
    if(K==EKeys::H)Aid->Order(EFogAidOrder::Permit,-1);
    else if(K==EKeys::X)Aid->Order(EFogAidOrder::Stop,-1);
    else if(K==EKeys::V&&Aid->Mark.Pulling>=0)Aid->Order(EFogAidOrder::Stop,-1);
    else if(K==EKeys::G||K==EKeys::V||K==EKeys::F)
    {
        if(Aid->Cargo.Copy>0&&Aid->Cargo.Copy<100)return true;
        auto* Run=UFogBuddy::Field(this);
        if(!Run)return true;
        const auto Target=FogFieldFocus::Crew(*Run,*Ch);
        if(K==EKeys::F)
        {
            if(Target.Mate<0&&Target.Crate<0&&!Target.bDesk)Aid->Order(EFogAidOrder::Evacuate,-1);
        }
        else if(Target.Mate>=0)
        {
            const auto& Plan=Aid->Info.Assistance;
            if(K==EKeys::V)Aid->Order(EFogAidOrder::Tow,Target.Mate);
            else Aid->ConfirmAid(Target.Mate,Plan.For(Target.Mate)?Plan.Item:-1,Plan.Region);
        }
    }
    else if(K==EKeys::B)
    {
        const auto& Plan=Aid->Info.Personal;
        Aid->ConfirmAid(-1,Plan.Item,Plan.Region);
    }
    else return K!=EKeys::W&&K!=EKeys::A&&K!=EKeys::S&&K!=EKeys::D&&K!=EKeys::L&&K!=EKeys::Q&&K!=EKeys::E&&
        K!=EKeys::LeftAlt&&K!=EKeys::RightAlt&&K!=EKeys::LeftControl&&K!=EKeys::RightControl&&K!=EKeys::MiddleMouseButton&&
        (Aid->Busy()||(K!=EKeys::LeftShift&&K!=EKeys::RightShift&&K!=EKeys::CapsLock&&K!=EKeys::Z&&K!=EKeys::SpaceBar));
    return true;
}

void ARidgeHUD::SquadView(ARidgeController* PC,ARidgeCharacter* Ch)
{
    using namespace FogStyle;
    auto* Match=UFogBuddy::Field(PC);
    const auto& Here=Ch->Buddy->Mark;
    const auto& Info=Ch->Buddy->Info;
    const float Mid=Width*.5f;
    if(!Match||!Match->Local||Here.Id<0)
    {
        Type(TEXT("正在进入行动"),0,Height*.5f,Width,22,Ivory,Heavy,.5f);return;
    }
    const auto& S=Match->R();
    const auto Feet=Ch->FootPoint();
    const bool West=Here.bArmed&&FVector::DistSquared2D(Feet,Match->Spot(Fog::West))<
        FVector::DistSquared2D(Feet,Match->Spot(Fog::East));
    const int32 Metres=FMath::CeilToInt(FVector::Dist2D(Feet,Match->Spot(West?Fog::West:Fog::East))*.01);
    const bool AtExit=FFogStock::Gate(*Match,*Ch,Here.bArmed)>=0;
    if(Here.bDown||Here.Outcome)Panel(0,0,Width,Height,Veil);
    if(!Here.Outcome)
    {
        const auto* Party=UFogParty::Get(GetWorld());
        const bool Solo=Party&&Party->bOpposed;
        if(Here.bArmed)
        {
            const bool Host=Party&&Party->Role==UFogParty::Owner;
            Panel(Width-317,30,285,44,Veil);
            Type(FString::Printf(TEXT("%s    /    %d 人    %s"),Solo?TEXT("自由对抗"):TEXT("同队行动"),
                Info.Present,Host?TEXT("房主"):TEXT("成员")),Width-298,52,248,17,Paper,Heavy,1);
            const auto& Cargo=Ch->Buddy->Cargo;
            Panel(Width-282,Height-151,250,37,Veil);
            Type(FString::Printf(TEXT("Tab  物资  %d 件    %d CR"),Cargo.Bag.Num(),Cargo.Sum()),Width-264,Height-133,214,16,Moss,Heavy,1);
            Panel(Width-282,Height-112,250,82,Veil);
            Type(FString::Printf(TEXT("%02d  /  30"),Info.Ammo),Width-264,Height-83,137,27,Info.Ammo?Ivory:Alert,Dial);
            Type(FString::Printf(TEXT("备匣  %d"),Info.Spares),Width-131,Height-83,81,16,Paper,Heavy,1);
            Type(Here.ReloadAt?TEXT("换弹中"):TEXT("R  换弹"),Width-264,Height-52,113,16,Moss,Heavy);
            Type(FString::Printf(TEXT("击倒  %d"),Info.Defeats),Width-148,Height-52,98,16,Paper,Heavy,1);
            if(!Here.bDown&&!Here.ReloadAt&&!Ch->Buddy->Busy())
            {
                const float Cy=Height*.5f;
                Panel(Mid-1.5f,Cy-1.5f,3,3,Here.bAiming?Alert:Ivory);
            }
        }
        const auto Target=FogFieldFocus::Crew(*Match,*Ch);
        const auto Near=Target.Mate;
        for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
        {
            const auto& Other=It->Buddy->Mark;
            if(Other.Id<0||Other.Id==Here.Id||Other.Outcome||Other.Crew!=Here.Crew)continue;
            FFogRunner Peer;Peer.Id=Other.Id;Peer.CrewId=Other.Crew;Peer.Body=*It;
            FVector At;
            if(!Match->CrewMarker(Match->Player(),Peer,Ch->FieldEye(),At))continue;
            const auto P=Project(At);
            if(P.Z<=0)continue;
            const float X=P.X/Scale,Y=P.Y/Scale;
            const bool Need=Other.bDown||Other.bAsking;
            const FLinearColor Tint=Need?Warm:Moss;
            Glyph(Need?Icon::Patch:Icon::People,X-9,Y-9,18,Tint);
            Type(FString::Printf(TEXT("%02d   %s"),Other.Id+1,Other.bDown?TEXT("失去意识"):Other.bAsking?TEXT("呼叫支援"):TEXT("队友")),X-85,Y-22,170,14,Tint,Heavy,.5f);
        }
        Panel(32,30,302,44,Veil);
        Glyph(Icon::Gate,46,42,20,Warm);
        Type(FString::Printf(TEXT("%s侧撤离   %d 米"),West?TEXT("西"):TEXT("东"),Metres),76,52,158,16,Ivory,Heavy);
        Type(Fog::Time(S.Limit-S.Elapsed),235,52,84,20,Warm,Dial,1);
        if(Here.bArmed&&Party&&!Here.bDown)Party->Brief.Field(*this,*PC,*Match);
        const float Y=Height-112;
    auto CareLine=[](int Item,int Region,bool Hidden)
    {
        if(Item<0)return FString(TEXT("唤醒 · 不耗物资"));
        return FString(Hidden?TEXT("伤情待查"):FFogBodyState::Name(Region))+TEXT(" · ")+FogStore::Label(Item)+TEXT(" ×1");
    };
    if(Info.Personal.For(Here.Id)&&!Ch->Buddy->Busy())
    {
        Panel(32,Y-34,330,32,Veil);
        Type(TEXT("B  自救 · 我的快取 · ")+CareLine(Info.Personal.Item,Info.Personal.Region,Info.bUnexamined),
            43,Y-18,308,15,Moss,Heavy);
    }
        Panel(32,Y,330,82,Veil);
        Glyph(Icon::Pulse,46,Y+16,24,Info.bBleed?Alert:Moss);
        Type(Info.bUnexamined?FString(TEXT("—")):FString::Printf(TEXT("%d"),Info.HP),82,Y+28,62,28,Ivory,Dial);
        Type(Info.bUnexamined?FString(TEXT("本人 · 伤情待查")):
            FString::Printf(TEXT("意识 %d  /  快取急救包 %d"),Info.Awareness,Info.Supplies),145,Y+27,206,16,Paper,Heavy);
        Type(Here.bDown?(Solo?TEXT("无法自救"):Here.bAsking?TEXT("已呼叫支援    H  取消"):TEXT("H  呼叫支援")):
            Solo?(Info.bBleed?TEXT("出血    B  自救"):TEXT("B  自救")):
            Here.bAsking?(Info.bBleed?TEXT("出血    已呼叫支援    H  取消"):TEXT("已呼叫支援    H  取消")):Info.bBleed?TEXT("出血    B  自救    H  呼叫支援"):TEXT("H  呼叫支援    B  自救"),48,Y+60,290,15,Info.bBleed?Alert:Steel,Heavy);
        const int Crate=Target.Crate;
        const bool Copying=Ch->Buddy->Cargo.Copy>0&&Ch->Buddy->Cargo.Copy<100;
        const bool Offering=Info.Assistance.For(Near)&&!Ch->Buddy->Busy();
        FString Tip=Copying?TEXT(""):Here.bLeaving?FString::Printf(TEXT("正在撤离    %.1f 秒    X  中止"),FogAmount::Tenths(UFogBuddy::EvacSeconds*(1.f-Info.Phase*.01f))):
            Here.CarriedBy>=0?TEXT("队友正在转运你    X  停止"):
            Here.Pulling>=0?(AtExit?TEXT("F  一起撤离    V  放下"):TEXT("转运队友    V  放下")):
            Here.Helping>=0||Info.Bandager>=0?FString():
            Here.bDown?(Info.bWake&&!Solo?TEXT("等待队友唤醒"):TEXT("失去意识")):
            Crate>=0?FString::Printf(TEXT("F  搜索物资箱    %02d"),Crate+1):
            Near>=0?FString::Printf(TEXT("队友 %02d    G  救治    V  转运"),Near+1):
            AtExit?TEXT("F  撤离"):TEXT("");
        FString Detail;
        if(!Copying&&!Here.bLeaving)
        {
            if(Here.Helping>=0||Info.Bandager>=0)
            {
                const bool Giving=Here.Helping>=0;
                Tip=Giving?(Here.Helping==Here.Id?FString(TEXT("本人自救")):FString::Printf(TEXT("救治队友 %02d"),Here.Helping+1)):
                    FString::Printf(TEXT("队友 %02d 正在救治你"),Info.Bandager+1);
                Tip+=TEXT("    ·    X 停止");
                Detail=CareLine(Info.ActiveItem,Info.Region,Info.bUnexamined&&(!Giving||Here.Helping==Here.Id));
                if(Info.ActiveItem>=0)Detail+=Giving?TEXT(" · 完成扣我的快取"):TEXT(" · 完成扣队友快取");
            }
            else if(Offering)Detail=CareLine(Info.Assistance.Item,Info.Assistance.Region,false)+
                (Info.Assistance.Item>=0?TEXT(" · 我的快取"):TEXT(""));
            else if(Near>=0&&!Ch->Buddy->Busy())
                Tip=FString::Printf(TEXT("队友 %02d   ·   %s    V 转运"),Near+1,
                    Info.Assistance.Patient==Near?TEXT("暂时无法唤醒"):TEXT("等待求助"));
        }
        if(!Tip.IsEmpty())
        {
            if(!Detail.IsEmpty())
            {
                Panel(Mid-212,Y-12,424,30,Veil);
                Type(Detail,Mid-200,Y+4,400,16,Moss,Heavy,.5f);
            }
            Panel(Mid-212,Y+18,424,48,Carbon);
            Type(Tip,Mid-200,Y+41,400,18,Ivory,Heavy,.5f);
            if(Info.Phase>0)Panel(Mid-212,Y+63,4.24f*Info.Phase,3,Moss);
        }
        if(Info.bAidDone||Info.bAidStopped||!Ch->Buddy->Busy())
        {
            const float At=Y-(Detail.IsEmpty()?14:32);
            if((Info.bAidStopped||Info.bAidDone)&&Info.RecentAid.Item>=0)
            {
                const auto& Last=Info.RecentAid;
                const bool Self=Last.Patient==Here.Id;
                const FString Who=Self?TEXT("本人"):FString::Printf(TEXT("队友 %02d"),Last.Patient+1);
                const auto Site=Self&&Info.bUnexamined?TEXT("伤情待查"):FFogBodyState::Name(Last.Region);
                const auto Result=Info.bAidStopped?TEXT("已中断 · 未扣物资"):Info.bOwnSupply?TEXT("已完成 · 我的快取 −1"):TEXT("已完成 · 队友快取 −1");
                Panel(Mid-278,At-15,556,30,Veil);
                Type(Who+TEXT(" · ")+Site+TEXT(" · ")+FogStore::Label(Last.Item)+TEXT("    ")+Result,
                     Mid-278,At,556,16,Info.bAidStopped?Warm:Moss,Heavy,.5f);
            }
            else if(PC->MessageEnd>GetWorld()->GetRealTimeSeconds())Type(PC->Message,Mid-300,At,600,16,Warm,Heavy,.5f);
        }
    }
    if(PC->bLeaveCrew||Here.Outcome)
    {
        const float Y=Height*.44f;
        Panel(Mid-232,Y-36,464,104,Carbon);
        Type(PC->bLeaveCrew?TEXT("返回船舱"):Here.Outcome==uint8(EFogOutcome::Evacuated)?
            FString::Printf(TEXT("撤离成功    +%d CR"),Info.Bonus):TEXT("行动结束"),Mid-210,Y,420,22,Warm,Heavy,.5f);
        Type(PC->bLeaveCrew?TEXT("Enter  确认离开    Esc  取消"):Here.bArmed&&Here.Outcome==uint8(EFogOutcome::Evacuated)?TEXT("U  个人任务    L  清单    Esc  离开行动"):TEXT("Esc  离开行动"),Mid-210,Y+40,420,16,Paper,Body,.5f);
    }
}
