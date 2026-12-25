#include "FogParty.h"
#include "FogBuddy.h"
#include "RidgeSession.h"
#include "Components/CapsuleComponent.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"

#if !UE_BUILD_SHIPPING
void UFogParty::Test(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||
       !FParse::Param(FCommandLine::Get(),TEXT("Multiprocess")))
    {PC.Require(false,TEXT("two isolated party profiles required"));PC.EndBench();return;}
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.25f)return;
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("ReachWest"));
    const int Players=FParse::Param(FCommandLine::Get(),TEXT("RidgePartyFull"))?4:2;
    const bool Extra=!Host&&!FParse::Param(FCommandLine::Get(),TEXT("ReachEast"));
    const bool Notes=FParse::Param(FCommandLine::Get(),TEXT("RidgeBrief"));
    const bool Goods=FParse::Param(FCommandLine::Get(),TEXT("RidgeLoot"));
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const auto& L=V->Ledger;
    auto* Body=PC.Runner();
    auto* Cabin=PC.Quarters.Get();
    auto* Story=PC.PersonalStory.Get();
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("RidgeTests");
    const auto Root=Folder/(V->SlotName(0).LeftChop(7)+TEXT("_Flats")+(Read?TEXT("Duel"):TEXT("Team")));
    auto Signal=[&](const TCHAR* Kind,FString Value=TEXT("ok"))
    {return FFileHelper::SaveStringToFile(Value,*(Root+Kind+TEXT(".ready")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);};
    auto ReadSignal=[&](const TCHAR* Kind)
    {
        FString Value;
        const auto File=Root+Kind+TEXT(".ready");
        if(FPaths::FileExists(File))FFileHelper::LoadFileToString(Value,*File);
        return Value;
    };
    // Never place or steer real players. Only these two isolated clients share a test token.
    FString Bound;
    if(!FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),Bound)||Bound!=TEXT("127.0.0.1"))
    {PC.Require(false,TEXT("loopback only"));PC.EndBench();return;}
    static int Phase=0,Screen=0,Fired=0;
    static double Since=FPlatformTime::Seconds();
    static FString Prior;
    static FGuid Member;
    auto* M=UFogBuddy::Field(&PC);
    auto& Aid=*Body->Buddy;
    const auto& Mark=Aid.Mark;
    const auto& I=Aid.Info;
    const auto Age=FPlatformTime::Seconds()-Since;
    auto Next=[&](int Step)
    {
        Phase=Step;Since=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("PARTY_STEP host=%d phase=%d net=%d id=%d peers=%d ready=%d live=%d ammo=%d hp=%d"),
            Host,Step,int(PC.GetNetMode()),Mark.Id,I.Present,I.ReadyCount,I.bLive,I.Ammo,I.HP);
    };
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        PC.Require(OK,Label);
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("PARTY_ERROR phase=%d host=%d role=%d net=%d runner=%d members=%d ready=%d live=%d armed=%d ammo=%d hp=%d menu=%d field=%d local=%d cabin=%d pos=%s hint=%s"),
                Phase,Host,int(Role),int(PC.GetNetMode()),Mark.Id,I.Present,I.ReadyCount,I.bLive,Mark.bArmed,I.Ammo,I.HP,
                PC.bMenu,!!M,M&&M->Local==&PC,Cabin&&Cabin->Inside(),*Body->FootPoint().ToCompactString(),*Hint);
            PC.EndBench();
        }
        return OK;
    };
    if(Age>48.){Check(false,TEXT("party step timed out"));return;}
    auto K=[&](FKey Key){PC.Hotkey(Key);};
    auto Click=[&](FKey Key)
    {
        if(!Render){K(Key);return true;}
        auto* H=Cast<ARidgeHUD>(PC.GetHUD());
        if(!H)return false;
        for(const auto& B:H->Buttons)if(B.Key==Key)
        {
            const auto Mid=B.P+.5*B.Size;
            PC.PointerDownAt=FVector2D(H->Left+H->Scale*Mid.X,H->Top+H->Scale*Mid.Y);
            PC.Hotkey(EKeys::LeftMouseButton);
            PC.PointerDownAt=FVector2D(-1,-1);
            return true;
        }
        return false;
    };
    auto Frame=[&](int Index,const TCHAR* Stem)
    {
        if(!Render||Screen>=Index)return false;
        PC.TakeFrame(Stem);Screen=Index;return true;
    };
    auto Stable=[&]()
    {
        return L.Key()==Prior&&L.Placed()&&L.Credits==(Host?4381:813)&&L.Returns==(Host?4:0);
    };
    auto Peer=[&]()->ARidgeCharacter*
    {
        for(TActorIterator<ARidgeCharacter> It(PC.GetWorld());It;++It)
            if(*It!=Body&&It->Buddy&&It->Buddy->Mark.Id==(Host?1:0))return *It;
        return nullptr;
    };
    auto Options=[&](){return TEXT("?RaidInvite=")+Card.Token.ToString(EGuidFormats::Digits)+
        TEXT("?RaidMap=")+FString::FromInt(Field)+TEXT("?RaidRule=")+FString::FromInt(int(bOpposed));};
    if(Phase!=0&&FParse::Param(FCommandLine::Get(),TEXT("RidgeInvitePreview")))
    {
        // UI samples stay in the cabin. Do not open a socket, travel or use the system clipboard.
        if(Age<.2||!Check(PC.GetNetMode()==NM_Standalone&&!PC.InFog()&&!PC.bChangingWorld&&Stable(),
            TEXT("invitation sample stays offline with original progress")))return;
        auto Has=[&](FKey Key)
        {
            const auto* H=Cast<ARidgeHUD>(PC.GetHUD());
            return H&&H->Buttons.ContainsByPredicate([&](const auto& B){return B.Key==Key;});
        };
        switch(Phase)
        {
        case 15:
            if(!Check(Click(EKeys::I)&&bChoose&&!Active(),TEXT("open real room chooser without hosting")))return;
            Next(701);return;
        case 701:
            if(Frame(1,TEXT("Choose")))return;
            if(!Check(Has(EKeys::H)&&Has(EKeys::Enter)&&Has(EKeys::V)&&Has(EKeys::D)&&Has(EKeys::T),
                TEXT("host and paste accessible with map and mode controls")))return;
            if(!Check(!Preview(TEXT("FOG1|127.0.0.1:7777|1234567890ABCDEF1234567890ABCDEF"))&&
                Hint.Contains(TEXT("荒地地图"))&&!Card.Token.IsValid(),TEXT("camp invite points back to the map")))return;
            Next(702);return;
        case 702:
            if(Frame(2,TEXT("CampInstead")))return;
            if(!Check(!Has(EKeys::Enter)&&!Has(EKeys::T)&&Has(EKeys::V)&&Has(EKeys::H)&&
                !Preview(TEXT("RAID1|0|0|198.51.100.32:7777|1234567890ABCDEF1234567890ABCDEF"))&&
                !Preview(TEXT("RAID1|0|0|127.0.0.1:7777|12"))&&Hint.Contains(TEXT("按 R"))&&!Active(),
                TEXT("no join on invalid or public address and clear renewal action")))return;
            Next(703);return;
        case 703:
            if(Frame(3,TEXT("BadInvite")))return;
            if(!Check(Preview(TEXT("RAID1|1|1|127.0.0.1:7777|1234567890ABCDEF1234567890ABCDEF"))&&
                Card.Token.IsValid()&&Field==1&&bOpposed&&!Active()&&bPasted&&Hint.Contains(TEXT("尚未加入")),
                TEXT("paste shows selected conditions but is not admission")))return;
            Next(704);return;
        case 704:
            if(Frame(4,TEXT("Preview")))return;
            if(!Check(Has(EKeys::Enter)&&!Has(EKeys::Y)&&!Has(EKeys::D)&&!Active()&&
                !Preview(TEXT("bad"))&&!Card.Token.IsValid(),TEXT("bad second paste clears prior invitation")))return;
            Next(705);return;
        case 705:
            if(!Check(!Has(EKeys::Enter)&&Click(EKeys::H)&&!bPasted&&!Active(),TEXT("host selection does not start a room")))return;
            bChoose=false;Role=Owner;Aid.Mark.Id=0;Aid.Info.Present=1;
            Addresses={TEXT("127.0.0.1:7777")};Renew();Next(706);return;
        case 706:
            if(Frame(5,TEXT("Room")))return;
            if(!Check(Has(EKeys::C)&&Has(EKeys::R)&&Has(EKeys::Y)&&Encode().StartsWith(TEXT("RAID1|1|1|127.0.0.1:7777|")),
                TEXT("copy available for fresh team invitation")))return;
            Hint=TEXT("已复制组队邀请 · 队友在出击页按 I 再按 V");Next(707);return;
        case 707:
            if(Frame(6,TEXT("CopiedSample")))return;
            if(!Check(I.Present==1&&!bLive,TEXT("copy result sample cannot count as join")))return;
            Hint.Reset();Expires=FPlatformTime::Seconds()-.01;Next(708);return;
        case 708:
            if(Frame(7,TEXT("Expired")))return;
            if(!Check(!Has(EKeys::C)&&Has(EKeys::R)&&Click(EKeys::R)&&Expires>FPlatformTime::Seconds(),
                TEXT("expired copy hidden and renewal usable")))return;
            if(!Check(Click(EKeys::Escape)&&PC.bLeaveCrew,TEXT("host exit requires confirmation")))return;
            Next(709);return;
        case 709:
            if(Frame(8,TEXT("CloseRoom")))return;
            if(!Check(Has(EKeys::Enter)&&Click(EKeys::Escape)&&!PC.bLeaveCrew,TEXT("cancel close without travel")))return;
            Clear();Role=Guest;Aid.Mark.Id=-1;Next(710);return;
        case 710:
            if(Frame(9,TEXT("Connecting")))return;
            if(!Check(!Has(EKeys::Y)&&!Has(EKeys::C),TEXT("no ready or copy until admission")))return;
            Aid.Mark.Id=1;Aid.Info.Present=2;Next(711);return;
        case 711:
            if(Frame(10,TEXT("Member")))return;
            if(!Check(Has(EKeys::Y)&&!Has(EKeys::C)&&!Has(EKeys::R),TEXT("member ready after admission only")))return;
            Clear();Aid.Mark.Id=-1;Aid.Info.Present=0;PC.EndBench();return;
        default:Check(false,TEXT("unexpected offline party sample"));return;
        }
    }
    if(Phase>=3&&Phase<=9&&(!M||M->Local!=&PC||Mark.Id<0))return;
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
            if(Host)Prep.Expeditions=Prep.Returns=4;
            if(!Check(V->Commit(Prep),TEXT("persist distinct pre-raid balances")))return;
        }
        Prior=L.Key();Member=Story->Identity;
        if(!Check(Story->Signed()&&Story->Path==(Host?FogOrigin::Leaver:FogOrigin::Office)&&Stable(),
            TEXT("different progress and origins load independently")))return;
        PC.ViewPage(EFogPage::Depot);
        Next(15);return;
    }
    case 15:
    {
        if(Age<.29||Frame(1,Host?TEXT("PartyDeparture"):TEXT("PartyInviteEntry"))||Age<.48)return;
        if(!Check(Click(EKeys::I)&&bChoose&&!Active()&&!Preview(TEXT("FOG1|127.0.0.1:7777|1234567890ABCDEF1234567890ABCDEF"))&&
            !Preview(TEXT("RAID1|0|0|198.51.100.32:7777|1234567890ABCDEF1234567890ABCDEF"))&&
            !Preview(TEXT("RAID1|0|0|127.0.0.1:7777?map=5|1234567890ABCDEF1234567890ABCDEF")),
            TEXT("camp cards, public addresses and option injection refused")))return;
        K(EKeys::Enter);
        if(!Check(!PC.bChangingWorld&&!Active()&&bChoose,TEXT("invalid paste cannot open a listen server")))return;
        K(EKeys::H);
        if(Notes)
        {
            if(!Check(Brief.CanFile()&&Brief.Log.Reader==Member&&Brief.Log.Path==Story->Path&&
                Brief.Log.Step==(Read&&!Host?2:0)&&Brief.Message().IsEmpty()&&Brief.Caller().IsEmpty(),
                TEXT("owner-only journal across cold start, no unearned calls")))return;
            K(EKeys::U);
            if(!Check(Brief.bOpen,TEXT("personal objective opens from own lobby")))return;
            K(EKeys::Escape);
        }
        if(Read&&Goods)
        {
            K(EKeys::L);
            if(!Check(Loot.bReceipt&&Loot.bSaved&&Loot.Last.Valid()&&Loot.Last.Map==0&&
                Loot.Last.Gate==(Host?Fog::West:Fog::East)&&Loot.Last.Kept.Num()==1,
                TEXT("cold reopen shows the correct owner's receipt and previous exit")))return;
            K(EKeys::Escape);
            if(!Check(bChoose&&!Loot.bReceipt&&Stable(),TEXT("viewing the receipt never grants funds")))return;
        }
        if(Host)
        {
            if(Field!=int(Read))K(EKeys::D);
            if(Read&&!Notes)K(EKeys::T);
        }
        Next(1);return;
    }
    case 1:
    {
        if(!Host)
        {
            if(Extra&&ReadSignal(TEXT("viewed")).IsEmpty())return;
            const auto Invite=ReadSignal(TEXT("card1"));
            if(Invite.IsEmpty())return;
            if(!Check(Preview(Invite)&&Card.Address.StartsWith(TEXT("127.0.0.1:")),TEXT("visitor decodes real lobby invite")))return;
        }
        if(!Check(bChoose&&Field==int(Read)&&bOpposed==(Read&&!Notes)&&Card.Token.IsValid()==!Host,TEXT("review map and rules before connecting")))return;
        Next(2);return;
    }
    case 2:
        if(Age<.24||Frame(2,Host?TEXT("ChooseRoom"):TEXT("JoinRoom"))||Age<.48)return;
        if(!Check(Click(EKeys::Enter)&&PC.bChangingWorld&&Role==(Host?Owner:Guest),TEXT("travel only on explicit confirmation")))return;
        Next(3);return;
    case 3:
    {
        if(Host)
        {
            if(!Card.Token.IsValid()||I.Present!=1)return;
            K(EKeys::Y);
            const auto Old=Options();
            if(!Check(!bLive&&Allows(Old)&&!Allows(Old+TEXT("99")),TEXT("cannot start alone or accept different rules")))return;
            K(EKeys::R);
            if(!Check(!Allows(Old)&&Allows(Options())&&Signal(TEXT("card1"),Encode()),TEXT("rotate and share fresh invitation")))return;
        }
        Next(4);return;
    }
    case 4:
    {
        if(Players==4&&Host&&I.Present>=2&&ReadSignal(TEXT("viewed")).IsEmpty())
        {
            if(!Check(Signal(TEXT("viewed")),TEXT("let two other players join after first guest")))return;
        }
        if(I.Present<Players||!Peer()||!Mark.bArmed||I.Ammo==0)return;
        if(!Check((Extra?Mark.Id>=2&&Mark.Id<4:Mark.Id==(Host?0:1))&&I.Ammo==30&&I.Spares==2&&!bLive&&!I.bLive&&
            (!Host||M->R().Elapsed==0.f)&&PC.bMenu&&PC.GetNetMode()==(Host?NM_ListenServer:NM_Client)&&
            ((Mark.Crew==Peer()->Buddy->Mark.Crew)==(!Read||Notes))&&
            (Host||Peer()->Buddy->Info.Ammo==0),TEXT("no clock before start, separate avatars, private loadouts")))return;
        Aid.Control(EFogFireKey::Press);Aid.Control(EFogFireKey::Release);
        Next(5);return;
    }
    case 5:
    {
        if(Age<.4||Frame(3,Host?TEXT("ReadyHost"):TEXT("ReadyGuest"))||Age<.76)return;
        if(Host&&I.ReadyCount<Players)return;
        if(!Check(I.Ammo==30&&!bLive&&(!Host||M->R().Elapsed==0.f),TEXT("no firing in lobby")))return;
        if(Host)
        {
            const auto Old=Options();
            if(!Check(Allows(Old)==(Players<Limit),TEXT("no fifth seat while room is full")))return;
            if(!Check(Click(EKeys::Y)&&bLive&&!Allows(Old)&&!Card.Token.IsValid(),TEXT("ready roster launches, access closed")))return;
        }
        else if(!Check(Click(EKeys::Y),TEXT("guest marks ready from lobby")))return;
        Next(6);return;
    }
    case 6:
    {
        if(!bLive||!I.bLive||PC.bMenu||!Peer()||Age<.9)return;
        if(Notes){Next(17);return;}
        if(Goods){Next(16);return;}
        if(Extra)
        {
            if(ReadSignal(TEXT("walked")).IsEmpty())return;
            if(!Check(I.Tick>0&&I.Ammo==30&&Mark.Crew==(Read?Mark.Id+1:1),TEXT("third or fourth player fully connected and active")))return;
            K(EKeys::Escape);K(EKeys::Enter);Next(12);return;
        }
        if(Host)
        {
            auto& S=M->R();
            if(!Check(S.MapId==int(Read)&&S.Elapsed>0.f&&S.Runners.Num()==Players&&S.Runners[0].Together(S.Runners[1])==!Read&&
                (FVector::Dist2D(Body->FootPoint(),Peer()->FootPoint())>2000.)==Read,
                TEXT("map, starting distance and server crew rule")))return;
            for(int X=2;X<Players;++X)
                for(int Y=0;Y<X;++Y)
                {
                    const auto& W=S.Runners[X];
                    const auto& Other=S.Runners[Y];
                    const double Gap=FVector::Dist2D(W.Body->FootPoint(),Other.Body->FootPoint());
                    if(!Check(W.IsActive()&&W.Together(Other)==!Read&&Gap>(Read?1800.:48.),TEXT("every player has an independent starting point")))return;
                }
            // Arrange a clear lane. Only the guest's real input can cause a hit.
            auto Place=[&](ARidgeCharacter* Ch,double X,double Yaw)
            {
                const auto At=M->Spot(Fog::East)+FVector(X,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3.);
                Ch->GetCharacterMovement()->StopMovementImmediately();
                Ch->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
                CastChecked<ARidgeController>(Ch->GetController())->ClientSetLocation(At,FRotator(0,Yaw,0));
            };
            Place(Body,-148,180);Place(Peer(),-535,0);
            if(!Check(Signal(TEXT("walked")),TEXT("positions sent")))return;
        }
        else if(ReadSignal(TEXT("walked")).IsEmpty())return;
        Next(7);return;
    }
    case 7:
    {
        auto* Other=Peer();
        if(!Other||Age<.35)return;
        PC.SetControlRotation((Other->FootPoint()+FVector(0,0,123)-Body->FieldEye()).Rotation());
        if(Age<.55)return;
        if(!Host)PC.Key(EKeys::RightMouseButton);
        Next(8);return;
    }
    case 8:
    {
        if(!Host)
        {
            if(!Peer())return;
            PC.SetControlRotation((Peer()->FootPoint()+FVector(0,0,123)-Body->FieldEye()).Rotation());
            if(Age<.7||!Mark.bAiming||Frame(4,TEXT("GuestAim"))||Age<.98)return;
            K(EKeys::J);PC.KeyUp(EKeys::RightMouseButton);
            Next(9);return;
        }
        auto& A=M->R().Runners[0];
        auto& B=M->R().Runners[1];
        if(B.Charge==30||Age<1.26||!M->R().Pulses.IsEmpty())return;
        if(!Fired)
        {
            Fired=30-B.Charge;
            UE_LOG(LogTemp,Display,TEXT("PARTY_HIT last=%.3f hp=%.2f shooter=%.2f shots=%d"),
                double(A.LastHit),double(A.Link),double(B.Link),Fired);
            if(!Check(Fired==1&&B.LastHit<0.f&&B.Link>99.f&&(Read?A.LastHit>=0.f&&A.Link<100.f:A.LastHit<0.f&&A.Link>99.f),
                TEXT("authoritative live hit only on an opponent")))return;
            if(!Check(Signal(TEXT("card2")),TEXT("observer confirmed impact")))return;
        }
        if(Frame(4,TEXT("HostContact")))return;
        Next(9);return;
    }
    case 9:
    {
        if(!Host)
        {
            if(ReadSignal(TEXT("card2")).IsEmpty()||I.Ammo!=29)return;
            if(!Check(I.HP==100&&I.Spares==2&&I.Ammo==29,TEXT("shooter receives only own ammo and vitals")))return;
            K(EKeys::R);
            Next(10);return;
        }
        auto& B=M->R().Runners[1];
        if(B.Charge!=30||B.Activity!=EFogActivity::None)return;
        int Total=B.Charge;
        for(int Round:B.Worn.Pouches)if(FogStore::IsMag(Round))Total+=FogStore::Rounds(Round);
        if(!Check(Total==90-Fired&&M->R().Runners[0].Charge==30,TEXT("reload conserves ammunition and does not debit peer")))return;
        PC.SetControlRotation((Peer()->FootPoint()+FVector(0,0,123)-Body->FieldEye()).Rotation());
        PC.Key(EKeys::RightMouseButton);
        Next(13);return;
    }
    case 10:
        if(!Mark.ReloadAt)return;
        Next(11);return;
    case 11:
        if(!Host&&(I.Ammo!=30||Mark.ReloadAt||ReadSignal(TEXT("observed")).IsEmpty()))return;
        if(!Host&&!Check(Read?I.HP<100:I.HP==100,TEXT("target sees own hit response")))return;
        if(Host)
        {
            if(I.Present!=1||Age<.5)return;
            if(!Check(M&&M->R().Runners[1].Outcome==EFogOutcome::Abandoned&&M->R().Runners[0].IsActive()&&
                M->R().Elapsed>1.f&&I.bLive,TEXT("guest exit keeps host in play")))return;
        }
        K(EKeys::Escape);K(EKeys::Escape);
        if(!Check(!PC.bLeaveCrew&&!PC.bChangingWorld,TEXT("cancel leave keeps the session")))return;
        K(EKeys::Escape);K(EKeys::Enter);
        if(!Check(PC.bChangingWorld,TEXT("confirm leave returns to own cabin")))return;
        Next(12);return;
    case 13:
        if(Age<.5||!Mark.bAiming)return;
        PC.SetControlRotation((Peer()->FootPoint()+FVector(0,0,123)-Body->FieldEye()).Rotation());
        K(EKeys::J);
        PC.KeyUp(EKeys::RightMouseButton);
        Next(14);return;
    case 14:
    {
        if(Age<.48||!M->R().Pulses.IsEmpty())return;
        const auto& B=M->R().Runners[1];
        UE_LOG(LogTemp,Display,TEXT("PARTY_RETURN last=%.3f hp=%.2f ammo=%d"),double(B.LastHit),double(B.Link),I.Ammo);
        if(!Check(I.Ammo==29&&(Read?B.LastHit>=0.f&&B.Link<100.f:B.LastHit<0.f&&B.Link>99.f)&&Signal(TEXT("observed")),
            TEXT("host can return fire with same rules and independent ammo")))return;
        Next(11);return;
    }
    case 17:
        if(!M||!BriefTest(PC))return;
        K(EKeys::Escape);K(EKeys::Enter);
        if(!Check(PC.bChangingWorld,TEXT("return to ship after private submission")))return;
        Next(12);return;
    case 16:
        if(!M||!TradeTest(PC))return;
        K(EKeys::Escape);K(EKeys::Enter);
        if(!Check(PC.bChangingWorld,TEXT("leave from settled individual result")))return;
        Next(12);return;
    case 12:
        if(!Cabin||!Cabin->Inside()||Active()||!Story)return;
        if(!Check(Stable()&&!bChoose&&Story->Identity==Member&&Story->Signed()&&!M&&
            !Card.Token.IsValid()&&!V->Suspended(),TEXT("own identity, ledger, and map restored without a raid grant")))return;
        if(Notes)
        {
            PC.ViewPage(EFogPage::Depot);K(EKeys::I);K(EKeys::U);
            const int Expected=Host?(Read?2:0):(Read?5:2);
            if(!Check(bChoose&&Brief.bOpen&&Brief.Log.Reader==Member&&Brief.Log.Step==Expected&&
                Brief.Message().IsEmpty()==(Expected!=5)&&!Brief.bHearing&&Stable(),
                TEXT("post-travel journal with no message replay or inventory change")))return;
            K(EKeys::Escape);K(EKeys::Escape);
            UE_LOG(LogTemp,Display,TEXT("LAN_NOTES host=%d map=%d step=%d separate=1"),Host,Read,Expected);
        }
        UE_LOG(LogTemp,Display,TEXT("PARTY_OK host=%d duel=%d credit=%d returns=%d separate=1"),Host,Read&&!Notes,L.Credits,L.Returns);
        PC.EndBench();return;
    }
}
#endif
