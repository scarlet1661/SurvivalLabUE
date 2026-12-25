#include "FogVisit.h"
#include "FogParty.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Interfaces/IPv4/IPv4Address.h"

namespace
{
    bool PrivateIP(const FString& Text)
    {
        FIPv4Address IP;
        return Text.Len()<=15&&FIPv4Address::Parse(Text,IP)&&IP.ToString()==Text&&
            (IP.A==10||(IP.A==192&&IP.B==168)||(IP.A==172&&IP.B>=16&&IP.B<=31)||Text==TEXT("127.0.0.1"));
    }
    bool ValidCall(const FString& Text)
    {
        if(Text.Len()!=6||Text[0]<'A'||Text[0]>'Z'||Text[1]!='-')return false;
        for(int I=2;I<6;++I)if(Text[I]<'0'||Text[I]>'9')return false;
        return true;
    }
}

FString FFogCard::Encode()const
{
    return Token.IsValid()?FString(TEXT("FOG1|"))+Address+TEXT("|")+Token.ToString(EGuidFormats::Digits):FString();
}

bool FFogCard::Decode(const FString& Text,FFogCard& Out)
{
    Out={};
    if(Text.Len()>90)return false;
    const FString Clean=Text.TrimStartAndEnd();
    FString Endpoint,Nonce,IP,Port;
    FGuid Id;
    if(!Clean.StartsWith(TEXT("FOG1|"),ESearchCase::CaseSensitive)||
        !Clean.Mid(5).Split(TEXT("|"),&Endpoint,&Nonce)||!Endpoint.Split(TEXT(":"),&IP,&Port)||
        !PrivateIP(IP)||Port.IsEmpty()||Port.Len()>5||Nonce.Len()!=32||
        !FGuid::ParseExact(Nonce,EGuidFormats::Digits,Id)||!Id.IsValid())return false;
    const int N=FCString::Atoi(*Port);
    if(N<1024||N>65535||FString::FromInt(N)!=Port||Id.ToString(EGuidFormats::Digits)!=Nonce.ToUpper())return false;
    Out={Endpoint,Id};
    return true;
}

TArray<FString> FFogCard::LocalAddresses(UWorld& World)
{
    const auto Bound=World.GetNetDriver()?World.GetNetDriver()->GetLocalAddr():nullptr;
    TArray<FString> Endpoints;
    const auto Port=Bound?Bound->GetPort():World.URL.Port;
    auto Add=[&](const FString& IP)
    {
        if(PrivateIP(IP))Endpoints.AddUnique(IP+TEXT(":")+FString::FromInt(Port));
    };
    if(Bound)Add(Bound->ToString(false));
    if(Endpoints.IsEmpty())
    {
        TArray<TSharedPtr<FInternetAddr>> List;
        if(auto* Network=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
            Network->GetLocalAdapterAddresses(List);
        for(auto& Addr:List)if(Addr&&Addr->ToString(false)!=TEXT("127.0.0.1"))Add(Addr->ToString(false));
        Add(TEXT("127.0.0.1"));
    }
    return Endpoints;
}

UFogVisit* UFogVisit::Get(const UWorld* World)
{
    auto* Game=World?World->GetGameInstance():nullptr;
    return Game?Game->GetSubsystem<UFogVisit>():nullptr;
}

bool UFogVisit::Eligible(ARidgeController& PC)const
{
    auto* V=PC.Voyage();
    const auto User=FogReach::Member(PC);
    FogReach::FBook Register;
    return V&&!V->bWriteBlocked&&!V->Suspended()&&User.IsValid()&&
        Register.Read(FogReach::Area(*V))&&V->Ledger.Camp.Home(User,Register.Mine(User));
}

bool UFogVisit::Preview(const FString& Text)
{
    bHostChoice=false;
    if(!FFogCard::Decode(Text,Card))
    {
        Notice=Text.TrimStartAndEnd().StartsWith(TEXT("RAID1|"))?TEXT("这是组队邀请 · 去出击页按 I 再按 V"):
            TEXT("营地邀请无效 · 请主人按 R 换新后重发");
        return false;
    }
    Notice=TEXT("核对地址后申请 · 还需主人确认你的呼号");
    return true;
}

bool UFogVisit::OfferKey(AFogCabin& Cabin,FKey K)
{
    auto& PC=*Cabin.PC;
    if(!bOffer)
    {
        if(K!=EKeys::I||!Cabin.Reach.bMap||Cabin.Reach.Selected>=0)return false;
        bOffer=true;Notice.Reset();Card={};bHostChoice=false;return true;
    }
    if(K==EKeys::LeftMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&PC.PointerDownAt.X>=0)H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
        return true;
    }
    if(K==EKeys::Escape||K==EKeys::RightMouseButton||K==EKeys::I||K==EKeys::G)
    {
        bOffer=bHostChoice=false;Card={};Notice.Reset();
        if(K==EKeys::G)Cabin.Reach.Leave(Cabin);
    }
    else if(K==EKeys::H)
    {
        Card={};
        bHostChoice=Eligible(PC);
        Notice=bHostChoice?TEXT("开启后再复制邀请 · 离开后邀请失效"):TEXT("需本人在登记地块搭好帐篷才能邀请。");
    }
    else if(K==EKeys::V)
    {
        FString Text;
        FPlatformApplicationMisc::ClipboardPaste(Text);
        Preview(Text);
    }
    else if(K==EKeys::Enter)Confirm(Cabin);
    return true;
}

