#include "FogShore.h"
#include "FogCabin.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
void FFogShore::Test(ARidgeController& PC)
{
    using namespace FogOrigin;
    auto* V=PC.Voyage();
    auto* Cabin=PC.Quarters.Get();
    auto* Story=PC.PersonalStory.Get();
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.28f)return;
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||!Story)
    {PC.Require(false,TEXT("shore requires isolated test slot"));PC.EndBench();return;}
    if(!Cabin||!Cabin->Inside())return;
    auto& Tape=Cabin->Shore;
    auto Press=[&](FKey K){PC.Hotkey(K);};
    auto Check=[&](bool OK,const TCHAR* Reason)
    {
        PC.Require(OK,Reason);
        if(!OK){UE_LOG(LogTemp,Error,TEXT("SHORE_ERROR stage=%d site=%d route=%d seen=%d %s"),
            PC.Stage,Tape.Site,Tape.Route,Tape.Heard,Reason);PC.EndBench();}
        return OK;
    };
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const int Path=FParse::Param(FCommandLine::Get(),TEXT("RidgeShoreTech"))?Technician:
        FParse::Param(FCommandLine::Get(),TEXT("RidgeShoreLeave"))?Leaver:Office;
    const TCHAR* Titles[][2]={{TEXT(""),TEXT("")},{TEXT("等人接班"),TEXT("第一班")},
        {TEXT("复印的名单"),TEXT("逆着人流")},{TEXT("搪瓷杯"),TEXT("剪掉的几秒")}};
    auto Proof=[&](const TCHAR* Tag)
    {
        if(!Render||PC.bObserved)return false;
        PC.TakeFrame(Tag);PC.bObserved=true;return true;
    };
    auto AtDesk=[&](){return Cabin->Panel==ECabinPage::Deck&&PC.Page==EFogPage::Field;};
    auto Clean=[&](){return V->Slot<0&&!V->Round.bStarted&&!V->Ledger.Expeditions&&!V->Ledger.Returns&&
        !UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0);};
    switch(PC.Stage)
    {
    case 0:
        if(!Check(Clean(),TEXT("starts without a battle or economy files")))return;
        Cabin->Show(ECabinPage::Passage);Press(EKeys::One);
        if(!Check(AtDesk(),TEXT("door leads to normal deck menu")))return;
        PC.Advance();return;
    case 1:
        if(Proof(TEXT("VisitDeck")))return;
        Press(EKeys::Four);
        if(!Check(Tape.Site==1&&!Tape.bPersonal&&AtDesk(),TEXT("four visits pier directly from deck")))return;
        if(Read)
        {
            if(!Check(Story->Signed()&&Story->Path==Path&&Tape.Heard==2,TEXT("both receipts restored on fresh process")))return;
            Press(EKeys::Two);Press(EKeys::Four);
            if(!Check(Tape.bPersonal&&FString(Tape.Title())==Titles[Path][1],TEXT("studio replay preserves selected route")))return;
            PC.Advance(6);return;
        }
        Press(EKeys::Four);
        if(!Check(!Tape.Route&&!Tape.Open()&&!Tape.bPersonal,TEXT("unsigned legacy visitor sees public reel only")))return;
        Press(EKeys::Two);Tape.Tick(PC,Duration);
        if(!Check(Tape.Site==2&&!Tape.Open()&&Tape.Complete()&&!Tape.Heard,TEXT("public recording freely watchable")))return;
        Press(EKeys::Escape);
        if(!Check(AtDesk()&&!Tape.Active(),TEXT("return without travelling")))return;
        Story->Identity=FGuid::NewGuid();Story->Alias=TEXT("PIER17");
        if(!Check(Story->Store(PC,true),TEXT("save signed member")))return;
        Story->Path=Path;Story->Port=Path==Technician?2:0;
        if(!Check(Story->Store(PC,false),TEXT("register unique path")))return;
        Press(EKeys::Four);Press(EKeys::Two);Press(EKeys::Four);
        if(!Check(!Tape.Open()&&!Tape.bPersonal&&FString(Tape.Title())!=Titles[Path][1],TEXT("studio never previews locked clue")))return;
        Press(EKeys::One);Press(EKeys::Four);
        if(!Check(Tape.bPersonal&&FString(Tape.Title())==Titles[Path][0],TEXT("own pier branch only")))return;
        Tape.Tick(PC,Duration-.15f);Press(EKeys::Escape);Press(EKeys::Four);
        if(!Check(!Tape.Heard&&FString(Tape.Guidance()).Contains(TEXT("按 4")),TEXT("leaving midway writes nothing")))return;
        Press(EKeys::Four);Tape.Tick(PC,3.f);Press(EKeys::SpaceBar);
        PC.Advance();return;
    case 2:
        if(!Check(Tape.bPaused&&Tape.Time==3.f,TEXT("real keyboard pause spans multiple ticks")))return;
        Press(EKeys::R);
        if(!Check(!Tape.bPaused&&!Tape.Time,TEXT("restart clears pause and clock")))return;
        Tape.Tick(PC,6.f);PC.Advance();return;
    case 3:
        if(Proof(TEXT("VisitPier")))return;
        Tape.Tick(PC,Duration);
        if(!Check(Tape.Heard==1&&!Tape.bFailed&&Tape.Complete(),TEXT("first full conversation unlocks studio")))return;
        if(!Check(FString(Tape.Guidance()).Contains(TEXT("按 2")),TEXT("pier points to studio only after last line")))return;
        Press(EKeys::Two);
        if(!Check(FString(Tape.Guidance()).Contains(TEXT("按 4")),TEXT("studio points to conversation instead of travel")))return;
        if(!Check(Tape.Open()&&!Tape.bPersonal,TEXT("changing location resets track")))return;
        PC.Advance();return;
    case 4:
        if(Proof(TEXT("VisitNext")))return;
        if(Render)
        {
            auto* H=Cast<ARidgeHUD>(PC.GetHUD());
            if(!Check(H&&H->DispatchClick((H->Width*.5f-378)*H->Scale,(H->Height*.5f+283)*H->Scale),
                TEXT("click on studio personal replay hits actual canvas button")))return;
        }
        else Press(EKeys::Four);
        if(!Check(Tape.bPersonal&&FString(Tape.Title())==Titles[Path][1],TEXT("eligible private tape starts")))return;
        Tape.Tick(PC,11.f);PC.Advance();return;
    case 5:
        if(Proof(TEXT("VisitStudio")))return;
        if(!Check(FString(Tape.Guidance()).Contains(TEXT("中途")),TEXT("incomplete conversation is not a receipt")))return;
        Tape.Tick(PC,Duration);
        if(!Check(Tape.Heard==2&&!Tape.bFailed&&FString(Tape.Guidance()).Contains(TEXT("已记录")),TEXT("second conversation saved independently")))return;
        PC.Advance();return;
    case 6:
    {
        if(Proof(TEXT("VisitReplay")))return;
        Press(EKeys::SpaceBar);Press(EKeys::R);Tape.Tick(PC,Duration);
        if(!Check(Tape.Heard==2&&!Tape.bFailed&&Tape.Complete(),TEXT("replay is repeatable")))return;
        const FGuid Real=Story->Identity;
        Story->Identity=FGuid::NewGuid();Tape.Tick(PC,0);
        if(!Check(!Tape.Heard&&!Tape.bPersonal,TEXT("changed player loses prior playback immediately")))return;
        Press(EKeys::Four);Tape.Tick(PC,Duration);
        if(!Check(Tape.bFailed&&!Tape.Heard,TEXT("foreign member cannot overwrite the saved receipt")))return;
        Story->Identity=Real;Tape.Tick(PC,0);
        if(!Check(Tape.Heard==2&&Clean(),TEXT("original preserved without writing ledger or starting match")))return;
        Press(EKeys::RightMouseButton);
        if(!Check(!Tape.Active()&&AtDesk(),TEXT("secondary click returns to deck")))return;
        Press(EKeys::Escape);Press(EKeys::Escape);
        if(!Check(Cabin->Panel==ECabinPage::Room&&Clean(),TEXT("walkable cabin restored")))return;
        UE_LOG(LogTemp,Display,TEXT("SHORE_OK path=%d cold=%d public=2 private=2 noSortie=1"),Path,int(Read));
        PC.EndBench();return;
    }
    }
}
#endif
