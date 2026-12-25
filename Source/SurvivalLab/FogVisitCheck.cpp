#include "FogVisit.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"

#if !UE_BUILD_SHIPPING
void UFogVisit::Test(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||
       !FParse::Param(FCommandLine::Get(),TEXT("Multiprocess")))
    {PC.Require(false,TEXT("two isolated visit profiles required"));PC.EndBench();return;}
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.25f)return;
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("ReachWest"));
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const auto& L=V->Ledger;
    auto* Body=PC.Runner();
    auto* Cabin=PC.Quarters.Get();
    auto* Story=PC.PersonalStory.Get();
    constexpr int Plot=13;
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("RidgeTests");
    const auto Root=Folder/(FogReach::Area(*V)+(Read?TEXT("Return"):TEXT("Visit")));
    auto Signal=[&](const TCHAR* Kind,FString Value=TEXT("ok"))
    {return FFileHelper::SaveStringToFile(Value,*(Root+Kind+TEXT(".ready")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);};
    auto ReadSignal=[&](const TCHAR* Kind)
    {
        FString Value;
        const auto File=Root+Kind+TEXT(".ready");
        if(FPaths::FileExists(File))FFileHelper::LoadFileToString(Value,*File);
        return Value;
    };
    // Only the test process persists this observer across level travel.
    static int Phase=0;
    static double Since=FPlatformTime::Seconds();
    static FString Prior,Old;
    static FGuid Member;
    static int Screen=0;
    static bool Stepped=false;
    const auto Age=FPlatformTime::Seconds()-Since;
    auto Next=[&](int Step)
    {
        Phase=Step;Since=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("VISIT_STEP host=%d phase=%d mode=%d lot=%d ready=%d"),Host,Step,int(PC.GetNetMode()),Lot,bEntered);
    };
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        PC.Require(OK,Label);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("VISIT_ERROR phase=%d host=%d side=%d mode=%d lot=%d pc=%d pending=%d grant=%d pos=%s report=%s hint=%s"),
                Phase,Host,int(Side),int(PC.GetNetMode()),Lot,PC.Stage,Guest.IsValid(),bGranted,
                *Body->FootPoint().ToCompactString(),*V->Report,*Notice);
            PC.EndBench();
        }
        return OK;
    };
    if(Age>65.){Check(false,TEXT("real camp visit transition exceeded one minute"));return;}
    auto K=[&](FKey Key){PC.Hotkey(Key);};
    auto Frame=[&](int Index,const TCHAR* Stem)
    {
        if(!Render||Screen>=Index)return false;
        PC.TakeFrame(Stem);Screen=Index;return true;
    };
    auto Map=[&]()
    {
        PC.ViewPage(EFogPage::Field);
        Cabin->Show(ECabinPage::Passage);K(EKeys::One);K(EKeys::Four);K(EKeys::Five);
        K(EKeys::M);K(EKeys::I);
        return Cabin->Reach.Active()&&Cabin->Reach.bMap&&bOffer;
    };
    auto Stable=[&]()
    {
        return L.Key()==Prior&&L.Placed()&&L.Credits==(Host?4381:813)&&L.Returns==(Host?4:0)&&
            (Host?(L.Camp.Home(Member,Plot)&&L.Camp.Cargo.Num()==1&&L.Camp.Cargo[0].State.Layers==37):!L.Camp.Pitched());
    };
    if(Phase!=0&&FParse::Param(FCommandLine::Get(),TEXT("RidgeInvitePreview")))
    {
        if(Age<.2||!Check(PC.GetNetMode()==NM_Standalone&&Side==Off&&!PC.bChangingWorld&&Stable()&&bOffer,
            TEXT("visit offer stays offline with independent records")))return;
        switch(Phase)
        {
        case 1:
            if(Frame(1,TEXT("Offer")))return;
            if(!Check(!Preview(TEXT("RAID1|1|0|127.0.0.1:7777|1234567890ABCDEF1234567890ABCDEF"))&&
                Notice.Contains(TEXT("出击页"))&&!bHostChoice&&!Card.Token.IsValid(),
                TEXT("room invitation points to departure and clears host option")))return;
            Next(701);return;
        case 701:
            if(Frame(2,TEXT("RoomInstead")))return;
            if(!Check(Preview(TEXT("FOG1|127.0.0.1:7777|1234567890ABCDEF1234567890ABCDEF"))&&
                Card.Token.IsValid()&&Notice.Contains(TEXT("确认"))&&!bGranted&&!bEntered,
                TEXT("camp preview needs confirmation and no admission")))return;
            Next(702);return;
        case 702:
            if(Frame(3,TEXT("Request")))return;
            if(!Check(!Preview(TEXT("FOG1|127.0.0.1:7777|001"))&&!Card.Token.IsValid()&&Notice.Contains(TEXT("按 R")),
                TEXT("broken invitation clears old address and explains renewal")))return;
            Next(703);return;
        case 703:
            if(Frame(4,TEXT("Invalid")))return;
            K(EKeys::Escape);
            if(!Check(!bOffer&&Cabin->Reach.bMap&&Stable(),TEXT("visit cancel leaves the user on the map")))return;
            PC.EndBench();return;
        default:Check(false,TEXT("unexpected offline visit sample"));return;
        }
    }
    switch(Phase)
    {
    case 0:
    {
        if(!Cabin||!Cabin->Inside()||!Story)return;
        if(!Read)
        {
            if(!Check(!Story->Signed()&&V->Slot<0,TEXT("start with a new profile")))return;
            Story->Identity=FGuid::NewGuid();Story->Alias=Host?TEXT("BRIDGE"):TEXT("DUNE");
            if(!Check(Story->Store(PC,true),TEXT("own paper identity")))return;
            Story->Path=Host?FogOrigin::Leaver:FogOrigin::Office;
            if(!Check(Story->Store(PC,false)&&Story->Signed(),TEXT("different origins on two clients")))return;
            auto Prep=L;
            Prep.Credits=Host?4381:813;
            if(Host)
            {
                FogReach::FBook Register;
                if(!Check(Register.Reserve(FogReach::Area(*V),Plot,Story->Identity),TEXT("resident owns dry river B5")))return;
                Prep.Expeditions=Prep.Returns=4;
                auto& C=Prep.Camp;
                C.Member=Story->Identity;C.Lot=Plot;C.Built=15;C.Power=4;
                C.LastRelay=FDateTime::UtcNow().ToUnixTimestamp();
                if(!Check(C.Stow(FogStore::Supply(2,5,false,30),FFogSpec::Magazine(37)),TEXT("one private mixed magazine")))return;
            }
            if(!Check(V->Commit(Prep),TEXT("persist private progress before inviting")))return;
        }
        Prior=L.Key();Member=Story->Identity;
        if(!Check(Story->Signed()&&Story->Path==(Host?FogOrigin::Leaver:FogOrigin::Office)&&Stable()&&Eligible(PC)==Host,
            TEXT("independent rungs of progress and valid ownership")))return;
        FFogCard Sample;
        if(!Check(!FFogCard::Decode(TEXT("FOG1|10.0.0.1:7777?Misc=1|1234567890ABCDEF1234567890ABCDEF"),Sample)&&
            !FFogCard::Decode(TEXT("FOG1|198.51.100.32:7777|1234567890ABCDEF1234567890ABCDEF"),Sample)&&
            !FFogCard::Decode(TEXT("FOG1|127.0.0.1:7777|00000000000000000000000000000000"),Sample)&&
            FFogCard::Decode(TEXT("FOG1|192.168.1.8:7777|1234567890ABCDEF1234567890ABCDEF"),Sample),
            TEXT("reject options injection, public IP and blank invitation")))return;
        if(!Check(Map(),TEXT("open visits from actual flats map")))return;
        K(EKeys::H);
        if(!Check(bHostChoice==Host,TEXT("only registered owner can offer accommodation")))return;
        Next(1);return;
    }
    case 1:
    {
        if(Age<.15||Frame(1,Host?TEXT("HostOffer"):TEXT("VisitorOffer")))return;
        if(Host)
        {
            K(EKeys::Enter);
            if(!Check(Side==Resident&&PC.bChangingWorld,TEXT("open session from home")))return;
            Next(2);return;
        }
        Next(3);return;
    }
    case 2:
    {
        if(PC.GetNetMode()!=NM_ListenServer||!bEntered||!bPanel)return;
        if(!Check(Card.Address.StartsWith(TEXT("127.0.0.1:"))&&Lot==Plot&&Built==15&&Ground.IsValid()&&
            Ground->Reach.Site.Lids.Num()==2&&PC.Runner()->bOnlyRelevantToOwner,TEXT("local listen server hosts same lot privately")))return;
        const FString First=Card.Encode();
        const auto Options=TEXT("?FogBell=")+Card.Token.ToString(EGuidFormats::Digits)+TEXT("?FogCall=K-0011");
        if(!Check(Allows(Options)&&!Allows(TEXT("")),TEXT("missing invitation denied")))return;
        K(EKeys::R);
        if(!Check(!Allows(Options)&&First!=Card.Encode(),TEXT("replacement immediately revokes the first invitation")))return;
        Old=Card.Encode();
        if(!Check(Signal(TEXT("card1"),Old),TEXT("share temporary invitation inside test folder")))return;
        Next(4);return;
    }
    case 3:case 6:
    {
        const auto Text=ReadSignal(Phase==3?TEXT("card1"):TEXT("card2"));
        if(Text.IsEmpty())return;
        if(!Check(Preview(Text)&&Card.Address.StartsWith(TEXT("127.0.0.1:"))&&Old!=Text&&Lot<0&&Stable(),
            TEXT("parse one fresh local invite with no destination or private payload")))return;
        Old=Text;
        K(EKeys::Enter);
        if(!Check(PC.bChangingWorld&&Side==Visitor&&Lot<0&&!Card.Token.IsValid(),TEXT("visitor explicitly requests entry")))return;
        Next(Phase==3?7:9);return;
    }
    case 4:case 8:
    {
        if(!Guest.IsValid()||!Guest->Runner()||!bPanel)return;
        if(!Check(!Card.Token.IsValid()&&!bGranted&&Caller.Len()==6&&Body->bOnlyRelevantToOwner,
            TEXT("pending peer has single-use code and no host relevance")))return;
        Next(Phase==4?14:18);return;
    }
    case 14:case 18:
        if(Age<.85||Frame(2,TEXT("HostConfirm")))return;
        K(Phase==14?EKeys::N:EKeys::Y);
        if(!Check(Phase==14?!bGranted&&RefusedAt>0:bGranted&&!Body->bOnlyRelevantToOwner,
            TEXT("explicit matching approval or rejection only")))return;
        Next(Phase==14?5:10);return;
    case 5:
        if(Guest.IsValid())return;
        K(EKeys::R);
        if(!Check(Card.Token.IsValid()&&Card.Encode()!=Old&&Signal(TEXT("card2"),Card.Encode()),TEXT("fresh invitation after refusal")))return;
        Next(8);return;
    case 7:
        if(PC.GetNetMode()==NM_Client)
        {
            if(Lot>=0||Ground.IsValid()||bEntered){Check(false,TEXT("data exposed before confirmation"));return;}
            if(Age>.4)Frame(2,TEXT("VisitorWaiting"));
            return;
        }
        if(!Cabin||!Cabin->Inside()||Side!=Off)return;
        if(!Check(Stable()&&Story&&Story->Identity==Member&&Map(),TEXT("refusal returns guest to independent ship intact")))return;
        Next(6);return;
    case 9:case 10:
    {
        if(Side==Off||!bEntered||Age<.65)return;
        const auto At=Body->FootPoint()-Base();
        if(FogReach::Locate(At)!=Plot||!Body->GetCharacterMovement()->IsMovingOnGround())return;
        ARidgeCharacter* Peer=nullptr;
        for(TActorIterator<ARidgeCharacter> It(PC.GetWorld());It;++It)
            if(*It!=Body&&!It->bMannequin&&FogReach::Locate(It->FootPoint()-Base())==Plot)Peer=*It;
        if(!Peer)return;
        if(!Stepped)
        {
            if(!Check(Ground.IsValid()&&Ground->Reach.Site.Lids.Num()==2&&Ground->Reach.Site.Active()&&
                !Ground->PC&&Lot==Plot&&Built==15&&bLit&&!PC.Quarters&&Stable()&&
                (Host?PC.GetNetMode()==NM_ListenServer:PC.GetNetMode()==NM_Client),
                TEXT("both see the same real tent with two boxes, beacon and the other pawn at B5")))return;
            Stepped=true;
        }
        if(Host)
        {
            if(ReadSignal(TEXT("walked"))!=TEXT("ok"))return;
            const auto Delta=Peer->FootPoint()-Base()-FogReach::Center(Plot);
            if(Delta.X< -60||Delta.X>70||FMath::Abs(Delta.Y)>80)return;
            if(!Check(Stable()&&bGranted&&Peer==Guest->Runner()&&Ground->Reach.Site.Open==0,
                TEXT("server observes actual visitor inside tent at closed chest")))return;
            if(!Check(Signal(TEXT("observed")),TEXT("host confirms visitor arrival")))return;
            Next(11);return;
        }
        const auto Diff=Base()+FogReach::Center(Plot)+FVector(-22,4,0)-Body->FootPoint();
        PC.SetControlRotation(FRotator(-7,Diff.Rotation().Yaw,0));
        if(Diff.Size2D()>40)
        {
            PC.Forward=FMath::Clamp(Diff.Size2D()/178.,.2,1.);
            if(Age>14.)Check(false,TEXT("blocked approaching the shared chest"));
            return;
        }
        PC.Forward=0;
        Body->GetCharacterMovement()->StopMovementImmediately();
        PC.SetControlRotation(FRotator(-26,0,0));
        K(EKeys::F);K(EKeys::P);K(EKeys::Tab);K(EKeys::Enter);K(EKeys::U);
        if(!Check(!bPanel&&!PC.bBag&&!PC.bMenu&&Ground->Reach.Page<0&&Ground->Reach.Site.Open==0&&
            Stable()&&!L.Camp.Pitched()&&PC.Page==EFogPage::Field,TEXT("guest cannot inspect, store, claim, sign, or take items")))return;
        if(!Check(Signal(TEXT("walked")),TEXT("ask host to verify replicated movement")))return;
        Next(12);return;
    }
    case 12:
        if(ReadSignal(TEXT("observed"))!=TEXT("ok"))return;
        if(Age<.3||Frame(3,TEXT("VisitorChest")))return;
        if(Read&&ReadSignal(TEXT("viewed"))!=TEXT("ok"))return;
        if(Read)K(EKeys::G);
        Next(13);return;
    case 11:
        if(Age<.9||Frame(3,TEXT("HostView")))return;
        if(!Check(Guest.IsValid()&&bGranted&&Signal(TEXT("viewed")),TEXT("both still present at the same time")))return;
        if(!Read){K(EKeys::I);K(EKeys::N);}
        Next(15);return;
    case 15:
        if(Guest.IsValid())return;
        if(!Check(!Card.Token.IsValid()&&!bGranted&&Body->bOnlyRelevantToOwner&&Stable(),TEXT("departed party leaves no access or transfer")))return;
        K(EKeys::G);
        Next(13);return;
    case 13:
        if(!Cabin||!Cabin->Inside()||Side!=Off||!Story)return;
        if(!Check(Stable()&&!bOffer&&!Guest.IsValid()&&Story->Identity==Member&&Story->Signed()&&
            !Ground.IsValid()&&!Card.Token.IsValid()&&!bEntered&&Lot<0&&!V->Suspended(),
            TEXT("each returns to own cabin, exact ledger and story, no residual grant")))return;
        UE_LOG(LogTemp,Display,TEXT("VISIT_OK host=%d read=%d plot=13 shared=1 private=1 credit=%d returns=%d items=%d"),
            Host,Read,L.Credits,L.Returns,L.Camp.Cargo.Num());
        PC.EndBench();return;
    }
}
#endif
