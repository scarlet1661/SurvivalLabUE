#include "FogVisit.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameSession.h"
#include "HAL/PlatformApplicationMisc.h"

FVector UFogVisit::Base(){return FVector(30000,-8200,7040);}

bool UFogVisit::Together(const UWorld* World)const
{
    return Side!=Off&&World&&World->GetNetMode()!=NM_Standalone;
}

void UFogVisit::ResetVisit()
{
    Side=Off;bSouth=bEntered=bGranted=bLeaving=bPanel=bHostChoice=bOffer=bLit=false;
    Expires=ClosingAt=RefusedAt=RequestUntil=HintUntil=0;
    Lot=INDEX_NONE;Built=0;Adapter=0;
    Ground.Reset();Guest.Reset();Card={};Addresses.Reset();
    Landholder.Invalidate();Caller.Reset();Notice.Reset();
}

void UFogVisit::OnShip(ARidgeController& PC)
{
    const bool End=Side!=Off;
    ResetVisit();
    if(End)PC.Notice(TEXT("来访结束，已回到自己的泊灯号"));
}

void UFogVisit::Show(ARidgeController& PC,bool Open)
{
    bPanel=Open;
    FogReach::Menu(PC,Open);
}

void UFogVisit::Invite()
{
    if(Side!=Resident||Guest.IsValid()||!Addresses.IsValidIndex(Adapter))return;
    Card={Addresses[Adapter],FGuid::NewGuid()};
    Expires=FPlatformTime::Seconds()+300.;
    Notice=TEXT("复制后私下发给队友，五分钟内可申请一次。");
}

bool UFogVisit::Assemble(ARidgeController& PC)
{
    auto* World=PC.GetWorld();
    if(!Together(World)||Lot<0||Lot>=FogReach::Plots||Built>15)return false;
    if(Side==Resident)
    {
        const auto* V=PC.Voyage();
        FogReach::FBook Register;
        if(PC.GetNetMode()!=NM_ListenServer||!V||!Landholder.IsValid()||!Register.Read(FogReach::Area(*V))||
            Register.Mine(Landholder)!=Lot||!V->Ledger.Camp.Home(Landholder,Lot)||V->Ledger.Camp.Built!=Built)return false;
    }
    FActorSpawnParameters Spawn;
    Spawn.Name=TEXT("CampVisit");
    Spawn.NameMode=FActorSpawnParameters::ESpawnActorNameMode::Required_ErrorAndReturnNull;
    auto* Anchor=World->SpawnActor<AFogCabin>(Base(),FRotator::ZeroRotator,Spawn);
    if(!Anchor)return false;
    // Fixed flooring must not become a local moving base for network prediction.
    Anchor->SetNetAddressable();
    Anchor->GetRootComponent()->SetMobility(EComponentMobility::Static);
    // This world contains the shared layout only. Never open a private cabin,
    // mount its commands, or attach the owner's inventory to a network actor.
    if(!Anchor->Reach.Build(*Anchor,FVector::ZeroVector)||
        !Anchor->Reach.Site.Build(*Anchor,FogReach::Center(Lot),Built))
    {Anchor->Destroy();return false;}
    Ground=Anchor;
    Anchor->Reach.Site.Step(0,false,bLit);
    bEntered=true;
    PC.Runner()->View=ERidgeCamera::Eye;
    if(Side==Resident)
    {
        PC.Runner()->bOnlyRelevantToOwner=true;
        FogReach::Move(PC,Base()+FogReach::Center(Lot)+FVector(-527,-132,0),11);
        Addresses=FFogCard::LocalAddresses(*World);
        Invite();
    }
    else FogReach::Move(PC,Base()+FogReach::Center(Lot)+FVector(-510,bSouth?132:-132,0),bSouth?-11:11);
    Show(PC,Side==Resident);
    return true;
}

