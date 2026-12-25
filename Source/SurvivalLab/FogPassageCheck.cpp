#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
// Exercise the actual field key path at the threshold, before the real handoff.
bool AFogRun::CheckPassageBlocks()
{
    auto& W=Player();
    auto* Move=W.Body->GetCharacterMovement();
    auto& L=Voyage->Ledger;
    const auto Stamp=L.Key();
    const auto Cargo=W.Cargo;
    if(Hauling()||!Move->IsMovingOnGround()||bLabChoice)return false;
    auto Blocked=[&](const TCHAR* Expected)
    {
        Local->Hotkey(EKeys::Two);
        const TCHAR* Reason=PassageBlocker();
        const bool OK=bLabChoice&&Reason&&FCString::Strcmp(Reason,Expected)==0&&!Local->bChangingWorld&&
            !Voyage->CrossingReady()&&L.Key()==Stamp&&W.Cargo==Cargo;
        Local->Require(OK,FString(TEXT("B1 no transfer / "))+Expected);
        return OK;
    };
    Tethers.FindOrAdd(0).TowId=Fog::LabAccess;
    Local->Hotkey(EKeys::F);
    bool OK=Hauling()&&Blocked(TEXT("先放下拖带物"));
    Move->SetMovementMode(MOVE_Falling);
    OK=OK&&Blocked(TEXT("先落地"))&&Hauling();
    Move->SetMovementMode(MOVE_Walking);
    OK=OK&&Blocked(TEXT("先放下拖带物"));
    Tethers.FindChecked(0).TowId=INDEX_NONE;
    W.Activity=EFogActivity::Mend;
    OK=OK&&Blocked(TEXT("等治疗结束"));
    W.Activity=EFogActivity::None;
    W.Exit=Fog::West;
    OK=OK&&Blocked(TEXT("先取消撤离"));
    W.Exit=INDEX_NONE;
    bLabUnavailable=true;
    OK=OK&&Blocked(TEXT("实验室未就绪 · 向西上楼撤离"));
    Local->Hotkey(EKeys::F);
    Local->Hotkey(EKeys::F);
    OK=OK&&bLabChoice&&!PassageBlocker();
    Local->Hotkey(EKeys::F);
    return OK&&!bLabChoice&&L.Key()==Stamp&&!Voyage->CrossingReady();
}

