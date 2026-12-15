#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::FogBench()
{
    auto* V=Voyage();
    auto* Run=Fog();
    auto* Ch=Runner();
    if(bChangingWorld||!V||!Ch||Stage==9999)return;
    const bool Recovery=FParse::Param(FCommandLine::Get(),TEXT("RidgeRecover"));
    const bool Gates=FParse::Param(FCommandLine::Get(),TEXT("RidgeGates"));
    const bool Contest=FParse::Param(FCommandLine::Get(),TEXT("RidgeContest"));
    const bool Visitor=FParse::Param(FCommandLine::Get(),TEXT("RidgeVisitor"));
    int32 Grade=0;FParse::Value(FCommandLine::Get(),TEXT("RidgeGrade="),Grade);
    Grade=FMath::Clamp(Grade,0,2);
    auto Capture=[&](const TCHAR* Frame)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(Frame);
    };
    auto Press=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto Guard=[&](bool Condition,const TCHAR* Title)
    {
        Require(Condition,Title);
        if(!Condition)EndBench();
        return Condition;
    };
    auto& S=V->Round;
    if(!InFog())
    {
        if(V->Phase==0)
        {
            if(Stage==0&&Elapsed>.7f)
            {
                if(!Guard(GetWorld()->GetMapName().EndsWith(TEXT("Fogline"))&&Page==EFogPage::Depot&&
                    !bCaptured&&UGameplayStatics::IsGamePaused(this),TEXT("default map opens directly on Fogline expedition base")))return;
                bool Desk=false;
                for(TActorIterator<ARidgeStation> It(GetWorld());It;++It)Desk|=It->Kind==ERidgeStation::Depot;
                if(!Guard(Desk&&Ch->Partner()&&Ch->Partner()->bMannequin,TEXT("base contains desk and separate medical dummy")))return;
                ProbeOrigin=Ch->FootPoint();
                Capture(TEXT("fog-00-entry"));Advance(20);
            }
            else if(Stage==20&&Elapsed>.27f){Press(EKeys::F6);Advance(21);}
            else if(Stage==21&&Elapsed>.33f)
            {
                if(!Guard(Page==EFogPage::Field&&!bCaptured&&!UGameplayStatics::IsGamePaused(this)&&
                    Ch->Partner()&&FVector::Dist(ProbeOrigin,Ch->FootPoint())<3,TEXT("F6 enters the same base court without travel")))return;
                Capture(TEXT("fog-00-court"));Advance(22);
            }
            else if(Stage==22&&Elapsed>.27f){Press(EKeys::F6);Advance(1);}
            else if(Stage==1&&Elapsed>.26f)
            {
                if(!Guard(Page==EFogPage::Depot&&!bCaptured&&UGameplayStatics::IsGamePaused(this),TEXT("F6 from training opens depot with focus released")))return;
                if(Recovery)
                {
                    Require(V->Slot>=0&&V->Ledger.Expeditions==1&&V->Ledger.Returns==1&&V->Ledger.Revision==2,TEXT("independent process reopens one settled mission"));
                    Require(V->Ledger.Stock[1]>=1&&V->Ledger.Stock[3]>=1&&V->Ledger.Quantity()>=2,TEXT("reopened inventory contains the collected pieces"));
                    Require(V->Ledger.Credits==1980+Grade*200,TEXT("reopened balance exactly matches map award"));
                    const int32 Before=V->Ledger.Value(),Credits=V->Ledger.Credits;
                    Press(EKeys::Tab);V->SampleCount=Before;V->Expected=Credits;Advance(8);return;
                }
                if(!Contest&&!Gates&&!Guard(!V->bWriteBlocked&&V->Slot<0&&V->Ledger.Revision==0,TEXT("unique proof save starts clean")))return;
                for(int I=0;I<Grade;++I)Press(EKeys::Right);
                if(V->bPractice!=(Contest||Gates))Press(EKeys::G);
                Advance();
            }
            else if(Stage==2&&Elapsed>.26f)
            {
                if(Grade==2&&V->Level==1){Press(EKeys::Right);Elapsed=0;return;}
                if(!Guard(V->Level==Grade&&(Contest||Gates||!V->bPractice),TEXT("grade and mission type selected through menu")))return;
                if(!Contest&&!Gates)Capture(TEXT("fog-01-depot"));
                Advance();
            }
            else if(Stage==3&&Elapsed>.25f){V->Phase=1;Press(EKeys::Enter);Advance();}
            else if(Stage==8&&Elapsed>.21f)
            {
                if(!Guard(Page==EFogPage::Warehouse,TEXT("reopened warehouse")))return;
                Press(EKeys::Y);Advance(80);
            }
            else if(Stage==80&&Elapsed>.24f)
            {
                Require(Page==EFogPage::SellConfirm&&V->Ledger.Value()==V->SampleCount,TEXT("bulk sale awaits confirmation without altering stock"));
                Press(EKeys::Escape);Advance(81);
            }
            else if(Stage==81&&Elapsed>.24f)
            {
                Require(Page==EFogPage::Warehouse&&V->Ledger.Credits==V->Expected,TEXT("cancel sale keeps wallet"));
                Press(EKeys::Y);Advance(82);
            }
            else if(Stage==82&&Elapsed>.24f){Press(EKeys::Enter);Advance(9);}
            else if(Stage==9&&Elapsed>.23f)
            {
                Require(V->Ledger.Value()==0&&V->Ledger.Credits==V->Expected+V->SampleCount,TEXT("sell inventory once"));
                Press(EKeys::Y);Advance();
            }
            else if(Stage==10&&Elapsed>.2f)
            {
                Require(V->Ledger.Revision==3&&V->Ledger.Credits==V->Expected+V->SampleCount,TEXT("repeat sale cannot duplicate credits"));
                Press(EKeys::U);Advance();
            }
            else if(Stage==11&&Elapsed>.2f)
            {
                Require(V->Ledger.Tier==1&&V->Ledger.Revision==4,TEXT("upgrade charged once"));
                V->bLoaded=false;V->Load();
                Require(V->Ledger.Credits==V->Expected+V->SampleCount-1600&&V->Ledger.Tier==1,TEXT("upgrade persisted to disk"));
                EndBench();
            }
        }
        else if(V->Phase==2)
        {
            if(Stage==0&&Elapsed>.6f)
            {
                Require(V->Suspended()&&Page==EFogPage::Field&&!bCaptured,TEXT("suspension returns to unlocked training mode"));
                Require(!Ch->Pack()->CargoCells&&!Ch->Pack()->bScanner,TEXT("training inventory and match are independent"));
                Require(S.Elapsed==V->CheckClock,TEXT("suspended clock does not advance"));
                Press(EKeys::F6);Advance();
            }
            else if(Stage==1&&Elapsed>.25f)
            {
                if(!Guard(Page==EFogPage::Depot&&V->Suspended(),TEXT("depot offers resume")))return;
                V->Phase=3;Press(EKeys::Enter);Advance();
            }
        }
        else if(V->Phase==4&&Elapsed>.6f)
        {
            if(Stage==0)
            {
                if(!Guard(Page==EFogPage::Depot&&!V->Suspended()&&V->Ledger.Revision==2,TEXT("return to depot after settlement")))return;
                Press(EKeys::Tab);Advance();
            }
            else if(Stage==1)
            {
                if(!Guard(Page==EFogPage::Warehouse&&V->Ledger.Quantity()==V->SampleCount,TEXT("depot inventory mirrors collected cargo")))return;
                Capture(TEXT("fog-09-stock"));Advance();
            }
        }
        if(V->Phase==4&&Stage==2&&Elapsed>.32f)EndBench();
        if(Elapsed>6){Require(false,FString::Printf(TEXT("depot stalled phase=%d stage=%d page=%d"),V->Phase,Stage,int32(Page)));EndBench();}
        return;
    }
    if(!Run||!Run->bReady)
    {
        if(Elapsed>6){Require(false,TEXT("Fogline actor did not initialise"));EndBench();}return;
    }
    if(Contest){ContestBench();return;}
    if(Gates){GateBench();return;}
    auto& Me=Run->Player();
    if(V->Phase==1)
    {
        if(Stage==0&&Elapsed>.65f)
        {
            if(!Guard(S.Caches.Num()==35&&Run->Points.Num()==45&&S.Runners.Num()==5+Grade*2,TEXT("playable map, 35 cases, five exits, grade population")))return;
            Require(S.Active()==S.Runners.Num()&&S.Runners[1].Body->GetClass()==Ch->GetClass()&&Ch->Pack()->bScanner,TEXT("every active rival uses shared player class and equipment"));
            Require(V->Ledger.Expeditions==1&&V->Ledger.Returns==0&&V->Ledger.Revision==1,TEXT("deployment recorded without pre-awarding loot"));
            if(Visitor)Require(S.Visitor==1&&S.Runners[1].Pilot->bExpert,TEXT("rare challenge uses a single seeded visitor"));
            int32 Missing=0;
            for(int I=0;I<=44;++I)if(I!=39&&Run->Path.To(Ch->FootPoint(),Run->Spot(I),I<40,false).IsEmpty())++Missing;
            Require(Missing==0,FString::Printf(TEXT("route hints reach every objective without crossing blocked cells, missing=%d"),Missing));
            Capture(TEXT("fog-02-north"));Inject(EKeys::W,true);Advance();
        }
        else if(Stage==1&&Ch->GetActorLocation().X>=-4240)
        {
            Inject(EKeys::W,false);Advance();
        }
        else if(Stage==2&&Elapsed>.48f)
        {
            if(!Guard(Run->Near(Me)==0,TEXT("walk into range of case 01 from spawn")))return;
            Press(EKeys::F);Advance();
        }
        else if(Stage==3&&Elapsed>.33f)
        {
            Require(Me.Activity==EFogActivity::Search&&S.Caches[0].Opening>.15&&S.Caches[0].Opening<.95,TEXT("lid follows search time"));
            Press(EKeys::F);Advance();
        }
        else if(Stage==4&&Elapsed>.44f)
        {
            Require(Me.Activity==EFogActivity::None&&!S.Caches[0].bSearched&&S.Caches[0].ClaimedBy<0&&S.Caches[0].Opening<.01f,TEXT("interruption releases the case and closes it"));
            Press(EKeys::F);Advance();
        }
        else if(Stage==5&&Elapsed>.91f)
        {
            Require(S.Caches[0].bSearched&&S.Caches[0].Opening==1&&Me.Cargo.Num()==0,TEXT("search finished without auto-collect"));
            Capture(TEXT("fog-03-open"));Advance();
        }
        else if(Stage==6&&Elapsed>.2f)
        {
            V->SampleCount=S.Caches[0].Contents.Num();
            Press(EKeys::F);Advance();
        }
        else if(Stage==7&&Elapsed>.18f)
        {
            if(!Guard(Me.Cargo.Num()==V->SampleCount&&Ch->Pack()->CargoCells>=2&&Ch->Pack()->CargoKg>=.5,TEXT("second interaction collects and applies size and mass")))return;
            Press(EKeys::F);Advance();
        }
        else if(Stage==8&&Elapsed>.2f)
        {
            Require(Me.Cargo.Num()==V->SampleCount&&S.Caches[0].Contents.IsEmpty(),TEXT("empty case cannot be collected twice"));
            Press(EKeys::Tab);Advance();
        }
        else if(Stage==9&&Elapsed>.2f)
        {
            Require(Page==EFogPage::Inventory&&!bCaptured,TEXT("inventory pauses the match"));
            V->CheckClock=S.Elapsed;Capture(TEXT("fog-04-bag"));Advance();
        }
        else if(Stage==10&&Elapsed>.3f)
        {
            Require(S.Elapsed==V->CheckClock,TEXT("no match ticks while inventory open"));
            Press(EKeys::M);Advance();
        }
        else if(Stage==11&&Elapsed>.22f)
        {
            Require(Page==EFogPage::District&&Run->Objective()==Fog::West&&!Run->Hint.IsEmpty(),TEXT("automatic exit tracking and M map"));
            Capture(TEXT("fog-05-map"));Advance();
        }
        else if(Stage==12&&Elapsed>.27f){Press(EKeys::P);Advance();}
        else if(Stage==13&&Elapsed>.23f)
        {
            V->CheckClock=S.Elapsed;V->Sample=Ch->FootPoint();V->Expected=S.Visitor;
            V->Phase=2;Hotkey(EKeys::F6);
        }
    }
    else if(V->Phase==3)
    {
        if(Stage==0&&Elapsed>.51f)
        {
            Require(Me.Cargo.Num()==V->SampleCount&&S.Caches[0].Contents.Num()==0&&Ch->Pack()->CargoCells>=2,TEXT("return resumes the cargo, contested cache and pack mass"));
            Require(S.Elapsed-V->CheckClock<1.2f&&FVector::Dist2D(V->Sample,Ch->FootPoint())<2&&S.Visitor==V->Expected,TEXT("position, clock and rare roll retained"));
            Require(V->Ledger.Expeditions==1&&V->Ledger.Revision==1,TEXT("resume does not bill twice"));
            Inject(EKeys::S,true);Advance();
        }
        else if(Stage==1&&Ch->GetActorLocation().X<=-4955)
        {
            Inject(EKeys::S,false);Advance();
        }
        else if(Stage==2&&Elapsed>.5f)
        {
            Require(Me.Exit==Fog::West&&Me.Waiting>0,TEXT("enter the west gate to start hold"));
            Inject(EKeys::W,true);Advance();
        }
        else if(Stage==3&&Ch->GetActorLocation().X>-4790)
        {
            Inject(EKeys::W,false);Advance();
        }
        else if(Stage==4&&Elapsed>.36f)
        {
            Require(Me.Waiting==0&&Me.Exit<0,TEXT("leaving the exit cancels its timer"));
            Inject(EKeys::S,true);Advance();
        }
        else if(Stage==5&&Ch->GetActorLocation().X<=-4940){Inject(EKeys::S,false);Advance();}
        else if(Stage==6&&Elapsed>4)
        {
            Require(Me.Waiting>3.9f&&Me.Waiting<7.f&&!S.bEnded,TEXT("hold must continue until seven seconds"));
            Capture(TEXT("fog-07-gate"));Advance();
        }
        else if(Stage==7&&S.bEnded)
        {
            if(!Guard(Me.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==Fog::West&&S.bSaved&&Page==EFogPage::Resolve,TEXT("live west exit succeeds and reads back saved balance")))return;
            Require(V->Ledger.Returns==1&&V->Ledger.Revision==2&&V->Ledger.Quantity()==V->SampleCount,TEXT("one copy of every piece in warehouse"));
            const auto Key=V->Ledger.Key();
            Run->EndRound(EFogOutcome::Lost);
            Require(Run->Settle()&&V->Ledger.Key()==Key,TEXT("duplicate resolution cannot pay twice"));
            Require(S.AILoot>0,TEXT("autonomous competitors took other cases while the player moved"));
            Capture(TEXT("fog-08-return"));Advance();
        }
        else if(Stage==8&&Elapsed>.33f){V->Phase=4;Press(EKeys::Enter);Advance();}
    }
    if(Elapsed>10)
    {
        Require(false,FString::Printf(TEXT("field blocked phase=%d stage=%d page=%d at=%s"),V->Phase,Stage,int32(Page),*Ch->FootPoint().ToString()));EndBench();
    }
}
#endif
