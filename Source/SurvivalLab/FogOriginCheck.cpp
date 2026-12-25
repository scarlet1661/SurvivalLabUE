#include "FogOrigin.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "FogCabin.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
void UFogOrigin::Test(ARidgeController& PC)
{
    using namespace FogOrigin;
    FString Route;
    auto* V=PC.Voyage();
    if(!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||
        !FParse::Value(FCommandLine::Get(),TEXT("StoryRoute="),Route))
    {PC.Require(false,TEXT("origin tests require isolated slots and a known route"));PC.EndBench();return;}
    const bool Timed=Route==TEXT("Timed");
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const int Want=(Route==TEXT("Tech")||Route==TEXT("OldPath"))?Technician:Route==TEXT("Records")?Office:Leaver;
    auto Tap=[&](FKey K){PC.Inject(K,true);PC.Inject(K,false);};
    auto Proof=[&](bool Success,const FString& Caption){PC.Require(Success,Caption);};
    auto Frame=[&](const TCHAR* Name)
    {
        if(!Render||PC.bObserved)return false;
        PC.TakeFrame(Name);PC.bObserved=true;
        return true;
    };
    auto Plain=[&](){return !V->bWriteBlocked&&V->Slot<0&&!V->Suspended()&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
        !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0);};
    const bool OldPath=Route==TEXT("OldPath");
    const bool Legacy=Route==TEXT("Legacy");
    static FString OldLedger;
    static TArray<uint8> Original;
    auto Snapshot=[&](TArray<uint8>& Bytes)
    {
        return V->Slot>=0&&UGameplayStatics::LoadDataFromSlot(Bytes,V->SlotName(V->Slot),0)&&Bytes.Num()>0;
    };
    auto IDFile=[&](){return Cast<UFogOrigin>(UGameplayStatics::LoadGameFromSlot(V->SlotName(0)+TEXT("_Badge"),0));};
    auto Stable=[&]()
    {
        auto* ID=IDFile();
        Proof(ID&&ID->Identity==Identity&&ID->Alias==TEXT("SHORE7")&&ID->Bound(),TEXT("registration and alias bound before disclosure"));
        if(!ID)return;
        const FString Ordinary=FString::Printf(TEXT("S-%04u"),Identity.A%10000);
        const FString Mark=FString::Printf(TEXT("%s-%04u"),Identity.B%3==0?TEXT("双环"):Identity.B%3==1?TEXT("归帆"):TEXT("沉星"),Identity.C%10000);
        Proof(Signal()==(Want==Office?Mark:Ordinary)&&Fixed()==(Want==Office)&&
            Badge(PC,TEXT("fallback"))==Signal()&&Signed(),TEXT("only matching personal callsign on operator card"));
        Proof(!CanInvite(PC)&&!Store(PC,true)&&!Store(PC,false),TEXT("no second registration or route replacement"));
        if(Want==Office&&PC.Runner())
        {
            TGuardValue<EFogPage> Screen(PC.Page,EFogPage::Depot);
            PC.CycleAppearance();
            Proof(!PC.Runner()->IsSilver(),TEXT("office portrait stays on duty face"));
        }
    };
    if(PC.Elapsed<.45f)return;
    // Seed only a fresh test slot. The following process must take the same
    // path as a returning player, without rewriting their old ledger.
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSeedProfile")))
    {
        const auto Story=V->SlotName(0)+TEXT("_Origin");
        if(!Plain()||UGameplayStatics::DoesSaveGameExist(V->SlotName(0)+TEXT("_Badge"),0)||UGameplayStatics::DoesSaveGameExist(Story,0)||(!Legacy&&!OldPath))
        {Proof(false,TEXT("profile seed requires an unused isolated slot"));PC.EndBench();return;}
        Proof(V->Commit(V->Ledger),TEXT("seed existing expedition ledger"));
        if(OldPath)
        {
            auto* Prior=NewObject<UFogOrigin>();
            Prior->Path=Technician;Prior->Port=2;
            Proof(UGameplayStatics::SaveGameToSlot(Prior,Story,0),TEXT("pre-registration personal path"));
        }
        PC.EndBench();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeProbeProfileRead")))
    {
        const auto From=V->SlotName(0)+TEXT("_Badge");
        auto* Broken=NewObject<UFogOrigin>();
        Broken->Alias=TEXT("1NO");Broken->Identity=FGuid::NewGuid();
        TArray<uint8> Before,After;
        if(!Plain()||UGameplayStatics::DoesSaveGameExist(From,0)||!UGameplayStatics::SaveGameToSlot(Broken,From,0)||
            !UGameplayStatics::LoadDataFromSlot(Before,From,0))
        {Proof(false,TEXT("fresh test slot for invalid profile"));PC.EndBench();return;}
        PC.PersonalStory=nullptr;
        Restore(PC);
        Proof(!PC.PersonalStory&&!CanInvite(PC)&&V->Report.Contains(TEXT("读取失败"))&&
            UGameplayStatics::LoadDataFromSlot(After,From,0)&&Before==After,TEXT("read error is separate, no reenrollment or overwrite"));
        PC.EndBench();return;
    }
    if((Legacy||OldPath)&&!PC.Stage&&!Bound()&&!Active())
    {
        if(!PC.Quarters||!PC.Quarters->Inside())return;
        if(Frame(TEXT("invitation")))return;
        Proof(PC.NewsAt<0&&CanInvite(PC)&&!IDFile()&&Signal().IsEmpty(),TEXT("legacy returns to quarters without a forced choice"));
        if(Legacy)
        {
            OldLedger=V->Ledger.Key();
            Proof(V->Ledger.Revision==1&&V->Ledger.Valid()&&Snapshot(Original),TEXT("legacy loaded an existing committed inventory"));
        }
        if(OldPath)Proof(Path==Technician&&Port==2,TEXT("existing path recognized before registering"));
        if(PC.Fails){PC.EndBench();return;}
        Tap(EKeys::K);PC.Advance(30);return;
    }
    if(PC.Stage==30)
    {
        Proof(Beat==EBeat::Enroll&&bOptional,TEXT("K in quarters opens registration"));
        Tap(EKeys::U);Tap(EKeys::End);
        Proof(!Active()&&Alias.IsEmpty()&&!IDFile(),TEXT("postpone before registration writes nothing"));
        Tap(EKeys::K);PC.Advance(31);return;
    }
    if(PC.Stage==31)
    {
        Proof(Beat==EBeat::Enroll&&bOptional,TEXT("second invitation still available"));
        PC.Advance(0);
        if(PC.Fails){PC.EndBench();return;}
        return;
    }
    if(Enrolling())
    {
        if(Beat==EBeat::Enroll)
        {
            if(Alias.IsEmpty())
            {
                Tap(EKeys::One);
                Proof(Trouble.Contains(TEXT("首位")),TEXT("leading digit gives a specific hint"));
                Tap(EKeys::Enter);
                Proof(Trouble.Contains(TEXT("请填写")),TEXT("empty name reports missing input"));
                Proof(Alias.IsEmpty()&&Beat==EBeat::Enroll&&!IDFile(),TEXT("reject numeric first letter and empty name"));
                Tap(EKeys::S);Tap(EKeys::H);Tap(EKeys::O);Tap(EKeys::R);Tap(EKeys::E);
                Tap(EKeys::SpaceBar);
                Proof(Alias==TEXT("SHORE")&&Trouble.Contains(TEXT("只允许")),TEXT("invalid space preserves the name"));
                Tap(EKeys::X);Tap(EKeys::BackSpace);Tap(EKeys::NumPadSeven);
                Proof(Trouble.IsEmpty()&&Alias==TEXT("SHORE7"),TEXT("accepted input clears the error"));
                for(int I=0;I<10;++I)Tap(EKeys::Q);
                Proof(Alias==TEXT("SHORE7QQQQQQ"),TEXT("keyboard entry and length limit"));
                Proof(Trouble.Contains(TEXT("12")),TEXT("overflow reports the limit without dropping valid letters"));
                if(PC.Fails){PC.EndBench();return;}
                if(Render)PC.TakeFrame(TEXT("register-full"));
                return;
            }
            if(Alias==TEXT("SHORE7QQQQQQ"))
            {
                for(int I=0;I<6;++I)Tap(EKeys::BackSpace);
                Proof(Trouble.IsEmpty(),TEXT("correction restores normal field"));
                if(PC.Fails){PC.EndBench();return;}
                return;
            }
            if(Frame(TEXT("register")))return;
            Tap(EKeys::Enter);Tap(EKeys::Enter);
            Proof(Beat==EBeat::Approve&&!Bound()&&!IDFile(),TEXT("separate name confirmation and duplicate key guard"));
            Tap(EKeys::Escape);Tap(EKeys::Enter);
            PC.bObserved=false;return;
        }
        if(Age<.36f)return;
        if(Frame(TEXT("approve")))return;
        {
            TGuardValue<bool> Locked(V->bWriteBlocked,true);
            Tap(EKeys::Enter);
            Proof(Beat==EBeat::Approve&&Trouble.Contains(TEXT("未保存"))&&Alias==TEXT("SHORE7")&&!Bound()&&!IDFile(),
                TEXT("write failure retains name and cannot grant an identity"));
        }
        Tap(EKeys::Enter);
        Proof(Bound()&&IDFile()&&!Store(PC,true),TEXT("immutable registration persisted once"));
        if(OldPath)
        {
            Proof(Path==Technician&&Port==2&&!Active(),TEXT("old path unchanged by badge-only upgrade"));
            Stable();PC.EndBench();return;
        }
        Proof(Signal().IsEmpty()&&Badge(PC,TEXT("fallback"))==TEXT("fallback"),TEXT("no callsign before branch confirmation"));
        if(Legacy)
        {
            Tap(EKeys::End);
            Proof(!Active()&&CanInvite(PC)&&Bound()&&PC.NewsAt<0,TEXT("defer after registration and keep assigned identifier"));
            Tap(EKeys::K);PC.Advance(32);return;
        }
        else Proof(PC.NewsAt>=0&&!Active(),TEXT("first registration leads to bulletin"));
        if(PC.Fails){PC.EndBench();return;}
        PC.bObserved=false;return;
    }
    if(PC.Stage==32)
    {
        Proof(Beat==EBeat::Notice&&bOptional,TEXT("return to voluntary shift without duplicate registration"));
        PC.Advance(0);
    }
    if(Read&&!Legacy&&!OldPath)
    {
        if(PC.Elapsed<1.f)return;
        Proof(Path==Want&&Port==(Want==Technician?2:0)&&ValidRoute(),TEXT("process restart kept the selected personal path and port"));
        Proof(!Active()&&PC.NewsAt<0&&PC.Quarters&&PC.Quarters->Inside(),TEXT("return to cabin without intro or rechoice"));
        if(Route==TEXT("Revisit"))Proof(V->Slot>=0&&V->Ledger.Revision==1&&V->Ledger.Valid()&&bJoinedLate,TEXT("reopened old equipment ledger still at its original revision"));
        else Proof(Plain(),TEXT("old inventory stays unopened on return"));
        Stable();
        PC.EndBench();return;
    }
    if(PC.Elapsed<.45f)return;
    static float PauseAt=0;
    if(!PC.Stage&&Age<.39f&&Beat==EBeat::Notice)return;
    switch(PC.Stage)
    {
    case 0:
        Proof(Beat==EBeat::Notice&&!Proposed&&!Selected&&!Path&&!Port&&PC.NewsAt<0,TEXT("news skip leaves first personal decision untouched"));
        Proof(Legacy?PC.Quarters&&OldLedger==V->Ledger.Key():Plain()&&PC.bStartDepot&&!PC.Quarters,TEXT("no loadout mutation before report"));
        if(!Legacy)
        {
            const auto Initial=Identity;
            Identity=FGuid::NewGuid();Path=Leaver;
            Proof(!Store(PC,false),TEXT("mismatched identity cannot bind a path"));
            Path=0;Identity=Initial;
        }
        if(PC.Fails){PC.EndBench();return;}
        Tap(EKeys::Tab);PauseAt=Scene;PC.Advance();return;
    case 1:
        if(Frame(TEXT("read")))return;
        Proof(bReading&&Scene==PauseAt,TEXT("reading stops the decision clock"));
        Tap(EKeys::Tab);Tap(EKeys::Escape);PC.Advance();return;
    case 2:
        Proof(bSettings&&Scene==PauseAt,TEXT("settings stop the decision clock"));
        Tap(EKeys::Escape);PC.NewsFocus(true);Tap(EKeys::R);PC.Advance();return;
    case 3:
        Proof(!bSettings&&!bReading&&Scene==PauseAt&&Beat==EBeat::Notice,TEXT("unfocused keys and clock suppressed"));PC.NewsFocus(false);
        Tick(PC,6.f);
        Proof(Scene==PauseAt&&!Path,TEXT("a hitch cannot accept a job or use up the clock"));
        if(!Timed)Tap(EKeys::SpaceBar);
        PC.Advance();return;
    case 4:
        if(Remaining()>0)return;
        if(Frame(TEXT("job")))return;
        Proof(Scene==20&&!Path&&!Proposed&&!Selected&&Beat==EBeat::Notice,TEXT("twenty seconds waits for an actual signature"));
        Tap(Want==Technician?EKeys::F:EKeys::R);PC.Advance();return;
    case 5:
        if(Want==Technician)
        {
            Proof(Beat==EBeat::Home&&!Selected,TEXT("only resignation opens the home port sheet"));
            Tap(EKeys::Enter);Proof(Beat==EBeat::Home&&!Proposed,TEXT("home port cannot be silently assigned"));
            Tap(EKeys::Three);Proof(Selected==3,TEXT("can pick third listed port"));
            Tap(EKeys::Two);PC.Advance(10);return;
        }
        Proof(Beat==EBeat::Shift&&!Selected&&!Proposed&&!Sheet,TEXT("retention enters the dark shift with no disclosed path"));
        Tap(EKeys::One);Tap(EKeys::E);
        Proof(Sheet==1&&!Proposed&&!Selected,TEXT("turn record without a port selection"));
        if(!Timed)Tap(EKeys::SpaceBar);
        PC.Advance();return;
    case 6:
        if(Remaining()>0)return;
        if(Frame(TEXT("night")))return;
        Proof(Scene==40&&!Selected&&!Proposed&&Beat==EBeat::Shift,TEXT("even forty seconds at the desk never picks a departure"));
        if(Timed)Proof(PC.Overall>=60,TEXT("one full minute of live choices plus holds"));
        Tap(EKeys::R);PC.Advance();return;
    case 7:
        if(Frame(TEXT("call")))return;
        Proof(Beat==EBeat::LastCall&&!Selected&&!Proposed&&!bAcknowledged,TEXT("explicit last boat warning before a missed pickup"));
        Tap(EKeys::R);Proof(Beat==EBeat::LastCall,TEXT("repeated inspect cannot confirm leaving the boat behind"));
        if(Want==Leaver){Tap(EKeys::F);PC.Advance(11);return;}
        Tap(EKeys::Enter);PC.Advance();return;
    case 8:
        Proof(Beat==EBeat::Late&&bAcknowledged&&!Selected&&!Proposed&&!Path,TEXT("no hidden reveal until the boat actually leaves"));
        PC.Advance();return;
    case 9:
        if(Beat==EBeat::Late||Age<.4f)return;
        PC.Advance(11);return;
    case 10:
        if(Frame(TEXT("port")))return;
        Proof(Selected==2&&Beat==EBeat::Home,TEXT("technical home port can be revised before report"));
        if(Render)
        {
            auto* H=Cast<ARidgeHUD>(PC.GetHUD());
            Proof(!Click(PC,{4,4})&&Beat==EBeat::Home,TEXT("outside click does not accept"));
            Proof(H&&Click(PC,FVector2D(H->Width*.5f+180,H->Height*.5f+161)*H->Scale)&&Beat==EBeat::Outcome,
                TEXT("pointer accepts correct technical assignment"));
        }
        else Tap(EKeys::Enter);
        PC.Advance();return;
    case 11:
    {
        if(Frame(TEXT("identity")))return;
        Proof(Proposed==Want&&!Path&&Beat==EBeat::Outcome,TEXT("correct result shown prior to saving"));
        Proof((Want==Technician&&Selected==2)||(Want!=Technician&&Selected==0),TEXT("only technician has a home port"));
        Proof((Legacy?OldLedger==V->Ledger.Key():Plain())&&ValidRoute(),TEXT("no equipment bonus at result"));
        if(Render)
        {
            auto* H=Cast<ARidgeHUD>(PC.GetHUD());
            bool OK=H&&Targets.Num()>=3;
            for(const auto& Target:Targets)OK&=H&&Target.Min.X>=0&&Target.Min.Y>=0&&Target.Max.X<=H->Width*H->Scale&&Target.Max.Y<=H->Height*H->Scale;
            Proof(OK,TEXT("visible actionable targets in screen bounds"));
        }
        if(Route==TEXT("Boat")){Tap(EKeys::BackSpace);PC.Advance(13);return;}
        Tap(EKeys::Enter);PC.Advance();return;
    }
    case 13:
        Proof(Beat==EBeat::Notice&&!Path&&!Port&&!Proposed&&!Selected&&!bAcknowledged,TEXT("withdraw before report keeps no provisional result"));
        Tap(EKeys::SpaceBar);Tap(EKeys::R);PC.Advance();return;
    case 14:
        Tap(EKeys::SpaceBar);Tap(EKeys::F);PC.Advance();return;
    case 15:
        Proof(Beat==EBeat::Outcome&&Proposed==Leaver&&!Selected,TEXT("second decision permits immediate pickup with no port"));
        Tap(EKeys::Enter);PC.Advance(12);return;
    case 12:
    {
        Proof(Path==Want&&ValidRoute()&&!Active()&&Trouble.IsEmpty(),TEXT("personal route saved"));
        Proof(PC.Quarters&&PC.Quarters->Inside()&&(Legacy||Plain()),TEXT("enters same physical cabin with no ledger write"));
        auto* Stored=Cast<UFogOrigin>(UGameplayStatics::LoadGameFromSlot(V->SlotName(0)+TEXT("_Origin"),0));
        Proof(Stored&&Stored->Path==Path&&Stored->Port==Port&&Stored->ValidRoute(),TEXT("read back stable route and harbor"));
        Stable();
        if(Legacy)
        {
            TArray<uint8> After;
            Proof(Snapshot(After)&&Original==After&&OldLedger==V->Ledger.Key(),TEXT("identical inventory bytes and loadout after optional choice"));
        }
        Tap(EKeys::F3);PC.Advance(16);return;
    }
    case 16:
        if(Frame(TEXT("badge")))return;
        Proof(PC.PersonalVitals.IsValid(),TEXT("F3 personal record visible in room"));
        Tap(EKeys::F3);PC.Advance(17);return;
    case 17:
        Proof(!PC.PersonalVitals,TEXT("second F3 closes the operator card"));
        Tap(EKeys::K);PC.Advance(18);return;
    case 18:
        Proof(!Active()&&Signed()&&!PC.PersonalVitals,TEXT("K cannot reopen signed choices"));
        PC.EndBench();return;
    }
}
#endif