void UFogVisit::Receive(ARidgeController& PC,int32 Spot,uint8 Fixtures,bool Lamp,bool South)
{
    if(Side!=Visitor||PC.GetNetMode()!=NM_Client||bLeaving||Lot>=0||bEntered)return;
    if(Spot<0||Spot>=FogReach::Plots||Fixtures>15){Home(PC);return;}
    Lot=Spot;Built=Fixtures;bLit=Lamp;bSouth=South;
    Notice=TEXT("已获准来访。箱子、设施和个人档案仅主人可管理。");
    HintUntil=FPlatformTime::Seconds()+5.;
}

void ARidgeController::ClientVisitSite_Implementation(int32 Spot,uint8 Fixtures,bool Lamp,bool South)
{
    if(auto* Room=UFogVisit::Get(GetWorld()))Room->Receive(*this,Spot,Fixtures,Lamp,South);
}

void ARidgeController::ClientEndVisit_Implementation()
{
    if(auto* Room=UFogVisit::Get(GetWorld());Room&&Room->Side==UFogVisit::Visitor)Room->Home(*this);
}

void UFogVisit::EndGuest(ARidgeController& PC)
{
    if(Side!=Resident||!Guest.IsValid()||RefusedAt)return;
    Card={};bGranted=false;RequestUntil=0;
    if(auto* Body=PC.Runner())Body->bOnlyRelevantToOwner=true;
    if(auto* Body=Guest->Runner())
    {
        Body->GetCharacterMovement()->DisableMovement();
        Body->SetActorEnableCollision(false);
        Body->SetActorHiddenInGame(true);
    }
    Guest->ClientEndVisit();
    RefusedAt=FPlatformTime::Seconds();
    Notice=TEXT("已撤回来访许可。");
}

void UFogVisit::Decide(ARidgeController& PC,bool Accept)
{
    if(Side!=Resident||!Guest.IsValid()||bGranted||RefusedAt||bLeaving)return;
    auto* Pawn=Guest->Runner();
    if(!Accept||FPlatformTime::Seconds()>=RequestUntil){EndGuest(PC);return;}
    if(!Pawn||!Ground.IsValid()){Notice=TEXT("队友还在连接，请稍后确认。");return;}
    auto* V=PC.Voyage();
    FogReach::FBook Register;
    if(!V||!Register.Read(FogReach::Area(*V))||Register.Mine(Landholder)!=Lot||
        !V->Ledger.Camp.Home(Landholder,Lot)||V->Ledger.Camp.Built!=Built)
    {EndGuest(PC);return;}
    const auto Center=Base()+FogReach::Center(Lot);
    // Pick a free landing beside the path, even if the owner is standing on it.
    const auto PeerStart=FVector(-510,PC.Runner()->FootPoint().Y<Center.Y?132:-132,0);
    const float Facing=PeerStart.Y>0?-11.f:11.f;
    bGranted=true;
    Guest->ClientVisitSite(Lot,Built,bLit,PeerStart.Y>0);
    FogReach::Move(*Guest,Center+PeerStart,Facing);
    Guest->ClientSetRotation(FRotator(-5,Facing,0),true);
    PC.Runner()->bOnlyRelevantToOwner=false;
    PC.Runner()->ForceNetUpdate();
    Pawn->ForceNetUpdate();
    Notice=TEXT("队友已到访。按 I 可结束来访。");
    HintUntil=FPlatformTime::Seconds()+4.;
    Show(PC,false);
}

void UFogVisit::Home(ARidgeController& PC)
{
    if(Side==Off||PC.bChangingWorld)return;
    if(!bLeaving)
    {
        bLeaving=true;
        ClosingAt=FPlatformTime::Seconds()+2.5;
        Card={};
        if(Guest.IsValid()){EndGuest(PC);return;}
    }
    if(Guest.IsValid()&&FPlatformTime::Seconds()<ClosingAt)return;
    PC.bChangingWorld=true;PC.ResetHeld();
    PC.Voyage()->bBackToCamp=true;
    UGameplayStatics::OpenLevel(&PC,TEXT("/Game/Ridge/Maps/Fogline"),true);
}