// Only called from StreetTest after validating the isolated Cabin_ slot.
bool ARidgeController::PassageTest(const FString& Route)
{
    auto* V=Voyage();
    auto& L=V->Ledger;
    const bool Power=Route==TEXT("HallPowerB"),Loss=Route==TEXT("HallLossB");
    const bool Parcel=FParse::Param(FCommandLine::Get(),TEXT("RidgeCrossLoad"));
    const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("RidgeLegacyCase"));
    const bool LastSeconds=Loss&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLastSeconds"));
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    auto Test=[&](bool OK,const TCHAR* Label)
    {
        Require(OK,Label);
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("PASSAGE_ERROR %s phase=%d stage=%d %s"),Label,V->Phase,Stage,*V->Report);
            EndBench();
        }
        return OK;
    };
    auto Verify=[&](const FFogRunner& W)
    {
        V->SampleCount=W.Cargo.Num();
        V->YardWitness.Reset();
        for(int I=0;I<Fog::Slots;++I)V->YardWitness+=FString::Printf(TEXT("%d/"),L.Stock[I]+W.Count(I));
    };
    const bool Frames=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    if(!InFog())
    {
        if(Elapsed<.6f)return true;
        if(Power&&Read&&!V->Phase&&V->CrossingReady())
        {
            if(!Test(V->Suspended()&&V->Round.bIncoming&&V->Round.Runners.Num()==1&&!L.Returns&&
                L.LastPassage==1&&L.Expeditions==1&&L.Placed(),TEXT("reboot resumes held manifest without paying twice")))return true;
            Verify(V->Round.Runners[0]);
            ViewPage(EFogPage::Depot);V->Phase=4;Advance(90);return true;
        }
        if(Stage==90)
        {
            if(Elapsed<.35f)return true;
            if(Frames&&!bObserved){TakeFrame(TEXT("passage-03-restart"));bObserved=true;return true;}
            Hotkey(EKeys::Enter);Test(bChangingWorld,TEXT("restart accepts the same inbound ticket via normal departure"));
            return true;
        }
        if((Read||V->Phase==3)&&!Test(L.LastPassage==1&&!V->CrossingReady()&&L.Expeditions==1&&
            L.Returns==int(!Loss)&&L.Placed(),TEXT("reload has exactly one outcome and no live handoff")))return true;
        if(Loss&&Read){EndBench();return true;}
        return false;
    }
    auto* Run=Fog();
    if(!Run)return true;
    if(Run->bMapFault){Test(false,TEXT("landing world ready"));return true;}
    if(!Run->bReady)return true;
    auto& S=Run->R();auto& W=Run->Player();
    if(S.bEnded)
    {
        const auto Revision=L.Revision;
        const auto Stamp=L.Key();
        FString Stock;
        for(int N:L.Stock)Stock+=FString::Printf(TEXT("%d/"),N);
        if(!Test(S.bSaved&&S.bReceiptValid&&Run->Settle()&&L.Revision==Revision&&L.Key()==Stamp&&
            !V->CrossingReady()&&!V->RecoverPassage()&&!V->AcceptPassage()&&L.LastPassage==1,
            TEXT("no duplicate collection after final settlement or receipt replay")))return true;
        if(Loss)
        {
            int Issued=0;for(int N:L.Stock)Issued+=N;
            Test(W.Outcome==EFogOutcome::Expired&&!L.Returns&&W.Cargo.Num()>0&&Stock!=V->YardWitness&&
                Issued==1&&W.Vault.Num()==1&&L.Count(W.Vault[0].Kind)==1&&
                L.Count(FogStore::Kind(FogStore::Safe,1))==1&&L.Credits==1560,
                TEXT("failure inside the lab returns only the insured piece and retains one safe"));
            EndBench();return true;
        }
        if(!Test(Stock==V->YardWitness&&W.Cargo.Num()==V->SampleCount&&L.Credits==1560+S.Bonus&&
            L.Count(FogStore::Kind(FogStore::Safe,1))==1,TEXT("exact pre-transfer quantities, one deposit per object")))return true;
        return false;
    }
    if(S.bFromHall&&Stage==0&&Elapsed>=.55f)
    {
        if(!Test(V->Shift==EFogShift::Night&&V->ShiftHours>0&&L.Credits==1560&&S.Paid==240&&W.Vault.Num()==1&&!S.bIncoming&&S.MapId==Fog::Lab&&!S.bAway&&S.Limit==960&&S.Elapsed>15.f&&Fog::RaidLimit(Fog::Lab)==780&&!L.Returns&&L.Expeditions==1&&
            W.bHasPack&&W.Cargo.Num()==V->SampleCount&&W.Visited.IsEmpty()&&!S.Cache(0)->bSearched&&
            S.Trip>85&&!S.bLabAdmit&&!V->CrossingReady()&&!V->AcceptPassage()&&!V->RecoverPassage(),
            TEXT("real lab arrival keeps prior loot, resets map and consumes one ticket")))return true;
        UE_LOG(LogTemp,Display,TEXT("PASSAGE_WITNESS layers=%lld wear=%d clock=%.3f water=%.2f"),W.LoadedLayers,
            W.Worn.Details[FogStore::Vest].Front.Wear,W.Condition.Sim.S.Clock,W.Condition.Sim.S.Water);
        if(!Test(W.LoadedLayers==5&&W.Worn.Details[FogStore::Vest].Front.Wear==9&&
            W.Condition.Sim.S.Clock>15&&W.Condition.Sim.S.Water<81&&W.Condition.Injuries[FFogBodyState::ArmL].Small==1,
            TEXT("mixed feed, worn plate, wound, hydration and clinical time survive travel")))return true;
        if((Parcel||Legacy)&&!Test(W.bEcho&&W.bRelayRead==Parcel&&W.Layout.FilterByPredicate([](const FFogTile& T){return T.Kind==FogStore::Echo;}).Num()==1&&
            FMath::IsNearlyEqual(Runner()->Pack()->CargoKg,.1f*W.KgTenths()),
            TEXT("one task case reaches the laboratory with correct weight")))return true;
        if(LastSeconds)
        {
            if(!Test(W.Order==2&&S.TrainAt==962.f&&S.AirAt==956.f&&Run->TimeLeft()>0.f&&Run->TimeLeft()<2.f&&
                !Run->Open(Fog::Train,W)&&!Run->Open(Fog::Air,W),TEXT("the regional lab has no outdoor exits or extra time")))return true;
            if(!bObserved)
                UE_LOG(LogTemp,Display,TEXT("REGION_LAST order=%d remaining=%.3f train=%.2f air=%.2f"),W.Order,Run->TimeLeft(),S.TrainAt,S.AirAt);
            bObserved=true;return true;
        }
        if(Frames&&!bObserved){TakeFrame(TEXT("passage-04-landing"));bObserved=true;return true;}
        UE_LOG(LogTemp,Display,TEXT("PASSAGE_IN shift=night trip=%d cargo=%d seconds=%.2f water=%.2f rev=%d"),L.Expeditions,
            W.Cargo.Num(),W.Condition.Sim.S.Clock,W.Condition.Sim.S.Water,L.Revision);
        if(Loss){S.Elapsed=S.Limit-.001f;return true;}
        return false;
    }
    if(Stage!=85)return false;
    if(Elapsed<.44f)return true;
    if(Frames&&!bObserved){TakeFrame(TEXT("passage-01-choice"));bObserved=true;return true;}
    const int Rev=L.Revision;
    Hotkey(EKeys::F);
    if(!Test(!Run->bLabChoice&&L.Revision==Rev&&!V->CrossingReady(),TEXT("cancel B1 choice without a write")))return true;
    Hotkey(EKeys::F);Hotkey(EKeys::One);
    if(!Test(!Run->bLabChoice&&!bChangingWorld&&L.Revision==Rev&&!Run->Hint.IsEmpty()&&
        (S.MarkNode==Fog::West||S.MarkNode==Fog::East),TEXT("choose a real surface exit without immediate payout")))return true;
    if(!Test(Run->CheckPassageBlocks(),TEXT("live B1 blockers clear in place, retry after asset fault")))return true;
    // Synthetic wear and mixed order on the real field inventory, not freshly fitted equipment.
    if(!Test(W.Charge>=3&&W.Worn.Rank[FogStore::Vest]>0,TEXT("loaded kit for transit fixture")))return true;
    if(!Test(W.Cargo.Num()>=2&&Run->Protect(W.Cargo[0])&&W.Vault.Num()==1,
        TEXT("one insured piece plus one ordinary item cross together")))return true;
    if(Parcel)
    {
        W.bEcho=W.bRelayRead=true;
        Run->ApplyCargo(W);
        if(!Test(W.Layout.ContainsByPredicate([](const FFogTile& T){return T.Kind==FogStore::Echo;}),
            TEXT("task case occupies one actual bag cell before sealing")))return true;
    }
    if(LastSeconds)
    {
        S.Elapsed=958.25f;S.TrainAt=962.f;S.AirAt=956.f;W.Order=2;
        if(!Test(Run->TimeLeft()==1.75f,TEXT("leave B1 with 1.75 seconds remaining")))return true;
    }
    W.LoadedLayers=5;
    auto& Plate=W.Worn.Details[FogStore::Vest].Front;Plate.Rank=1;Plate.Wear=9;
    W.Condition.Sim.S.Water=Runner()->Vitals->Status.Hydration=78.25f;
    W.Condition.Sim.Wound(FFogBodyState::ArmL,false);
    W.Condition.Project();
    UE_LOG(LogTemp,Display,TEXT("PASSAGE_START layers=%lld wear=%d clock=%.3f water=%.2f"),W.LoadedLayers,
        Plate.Wear,W.Condition.Sim.S.Clock,W.Condition.Sim.S.Water);
    Verify(W);
    const auto Stock=L.Stock;
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnCheck")))
    {
        if(!Test(!S.bRouteMuted,TEXT("explicit surface choice overrides previous cancellation")))return true;
        Hotkey(EKeys::M);Hotkey(EKeys::BackSpace);Hotkey(EKeys::M);
        if(!Test(S.bRouteMuted&&Run->Hint.IsEmpty()&&!Run->NextTurn.IsSet(),TEXT("cancel the new surface choice before sealing")))return true;
    }
    Hotkey(EKeys::F);Hotkey(EKeys::Two);
    if(!Test(bChangingWorld&&V->CrossingReady()&&L.Revision==Rev+1&&L.LastPassage==1&&
        L.Stock==Stock&&L.Returns==0&&!V->SealPassage(W),TEXT("one durable in-transit copy, no premature deposit or second departure")))return true;
    auto* Shadow=NewObject<UFogVoyage>(GetGameInstance());
    Shadow->Load();
    if(!Test(Shadow->Suspended()&&Shadow->Round.Runners.Num()==1&&Shadow->Round.bRouteMuted==S.bRouteMuted&&Shadow->Ledger.Key()==L.Key(),
        TEXT("new ledger reader sees same manifest")))return true;
    auto& Copy=Shadow->Round.Runners[0];
    if(!Test(Shadow->Round.Elapsed==S.Elapsed&&Shadow->Round.Limit==S.Limit&&Copy.Order==W.Order&&
        Shadow->Round.TrainAt==S.TrainAt&&Shadow->Round.AirAt==S.AirAt&&Shadow->Round.Contract==S.Contract&&
        Shadow->Round.Chapter==S.Chapter,TEXT("same expedition clock, passenger receipt and arrivals on readback")))return true;
    if(!Test(Copy.bEcho==W.bEcho&&Copy.bMail==W.bMail&&Copy.bRelayRead==W.bRelayRead&&
        Copy.KgTenths()==W.KgTenths()&&Copy.Fitness.Stamina==Runner()->Vitals->Status.Stamina,
        TEXT("manifest preserves mission goods, mass and stamina before unloading the origin")))return true;
    if(!Test(Copy.Cargo==W.Cargo&&Copy.Worn.Pouches==W.Worn.Pouches&&Copy.Worn.PocketCells==W.Worn.PocketCells&&
        Copy.Vault==W.Vault&&Copy.Layout==W.Layout&&Copy.Spares==W.Spares&&Copy.Worn.Details[FogStore::Vest].Front==Plate&&
        Copy.OtherLayers==W.OtherLayers&&Copy.Charge==W.Charge&&Copy.LoadedLayers==5&&Copy.Link==W.Link&&
        Copy.Condition.Sim.S.Water==78.25&&Copy.Condition.Sim.S.Clock==W.Condition.Sim.S.Clock,
        TEXT("all carried grids, mounted state and medical values read back before travel")))return true;
    UE_LOG(LogTemp,Display,TEXT("PASSAGE_HELD bytes=%d cargo=%d paid=%d rev=%d"),L.Crossing.Num(),W.Cargo.Num(),S.Paid,L.Revision);
    if(Power||Route==TEXT("HallFailB"))
    {
        auto& PendingURL=GEngine->GetWorldContextFromWorldChecked(GetWorld()).TravelURL;
        if(!Test(PendingURL.Contains(TEXT("Maps/CoreLab")),TEXT("deliberate interruption exactly between map request and load")))return true;
        PendingURL.Reset();
        if(Power){EndBench();return true;}
        V->TravelFailed(GetWorld(),ETravelFailure::LoadMapFailure,TEXT("fixture"));
        if(!Test(!bChangingWorld&&!V->CrossingReady()&&S.MapId==Fog::Hall&&Run->AtLabAccess()&&
            L.Stock==Stock&&W.Cargo==Copy.Cargo&&!L.Returns&&!Shadow->AcceptPassage(),
            TEXT("load failure restores original ownership and rejects stale consumer")))return true;
        Hotkey(EKeys::U);Hotkey(EKeys::Four);Hotkey(EKeys::Enter);
        if(!Test(S.MarkNode==Fog::LabAccess,TEXT("retarget the B1 threshold before suspending on the old map")))return true;
        Run->SendHome(true);return true;
    }
    return true;
}
#endif
