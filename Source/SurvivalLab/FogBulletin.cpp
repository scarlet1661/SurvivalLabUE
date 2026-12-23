#include "FogBulletin.h"
#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"

namespace
{
    FString ReelSlot(const UFogVoyage& V){return V.SlotName(0)+TEXT("_Reel");}
}

bool ARidgeController::FirstReel()const
{
    auto* V=Voyage();
    if(!V||V->bWriteBlocked||V->Slot>=0||V->Suspended()||GetNetMode()!=NM_Standalone)return false;
#if !UE_BUILD_SHIPPING
    if(bTesting&&!FParse::Param(FCommandLine::Get(),TEXT("RidgeBulletin")))return false;
#endif
    // Even a player with a cabin bookmark but no paid purchases is a returning player.
    return !UGameplayStatics::DoesSaveGameExist(V->SlotName(0)+TEXT("_View"),0)&&
           !UGameplayStatics::DoesSaveGameExist(ReelSlot(*V),0);
}

void ARidgeController::PlayNews(bool Replay)
{
    if(NewsAt>=0||bChangingWorld||!Voyage()||GetNetMode()!=NM_Standalone)return;
    if(Replay&&(!Quarters||!Quarters->Inside()||Quarters->Panel!=ECabinPage::Room||Page!=EFogPage::Field))return;
    bReplaying=Replay;bNewsCapture=bCaptured;
    ResetHeld();SetCapture(false);
    NewsAt=0;bNewsPaused=false;
}

void ARidgeController::StepNews(float Dt)
{
    if(bNewsPaused||bAway||!Runner())return;
    if(NewsAt==0)
    {
        // Start sound on the first live frame, not while the world is still loading.
        if(auto* Track=LoadObject<USoundWave>(nullptr,FogBulletin::Path))
            NewsAudio=UGameplayStatics::SpawnSound2D(this,Track,.68f,1.f,0.f,nullptr,false,true);
        if(!NewsAudio)UE_LOG(LogTemp,Warning,TEXT("No bulletin audio device or wave. Continuing with timed captions."));
        NewsAt=UE_SMALL_NUMBER;
        return;
    }
    NewsAt+=Dt;
    if(NewsAt>=FogBulletin::Length)CloseNews(true);
}

void ARidgeController::NewsFocus(bool Away)
{
    bAway=Away;
    if(IsValid(NewsAudio))NewsAudio->SetPaused(bAway||bNewsPaused);
}

void ARidgeController::NewsKey(FKey K)
{
    if(bAway||NewsAt<0)return;
    if(K==EKeys::Escape||K==EKeys::Enter)CloseNews(true);
    else if(K==EKeys::SpaceBar)
    {
        bNewsPaused=!bNewsPaused;
        NewsFocus(false);
    }
}

void ARidgeController::CloseNews(bool Mark)
{
    if(NewsAt<0)return;
    if(IsValid(NewsAudio))NewsAudio->Stop();
    NewsAudio=nullptr;
    NewsAt=-1;bNewsPaused=false;
    if(Mark&&!bReplaying&&FirstReel())
    {
        UFogOrigin::AfterNews(*this);
        auto* Flag=NewObject<UFogFirstReel>();
        Flag->Watched=true;
        if(!UGameplayStatics::SaveGameToSlot(Flag,ReelSlot(*Voyage()),0))
            UE_LOG(LogTemp,Warning,TEXT("Could not remember bulletin. Career was left alone."));
    }
    if(Mark&&bReplaying)SetCapture(bNewsCapture);
    bReplaying=false;
}

