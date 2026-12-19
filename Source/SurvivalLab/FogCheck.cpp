#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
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
    const bool Appearance=FParse::Param(FCommandLine::Get(),TEXT("RidgeAppearance"));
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
                if(!Guard(Ch->IsSilver()==(Appearance&&Recovery)&&Ch->BodyAsset&&
                          Ch->BodyAsset->GetFName()==FName(Appearance&&Recovery?TEXT("SK_SilverH"):TEXT("SK_PatrolBase")),
                          TEXT("fresh default or saved local appearance is present at startup")))return;
                ProbeOrigin=Ch->FootPoint();
                Capture(TEXT("fog-00-entry"));Advance(20);
            }
            else if(Stage==20&&Elapsed>.27f)
            {
                if(!Appearance){Press(EKeys::F6);Advance(21);return;}
                Press(EKeys::V);Advance(23);
            }
            else if(Stage==23&&Elapsed>.28f)
            {
                if(!Guard(Page==EFogPage::Depot&&Ch->IsSilver()!=Recovery&&
                           Ch->GetMesh()->GetSkeletalMeshAsset()==Ch->BodyAsset&&Ch->GetMesh()->GetAnimInstance()&&
                           Ch->Partner()->BodyAsset->GetFName()==TEXT("SK_PracticeDummy")&&
                           V->Ledger.Revision==(Recovery?2:0)&&UGameplayStatics::IsGamePaused(this),
                           TEXT("depot switch preserves rig, independent dummy, paused world and ledger")))return;
                Capture(Recovery?TEXT("look-02-restored"):TEXT("look-01-silver"));Advance(24);
            }
            else if(Stage==24&&Elapsed>.28f){Press(EKeys::F6);Advance(21);}
            else if(Stage==21&&Elapsed>.33f)
            {
                if(!Guard(Page==EFogPage::Field&&!bCaptured&&!UGameplayStatics::IsGamePaused(this)&&
                    Ch->Partner()&&FVector::Dist(ProbeOrigin,Ch->FootPoint())<3,TEXT("F6 enters the same base court without travel")))return;
                if(!Guard(Ch->IsSilver()==(Appearance&&!Recovery),TEXT("selected look carries into the practice court")))return;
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
                Press(EKeys::Y);
                if(!Guard(Page==EFogPage::Warehouse&&V->Ledger.Value()==V->SampleCount&&V->Ledger.Credits==V->Expected,
                    TEXT("warehouse never opens a sale or changes the wallet")))return;
                Press(EKeys::B);Press(EKeys::Y);Advance(80);
            }
            else if(Stage==80&&Elapsed>.24f)
            {
                Require(Page==EFogPage::SellConfirm&&V->Ledger.Value()==V->SampleCount,TEXT("bulk sale awaits confirmation without altering stock"));
                Press(EKeys::Escape);Advance(81);
            }
            else if(Stage==81&&Elapsed>.24f)
            {
                Require(Page==EFogPage::Market&&V->Ledger.Credits==V->Expected,TEXT("cancel sale keeps wallet and returns to market"));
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
                Press(EKeys::Tab);Press(EKeys::U);Advance();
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
    // Turn the view while finishing the search. Movement still goes through
    // the normal input map, including braking and stepping out of the gate.
    const FKey HomeKey=Grade?EKeys::W:EKeys::S;
    const FKey AwayKey=Grade?EKeys::S:EKeys::W;
    if(V->Phase==1)
    {
        if(Grade&&Stage==5)SetControlRotation(FRotator(-2,180*FMath::SmoothStep(.02f,.68f,Elapsed),0));
        if(Stage==0&&Elapsed>(Grade?.12f:.65f))
        {
            if(!Guard(S.Caches.Num()==35&&Run->Points.Num()==45&&S.Runners.Num()==5+Grade*2,TEXT("playable map, 35 cases, five exits, grade population")))return;
            Require(S.Active()==S.Runners.Num()&&S.Runners[1].Body->GetClass()==Ch->GetClass()&&S.Runners[1].Body->Pack()->bScanner,TEXT("active rivals use the shared rig and equipment"));
            Require(!Ch->Pack()->bScanner&&!Me.bEquipped&&!Me.bHasPack&&!Ch->Pack()->Occupied()&&!Ch->Pack()->Capacity&&
                !Me.Charge&&!Me.CarrierLeft()&&Me.Module<0&&S.Caches[0].Equipment==Fog::FieldSet,TEXT("unarmed new arrival, equipment in field only"));
            Require(Ch->IsSilver()==Appearance&&Ch->GetMesh()->GetSkeletalMeshAsset()==Ch->BodyAsset&&
                    S.Runners[1].Body->BodyAsset->GetFName()==TEXT("SK_PatrolBase")&&!S.Runners[1].Body->IsSilver(),
                    TEXT("map travel restores player preference, opponents keep the original body"));
            Require(V->Ledger.Expeditions==1&&V->Ledger.Returns==0&&V->Ledger.Revision==1,TEXT("deployment recorded without pre-awarding loot"));
            if(Visitor)Require(S.Visitor==1&&S.Runners[1].Pilot->bExpert,TEXT("rare challenge uses a single seeded visitor"));
            int32 Missing=0;
            for(int I=0;I<=44;++I)if(I!=39&&Run->Path.To(Ch->FootPoint(),Run->Spot(I),I<40,false).IsEmpty())++Missing;
            Require(Missing==0,FString::Printf(TEXT("route hints reach every objective without crossing blocked cells, missing=%d"),Missing));
            Capture(TEXT("fog-02-north"));
            // The higher grades can interrupt a standing search in the open.
            // Use the same sprint, prone and recover inputs offered to players.
            if(Grade)Press(EKeys::CapsLock);
            Inject(EKeys::W,true);Advance();
        }
        else if(Stage==1&&Ch->GetActorLocation().X>=(Grade?-4275:-4240))
        {
            Inject(EKeys::W,false);
            if(Grade)Press(EKeys::CapsLock);
            Advance();
        }
        else if(Stage==2&&Grade&&!bObserved&&Elapsed>.09f&&Ch->GetVelocity().Size2D()<300)
        {
            Press(EKeys::Z);bObserved=true;
        }
        else if(Stage==2&&(Grade?(bObserved&&Ch->Stance==ERidgeStance::Prone&&Run->Near(Me)==0):Elapsed>.48f))
        {
            if(Grade&&!Guard(Ch->Stance==ERidgeStance::Prone,TEXT("lower posture before searching on higher grades")))return;
            if(!Guard(Run->Near(Me)==0,TEXT("walk into range of case 01 from spawn")))return;
            Press(EKeys::F);Advance();
        }
        else if(Stage==3&&Elapsed>Me.ActivityTime*.38f)
        {
            Require(Page==EFogPage::Transfer&&Me.Activity==EFogActivity::Search&&S.Caches[0].Opening>.15&&S.Caches[0].Opening<.95,TEXT("the immediate panel follows search time"));
            Hotkey(EKeys::F);
            Require(Page==EFogPage::Transfer&&Me.Activity==EFogActivity::Search&&S.Caches[0].ClaimedBy==0,TEXT("F does not cancel a search"));
            Press(EKeys::G);Advance();
        }
        else if(Stage==4&&Elapsed>(Grade?.2f:.44f))
        {
            Require(Me.Activity==EFogActivity::None&&!S.Caches[0].bSearched&&S.Caches[0].ClaimedBy<0&&S.Caches[0].Opening<.01f,TEXT("interruption releases the case and closes it"));
            Press(EKeys::F);Advance();
        }
        else if(Stage==5&&Elapsed>(Grade?.735f:.91f)&&Me.Activity!=EFogActivity::Search)
        {
            Require(S.Caches[0].bSearched&&S.Caches[0].Opening==1&&Me.Cargo.Num()==0,TEXT("search finished without auto-collect"));
            Require(!Me.bEquipped&&!Me.bHasPack&&!Ch->Pack()->Occupied(),TEXT("opening does not equip the player"));
            Capture(TEXT("fog-03-open"));Advance();
        }
        else if(Stage==6&&Elapsed>(Grade?.075f:.2f))
        {
            V->SampleCount=S.Caches[0].Contents.Num();
            Hotkey(EKeys::F);
            if(!Guard(Page==EFogPage::Transfer&&!Me.bEquipped&&!Me.bHasPack&&Me.Cargo.IsEmpty()&&
                PackCaseForBench(),TEXT("F collects nothing, equip and select individual pieces")))return;
            Advance();
        }
        else if(Stage==7&&Elapsed>.18f)
        {
            if(!Guard(Me.bHasPack&&Me.bEquipped&&Ch->Pack()->bScanner&&Ch->Pack()->Pieces(ERidgeItem::Scanner)==1&&
                S.Caches[0].Equipment==0&&Me.Charge==30,TEXT("explicit collection equips each found item once")))return;
            if(!Guard(Me.Cargo.Num()==V->SampleCount&&Ch->Pack()->CargoCells>=2&&Ch->Pack()->CargoKg>=.5,TEXT("individual transfers apply size and mass")))return;
            Press(EKeys::F);Advance();
        }
        else if(Stage==8&&Elapsed>.2f)
        {
            Require(Me.Cargo.Num()==V->SampleCount&&S.Caches[0].Contents.IsEmpty(),TEXT("empty case cannot be collected twice"));
            Press(EKeys::Tab);Advance();
        }
        else if(Stage==9&&Elapsed>.2f)
        {
            Require(Page==EFogPage::Inventory&&!bCaptured&&!UGameplayStatics::IsGamePaused(this),TEXT("inventory releases cursor without pausing"));
            V->CheckClock=S.Elapsed;Capture(TEXT("fog-04-bag"));Advance();
        }
        else if(Stage==10&&Elapsed>.3f)
        {
            Require(S.Elapsed>V->CheckClock,TEXT("match ticks while inventory open"));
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
        if(Stage==0&&Elapsed>(Grade?.19f:.51f))
        {
            Require(Me.bHasPack&&Me.bEquipped&&Ch->Pack()->bScanner&&Ch->Pack()->Pieces(ERidgeItem::Scanner)==1,TEXT("held terminal and pack survive transfer, no extra gear"));
            Require(Me.Cargo.Num()==V->SampleCount&&S.Caches[0].Contents.Num()==0&&Ch->Pack()->CargoCells>=2,TEXT("return resumes the cargo, contested cache and pack mass"));
            Require(S.Elapsed-V->CheckClock<1.2f&&FVector::Dist2D(V->Sample,Ch->FootPoint())<2&&S.Visitor==V->Expected,TEXT("position, clock and rare roll retained"));
            Require(V->Ledger.Expeditions==1&&V->Ledger.Revision==1,TEXT("resume does not bill twice"));
            if(Grade)
            {
                Require(Ch->Stance==ERidgeStance::Prone,TEXT("resume restores prone stance"));
                Require(FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw,180.))<1.,TEXT("resume restores orientation to the gate"));
                Press(EKeys::Z);
                Press(EKeys::CapsLock);
            }
            Inject(HomeKey,true);Advance();
        }
        else if(Stage==1&&Ch->GetActorLocation().X<=(Grade?-4880:-4955))
        {
            Inject(HomeKey,false);
            if(Grade)Press(EKeys::CapsLock);
            Advance();
        }
        else if(Stage==2&&Elapsed>.5f)
        {
            Require(Me.Exit==Fog::West&&Me.Waiting>0,TEXT("enter the west gate to start hold"));
            Inject(AwayKey,true);Advance();
        }
        else if(Stage==3&&Ch->GetActorLocation().X>-4790)
        {
            Inject(AwayKey,false);Advance();
        }
        else if(Stage==4&&Elapsed>.36f)
        {
            Require(Me.Waiting==0&&Me.Exit<0,TEXT("leaving the exit cancels its timer"));
            Inject(HomeKey,true);Advance();
        }
        else if(Stage==5&&Ch->GetActorLocation().X<=-4940)
        {
            Inject(HomeKey,false);
            if(Grade)Press(EKeys::Z);
            Advance();
        }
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
            Require(Run->ReportAge()<.2f,TEXT("report starts with the outcome after the ledger is final"));
            Capture(TEXT("fog-08-open"));Advance();
        }
        else if(Stage==8&&Run->ReportAge()>=.62f)
        {
            if(!Guard(Run->ReportAge()<.81f&&UGameplayStatics::IsGamePaused(this),
                TEXT("earning lines reveal in sequence while the finished round is paused")))return;
            Capture(TEXT("fog-08-earnings"));Advance();
        }
        else if(Stage==9&&Run->ReportAge()>1.04f)
        {
            if(!Guard(V->Ledger.Revision==2&&V->Ledger.Returns==1&&Run->Settle()&&V->Ledger.Revision==2,
                TEXT("revealing the report never repeats a credit or receipt")))return;
            Capture(TEXT("fog-08-return"));Advance();
        }
        else if(Stage==10&&Elapsed>.16f){V->Phase=4;Press(EKeys::Enter);Advance();}
        else if(Stage>=8&&Elapsed>3.f){Guard(false,TEXT("report clock stalled while paused"));return;}
    }
    if(Elapsed>10)
    {
        Require(false,FString::Printf(TEXT("field blocked phase=%d stage=%d page=%d at=%s"),V->Phase,Stage,int32(Page),*Ch->FootPoint().ToString()));EndBench();
    }
}

