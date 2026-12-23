#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "FogCabin.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::StreetTest()
{
    auto* V=Voyage();
    if(bChangingWorld||bStartDepot||Elapsed<.1f)return;
    if(!bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_")))
    {Require(false,TEXT("street tests require their own cabin"));EndBench();return;}
    FString Option;
    FParse::Value(FCommandLine::Get(),TEXT("Street="),Option);
    const bool East=Option.EndsWith(TEXT("B"));
    const int Gate=East?Fog::East:Fog::West;
    const auto& L=V->Ledger;
    auto& Phase=V->Phase;
    auto Proof=[&](bool OK,const TCHAR* Label)
    {
        Require(OK,Label);
        if(OK)return true;
        UE_LOG(LogTemp,Error,TEXT("STREET_ERROR %s phase=%d step=%d page=%d xyz=%s reason=%s %s"), Label,Phase,Stage,int(Page),
            *GetPawn()->GetActorLocation().ToCompactString(),*V->Report,*DepartureReason);
        EndBench();return false;
    };
    auto Frame=[&](const TCHAR* Key)
    {
        if(bObserved||FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))return false;
        TakeFrame(Key);bObserved=true;return true;
    };
    auto Home=[&]()
    {
        if(Elapsed<.6f)return;
        Proof(L.Returns==1&&L.Expeditions==1&&L.Placed()&&!L.Wearing.Gear.IsEmpty()&&L.Total()>0,
            TEXT("one settled street run with recovered kit, balanced storage and no duplicate"));
        EndBench();
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"))){Home();return;}
    if(!InFog())
    {
        if(Elapsed<.5f)return;
        if(Phase==3){Home();return;}
        if(Phase==1)
        {
            if(!Proof(V->Suspended()&&V->Round.MapId==Fog::Tiger&&!L.Returns&&V->Round.Runners[0].Cargo.Num()==V->SampleCount,
                TEXT("cabin holds the unfinished street and its exact carried items")))return;
            Phase=2;ViewPage(EFogPage::Depot);Hotkey(EKeys::Enter);
            Proof(bChangingWorld,TEXT("resume same street from cabin"));return;
        }
        if(Stage==0)
        {
            auto Seed=L;Seed.Cabin.Issued=Seed.Expeditions;
            if(!Proof(!L.Expeditions&&V->Commit(Seed),TEXT("fresh isolated ledger with departure allowance")))return;
            V->Kit=0;V->Contract=-1;V->Module=-1;V->Level=0;V->MapId=0;V->bPractice=false;
            V->Shift=EFogShift::Live;V->CycleShift();if(!East)V->CycleShift();
            ViewPage(EFogPage::Depot);Hotkey(EKeys::PageDown);
            if(!Proof(V->MapId==Fog::Tiger&&Page==EFogPage::Depot,TEXT("PgDn selects Tiger Mouth from depot")))return;
            Hotkey(EKeys::D);
            if(!Proof(V->MapId==0,TEXT("D returns to the original trial maps")))return;
            Hotkey(EKeys::PageDown);Advance();return;
        }
        if(Frame(TEXT("street-01-plan")))return;
        Phase=1;Hotkey(EKeys::Enter);Proof(bChangingWorld,TEXT("departure through ordinary confirm"));return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty())return;
    auto& S=Run->R();
    auto& W=Run->Player();
    const FVector Here=Runner()->FootPoint();
    // A route-only fixture isolates geometry, packaging and receipts from a firefight.
    // TigerA and TigerB keep full, live opponents, including their normal attacks.
    if(Option==TEXT("TigerRouteB"))
        for(auto& Rival:S.Runners)if(Rival.Id>0)Rival.NextSignal=S.Limit;
    if(S.bEnded)
    {
        if(!Proof(S.bSaved&&S.bReceiptValid&&S.ExitUsed==Gate&&L.Returns==1&&W.Outcome==EFogOutcome::Evacuated&&
            S.Trip>(East?129:18),TEXT("walked to chosen gate and took recovered supplies back exactly once")))return;
        if(Frame(TEXT("street-06-receipt")))return;
        UE_LOG(LogTemp,Display,TEXT("STREET_SETTLED %s gate=%d walked=%.1f cargo=%d returns=%d"),*Option,Gate,S.Trip,V->SampleCount,L.Returns);
        Phase=3;Run->SendHome(false);return;
    }
    if(Stage==0)
    {
        if(Elapsed<.55f)return;
        if(Phase==2)
        {
            if(!Proof(S.City()&&S.MapId==Fog::Tiger&&S.Cache(0)->bSearched&&S.Cache(0)->Contents.IsEmpty()&&
                W.Cargo.Num()==V->SampleCount&&S.MarkNode==Gate,TEXT("resume preserves empty chest, pack and pin")))return;
            Advance(7);return;
        }
        if(Frame(TEXT("street-02-entry")))return;
        if(!Proof(S.MapId==Fog::Tiger&&S.City()&&!S.bPractice&&Run->Points.Num()==37&&S.Caches.Num()==35&&
            Run->YardLamps.Num()==18&&S.Limit==870&&S.Contract<0&&S.Line.bGone&&!S.Line.bScheduled&&S.Runners.Num()>1,
            TEXT("fixed 35 outdoor cases, two gates, timed free raid with rivals, no trial schedule")))return;
        for(int I=0;I<Fog::Relay;++I)
        {
            auto* Bin=Run->Node(I);auto* Cache=S.Cache(I);
            if(!Proof(Bin&&Cache&&Bin->FindCaseWall(*Cache),TEXT("one paired physical case wall")))return;
            const auto Way=Run->Path.To(Here,Run->Spot(I),true,false);
            if(Way.IsEmpty())UE_LOG(LogTemp,Error,TEXT("STREET_UNREACHABLE %d at %s"),I,*Run->Spot(I).ToString());
            if(!Proof(!Way.IsEmpty()&&FVector::Dist2D(Way.Last(),Run->Spot(I))<=145,TEXT("walkable supply path from spawn")))return;
        }
        if(!Proof(!Run->Path.To(Here,Run->Spot(Fog::West),false,false).IsEmpty()&&
            !Run->Path.To(Here,Run->Spot(Fog::East),false,false).IsEmpty()&&
            Run->Path.To(Here,FVector(2200,-1240,0),false,true).IsEmpty()&&
            Run->GateTime(Fog::West)==7&&Run->GateTime(Fog::East)==4&&
            !Run->Open(Fog::Train,W)&&!Run->Open(Fog::Air,W),TEXT("perimeter remains connected while bonded stock is sealed")))return;
        UE_LOG(LogTemp,Display,TEXT("STREET_ROUTES %s cases=35 gates=2 walls=%d actors=%d"),*Option,Run->Path.Blocks.Num(),S.Runners.Num());
        SetControlRotation(FRotator::ZeroRotator);Inject(EKeys::W,true);Advance();return;
    }
    if(Stage==1)
    {
        if(Here.X< -4455&&Elapsed<1.8f)return;
        Inject(EKeys::W,false);Advance();return;
    }
    if(Stage==2&&Elapsed>.5f)
    {
        if(!Proof(Run->Near(W)==0,TEXT("walk from landing to first case through visible space")))return;
        Hotkey(EKeys::F);Advance();return;
    }
    if(Stage==3&&Elapsed>.25f)
    {
        if(!Proof(Page==EFogPage::Transfer&&W.Activity==EFogActivity::Search,TEXT("ordinary F starts gradual street search")))return;
        Advance();return;
    }
    if(Stage==4&&(S.Cache(0)->bSearched||Elapsed>11))
    {
        if(Frame(TEXT("street-03-case")))return;
        V->SampleCount=S.Cache(0)->Contents.Num();
        if(!Proof(V->SampleCount>0&&PackCaseForBench()&&W.bHasPack&&W.Cargo.Num()==V->SampleCount,TEXT("each selected street item goes into bag")))return;
        Hotkey(EKeys::M);Hotkey(East?EKeys::Two:EKeys::One);Advance();return;
    }
    if(Stage==5&&Elapsed>.45f)
    {
        if(!Proof(Page==EFogPage::District&&S.MarkNode==Gate&&!Run->Hint.IsEmpty(),TEXT("map response and an obstacle-aware route to selected gate")))return;
        if(Frame(TEXT("street-04-map")))return;
        Hotkey(EKeys::M);Advance();return;
    }
    if(Stage==6&&Elapsed>.32f)
    {
        if(!East){Run->SendHome(true);return;}
        Advance();return;
    }
    if(Stage==7)
    {
        // Crossing the open freight straight is optional. A longer north arc uses the bonded wall as cover.
        if(Option==TEXT("TigerB"))
        {
            StreetSteps.Reset();
            for(FVector Stop:{FVector(-3880,-2370,0),FVector(8490,-2330,0),FVector(9700,-2400,0),
                FVector(9760,70,0),FVector(9700,1750,0),Run->Spot(Gate)})
            {
                auto Leg=Run->Path.To(StreetSteps.IsEmpty()?Here:StreetSteps.Last(),Stop,false,false);
                if(!Proof(!Leg.IsEmpty(),TEXT("north loop open on foot")))return;
                StreetSteps.Append(Leg);
            }
        }
        else StreetSteps=Run->Path.To(Here,Run->Spot(Gate),false,false);
        if(!Proof(!StreetSteps.IsEmpty(),TEXT("continuation still has an exit route")))return;
        if(East){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
        Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed>85){Proof(false,TEXT("exit approach blocked"));return;}
        if(East&&Here.X>4900&&Frame(TEXT("street-04b-yard")))return;
        while(!StreetSteps.IsEmpty()&&FVector::Dist2D(Here,StreetSteps[0])<45)StreetSteps.RemoveAt(0);
        if(W.Exit==Gate||StreetSteps.IsEmpty())
        {
            if(bSprintLock){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
            Forward=Side=0;Advance();return;
        }
        auto Turn=(StreetSteps[0]-Here).Rotation();Turn.Pitch=0;SetControlRotation(Turn);
        Forward=1;Side=0;return;
    }
    if(Stage==9&&Elapsed>1)
    {
        if(!Proof(W.Exit==Gate&&W.Waiting>0,TEXT("countdown begins on foot with retrieved items")))return;
        if(Frame(TEXT("street-05-exit")))return;
        Advance();return;
    }
    if(Stage==10&&Elapsed>10)Proof(false,TEXT("gate did not settle"));
}
#endif
