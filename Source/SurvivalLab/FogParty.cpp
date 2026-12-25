#include "FogParty.h"
#include "FogBuddy.h"
#include "FogBasin.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformApplicationMisc.h"

UFogParty* UFogParty::Get(const UWorld* World)
{
    auto* GI=World?World->GetGameInstance():nullptr;
    return GI?GI->GetSubsystem<UFogParty>():nullptr;
}

void UFogParty::Clear()
{
    bChoose=bPasted=bOpposed=bLive=bClosing=bReadyView=false;
    Field=Adapter=0;
    Role=Offline;Expires=0;
    Card={};Addresses.Reset();Hint.Reset();
    Loot={};Brief={};
}

FString UFogParty::Encode()const
{
    if(!Card.Token.IsValid())return {};
    return FString::Printf(TEXT("RAID1|%d|%d|%s"),Field,int(bOpposed),*Card.Encode().Mid(5));
}

bool UFogParty::Preview(const FString& Text)
{
    bPasted=true;Card={};
    TArray<FString> P;
    if(Text.Len()<112)Text.TrimStartAndEnd().ParseIntoArray(P,TEXT("|"),false);
    if(P.Num()!=5||P[0]!=TEXT("RAID1")||(P[1]!=TEXT("0")&&P[1]!=TEXT("1"))||
        (P[2]!=TEXT("0")&&P[2]!=TEXT("1"))||!FFogCard::Decode(TEXT("FOG1|")+P[3]+TEXT("|")+P[4],Card))
    {
        Hint=P.Num()&&P[0]==TEXT("FOG1")?TEXT("这是营地邀请 · 去荒地地图按 I 再按 V"):
            TEXT("组队邀请无效 · 请房主按 R 换新后重发");
        return false;
    }
    Field=P[1]==TEXT("1")?1:0;
    bOpposed=P[2]==TEXT("1");
    Hint=TEXT("尚未加入 · 请与房主核对地址、地图和玩法");
    return true;
}

void UFogParty::Renew()
{
    if(Role!=Owner||bLive||bClosing||!Addresses.IsValidIndex(Adapter))return;
    Card={Addresses[Adapter],FGuid::NewGuid()};
    Expires=FPlatformTime::Seconds()+300.;
    Hint=TEXT("邀请只发给队友 · 开局后不能加入");
}

int UFogParty::Seats()const
{
    int N=0;
    auto* World=GetWorld();
    if(World)for(auto It=World->GetPlayerControllerIterator();It;++It)if(It->IsValid())++N;
    return N;
}

bool UFogParty::Allows(const FString& Options)const
{
    if(Role!=Owner||bLive||bClosing||!Card.Token.IsValid()||FPlatformTime::Seconds()>=Expires||
        !GetWorld()||GetWorld()->GetNetMode()!=NM_ListenServer||Seats()>=Limit)return false;
    const auto* Match=UFogBuddy::Field(this);
    return Match&&Match->bReady&&Match->R().MapId==Field&&!Match->R().bEnded&&Match->R().Runners.Num()<24&&
        UGameplayStatics::ParseOption(Options,TEXT("RaidInvite"))==Card.Token.ToString(EGuidFormats::Digits)&&
        UGameplayStatics::ParseOption(Options,TEXT("RaidMap"))==FString::FromInt(Field)&&
        UGameplayStatics::ParseOption(Options,TEXT("RaidRule"))==FString::FromInt(int(bOpposed));
}

void UFogParty::Admitted(ARidgeController& PC)
{
    if(Role==Owner)Hint=TEXT("成员正在进入 · 全员准备后由房主开始");
}

void UFogParty::Left(AController* PC)
{
    if(Role!=Owner||!PC||PC->IsLocalController())return;
    if(auto* Match=UFogBuddy::Field(PC))
        for(auto& W:Match->R().Runners)
            if(W.IsActive()&&W.Body.IsValid()&&W.Body->GetController()==PC)
                Match->LeaveCrew(W,EFogOutcome::Abandoned);
    Hint=TEXT("一位成员已离开。");
}

void UFogParty::Open(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    if(!V||PC.bChangingWorld||PC.GetNetMode()!=NM_Standalone||V->Suspended()||
       PC.Page!=EFogPage::Depot||!bChoose||Field<0||Field>1)return;
    if(bPasted&&!Card.Token.IsValid())return;
    Role=bPasted?Guest:Owner;
    Hint.Reset();
    PC.bFitDrag=false;PC.ResetHeld();PC.bChangingWorld=true;
    V->bBackToCamp=true;bChoose=false;
    if(Role==Owner)UGameplayStatics::OpenLevel(&PC,Fog::FieldLevel(Field),true,TEXT("listen"));
    else
    {
        auto Address=Card.Address+TEXT("?RaidInvite=")+Card.Token.ToString(EGuidFormats::Digits)+
            TEXT("?RaidMap=")+FString::FromInt(Field)+TEXT("?RaidRule=")+FString::FromInt(int(bOpposed));
        Card={};
        PC.ClientTravel(Address,TRAVEL_Absolute);
    }
}

