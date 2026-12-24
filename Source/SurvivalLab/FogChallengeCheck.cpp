#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
bool ARidgeController::GetBenchKit()
{
    // This fixture only shortens travel. Use the actual closed crate, search
    // timer and equipment transfer. Do not alter stock, slots, fees or clock.
    auto* Run=Fog();
    auto* Ch=Runner();
    if(!Run||!Ch||!Run->bReady)return false;
    auto& Me=Run->Player();
    if(Me.bEquipped&&Me.bHasPack)return true;
    auto* Cache=Run->R().Cache(0);
    auto Move=[&](FVector At)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    };
    if(!AfterPickup.IsSet())
    {
        const bool Ready=Cache&&!Cache->bSearched&&Cache->Equipment==Fog::FieldSet&&
            !Me.bHasPack&&!Me.bEquipped&&Ch->Pack()->Occupied()==0&&Ch->Pack()->Capacity==0;
        Require(Ready,TEXT("assisted scenario begins empty at a stocked, closed crate"));
        if(!Ready){EndBench();return false;}
        AfterPickup=Ch->GetActorLocation();
        Move(Run->Spot(0)+FVector(-124,0,92));
        Hotkey(EKeys::F);
        if(Me.Activity!=EFogActivity::Search){Require(false,TEXT("entry search did not start"));EndBench();}
        return false;
    }
    if(Me.Activity==EFogActivity::Search)return false;
    const bool OK=Cache&&Cache->bSearched&&Run->EquipFound(0,Fog::FieldSet)&&
        Me.bHasPack&&Me.bEquipped&&Ch->Pack()->bScanner&&!Cache->Equipment;
    if(Page==EFogPage::Transfer)Hotkey(EKeys::G);
    Move(AfterPickup.GetValue());
    AfterPickup.Reset();
    Require(OK,TEXT("field equipment recovered from a completed search"));
    if(!OK)EndBench();
    return false;
}

