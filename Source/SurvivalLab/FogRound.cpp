#include "FogRun.h"
#include "FogDoorway.h"
#include "ClinicBody.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"

void FFogRound::StationNews(const FString& Text,bool Mail)
{
    News(Text);
    bRadioMail=Mail;
    RadioLog=Events[0];
    // Only the latest receipt survives a blackout. Keep the actual event
    // time in the text and start the short HUD notice on reception.
    RadioAt=Elapsed+(Fog::Quiet(*this)?Fog::WeatherChange(*this):0.f);
}

bool FFogRound::HeardStation()const
{
    return !RadioLog.IsEmpty()&&Elapsed>=RadioAt&&!Fog::Quiet(*this);
}

void FFogRound::CarrierLeft(int32 Id)
{
    Line.bGone=true;
    Line.bCheckIn=false;
    Line.Charge=0;
    StationNews(NameOf(Id)+(Line.bVerified?TEXT("   中转箱已交付"):TEXT("   带箱撤离，未核验")));
}

void AFogRun::TickRound(float Dt)
{
    auto& S=R();
    S.Elapsed=FMath::Min(S.Limit,S.Elapsed+Dt);
    if(S.Elapsed>=S.Limit){EndRound(EFogOutcome::Expired);return;}
    if(S.MapId==1||bLeveeOpen)TickTide();
    if(S.MapId==Fog::Lab)TickLab(Dt);
    TickFlights(Dt);
    if(S.bEnded)return;
    const FVector Here=Player().Body->FootPoint();
    if(Local&&!SharedRound&&!(Local->FirstSteps.Learned&FFogFirst::Cross)&&!S.BetweenWards(Here))
    {
        // Adjacent roads stream independently of the six-area circuit.
        const int In=FFogCircuit::Region(Here+FFogCircuit::Origin(S.EntryMap()));
        if(In>=0&&In!=S.EntryMap())Local->FirstSteps.Learn(*Local,FFogFirst::Cross);
    }
    S.Trip+=FVector::Dist2D(Here,S.Previous)*.01f;
    S.Previous=Here;
    if(S.Trail.IsEmpty()||FVector::DistSquared2D(Here,S.Trail.Last())>70*70)S.Trail.Add(Here);
    if(!S.City())
    {
        Admit();
        ChooseCourier();
        TickLine(Dt);
        TickSupply();
        TickWatch();
    }
    if(S.Elapsed>=NextHint)RefreshRoute();
    if(S.Decoder>=0&&S.Decode<12)
    {
        for(auto& Who:S.Runners)
        {
            if(!Who.IsActive()||!Who.Body.IsValid()||FVector::Dist2D(Who.Body->FootPoint(),Spot(Fog::Echo))>1400)continue;
            S.Decode=FMath::Min(12.f,S.Decode+Dt);
            if(S.Decode>=12)
            {
                S.News(TEXT("回声舱解码完成。"));Notify(0,TEXT("回声舱已就绪。"));
                Player().Body->Cue(TEXT("seal"),.23f);
            }
            break;
        }
    }
    for(auto& C:S.Caches)
    {
        const float Was=C.Opening;
        if(C.bSearched)C.Opening=FMath::Min(1.f,Was+Dt*3.4f);
        else if(C.ClaimedBy<0)C.Opening=FMath::Max(0.f,Was-Dt*3);
        if(C.Opening!=Was)if(auto* P=Node(C.Serial))P->SetOpening(C.Opening);
    }
    for(auto& Who:S.Runners)
    {
        if(!Who.IsActive()||!Who.Body.IsValid())continue;
        TickRunner(Who,Dt);
        if(S.bEnded)return;
    }
    TickTransport();TickPulses(Dt);
    if(!S.bEnded)AnimateScene(Dt);
}
void AFogRun::TickRunner(FFogRunner& Who,float Dt)
{
    auto& S=R();
    auto* Body=Who.Body.Get();
    Body->RushRemaining=FMath::Max(0.f,Who.RushUntil-S.Elapsed);
    Body->WornMagazine=Who.HandShell();
    if(Body->bReturningMagazine)
    {
        float& Phase=Body->Pose.ReloadPhase;
        Phase+=Phase>.5f?Dt*3.6f:-Dt*3.6f;
        if(Phase<=0.f||Phase>=1.f){Phase=-1.f;Body->bReturningMagazine=false;}
    }
    // Heavier outfits trade sustained movement for protection and space.
    Body->FieldMass=Who.WornMass();
    const float Effort=1.f+FMath::Max(0.f,Body->FieldMass-8.f)*.024f;
    Body->ExertionScale=Effort*(Fog::Quiet(S)?1.f-.2f*Who.Worn.Rank[FogStore::Mask]:1.f);
    auto& Condition=Who.Condition;
    auto& Clinical=Condition.Sim;
    if(Who.Id)Clinical.RealTime(Dt,false);
    Clinical.S.Gait=Body->GetVelocity().Size2D()<12.f?EClinicGait::Rest:Body->Sprinting()?EClinicGait::Sprint:
        Body->Stance==ERidgeStance::Prone?EClinicGait::Crawl:EClinicGait::Walk;
    Condition.TickCondition(Dt,Who.Link,Body->Vitals->Status);
    if(Who.Link<=0)
    {
        const int32 Source=Condition.LastSource;
        const bool Attributed=S.Runners.IsValidIndex(Source)&&Source!=Who.Id;
        if(Attributed)++S.Runners[Source].Tags;
        // A later blocked impact can change the directional indicator, but
        // the report must use the same source as the delayed elimination.
        if(!Who.Id)S.LastOpponent=Attributed?Source:INDEX_NONE;
        Resolve(Who,EFogOutcome::Lost);return;
    }
    Body->Clinical->ProjectMobility(Clinical.S);
    const auto& Drive=Body->Clinical->Drive;
    if((Drive.bCrawl||Drive.bCollapsed)&&Body->Stance!=ERidgeStance::Prone&&!Body->Transit.IsBusy())
    {
        Body->Stance=ERidgeStance::Prone;Body->OnRep_Stance();
    }
    if((Who.Activity==EFogActivity::Charge||Who.Activity==EFogActivity::PackRounds)&&!Drive.bTwoHands)Abort(Who);
    Condition.Update(Dt,Body->Vitals->Status.Stamina,Body->GetVelocity().Size2D(),
        Who.bEquipped?Body->Pose.Focus:0.f,Body->Pose.Single,Effort,Who.Link,S.Elapsed-Who.LastHit);
    Body->FieldFatigue=FMath::Clamp((30.f-Condition.Hold)/30.f,0.f,1.f);
    Body->ExertionScale*=Condition.StepCost();
    const FVector Here=Body->FootPoint();
    if(Who.LastSole!=Body->Sole)
    {
        Who.LastSole=Body->Sole;
        auto& Listener=Player();
        const int Headset=Listener.Worn.Rank[FogStore::Headset];
        if(Who.Id&&Headset>0&&Listener.IsActive()&&Listener.Body.IsValid()&&
           Body->GetVelocity().Size2D()>65&&Body->Stance!=ERidgeStance::Prone)
        {
            const float Distance=FVector::Dist2D(Listener.Body->FootPoint(),Here);
            const float Range=(1400+Headset*700)*(Body->Stance==ERidgeStance::Low?.55f:1.f);
            if(Distance<Range&&(S.Elapsed-Listener.FootstepAt>.34f||Distance<Listener.FootstepDistance))
            {
                const auto MixPath=FogDoorway::Listen(*Body,*Listener.Body.Get());
                if(Distance<Range*FMath::Sqrt(MixPath.Gain))
                {
                    Listener.FootstepAt=S.Elapsed;Listener.HeardFrom=MixPath.Origin;Listener.FootstepDistance=Distance;
                }
            }
        }
    }
    const bool Walkable=Body->GetCharacterMovement()->IsMovingOnGround()&&!Body->Transit.IsBusy();
    if(Walkable)Who.LastSafe=Here;
    if(Who.Activity==EFogActivity::PickShelf)ProgressShelf(Who,Dt);
    else if(Who.Activity==EFogActivity::Search)ProgressSearch(Who,Dt);
    else if(Who.Activity==EFogActivity::PackRounds)ProgressPacking(Who,Dt);
    else if(Who.Activity==EFogActivity::Toss)ProgressToss(Who,Dt);
    else if(Who.Activity!=EFogActivity::None)
    {
        if(Who.Activity==EFogActivity::Mend)
        {
            if(!Clinical.S.Job.Active()){Abort(Who);return;}
            Who.ActivityLeft=Clinical.S.Job.Remaining;
            Body->Pose.Aid.Phase=FMath::Clamp(1.f-Who.ActivityLeft/FMath::Max(.01f,Who.ActivityTime),0.f,1.f);
        }
        else Who.ActivityLeft-=Dt;
        if(Who.Activity==EFogActivity::SwitchPrimary)
        {
            float& Phase=Body->Pose.DrawPhase;
            const bool Before=Phase<.5f;
            Phase=FMath::Clamp(1.f-Who.ActivityLeft/Who.ActivityTime,0.f,1.f);
            if(Before&&Phase>=.5f)ExchangePrimaries(Who);
            if(Who.ActivityLeft<=0.f)Phase=-1.f;
        }
        if(Who.Activity==EFogActivity::Charge)
        {
            const float Rack=Who.MagPass.RackTime();
            const float T=FMath::Clamp(1.f-(Who.ActivityLeft-Rack)/(Who.ActivityTime-Rack),0.f,1.f);
            if(!StepSwap(Who,Who.MagPass.Was>=0?T:.49f+.51f*T))
            {Abort(Who);Notify(Who.Id,TEXT("备用匣已移动，换匣取消。"));return;}
        }
        if(Who.Activity==EFogActivity::Transcribe){WriteNote(Walkable);return;}
        if(Who.ActivityLeft<=0)
        {
            if(Who.Activity==EFogActivity::Charge)
            {
                Body->Pose.ReloadPhase=-1.f;Body->Pose.BoltPhase=-1.f;
                Body->IncomingMagazine=Body->WornMagazine;
            }
            if(Who.Activity==EFogActivity::Mend){Body->Pose.Aid.bActive=false;FinishCare(Who);}
            Who.ClearAction();
        }
    }
    if(Sighting())return;
    int32 Gate=INDEX_NONE;
    if(Walkable&&HasLoad(Who))
    {
        for(int I=Fog::West;I<=Fog::Air;++I)
        {
            // Only an explicit boarding action may arm the local runner. Opponents
            // arrive here after choosing an exit in their own movement plan.
            if(!Who.Id&&Who.Exit!=I)continue;
            if(Open(I,Who)&&OnBoardingPad(I,Who)){Gate=I;break;}
        }
    }
    const int32 LastGate=Who.Exit;
    const bool WasBoarding=Who.Waiting>0&&LastGate!=INDEX_NONE;
    if(LastGate!=Gate){Who.Exit=Gate;Who.Waiting=0;}
    // Advance dwell and the world clock together before checking the departure deadline.
    if(Gate!=INDEX_NONE)Who.Waiting+=Dt;
    if(Gate!=INDEX_NONE&&GateReady(Gate,Who))
    {
        if(!Who.Id)BoardingStopUntil=-1.f;
        if(Who.Waiting>=GateTime(Gate)){Resolve(Who,EFogOutcome::Evacuated);return;}
    }
    else
    {
        Who.Waiting=0.f;
        if(!Who.Id)Who.Exit=INDEX_NONE;
        if(!Who.Id&&WasBoarding)
        {
            const FString Reason=!Walkable?FString(TEXT("请站稳后重新候乘")):
                !OnBoardingPad(LastGate,Who)?FString(TEXT("已离开候乘区")):GateNote(LastGate,Who,true);
            BoardingStop=FString(TEXT("撤离中断  ·  "))+Reason;
            BoardingStopUntil=S.Elapsed+2.f;
        }
    }
    if(Who.Id>0)
    {
        if(!PilotHands(Who,Dt))TickPilot(Who);
        // Include actions started by this tick's decision, not just those
        // already running when the character tick began.
        if(auto* AI=Who.Pilot.Get())
            AI->bHandsBusy=Who.Activity!=EFogActivity::None||Who.RushUntil>S.Elapsed||
                AI->PullCase>=0||Body->bHauling||Body->Pose.PistolReload>=0.f||
                (!Who.bEquipped&&!Body->bKnifeOut&&!Body->bSideOut)||!Condition.Sim.S.Abilities().bWeapon;
    }
}
void AFogRun::LeaveSearch(int32 Serial)
{
    if(R().Runners.IsEmpty())return;
    if(Sighting())
    {
        // No dispatch, credit or watch events on the deck. Empty piles
        // stay available for returns until the transfer screen is closed.
        const auto* Bin=R().Cache(Serial);
        if(Bin&&Serial>=Fog::FirstDrop&&!Bin->Equipment&&Bin->Extras.IsEmpty()&&Bin->Contents.IsEmpty())
        {
            if(auto* Point=Node(Serial))Point->Destroy();
            Points.Remove(Serial);
            R().Caches.RemoveAll([Serial](const FFogCache& C){return C.Serial==Serial;});
        }
        return;
    }
    auto& W=Player();
    if(W.Activity==EFogActivity::Search&&W.ActivityNode==Serial)
    {
        Abort(W);
        if(auto* C=R().Cache(Serial);C&&!C->bSearched&&C->ClaimedBy<0)
        {
            C->Opening=0;
            if(auto* P=Node(Serial))P->SetOpening(0.f);
        }
    }
    else if(auto* C=R().Cache(Serial);C&&C->bSearched)NoteSearch();
}
void AFogRun::ProgressSearch(FFogRunner& W,float Dt)
{
    auto* C=R().Cache(W.ActivityNode);
    auto* Body=W.Body.Get();
    if(!C||!Body||!W.IsActive()||C->ClaimedBy!=W.Id||!Body->GetCharacterMovement()->IsMovingOnGround()||
       Body->Transit.IsBusy()||FVector::Dist2D(C->Position,Body->FootPoint())>185||
       FMath::Abs(C->Position.Z-Body->FootPoint().Z)>85||(W.Id==0&&Near(W)!=C->Serial))
    {
        Abort(W);
        if(W.Id==0&&Local&&Local->Page==EFogPage::Transfer)
        {
            Local->ViewPage(EFogPage::Field);
            if(Local->bWasActive)Local->SetCapture(true);
        }
        Notify(W.Id,TEXT("已离开搜索范围。"));return;
    }
    W.ActivityLeft=FMath::Max(0.f,W.ActivityLeft-Dt);
    C->Opening=1-W.ActivityLeft/FMath::Max(.001f,W.ActivityTime);
    const int32 Found=C->Discover(C->Opening);
    if(Found)C->FindUntil=GetWorld()->GetRealTimeSeconds()+.29;
    if(Found&&W.Id==0&&W.ActivityLeft>0.f)Body->Cue(TEXT("paper"),.14f,.98f+.07f*(C->PendingFinds.Num()%3));
    if(auto* P=Node(C->Serial))P->SetOpening(C->Opening);
    if(W.ActivityLeft>0.f)return;
    C->bSearched=true;C->ClaimedBy=-1;W.ClearAction();
    ReadAccess(W.Id,C->Serial);
    if(auto* P=Node(C->Serial))P->ShowStock(*C,C->Serial>=Fog::FirstDrop&&!C->bSupply);
    Body->Cue(TEXT("snap"),.24f);
    // The completed stop owns this decision. A new contract may change
    // the runner's route in TickPilot later in this same frame.
    if(W.Id>0)GatherAtCase(W,C->Serial);
    else if(Local){Local->MessageEnd=0;NoteSearch();}
}
void AFogRun::Resolve(FFogRunner& Who,EFogOutcome Status)
{
    if(!Who.IsActive()||R().bEnded)return;
    auto& S=R();
    if(Who.Id==0){EndRound(Status);return;}
    EndHaul(Who.Id);
    Who.Outcome=Status;Abort(Who);
    auto* AI=Who.Pilot.Get();
    if(AI)
    {
        Who.Actions+=AI->GetActionCount(TEXT("Interact"));
        UE_LOG(LogTemp,Display,TEXT("FOG_RIVAL_RESULT id=%d state=%d collected=%d tags=%d at=%.1f changes=%d %s"),
            Who.Id,int32(Status),Who.Collected,Who.Tags,S.Elapsed,Who.Switches,*AI->GetActionSummary());
        AI->StopRace();
    }
    if(Status==EFogOutcome::Evacuated)
    {
        if(Who.bMail)
        {
            Who.bMail=false;
            S.CarrierLeft(Who.Id);
            if(S.Focus==7)Track(S.Contract>=0?6:HasLoad(Player())?1:0);
        }
        else
        {
            const int Wanted=RestockKind(Who);
            if(Wanted>=0&&Who.Count(Wanted)>0)
                S.StationNews(S.NameOf(Who.Id)+(TimeLeft()>55.f?TEXT("   补齐物资，提前撤离"):TEXT("   补齐物资，已撤离")));
            else S.News(S.NameOf(Who.Id)+TEXT(" 已撤离。"));
        }
        ++S.Escaped;
    }
    else
    {
        if(Local&&Local->DebugField())S.News(S.NameOf(Who.Id)+TEXT(" 已倒下。"));
        if(Who.Body.IsValid())Drop(Who);
    }
    if(Who.Body.IsValid())
    {
        auto* Body=Who.Body.Get();
        Body->SetActorEnableCollision(false);
        Body->GetCharacterMovement()->DisableMovement();
        Body->SetActorHiddenInGame(true);
        Body->SetLifeSpan(.3f);
    }
    if(AI)AI->SetLifeSpan(.42f);
}
void AFogRun::EndRound(EFogOutcome Outcome)
{
    auto& S=R();
    if(S.bEnded||!bReady||Outcome==EFogOutcome::Active)return;
    // A handoff owns the runner from seal through admission. Callbacks queued
    // on the outgoing world must never open a second report or drop the kit.
    if(S.bAway||S.bIncoming||!Local||Local->bChangingWorld||
        (!SharedRound&&(Voyage->ActiveRun.Get()!=this||Voyage->CrossingReady())))return;
    auto& Me=Player();
    S.ExitUsed=Me.Exit;
    S.bEnded=true;Me.Outcome=Outcome;Abort(Me);
    if(auto* Ch=Me.Body.Get())
    {
        Ch->StowKnife();
        Ch->HolsterSidearm();
        Ch->bFreeLook=Ch->bSingleAim=Ch->bClose=false;
    }
    for(auto& Rival:S.Runners)if(auto* Ctrl=Rival.Pilot.Get())Ctrl->StopRace();
    S.Pending=Voyage->Ledger;
    if(!S.bPractice)S.Receipt.Begin(Voyage->Ledger);
    const bool Won=Outcome==EFogOutcome::Evacuated;
    if(Won&&!SharedRound)Local->FirstSteps.Learn(*Local,FFogFirst::Exit);
    if(!S.bPractice)
    {
        S.MarketIncome=S.Pending.SettleListings();
        const int Carry=FMath::RoundToInt(Me.Condition.Stress*.45f)+(Won?0:15);
        S.Pending.Cabin.Stress=FMath::Clamp(Carry,0,60);
        auto ReturnPiece=[&](int K,const FFogSpec& Spec=FFogSpec{})
        {
            if(!S.Pending.Deposit(K,Spec))
            {
                // An over-cap or corrupt receipt must not silently consume a piece.
                S.bReceiptValid=false;
                UE_LOG(LogTemp,Error,TEXT("FOG_RECEIPT invalid piece k=%d"),K);
            }
        };
        // A personal safe remains owned even if the process exits before settlement.
        for(int I=0;I<FogStore::WearSlots;++I)
            if((Won||I==FogStore::Safe)&&Me.Worn.Rank[I]>0&&!(I==FogStore::Safe&&S.Fitted.Rank[I]>0))
                ReturnPiece(FogStore::Kind(I,Me.Worn.Rank[I]),Me.Worn.Details[I]);
        if(Won)
        {
            ++S.Pending.Returns;
            auto& D=S.Pending.Duty;
            // The clearance belongs to this runner, not whoever unlocked the door.
            if(S.MapId==Fog::Lab&&S.bLabAdmit&&D.Met()&&D.Checked&&D.Way==FogDuty::Aboard&&
                Me.Visited.Contains(Fog::RecordsCase)&&Me.Visited.Contains(Fog::CoreCase)&&Me.Count(6)>0&&Me.Count(7)>0)
                D.bWarrant=true;
            if(S.Watch.bCopied)S.Pending.Journal|=FogWatch::Site(S.MapId);
            for(int Item:Me.Cargo)++S.Pending.Stock[Item];
            for(const auto& Part:Me.Unissued)ReturnPiece(Part.Kind,Part.State);
            for(const auto& T:Me.Worn.PocketGrid().Tiles)ReturnPiece(T.Kind,T.State);
            for(int K:{FogStore::Water,FogStore::Patch})
                for(int I=Me.BagPieces(K);I>0;--I)ReturnPiece(K);
            auto Details=Me.Layout;
            for(int K:Me.Spares)
            {
                const int Index=Details.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
                ReturnPiece(K,Index>=0?Details[Index].State:FFogSpec{});
                if(Index>=0)Details.RemoveAt(Index);
            }
            if(Me.bMagazine&&!Me.bLoanMagazine)ReturnPiece(Me.MountedSupply(FogStore::Primary),FFogSpec::Magazine(Me.LoadedLayers));
            if(Me.OtherMagazine>=0&&!Me.bOtherLoan)ReturnPiece(Me.OtherMagazine,FFogSpec::Magazine(Me.OtherLayers));
            S.Bonus=180+S.Level*200+90*Me.MarkedTags;
            if(Me.Order==2)S.Bonus+=S.ExitUsed==Fog::Train?2100:1200;
            if(Me.bEcho)
            {
                S.Bonus+=S.Pending.Archive<3?1200:450;
                ++S.Pending.Archive;
                if(S.ExitUsed==Fog::Air)S.Bonus+=900;
            }
            Fog::Award(S,Me);
            // Post with the same receipt as the cash reward. A failed save retries
            // this snapshot without rolling or depositing the packet a second time.
            const int Gift=Fog::EarnedAmmo(S);
            if(Gift!=INDEX_NONE)ReturnPiece(Gift);
            Fog::PayLine(S,Me);
            // Preserve the exact items, not a recipe that could consume a
            // spare of the same type. Borrowed parts leave with their lender.
            auto Out=Me.Worn;
            for(int I=0;I<FogStore::WearSlots;++I)
                if(Out.Rank[I]<0){Out.Rank[I]=0;Out.Details[I]={};}
            if(Out.Rank[FogStore::Primary])
                Out.MainShell=Me.bLoanMagazine?INDEX_NONE:Me.MountedSupply(FogStore::Primary);
            if(Out.Rank[FogStore::OtherPrimary])
                Out.ReserveShell=Me.bOtherLoan?INDEX_NONE:Me.OtherMagazine;
            Out.MainLayers=Out.MainShell>=0?Me.LoadedLayers:0;
        Out.ReserveLayers=Out.ReserveShell>=0?Me.OtherLayers:0;
        if(!Out.Rank[FogStore::Primary]&&Out.Rank[FogStore::OtherPrimary])Out.FlipPrimaries();
            if(!Out.Rank[FogStore::Primary])Out.bSecondActive=false;
            if(!S.Pending.Dress(Out))
            {
                S.bReceiptValid=false;
                UE_LOG(LogTemp,Error,TEXT("FOG_RECEIPT could not restore worn pieces"));
            }
            S.Pending.Credits+=S.Bonus;
            S.Pending.Best=FMath::Max(S.Pending.Best,Me.Value()+S.Bonus);
        }
        else
        {
            S.Pending.Streak=0;
            for(int I=0;I<Fog::Slots;++I)S.Pending.Stock[I]+=Me.ProtectedCount(I);
        }
    }
    S.Receipt.Bill(S,Me,Voyage->Ledger);
    S.News(Won?TEXT("本次行动已撤离。"):TEXT("行动结束。"));
    Settle();
    Local->MessageEnd=0;
    Me.Body->Cue(Won?TEXT("seal"):TEXT("thud"),.38f);
    if(Outcome==EFogOutcome::Lost)BeginLoss();
    else FieldCue(Won?TEXT("return"):TEXT("loss"),.47f);
    if(Won)BeginRide(S.ExitUsed);
    Local->ViewPage(EFogPage::Resolve);
    UE_LOG(LogTemp,Display,TEXT("FOG_RESULT status=%d exit=%d practice=%d saved=%d time=%.2f loot=%d AI_goods=%d AI_hits=%d AI_out=%d"),
        int32(Outcome),S.ExitUsed,S.bPractice,S.bSaved,S.Elapsed,Me.Value(),S.AILoot,S.AIHits,S.Escaped);
}
bool AFogRun::Settle()
{
    auto& S=R();
    if(!S.bEnded)return false;
    if(S.bSaved)return true;
    if(!S.bReceiptValid){Voyage->Report=TEXT("有一件物资无法入账，未覆盖原存档");return false;}
    S.bSaved=S.bPractice||Voyage->Commit(S.Pending);
    if(S.bSaved&&!S.bPractice)
    {
        S.Receipt.Seal(Voyage->Ledger,Player());
        Voyage->Selected=Voyage->Ledger.Outfit();
    }
    if(S.bSaved&&!S.bPractice&&S.Outfit>=0&&Voyage->Ledger.Modules[S.Outfit]==0)Voyage->Module=-1;
    return S.bSaved;
}