void UFogVisit::Confirm(AFogCabin& Cabin)
{
    auto& PC=*Cabin.PC;
    auto* V=PC.Voyage();
    if(!bOffer||!Cabin.Reach.bMap||!Cabin.Reach.Active()||PC.bChangingWorld||PC.GetNetMode()!=NM_Standalone||
        !V||V->Suspended()||!FogReach::Member(PC).IsValid()||!PC.PersonalStory)
    {Notice=TEXT("请先回舰完成身份登记并结束行动。");return;}
    if(bHostChoice)
    {
        if(!Eligible(PC)){Notice=TEXT("请重新核对本人地契。");return;}
        const auto& Camp=V->Ledger.Camp;
        Landholder=Camp.Member;Lot=Camp.Lot;Built=Camp.Built;
        auto Live=Camp;
        Live.Receive(FDateTime::UtcNow().ToUnixTimestamp());
        bLit=Live.Power>0;
        Side=Resident;
    }
    else if(Card.Token.IsValid())
    {
        Lot=INDEX_NONE;Built=0;bLit=false;
        Side=Visitor;
        const FGuid Call=FGuid::NewGuid();
        Caller=FString::Printf(TEXT("%c-%04u"),'A'+int(Call.B%26),Call.A%10000);
    }
    else {Notice=TEXT("请先选择邀请或粘贴队友的邀请。");return;}
    PC.ResetHeld();PC.bChangingWorld=true;
    bOffer=false;Notice.Reset();
    V->bBackToCamp=true;
    if(Side==Resident)
        UGameplayStatics::OpenLevel(&PC,TEXT("/Game/Ridge/Maps/Fogline"),true,TEXT("listen"));
    else
    {
        const FString Travel=Card.Address+TEXT("?FogBell=")+Card.Token.ToString(EGuidFormats::Digits)+
            TEXT("?FogCall=")+Caller+TEXT("?Name=Guest");
        Card={};
        PC.ClientTravel(Travel,TRAVEL_Absolute);
    }
}

bool UFogVisit::Allows(const FString& Options)const
{
    return Side==Resident&&bEntered&&!bLeaving&&!Guest.IsValid()&&Card.Token.IsValid()&&
        FPlatformTime::Seconds()<Expires&&
        UGameplayStatics::ParseOption(Options,TEXT("FogBell"))==Card.Token.ToString(EGuidFormats::Digits)&&
        ValidCall(UGameplayStatics::ParseOption(Options,TEXT("FogCall")));
}

void ARidgeGymMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& Error)
{
    Super::PreLogin(Options,Address,UniqueId,Error);
    auto* Session=UFogVisit::Get(GetWorld());
    if(auto* Raid=UFogParty::Get(GetWorld());Raid&&Raid->Role==UFogParty::Owner&&!Raid->Allows(Options))
        Error=TEXT("This raid is no longer accepting players");
    if(Session&&Session->Side==UFogVisit::Resident&&!Session->Allows(Options))
        Error=TEXT("Invitation expired or already in use");
}

APlayerController* ARidgeGymMode::Login(UPlayer* Connecting,ENetRole Remote,const FString& Portal,
    const FString& Options,const FUniqueNetIdRepl& UniqueId,FString& Error)
{
    auto* Session=UFogVisit::Get(GetWorld());
    const bool Hosting=Session&&Session->Side==UFogVisit::Resident;
    const bool Peer=Hosting&&Cast<UNetConnection>(Connecting)!=nullptr;
    if(Peer&&!Session->Allows(Options)){Error=TEXT("Invitation unavailable");return nullptr;}
    auto* Raid=UFogParty::Get(GetWorld());
    const bool IsRaid=Raid&&Raid->Role==UFogParty::Owner;
    const bool Join=IsRaid&&Cast<UNetConnection>(Connecting)!=nullptr;
    if(Join&&!Raid->Allows(Options)){Error=TEXT("Raid unavailable");return nullptr;}
    auto* NewPC=Super::Login(Connecting,Remote,Portal,Options,UniqueId,Error);
    if(Hosting&&NewPC)
    {
        ChangeName(NewPC,Peer?TEXT("Visitor"):TEXT("Resident"),false);
        if(Peer)Session->Arrived(*CastChecked<ARidgeController>(NewPC),Options);
    }
    if(IsRaid&&NewPC)
    {
        ChangeName(NewPC,Join?TEXT("Member"):TEXT("Host"),false);
        if(Join)Raid->Admitted(*CastChecked<ARidgeController>(NewPC));
    }
    return NewPC;
}

void ARidgeGymMode::Logout(AController* Exiting)
{
    if(auto* Session=UFogVisit::Get(GetWorld()))Session->Gone(Exiting);
    if(auto* Raid=UFogParty::Get(GetWorld()))Raid->Left(Exiting);
    Super::Logout(Exiting);
}

void UFogVisit::Arrived(ARidgeController& Player,const FString& Options)
{
    Caller=UGameplayStatics::ParseOption(Options,TEXT("FogCall"));
    Guest=&Player;
    RequestUntil=FPlatformTime::Seconds()+45.;
    Card={};Expires=0;
    Notice=TEXT("请和队友核对呼号，再允许来访。");
}

void UFogVisit::Gone(AController* PC)
{
    if(Side!=Resident||!PC||Guest.Get()!=PC)return;
    if(auto* Host=Cast<ARidgeController>(PC->GetWorld()->GetFirstPlayerController());Host&&Host->Runner())
        Host->Runner()->bOnlyRelevantToOwner=true;
    Guest.Reset();Caller.Reset();bGranted=false;RefusedAt=RequestUntil=0;
    Notice=TEXT("来访已结束，再次来访需要新的邀请。");
}