void UFogParty::Depart(ARidgeController& PC)
{
    if(PC.bChangingWorld||!Active())return;
    bClosing=true;Card={};
    PC.bChangingWorld=true;PC.ResetHeld();
    PC.Voyage()->bBackToCamp=true;
    UGameplayStatics::OpenLevel(&PC,TEXT("/Game/Ridge/Maps/Fogline"),true);
}

bool UFogParty::Assemble(AFogRun& Match)
{
    if(Role!=Owner||Match.GetNetMode()!=NM_ListenServer)return false;
    if(Addresses.IsEmpty())
    {
        Addresses=FFogCard::LocalAddresses(*Match.GetWorld());
        Renew();
    }
    if(!bLive&&Card.Token.IsValid()&&FPlatformTime::Seconds()>=Expires)
    {Card={};Hint=TEXT("旧邀请已过期 · 请把新邀请发给队友");}
    int Count=0,Ready=0;
    for(auto& W:Match.R().Runners)if(W.IsActive())
    {
        auto* Ch=W.Body.Get();
        if(!Ch||!Ch->IsPlayerControlled()){Match.LeaveCrew(W,EFogOutcome::Abandoned);continue;}
        ++Count;
        if(Ch->Buddy->Mark.bReady)++Ready;
    }
    for(auto& W:Match.R().Runners)if(auto* Ch=W.Body.Get())
    {
        auto& Info=Ch->Buddy->Info;
        Info.Present=Count;
        Info.ReadyCount=Ready;
        Info.bLive=bLive;
        if(!bLive&&W.IsActive())Ch->GetCharacterMovement()->DisableMovement();
    }
    return !bLive||bClosing;
}

void UFogParty::Start(ARidgeController& PC)
{
    auto* M=UFogBuddy::Field(&PC);
    if(Role!=Owner||!M||!M->bReady||!M->HasAuthority()||bLive||bClosing)return;
    TArray<ARidgeCharacter*> All;
    for(auto& W:M->R().Runners)if(W.IsActive()&&W.Body.IsValid()&&W.Body->IsPlayerControlled())
    {
        if(!W.Body->Buddy->Mark.bReady){Hint=TEXT("等待成员按 Y 准备。");return;}
        All.Add(W.Body.Get());
    }
    if(All.Num()<2||All.Num()!=Seats()||All.Num()>Limit)
    {Hint=TEXT("至少 2 人 · 全员到齐并准备后才能开始");return;}
    // Rival insertions use the established field entry points. A party stays together.
    static const FVector Starts[]={{4820,100,93},{-3750,-2450,93},{3760,2420,93}};
    FVector Landing[Limit];
    for(int I=1;I<All.Num()&&bOpposed;++I)
    {
        Landing[I]=Starts[I-1];
        auto Facing=(-Landing[I]).Rotation();Facing.Pitch=0;
        if(!PC.GetWorld()->FindTeleportSpot(All[I],Landing[I],Facing))
        {Hint=TEXT("入口暂时受阻，请重新准备。");return;}
    }
    M->StockField();
    Card={};Expires=0;bLive=true;
    for(int I=0;I<All.Num();++I)
    {
        auto& Ch=*All[I];
        Ch.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        if(I&&bOpposed)
        {
            const auto Facing=FRotator(0,(-Landing[I]).Rotation().Yaw,0);
            Ch.SetActorLocationAndRotation(Landing[I],Facing,false,nullptr,ETeleportType::TeleportPhysics);
            Ch.GetController()->SetControlRotation(Facing);
            CastChecked<ARidgeController>(Ch.GetController())->ClientSetLocation(Landing[I],Facing);
        }
        Ch.Buddy->Info.bLive=true;Ch.ForceNetUpdate();
    }
    UE_LOG(LogTemp,Display,TEXT("FOG_PARTY begin map=%d versus=%d people=%d"),Field,bOpposed,All.Num());
}

void UFogParty::Update(ARidgeController& PC)
{
    if(!Active()||!PC.InFog()||PC.bChangingWorld||!PC.Runner())return;
    if(PC.GetNetMode()==NM_Standalone)
    {
        PC.Notice(TEXT("局域网未能开启，正在回舰。"));
        Depart(PC);return;
    }
    auto* Aid=PC.Runner()->Buddy.Get();
    if(Role==Guest)bLive=Aid->Info.bLive;
    if(!bReadyView)
    {
        bReadyView=true;
        PC.SetMenu(true);
    }
    if(bLive&&PC.bMenu)
    {
        PC.SetMenu(false);PC.SetCapture(true);
        PC.Notice(bOpposed?TEXT("分散入场    独立行动"):TEXT("同队行动    H 呼叫支援"));
    }
    if(bLive){Loot.Sync(PC);Brief.Update(PC);}
}