void UFogVisit::Step(ARidgeController& PC)
{
    if(PC.bChangingWorld)return;
    if(bLeaving){Home(PC);return;}
    if(!PC.Runner())return;
    if(!bEntered)
    {
        if(Side==Visitor&&Lot<0)
        {
            if(!bPanel)Show(PC,true);
            return;
        }
        if(!Assemble(PC)){Home(PC);return;}
    }
    if(Side!=Resident)return;
    const double Now=FPlatformTime::Seconds();
    if(Card.Token.IsValid()&&Now>=Expires)
    {Card={};Notice=TEXT("上次邀请已过期。按 R 重新邀请。");}
    if(Guest.IsValid())
    {
        if(RefusedAt&&Now-RefusedAt>1.5)
        {
            if(auto* Mode=PC.GetWorld()->GetAuthGameMode();Mode&&Mode->GameSession)
                Mode->GameSession->KickPlayer(Guest.Get(),FText::FromString(TEXT("来访已结束")));
        }
        else if(!bGranted&&!RefusedAt)
        {
            if(Now>=RequestUntil)EndGuest(PC);
            else if(!bPanel)Show(PC,true);
        }
    }
    for(auto* Player:{&PC,Guest.Get()})
    {
        auto* Ch=Player?Player->Runner():nullptr;
        if(!Ch)continue;
        if(Player!=&PC&&!bGranted)
        {Ch->GetCharacterMovement()->DisableMovement();continue;}
        const auto Delta=Ch->FootPoint()-Base()-FogReach::Center(Lot);
        if(Delta.Z< -90.||Delta.SizeSquared2D()>FMath::Square(1800.))
            FogReach::Move(*Player,Base()+FogReach::Center(Lot)+FVector(-520,Player==&PC?-135:135,0),0);
    }
}

bool UFogVisit::Key(ARidgeController& PC,FKey K)
{
    if(bLeaving||PC.bChangingWorld)return true;
    if(K==EKeys::G||K==EKeys::F6){Home(PC);return true;}
    if(bPanel&&K==EKeys::LeftMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&PC.PointerDownAt.X>=0)
            H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
        return true;
    }
    if(!bEntered)return true;
    if(bPanel&&Side==Resident&&Guest.IsValid()&&!bGranted&&!RefusedAt)
    {
        if(K==EKeys::Y||K==EKeys::N)Decide(PC,K==EKeys::Y);
        return true;
    }
    if(K==EKeys::I||K==EKeys::M||K==EKeys::Escape)
    {Show(PC,!bPanel);return true;}
    if(bPanel)
    {
        if(Side!=Resident)return true;
        if(K==EKeys::R&&!Guest.IsValid())Invite();
        if(K==EKeys::T&&Addresses.Num()>1&&!Guest.IsValid())
        {Adapter=(Adapter+1)%Addresses.Num();Invite();}
        if(K==EKeys::C&&Card.Token.IsValid()&&FPlatformTime::Seconds()<Expires)
        {
            FPlatformApplicationMisc::ClipboardCopy(*Card.Encode());
            Notice=TEXT("邀请已复制。提醒队友从荒地地图按 I 再按 V。");
        }
        if(K==EKeys::N&&bGranted)EndGuest(PC);
        return true;
    }
    if(K==EKeys::F||K==EKeys::Tab||K==EKeys::P)
    {
        Notice=TEXT("来访期间只开放参观，主箱和设施保持上锁。");
        HintUntil=FPlatformTime::Seconds()+3.;
    }
    // Share native walking and looking, never issue training or raid commands here.
    return K!=EKeys::W&&K!=EKeys::S&&K!=EKeys::A&&K!=EKeys::D&&K!=EKeys::L;
}