#if !UE_BUILD_SHIPPING
void ARidgeController::NewsBench()
{
    auto* V=Voyage();
    if(!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_")))
    {Require(false,TEXT("isolated bulletin slot required"));EndBench();return;}
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Skip=FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const auto Marker=ReelSlot(*V);
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto Seen=[&](){auto* Flag=Cast<UFogFirstReel>(UGameplayStatics::LoadGameFromSlot(Marker,0));return Flag&&Flag->Watched;};
    auto Playing=[&](){return IsValid(NewsAudio)&&NewsAudio->IsPlaying()&&FMath::IsNearlyEqual(NewsAudio->Sound->Duration,FogBulletin::Length,.01f);};
    static float Mark=0;
    static TArray<uint8> Before,FlagBytes;
    switch(Stage)
    {
    case 0:
        if(Elapsed<.65f)return;
        Require(V->Slot==-1&&!V->bWriteBlocked&&!V->Suspended(),TEXT("empty isolated profile"));
        if(Read)
        {
            Require(NewsAt<0&&Seen()&&!FirstReel()&&Quarters&&Quarters->Inside(),TEXT("reopened preference enters cabin without replay"));
            Require(V->Commit(V->Ledger)&&V->Slot>=0,TEXT("set up isolated existing ledger"));
            Advance(12);return;
        }
        Require(bStartDepot&&!Quarters&&NewsAt>.2f&&NewsAt<1&&!bReplaying&&FirstReel(),TEXT("first frame before cabin"));
        Require(Playing()&&!UGameplayStatics::DoesSaveGameExist(Marker,0),TEXT("41 second mixer and no early completion"));
        if(Fails){EndBench();return;}
        Tap(EKeys::Tab);Tap(EKeys::SpaceBar);Mark=NewsAt;Advance();return;
    case 1:
        if(Elapsed<.35f)return;
        Require(NewsAt==Mark&&bNewsPaused&&Page==EFogPage::Field&&!bBag,TEXT("space freezes clock and bag stays shut"));
        Require(IsValid(NewsAudio)&&NewsAudio->GetPlayState()==EAudioComponentPlayState::Paused,TEXT("wave is paused too"));
        NewsFocus(true);Tap(EKeys::SpaceBar);NewsFocus(false);
        Require(bNewsPaused,TEXT("focus change preserves manual pause"));
        Tap(EKeys::SpaceBar);Advance();return;
    case 2:
        if(Elapsed<.5f)return;
        Require(!bNewsPaused&&NewsAt>Mark+.2f&&Playing(),TEXT("resumes in place"));
        NewsFocus(true);Mark=NewsAt;Advance();return;
    case 3:
        if(Elapsed<.35f)return;
        Require(Mark==NewsAt&&IsValid(NewsAudio)&&NewsAudio->GetPlayState()==EAudioComponentPlayState::Paused,TEXT("background holds audio and subtitles"));
        NewsFocus(false);
        if(Skip){Tap(EKeys::Escape);Advance(11);return;}
        Advance();return;
    case 4:case 5:case 6:case 7:case 8:case 9:case 10:
    {
        const float At[]={3.8f,9.1f,12.35f,21.25f,25.f,32.f,38.4f};
        if(NewsAt>=At[Stage-4])
        {
            Require(Playing()&&!Quarters,FString::Printf(TEXT("news frame %d in sync with audio"),Stage));
            TakeFrame(FString::Printf(TEXT("news%d"),Stage));Advance();
        }
        return;
    }
    case 11:
        if(!Quarters)return;
        if(!Skip&&!bObserved){TakeFrame(TEXT("boarding"));bObserved=true;return;}
        if(Quarters->GetGameTimeSinceCreation()<.72f)return;
        Require(NewsAt<0&&!NewsAudio&&Quarters->Inside()&&Page==EFogPage::Field,TEXT("cabin takes over without sound spill"));
        Require(Seen()&&!FirstReel(),Skip?TEXT("skip persists"):TEXT("played to the end persists"));
        Require(V->Slot==-1&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
            !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0)&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0)+TEXT("_View"),0),
            TEXT("no career or bookmark written on first watch"));
        if(!Skip)TakeFrame(TEXT("afternews"));
        Advance();return;
    case 12:
        if(Elapsed<.42f)return;
        if(Read)Require(UGameplayStatics::LoadDataFromSlot(Before,V->SlotName(V->Slot),0)&&!Before.IsEmpty(),TEXT("old ledger readable"));
        Require(UGameplayStatics::LoadDataFromSlot(FlagBytes,Marker,0),TEXT("stored preference readable"));
        Tap(EKeys::Y);Advance();return;
    case 13:
        if(Elapsed<.7f)return;
        Require(NewsAt>.1f&&bReplaying&&Playing(),TEXT("Y replays in room"));
        Tap(EKeys::Escape);Advance();return;
    case 14:
    {
        if(Elapsed<.32f)return;
        TArray<uint8> After;
        Require(NewsAt<0&&!NewsAudio&&!bReplaying&&Quarters&&Quarters->Inside()&&Page==EFogPage::Field,TEXT("skip returns to original cabin"));
        Require(UGameplayStatics::LoadDataFromSlot(After,Marker,0)&&After==FlagBytes,TEXT("replay never rewrites first view"));
        if(Read)Require(UGameplayStatics::LoadDataFromSlot(After,V->SlotName(V->Slot),0)&&After==Before,TEXT("old ledger byte identical after replay"));
        EndBench();return;
    }
    }
}
#endif
