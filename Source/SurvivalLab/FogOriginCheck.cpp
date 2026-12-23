#include "FogOrigin.h"
#include "RidgeController.h"
#include "FogRecord.h"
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
    const int Want=Route==TEXT("Tech")?Technician:Route==TEXT("Records")?Office:Leaver;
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
    if(Read)
    {
        if(PC.Elapsed<1.f)return;
        Proof(Path==Want&&Port==(Want==Technician?2:0)&&ValidRoute(),TEXT("process restart kept the selected personal path and port"));
        Proof(!Active()&&PC.NewsAt<0&&PC.Quarters&&PC.Quarters->Inside(),TEXT("return to cabin without intro or rechoice"));
        Proof(Plain(),TEXT("old inventory stays unopened on return"));
        PC.EndBench();return;
    }
    if(PC.Elapsed<.45f)return;
    static float PauseAt=0;
    if(!PC.Stage&&Age<.39f&&Beat==EBeat::Notice)return;
    switch(PC.Stage)
    {
    case 0:
        Proof(Beat==EBeat::Notice&&!Proposed&&!Selected&&!Path&&!Port&&PC.NewsAt<0,TEXT("news skip leaves first personal decision untouched"));
        Proof(Plain()&&PC.bStartDepot&&!PC.Quarters,TEXT("no loadout mutation before report"));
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
        Proof(Plain()&&ValidRoute(),TEXT("no equipment bonus at result"));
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
        Proof(Path==Want&&ValidRoute()&&!Active()&&Trouble.IsEmpty(),TEXT("personal route saved"));
        Proof(PC.Quarters&&PC.Quarters->Inside()&&Plain(),TEXT("enters same physical cabin with no ledger write"));
        auto* Stored=Cast<UFogOrigin>(UGameplayStatics::LoadGameFromSlot(V->SlotName(0)+TEXT("_Origin"),0));
        Proof(Stored&&Stored->Path==Path&&Stored->Port==Port&&Stored->ValidRoute(),TEXT("read back stable route and harbor"));
        PC.EndBench();return;
    }
}
#endif