// Exercise actual depot input and level travel. Move to isolated start marks
// between trials, then cross both surfaces using normal movement and collision.
void ARidgeController::BasinBench()
{
    auto* V=Voyage();
    auto* Ch=Runner();
    if(!V||!Ch||bChangingWorld||Stage==9999||Elapsed<.2f)return;
    const auto Verify=[&](bool Ok,const TCHAR* Label)
    {
        Require(Ok,Label);
        if(!Ok)EndBench();
        return Ok;
    };
    auto Press=[&](const FKey& K){BenchTaps.Add(K);};
    auto Frame=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(Name);
    };
    auto& S=V->Round;
    if(Elapsed>15.f)
    {
        Require(false,FString::Printf(TEXT("basin stalled at phase=%d stage=%d pos=%s"),V->Phase,Stage,*Ch->FootPoint().ToString()));
        EndBench();return;
    }
    if(!InFog())
    {
        if(V->Phase==0&&Stage==0&&Elapsed>.5f)
        {
            if(!Verify(Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_"))&&
                V->MapId==0&&!V->bPractice,TEXT("isolated depot defaults to North Ridge")))return;
            Press(EKeys::D);Press(EKeys::G);Advance();return;
        }
        if(V->Phase==0&&Stage==1)
        {
            if(!Verify(V->MapId==1&&V->bPractice,TEXT("select basin and rehearsal through depot keys")))return;
            Frame(TEXT("basin-00-depot"));Advance();return;
        }
        if(V->Phase==0&&Stage==2){V->Phase=1;Press(EKeys::Enter);Advance();return;}
        if(V->Phase==2&&Stage==0&&Elapsed>.42f)
        {
            if(!Verify(Page==EFogPage::Field&&Ch->Partner()&&V->Suspended()&&S.MapId==1,
                TEXT("return to training floor keeps basin round")))return;
            Press(EKeys::F6);Press(EKeys::D);Press(EKeys::Right);Advance();return;
        }
        if(V->Phase==2&&Stage==1)
        {
            if(!Verify(Page==EFogPage::Depot&&V->Suspended()&&V->MapId==1&&V->Level==0&&S.Elapsed==V->CheckClock,
                TEXT("suspended map, clock and difficulty cannot be changed")))return;
            V->Phase=3;Press(EKeys::Enter);Advance();return;
        }
        if(V->Phase==4&&Stage==0&&Elapsed>.45f)
        {
            if(!Verify(Page==EFogPage::Depot&&!V->Suspended()&&V->MapId==1,TEXT("basin return retains selection")))return;
            Press(EKeys::D);Advance();return;
        }
        if(V->Phase==4&&Stage==1)
        {
            Require(V->MapId==0&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
                !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0)&&V->Ledger.Revision==0,
                TEXT("after settlement switch back to ridge with both real save slots untouched"));
            EndBench();
        }
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    auto* Move=Ch->GetCharacterMovement();
    const auto Mark=[&](FVector P)
    {
        Move->StopMovementImmediately();
        Ch->SetActorLocation(P+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator::ZeroRotator);
        Ch->SetActorRotation(FRotator::ZeroRotator);
        Move->SetMovementMode(MOVE_Walking);
    };
    const auto AtHeight=[&](int I,float H)
    {
        const auto* Actor=Run->Water[I].Get();
        return Actor&&FMath::Abs(Actor->GetActorLocation().Z-H)<.08;
    };
    const FVector From(-2304,288,0),To(-1296,288,0);
    auto& Me=Run->Player();
    if(V->Phase==1)
    {
        if(Stage==0&&Elapsed>.54f)
        {
            if(!Verify(GetWorld()->GetMapName().EndsWith(TEXT("TidalBasin"))&&S.bPractice&&S.MapId==1&&
                !S.bIntroduction&&S.Caches.Num()==35&&Run->Points.Num()==45&&S.Active()==5,
                TEXT("basin field, actors and rivals ready")))return;
            Require(Ch->StepSound({1800,160,22},2)==TEXT("plank2")&&Ch->StepSound({1800,162,0},2)==TEXT("sole2")&&
                Ch->StepSound({1800,0,0},1)==TEXT("sole1")&&Ch->StepSound({1800,-1630,22},1)==TEXT("plank1")&&
                Ch->StepSound({-1800,-2780,0},2)==TEXT("plate2")&&Ch->StepSound({-5053,-1008,0},3)==TEXT("gravel3"),
                TEXT("basin contact height, bridge edges, outer gangway, drain cover and scree"));
            int Missing=0;
            for(int I=0;I<=44;++I)if(I!=39&&Run->Path.To(Ch->FootPoint(),Run->Spot(I),I<40,false).IsEmpty())++Missing;
            Require(!Missing,FString::Printf(TEXT("basin routes to 44 objects, missing=%d"),Missing));
            Require(AtHeight(0,16)&&AtHeight(1,.7f),TEXT("west is full and east drained on entry"));
            Require(!Run->CanLeaveHome(Me)&&Run->Open(Fog::East,Me),TEXT("first-run west exemption only applies at North Ridge"));
            const auto Route=Run->Path.To(From,To,false,false);
            Require(Route.Num()>1&&Route.ContainsByPredicate([](const FVector& P){return FMath::Abs(P.Y)<=161;}),
                TEXT("high water sends competitors and hint route to bridge"));
            Frame(TEXT("basin-01-entry"));Advance();return;
        }
        if(Stage==1){Press(EKeys::M);Advance();return;}
        if(Stage==2)
        {
            if(!Verify(Page==EFogPage::District,TEXT("basin map opens with clock paused")))return;
            Frame(TEXT("basin-02-map"));Press(EKeys::M);Advance();return;
        }
        if(Stage==3)
        {
            Inject(EKeys::W,true);Advance(30);return;
        }
        if(Stage==30&&Ch->FootPoint().X>=-4315)
        {
            Inject(EKeys::W,false);Advance(31);return;
        }
        if(Stage==31&&Elapsed>.42f)
        {
            if(!Verify(Run->Near(Me)==0&&Me.Cargo.IsEmpty(),TEXT("reach the first basin case on foot")))return;
            Press(EKeys::F);Advance(32);return;
        }
        if(Stage==32&&Elapsed>.98f&&Me.Activity!=EFogActivity::Search)
        {
            if(!Verify(S.Caches[0].bSearched&&Me.Cargo.IsEmpty(),TEXT("complete search before taking supplies")))return;
            if(!Verify(PackCaseForBench(),TEXT("basin case transfers by individual picks")))return;
            Advance(33);return;
        }
        if(Stage==33)
        {
            if(!Verify(Me.Count(1)>0&&S.Caches[0].Contents.IsEmpty(),TEXT("carry real basin freight to qualify for extraction")))return;
            Mark(From);ProbeOrigin=Ch->FootPoint();
            MaxZ=Move->GetMaxSpeed();Inject(EKeys::W,true);Advance(4);return;
        }
        if(Stage==4&&Ch->FootPoint().X>=-1840)
        {
            Require(Ch->WadeDrag>.43f&&FMath::IsNearlyEqual(Move->GetMaxSpeed()/MaxZ,.56f,.015f)&&
                Ch->GetVelocity().Size2D()<=MaxZ*.58f,TEXT("actual wading movement follows flooded speed limit"));
            auto* West=Run->WaterSkin[0].Get();
            auto* East=Run->WaterSkin[1].Get();
            const auto Wake=West?West->K2_GetVectorParameterValue(TEXT("Wake0")):FLinearColor::Black;
            Require(West&&East&&West!=East&&West->K2_GetVectorParameterValue(TEXT("Canal")).R>.99f&&
                East->K2_GetVectorParameterValue(TEXT("Canal")).R<.01f&&
                Wake.R>=-2060&&Wake.R<=-1540&&FMath::Abs(Wake.G-288)<55&&Wake.B>0&&Wake.B<=S.Elapsed,
                TEXT("fresh planted foot disturbs only the occupied high channel"));
            Frame(TEXT("basin-03-water"));
            Inject(EKeys::W,false);Advance();return;
        }
        if(Stage==5)
        {
            if(!Verify(Ch->WadeDrag>.43f&&Move->IsMovingOnGround(),TEXT("standing in channel stays grounded")))return;
            Press(EKeys::P);Advance();return;
        }
        if(Stage==6)
        {
            // Measure the suspension boundary after the input tick, not while
            // F6 is still waiting behind several live simulation frames.
            if(!Verify(Page==EFogPage::Pause&&UGameplayStatics::IsGamePaused(this),
                TEXT("pause clock before comparing exact suspension state")))return;
            V->CheckClock=S.Elapsed;V->Sample=Ch->FootPoint();V->Expected=S.Seed;V->SampleCount=S.Visitor;
            V->Phase=2;Press(EKeys::F6);Advance();return;
        }
    }
    if(V->Phase!=3)return;
    if(Stage==0&&Elapsed>.5f)
    {
        if(!Verify(S.MapId==1&&Me.Count(1)>0&&S.Caches[0].Contents.IsEmpty()&&S.Seed==V->Expected&&S.Visitor==V->SampleCount&&S.Elapsed>=V->CheckClock&&
            S.Elapsed-V->CheckClock<1.2f&&FVector::Dist2D(V->Sample,Ch->FootPoint())<3&&Ch->WadeDrag>.43f&&
            AtHeight(0,16)&&AtHeight(1,.7f),TEXT("resume restores wet surface, position, time, rivals and seed")))return;
        Mark(FVector(-2304,0,0));Inject(EKeys::W,true);Advance();return;
    }
    if(Stage==1&&Ch->FootPoint().X>=-1870)
    {
        Require(Ch->FootPoint().Z>=20&&Ch->FootPoint().Z<25&&Ch->WadeDrag==0&&Ch->GetVelocity().Size2D()>240,
            TEXT("raised walkway crosses live water at normal pace"));
        if(auto* West=Run->WaterSkin[0].Get())
            Require(West->K2_GetVectorParameterValue(TEXT("Wake0")).B<0,
                TEXT("no stale splash after reopening or on dry bridge"));
        Frame(TEXT("basin-04-bridge"));Inject(EKeys::W,false);Advance();return;
    }
    if(Stage==2)
    {
        S.Elapsed=35.f;Run->TickTide();
        Require(AtHeight(0,8.35f)&&AtHeight(1,8.35f),TEXT("equal depth halfway through pump swap"));
        S.Elapsed=50;Run->TickTide();
        Require(AtHeight(0,.7f)&&AtHeight(1,16)&&Run->Path.To(From,To,false,false).Num()==1,
            TEXT("drained west permits direct route after reversal"));
        Mark(FVector(1800,780,0));Advance();return;
    }
    if(Stage==3)
    {
        if(!Verify(Ch->WadeDrag>.43f,TEXT("east now slows player")))return;
        Frame(TEXT("basin-05-east"));Advance(34);return;
    }
    if(Stage==34)
    {
        auto* Rival=S.Runners[1].Body.Get();
        if(!Verify(Rival!=nullptr,TEXT("autonomous contestant still active")))return;
        auto* Motion=Rival->GetCharacterMovement();
        const auto Saved=Rival->GetActorTransform();
        const auto Mode=Motion->MovementMode;
        const auto Speed=Motion->Velocity;
        Rival->SetActorLocation(FVector(1800,-740,92),false,nullptr,ETeleportType::TeleportPhysics);
        Motion->SetMovementMode(MOVE_Walking);
        Run->TickTide();
        Require(Rival->WadeDrag>.43f&&FMath::IsNearlyEqual(Ch->WadeDrag,Rival->WadeDrag),
            TEXT("AI on identical terrain receives same drag"));
        Rival->SetActorTransform(Saved,false,nullptr,ETeleportType::TeleportPhysics);
        Motion->SetMovementMode(Mode);Motion->Velocity=Speed;
        Mark(Run->Spot(Fog::East)+FVector(-25,0,0));Advance(4);return;
    }
    if(Stage==4&&Elapsed>.63f)
    {
        if(!Verify(Ch->WadeDrag==0&&Me.Exit==Fog::East&&Me.Waiting>0&&!S.bEnded,TEXT("dry exit starts normal hold")))return;
        Advance();return;
    }
    if(Stage==5&&S.bEnded)
    {
        if(!Verify(S.bSaved&&Me.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==Fog::East&&Page==EFogPage::Resolve&&
            S.AILoot>0,TEXT("timed basin exit and autonomous looting completed")))return;
        Frame(TEXT("basin-06-return"));Advance();return;
    }
    if(Stage==6){V->Phase=4;Press(EKeys::Enter);Advance();}
}
#endif