void ARidgeController::GateBench()
{
    auto* Run=Fog();
    auto& S=Run->R();auto& Me=Run->Player();auto* Ch=Runner();
    auto Move=[&](FVector P)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(P+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto At=[&](int32 I)
    {
        Move(Run->Spot(I)+FVector(I<Fog::West?-123:0,0,0));
        Require(Run->Near(Me)==I,FString::Printf(TEXT("approachable point %d"),I));
    };
    auto& L=Voyage()->Ledger;
    // Isolate the gate timeline from all competitors, including later arrivals.
    if(Stage||Elapsed>.43f)for(int I=1;I<S.Runners.Num();++I)
    {
        auto& Rival=S.Runners[I];
        if(!Rival.IsActive())continue;
        if(Rival.Pilot.IsValid())Rival.Pilot->StopRace();
        if(Rival.Body.IsValid())Rival.Body->SetActorEnableCollision(false);
        Rival.Outcome=EFogOutcome::Lost;
    }
    if(Stage==0&&Elapsed>.43f)
    {
        if(!GetBenchKit())return;
        Require(S.bPractice&&L.Revision==0,TEXT("test environment isolated from live storage"));
        Require(Run->Open(40,Me)&&Run->Open(41,Me)&&!Run->Open(42,Me)&&!Run->Open(43,Me)&&!Run->Open(44,Me),TEXT("exact gate defaults"));
        Require(Run->GateTime(40)==7&&Run->GateTime(41)==7&&Run->GateTime(42)==4&&Run->GateTime(43)==4&&Run->GateTime(44)==3,TEXT("distinct dwell requirements"));
        At(37);Hotkey(EKeys::F);
        Require(Me.Order==0&&S.TrainAt<0,TEXT("B cannot precede A"));
        At(38);Hotkey(EKeys::F);Advance();
    }
    else if(Stage==1&&Elapsed>1.f)
    {
        Require(S.Decode>.8f&&S.Decode<1.2f,TEXT("decoder started once near echo station"));
        MaxZ=S.Decode;At(35);Hotkey(EKeys::F);
        Require(Run->Open(42,Me),TEXT("relay unlocks gate 03"));
        Advance();
    }
    else if(Stage==2&&Elapsed>1.f)
    {
        Require(S.Decode==MaxZ,TEXT("leaving radius suspends decoding"));
        At(36);Hotkey(EKeys::F);
        Require(Me.Order==1,TEXT("A registers once"));
        At(37);Hotkey(EKeys::F);const float First=S.TrainAt;Hotkey(EKeys::F);
        Require(Me.Order==2&&S.TrainAt==First&&FMath::IsNearlyEqual(S.TrainAt,S.Elapsed+24)&&!Run->Open(43,Me),TEXT("train request does not reset or open immediately"));
        At(38);Advance();
    }
    else if(Stage==3&&Elapsed>11.5f)
    {
        Require(S.Decode==12.f,TEXT("decoder resumes to a full twelve seconds"));
        const int32 Cells=Ch->Pack()->Occupied();
        Ch->Pack()->Capacity=Cells;Hotkey(EKeys::F);
        Require(!Me.bEcho&&S.EchoBy<0,TEXT("full bag leaves echo available"));
        Ch->Pack()->Capacity=20;Hotkey(EKeys::F);
        Require(Me.bEcho&&Ch->Pack()->Occupied()==Cells+1&&FMath::IsNearlyEqual(Ch->Pack()->CargoKg,.7f),TEXT("echo consumes exactly one cell and 0.7 kg"));
        At(44);Hotkey(EKeys::F);const float Time=S.AirAt;Hotkey(EKeys::F);
        Require(Time==S.AirAt&&FMath::IsNearlyEqual(S.AirAt,S.Elapsed+14)&&!Run->Open(44,Me),TEXT("air pickup scheduled once"));
        Move(FVector(4380,3130,0));Advance();
    }
    else if(Stage==4&&S.Elapsed>S.TrainAt+.6f)
    {
        Require(Run->Open(43,Me)&&!Run->Open(44,Me)&&FMath::Abs(Run->Spot(50).X)<1,TEXT("train arrives on time and visibly stops before air pickup"));
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))
        {
            Move(FVector(0,2820,0));SetControlRotation(FRotator(0,90,0));
        }
        Advance();
    }
    else if(Stage==5&&Elapsed>.47f)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(TEXT("fog-10-shuttle"));
        Advance();
    }
    else if(Stage==6&&S.Elapsed>S.AirAt+.22f)
    {
        Require(Run->Open(44,Me),TEXT("air pickup opens after fourteen seconds"));
        Require(Run->AirTaxi&&Run->AirTaxi->IsVisible()&&Run->TaxiFans.Num()==4&&
            FVector::Dist2D(Run->AirTaxi->GetComponentLocation(),Run->Spot(44))<1,
            TEXT("the independent pickup is physically at the boarding point"));
        Require(Run->Lift&&Run->AirTaxi&&Run->AirTaxi->GetStaticMesh()==Run->Lift->GetStaticMesh()&&
            Run->Lift->GetMaterialIndex(TEXT("HarbourTug"))!=INDEX_NONE&&Run->Fans.Num()==4&&
            Run->Sling&&Run->Hook&&Run->Hook->GetCollisionEnabled()==ECollisionEnabled::NoCollision,
            TEXT("one rated hauler shell on both routes, separate non-blocking rig"));
        for(int I=0;I<Run->TaxiFans.Num();++I)
        {
            const auto* Fan=Run->TaxiFans[I].Get();
            const FVector Hub(I<2?-98.:98.,(I%2)?155.:-155.,3.);
            Require(Fan&&Fan->GetAttachParent()==Run->AirTaxi&&Fan->IsVisible()&&
                Fan->GetRelativeLocation().Equals(Hub,.02)&&Run->Fans.IsValidIndex(I)&&
                Run->Fans[I]->GetRelativeLocation().Equals(Hub,.02)&&Fan->GetStaticMesh()==Run->Fans[I]->GetStaticMesh(),
                TEXT("shuttle and supply impellers share matching independent hubs"));
        }
        Move(Run->Spot(44)+FVector(-436,287,0));
        SetControlRotation(FRotator(48,-33,0));Advance(61);
    }
    else if(Stage==61&&Elapsed>.42f)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(TEXT("harbour-pickup"));
        Advance(62);
    }
    else if(Stage==62&&Elapsed>.15f)
    {
        At(44);Hotkey(EKeys::F);Advance(7);
    }
    else if(Stage==7&&Elapsed>1.1f)
    {
        Require(Me.Waiting>=1&&Me.Exit==44,TEXT("air gate dwell counts"));
        Move(FVector(4380,3130,0));
        Advance();
    }
    else if(Stage==8&&S.Elapsed>S.AirAt+38.25f)
    {
        Require(!Run->Open(44,Me)&&Run->Open(43,Me)&&Me.Waiting==0,TEXT("expired air window cannot carry partial progress"));
        Move(Run->SupplyLocation()+FVector(-246,-151,0));
        SetControlRotation(FRotator(-8,32,0));Advance(81);
    }
    else if(Stage==81&&S.Elapsed>79.72f)
    {
        const auto* Rig=Run->Hook.Get();
        const auto* Rope=Run->Sling.Get();
        const bool Assembled=Run->Parcel&&Rig&&Rope&&Rig->IsVisible()&&Rope->IsVisible()&&Run->Lift->IsVisible();
        Require(Assembled,TEXT("supply aircraft, line, spreader and actual case descend together"));
        if(Assembled)
        {
            const FVector Foot=Rig->GetComponentLocation()-FVector(0,0,32.5);
            Require((Foot-Run->Parcel->GetActorLocation()).Equals(FVector(0,0,71.6),.08),
                TEXT("lifting shoes rest on lid without sinking"));
            Require((Run->Lift->GetComponentLocation()-Rope->GetComponentLocation()).Equals(FVector(0,0,70.9),.08)&&
                Rope->GetComponentTransform().TransformPosition(FVector(0,0,-100)).Equals(Rig->GetComponentLocation()+FVector(0,0,24),.08),
                TEXT("unscaled rope terminals meet fairlead and socket"));
        }
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(TEXT("harbour-spreader"));
        Advance(9);
    }
    else if(Stage==9&&S.Elapsed>S.TrainAt+69.2f)
    {
        Require(!Run->Open(43,Me)&&Run->Spot(50).X<-12200,TEXT("train leaves and closes boarding"));
        Require(S.Active()==1,TEXT("isolated gate clock also excludes the incoming rivals"));
        Require(!Run->AirTaxi->IsVisible(),TEXT("transport departure follows the expired air ticket"));
        Require(S.bSupply&&S.Cache(S.NextFocus)&&S.Cache(S.NextFocus)->Contents.Contains(7),TEXT("supply event creates loot in the world"));
        At(42);Hotkey(EKeys::F);Advance();
    }
    else if(Stage==10&&Elapsed>4.12f)
    {
        Require(S.bEnded&&Me.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==42,TEXT("relay gate resolves a real timer"));
        Require(L.Revision==0&&L.Credits==1800&&L.Quantity()==0&&L.Archive==0,TEXT("practice, bonus and archive do not alter persistent data"));
        EndBench();
    }
}
void ARidgeController::ContestBench()
{
    auto* Run=Fog();
    auto& S=Run->R();auto& Me=Run->Player();auto* Ch=Runner();
    const bool Rare=FParse::Param(FCommandLine::Get(),TEXT("RidgeVisitor"));
    const bool Delayed=FParse::Param(FCommandLine::Get(),TEXT("RidgeDelayedDrop"));
    auto CorridorDrop=[&](const FFogCache& C){return C.Serial>=Subtest&&C.FallenId==1;};
    auto DropCount=[&]()
    {
        int N=0;
        for(const auto& C:S.Caches)if(CorridorDrop(C))++N;
        return N;
    };
    const bool Signal=FParse::Param(FCommandLine::Get(),TEXT("RidgeSignal"));
    const bool Observe=FParse::Param(FCommandLine::Get(),TEXT("RidgeObserve"));
    const bool Frames=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    if(Stage==0&&Elapsed>.12f)
    {
        if(!Observe&&!GetBenchKit())return;
        if(Signal){Advance(30);return;}
        if(Observe)
        {
            Ch->GetCharacterMovement()->DisableMovement();
            Ch->SetActorEnableCollision(false);
            Ch->SetActorHiddenInGame(true);
        }
        const int32 Expected[]={3,8,15};
        int Prev=0;
        for(int Grade=0;Grade<3;++Grade)
        {
            FRandomStream Stream(209945);
            int32 Total=0,Invalid=0;
            for(int I=0;I<100000;++I)
            {
                const int32 Who=Fog::DrawVisitor(Stream,4+Grade*2,Grade);
                if(Who>0)++Total;
                if(Who!=-1&&(Who<1||Who>4+Grade*2))++Invalid;
            }
            Require(!Invalid&&Total>Prev&&FMath::Abs(Total-1000*Expected[Grade])<400,
                FString::Printf(TEXT("100000 draws level=%d selected=%d invalid_slot=%d"),Grade,Total,Invalid));
            Prev=Total;
        }
        bool Correct=true;
        for(int I=1;I<S.Runners.Num();++I)
        {
            const auto& Other=S.Runners[I];
            if(!Other.Pilot.IsValid()||!Other.Body.IsValid()||Other.Body->GetClass()!=Ch->GetClass()){Correct=false;continue;}
            const int Tier=I==S.Visitor?3:S.Level;
            Correct&=Other.Pilot->SkillRank==Tier&&Other.Pilot->bExpert==(Tier==3)&&
                Other.Body->Spec.Sprint==Ch->Spec.Sprint&&Other.Body->Spec.MaxClimb==Ch->Spec.MaxClimb;
        }
        Require(Correct,TEXT("difficulty applies to every rival without movement overrides"));
        if(Rare)
        {
            Require(S.Visitor==1&&S.Runners[1].Cargo.Contains(7),TEXT("seeded visitor carries a physical high-value item"));
            const auto& Gear=S.Runners[1].Worn;
            Require(Gear.Pouches.FilterByPredicate(FogStore::IsCast).Num()==1&&
                Gear.Pouches.Contains(FogStore::Whitecap)&&Gear.PocketGrid().Tiles.Num()==Gear.Pouches.Num(),
                TEXT("visitor entry includes just one real flash in a valid pocket"));
        }
        if(!Correct){EndBench();return;}
        ProbeOrigin=S.Runners[1].Body->FootPoint();
        Advance();
    }
    else if(Stage==1&&Elapsed>5.f)
    {
        Require(FVector::Dist2D(ProbeOrigin,S.Runners[1].Body.IsValid()?S.Runners[1].Body->FootPoint():S.Runners[1].LastSafe)>320,TEXT("opponent departed using player movement"));
        if(Frames)TakeFrame(TEXT("fog-11-rivals"));
        Advance();
    }
    else if(Stage==2&&(S.Elapsed>(Observe?120.f:67.f)||S.bEnded||(Observe&&S.Active()==1)))
    {
        UE_LOG(LogTemp,Display,TEXT("FOG_CONTEST level=%d visitor=%d ai_loot=%d contacts=%d escapes=%d active=%d time=%.2f"),S.Level,S.Visitor,S.AILoot,S.AIHits,S.Escaped,S.Active(),S.Elapsed);
        for(const auto& Who:S.Runners)
        {
            UE_LOG(LogTemp,Display,TEXT("FOG_PILOT id=%d target=%d goals=%d replans=%d items=%d status=%d position=%s"),Who.Id,Who.Target,Who.Decision,Who.Switches,Who.Collected,int32(Who.Outcome),*Who.LastSafe.ToString());
        }
        Require(S.AILoot>=4,TEXT("AI independently collected actual cargo"));
        Require(S.Escaped>0||S.AIHits>0,TEXT("autonomous extraction or contested signals"));
        if(Observe)
        {
            int32 Exits=0;
            for(auto& Who:S.Runners)
                if(Who.Id&&Who.Outcome==EFogOutcome::Evacuated&&Who.Collected>0&&Who.Value()>0&&Who.Waiting>=Run->GateTime(Who.Exit))++Exits;
            Require(Exits>0&&Exits==S.Escaped,TEXT("rivals independently bank cargo after a full exit hold"));
            Require(!S.bEnded&&Me.Link==100&&Voyage()->Ledger.Revision==0,TEXT("observation session remains isolated"));
            EndBench();return;
        }
        if(S.bEnded){Require(Me.Outcome==EFogOutcome::Lost,TEXT("contest can eliminate the local runner"));EndBench();return;}
        Advance(30);
    }
    else if(Stage==30)
    {
        // Independent signal corridor test. Placement only happens between encounters.
        for(int I=1;I<S.Runners.Num();++I)
        {
            auto& Other=S.Runners[I];
            if(Other.Pilot.IsValid())Other.Pilot->StopRace();
            if(!Other.Body.IsValid()||!Other.IsActive())continue;
            Other.Outcome=EFogOutcome::Lost;Other.Body->SetActorEnableCollision(false);
            Other.Body->SetActorHiddenInGame(true);
        }
        const auto* Mode=GetWorld()->GetAuthGameMode<ARidgeGymMode>();
        auto* AI=GetWorld()->SpawnActor<ARidgeRivalController>();
        auto* Counterpart=GetWorld()->SpawnActor<ARidgeCharacter>(Mode->DefaultPawnClass,FVector(1260,0,92),FRotator(0,180,0));
        if(!AI||!Counterpart){Require(false,TEXT("fixed corridor setup"));EndBench();return;}
        AI->Possess(Counterpart);AI->SetControlRotation(FRotator(0,180,0));
        auto& Other=S.Runners[1];
        Other=FFogRunner{};Other.Id=1;Other.Pilot=AI;Other.Body=Counterpart;Other.NextPlan=S.Elapsed+30;
        // A corridor target needs the same initialized patient as a deployed
        // rival. With no record, mobility correctly classified it unconscious.
        if(!Me.Condition.Sim.Rules){Require(false,TEXT("missing field medical rules"));EndBench();return;}
        const auto& Rules=*Me.Condition.Sim.Rules;
        const auto Now=GetWorld()->GetRealTimeSeconds();
        Other.Condition.Bind(Rules,S.Seed^65537,S.Limit,false,Now);
        // Match the fresh corridor opponent with a fresh test patient. A survivor
        // of the preceding 67 s fight can arrive with real, independent wounds.
        const auto& Arrival=Me.Condition.Sim.S;
        const double Incoming=Arrival.Drain();
        Require(Arrival.Alive()&&FMath::IsNearlyEqual(Arrival.HP,double(Me.Link),.01)&&
            (!Arrival.Bleeding()||(Incoming>=24.&&Me.Condition.LastSource>0)),
            FString::Printf(TEXT("contest survivor hp=%.2f drain=%.2f source=%d"),Me.Link,Incoming,Me.Condition.LastSource));
        Me.Condition=FFogBodyState{};
        Me.Condition.Bind(Rules,S.Seed,S.Limit,false,Now);
        Me.Link=Me.Condition.Sim.S.HP;
        Me.LastHit=-100.f;
        Other.Cargo.Add(7);Run->ApplyCargo(Other);
        // A previous encounter may already have produced a body with the same
        // runner id and cargo. Only the new corridor drop counts.
        Subtest=S.NextSerial;
        Counterpart->Pack()->Change(ERidgeItem::Scanner,1);Counterpart->Pack()->bScanner=true;
        Ch->SetActorLocation(FVector(-1250,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-1.1f,0,0));
        S.Pulses.Reset();S.Trails.Reset();
        // Use the actual sights for the timed burst. With hip spread a target
        // can survive it and bleed out during the subsequent medical scenario.
        if(!Delayed)Inject(EKeys::RightMouseButton,true);
        Advance(3);
    }
    else if(Stage==3&&Elapsed>.45f)
    {
        if(!Delayed)Require(Ch->bClose&&Ch->Pose.Focus>.9f,TEXT("corridor sights settled before the first shot"));
        if(Frames)TakeFrame(TEXT("signal-sight"));
        Require(S.Runners[1].Condition.Sim.S.Ready()&&S.Runners[1].Body->Stance==ERidgeStance::Standing,
            TEXT("corridor target upright with nine active body regions"));
        // A held trigger for .13 seconds can send two rounds. Measure a
        // single press at every frame rate, except in the exact hip-fire replay.
        Inject(EKeys::J,true);
        if(!Delayed)Inject(EKeys::J,false);
        Advance();
    }
    else if(Stage==4&&Elapsed>.13f)
    {
        if(Delayed)Inject(EKeys::J,false);
        Require((Delayed||S.Sent==1)&&S.Hits==1&&S.AgeOnContact>.025f&&S.AgeOnContact<.06f,
            FString::Printf(TEXT("25 m pulse elapsed %.5f s, hits=%d"),S.AgeOnContact,S.Hits));
        Advance();
    }
    else if(Stage==5&&Elapsed>.18f)
    {
        Inject(EKeys::J,true);Advance();
    }
    else if(Stage==6&&Elapsed<=1.14f&&!Delayed)
    {
        // Two short pauses give the sights time to settle. Use normal trigger
        // edges, the same 1.14 s window and no change to weapon or patient.
        const bool Press=Elapsed<.20f||(Elapsed>=.44f&&Elapsed<.65f)||Elapsed>=.89f;
        if(Press!=Held.Contains(EKeys::J))Inject(EKeys::J,Press);
    }
    else if((Stage==6&&Elapsed>1.14f)||Stage==31)
    {
        const auto& Target=S.Runners[1];
        if(Stage==6)
        {
            Inject(EKeys::J,false);
            if(!Delayed)Inject(EKeys::RightMouseButton,false);
            else
            {
                Require(Me.Tags==0&&Target.IsActive()&&Target.Link>0&&Target.Condition.Sim.S.Bleeding()&&
                    Target.Condition.LastSource==Me.Id&&DropCount()==0,
                    FString::Printf(TEXT("continuous hip fire: no early credit or drop, hp=%.2f hits=%d"),Target.Link,S.Hits));
                Advance(31);return;
            }
        }
        else if(Target.IsActive()&&Elapsed<8.f)return;
        Require(Me.Tags==1&&Target.Outcome==EFogOutcome::Lost&&Target.Link<=0,
            FString::Printf(TEXT("shared link reaches zero once: hp=%.2f tags=%d shots=%d hits=%d last=%.2f status=%d"),
                Target.Link,Me.Tags,S.Sent,S.Hits,Target.LastHit,int(Target.Outcome)));
        const auto* Drop=S.Caches.FindByPredicate(CorridorDrop);
        Require(DropCount()==1&&Drop&&Drop->Contents.Contains(7),TEXT("only the fresh competitor's drop carries the test item"));
        Require(!Me.Condition.Sim.S.Bleeding()&&Ch->Pack()->Pieces(ERidgeItem::Patch)==1,
            TEXT("single-wound corridor starts clean with exactly one acquired patch"));
        Me.Condition.Sim.Wound(FFogBodyState::ArmL,false);Me.Condition.Project();
        Me.Link=35;
        Hotkey(EKeys::Four);Advance(7);
    }
    else if(Stage==7&&Elapsed>5.1f)
    {
        Require(Me.Tags==1&&DropCount()==1,TEXT("no duplicate credit or drop after the next treatment"));
        Require(Me.Link>32.9f&&Me.Link<33.2f&&!Me.Condition.Sim.S.Bleeding()&&Ch->Pack()->Pieces(ERidgeItem::Patch)==0,FString::Printf(
            TEXT("stop one active bleed once and consume actual patch link=%.3f bleeding=%d patch=%d activity=%d"),
            Me.Link,int(Me.Condition.Sim.S.Bleeding()),Ch->Pack()->Pieces(ERidgeItem::Patch),int(Me.Activity)));
        Hotkey(EKeys::R);Advance();
    }
    else if(Stage==8&&Elapsed>1.56f)
    {
        Require(Me.Charge==30&&Me.Activity==EFogActivity::None,TEXT("recharge finishes"));
        const int32 Start=S.Blocks;
        SetControlRotation(FRotator(-7,0,0));
        MaxZ=Start;Advance();
    }
    else if(Stage==9&&Elapsed>.22f)
    {
        Hotkey(EKeys::J);Advance();
    }
    else if(Stage==10&&Elapsed>.34f)
    {
        Require(S.Blocks>MaxZ,TEXT("full segment blocks on solid scenery"));
        Run->Tag(0,1);Run->Tag(0,1);Run->Tag(0,1);Run->Tag(0,1);
        Require(S.bEnded&&Me.Outcome==EFogOutcome::Lost&&S.bSaved&&Voyage()->Ledger.Revision==0,TEXT("loss ends a practice mission with no deposit"));
        if(!S.bEnded){EndBench();return;}
        Require(Run->ShowingLoss()&&Run->LossBody&&Run->LossBody->Falling&&
            Run->LossBody->Falling->IsSimulatingPhysics(TEXT("Chest"))&&Me.FallPush.Size()>64&&
            !Ch->GetActorEnableCollision()&&Ch->IsHidden()&&!UGameplayStatics::IsGamePaused(this),
            TEXT("own death transfers standing pose to a live Chaos body with hit impulse"));
        ProbeOrigin=Run->LossHead;
        KitPeak=S.Elapsed;KitMin=S.Caches.Num();Advance();
    }
    else if(Stage==11&&Run->LossAge>.32f)
    {
        if(Frames)TakeFrame(TEXT("loss-01-fall"));
        Require(Run->ShowingLoss()&&Page==EFogPage::Resolve&&Run->LossHead.Z<ProbeOrigin.Z-7&&
            !bShowMouseCursor&&!bCaptured,TEXT("camera leaves gameplay as head drops, input disabled"));
        Hotkey(EKeys::Enter);Hotkey(EKeys::Tab);Advance();
    }
    else if(Stage==12&&Run->LossAge>.79f)
    {
        if(Frames)TakeFrame(TEXT("loss-02-ground"));
        Require(Run->ShowingLoss()&&!bChangingWorld&&Page==EFogPage::Resolve&&
            Run->LossHead.Z<ProbeOrigin.Z-43&&Ch->LastCam.Z<ProbeOrigin.Z+30&&
            FVector::Dist(Run->LossHead,Ch->LastCam)<200,
            FString::Printf(TEXT("physical collapse, head drops %.1f cm, camera %.1f cm away"),ProbeOrigin.Z-Run->LossHead.Z,
                FVector::Dist(Run->LossHead,Ch->LastCam)));
        Advance();
    }
    else if(Stage==13&&Run->LossAge>1.3f)
    {
        if(Frames)TakeFrame(TEXT("loss-03-black"));
        Require(Run->ShowingLoss()&&Run->LossAge>=FogLossTime::BlackAt,TEXT("blackout precedes casualty title"));
        Advance();
    }
    else if(Stage==14&&Run->LossAge>1.92f)
    {
        if(Frames)TakeFrame(TEXT("loss-04-title"));
        Run->EndRound(EFogOutcome::Evacuated);
        Require(S.bSaved&&Me.Outcome==EFogOutcome::Lost&&!bChangingWorld&&Run->ShowingLoss(),
            TEXT("repeat settlement and return cannot cut the transition short"));
        Advance();
    }
    else if(Stage==15&&!Run->ShowingLoss())
    {
        if(Frames)TakeFrame(TEXT("loss-05-report"));
        Require(UGameplayStatics::IsGamePaused(this)&&Page==EFogPage::Resolve&&
            Run->LossAge>=FogLossTime::ReportAt&&S.Elapsed==KitPeak&&S.Caches.Num()==int32(KitMin)&&
            Voyage()->Ledger.Revision==0,TEXT("report pauses after transition, no extra loot, time, or duplicate payment"));
        Advance();
    }
    else if(Stage==16&&Elapsed>.12f)EndBench();
}
#endif
