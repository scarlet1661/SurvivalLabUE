#include "FogRun.h"
#include "FogRoom.h"
#include "FogBuddy.h"
#include "FogShotFX.h"
#include "FogCareer.h"
#include "FogWorkshop.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
// Stock is local knowledge. Split the regular roster across intake, archives
// and machinery. The sealed side can patrol, but needs the real 06 opening
// before it can return to the west exit. The patrol skips the two story items.
namespace
{
    int LabCircuit(const FFogRound& S,const FFogRunner& W,bool Bank)
    {
        if(S.MapId!=Fog::Lab||W.Flight||!W.Body.IsValid())return INDEX_NONE;
        const FVector P=W.Body->FootPoint()-S.StreetBase();
        const bool Inner=P.X>320;
        const bool Sealed=S.LabTravel<1.f;
        if(!Inner&&(Bank||W.Decision>=3))return INDEX_NONE;
        if(Inner&&!Sealed&&(Bank||W.Decision>=4))return INDEX_NONE;

        // Each row starts in its own room. En route between areas, a
        // competitor picks a sector from its feet, never the player's track.
        static constexpr int Sweeps[][5]={
            {34,33,4,1,0},{29,28,2,3,1},{12,14,10,8,25},{21,18,22,23,20},
            {31,32,1,4,33},{27,26,11,13,15},{30,3,1,2,28},{19,20,23,16,22}};
        int Row=W.Id-1;
        if(Row<0||Row>=int(UE_ARRAY_COUNT(Sweeps))||(Sweeps[Row][0]<28)!=Inner)
            Row=Inner?(P.X>5580?(P.Y<0?3:7):(P.Y<0?5:2)):(P.Y<0?1:0);
        // Reverse which adjoining room to inspect second on alternate raids.
        int Index=W.Decision%5;
        if((Index==1||Index==2)&&((uint32(S.Seed)>>(Row%5))&1u))Index=3-Index;
        return Sweeps[Row][Index];
    }
}

// Runners with a short shopping list share the same public packing lists,
// capacity, gate rules and physical caches as the local player. No global
// inventory or encounter roll is queried in deciding where to look next.
int32 AFogRun::RestockKind(const FFogRunner& Who)const
{
    const auto& S=R();
    if((Who.Id!=1&&Who.Id!=5)||Who.Id==S.Visitor||Who.Flight>0||Who.bMail||Who.bEcho)return INDEX_NONE;
    constexpr int Needs[]={0,2,3,5};
    return Needs[(S.MapId*3+S.Level+Who.Id/4*2)%4];
}
int32 AFogRun::RestockBid(const FFogRunner& Who,float Reserve)const
{
    const int Wanted=RestockKind(Who);
    if(Wanted<0||!Who.Body.IsValid())return INDEX_NONE;
    if(Who.Count(Wanted)>0)return NearestGate(Who);
    if(Reserve<45.f||Who.Decision==0||Who.Switches>=3||Who.Link<42||!CanTake(Who,Wanted))return INDEX_NONE;
    const FVector Here=Who.Body->FootPoint();
    double Best=DBL_MAX;int Chosen=INDEX_NONE;
    for(const auto& C:R().Caches)
    {
        if(R().MapId==Fog::Lab&&C.Serial==Fog::AccessDesk&&!R().bLabAdmit)continue;
        if(FogWorks::Specialty(C.Serial)!=Wanted||Who.Visited.Contains(C.Serial))continue;
        const double Distance=FVector::Dist2D(Here,C.Position);
        if(Distance>=Best||Distance/230.+8.>=Reserve)continue;
        if(Path.To(Here,C.Position,true,false).IsEmpty())continue;
        Chosen=C.Serial;Best=Distance;
    }
    return Chosen;
}
void AFogRun::Plan(int32 Id)
{
    auto& S=R();
    auto& Who=S.Runners[Id];
    auto* AI=Who.Pilot.Get();
    if(!AI||!Who.Body.IsValid()||!Who.IsActive()||Who.Exit>=0)return;
    const auto* Pawn=Who.Body.Get();
    const auto Here=Pawn->FootPoint();
    const auto* Bag=Pawn->Pack();
    const bool Full=Bag->Occupied()>=Bag->Capacity-1;
    const bool Expert=S.Visitor==Id;
    const float Reserve=TimeLeft()-(FVector::Dist2D(Here,Spot(NearestGate(Who)))/250.f+8);
    const bool ShouldBank=S.Level>=1&&(Reserve<28||Bag->Occupied()>=Bag->Capacity-3||
        (Who.Value()>=4000&&Who.Link<54&&Who.SafetyMargin()<=0));
    const bool Ready=Who.Collected>=(6+Id%3*2)||Full||Who.Value()>=6100||TimeLeft()<55||ShouldBank;
    const bool Loaded=HasLoad(Who);
    const bool Return=Loaded&&(Ready||Who.Link<26+S.Level*7||Who.Decision>11);
    int32 Goal=LabCircuit(S,Who,Return);
    if(!S.City())
    {
        Goal=SupplyBid(Who,Reserve);
        if(Goal<0)Goal=CourierBid(Who,Reserve);
    }
    if(Goal<0&&!Return)Goal=RestockBid(Who,Reserve);
    if(Goal<0&&!S.City())Goal=RivalContract(Who,Reserve);
    if(Goal<0)
    {
        if(Return)Goal=NearestGate(Who);
        else if(!S.City()&&Expert&&Who.Decision==0)Goal=Here.X<0?3:4;
        else if(!S.City()&&Expert&&!Who.Visited.Contains(Fog::Relay)&&S.RelayBy<0&&Who.Collected>2)Goal=Fog::Relay;
        else if(!S.City()&&Who.Decision==0&&Id<5)
        {
            // Diversify opening goals. After the first stop, choices depend on what the runner has seen and carried.
            const int32 First[]={0,7,17,23,25};
            Goal=First[Id];
        }
        else if(!S.City()&&Id%4==0&&S.RelayBy<0&&!Who.Visited.Contains(Fog::Relay)&&Who.Collected)Goal=Fog::Relay;
        else if(!S.City()&&Id%4==3&&Who.Collected>1&&Who.Order<2&&S.TrainAt<0)Goal=Who.Order==0?Fog::Dispatch:Fog::Receipt;
        else
        {
            double Best=DBL_MAX;
            for(const auto& C:S.Caches)
            {
                if(Who.Visited.Contains(C.Serial))continue;
                // The player has to scan in person. Reconsider the east half once the doors actually clear.
                if(S.MapId==Fog::Lab&&(C.Serial==Fog::CoreCase||C.Serial==Fog::RecordsCase))continue;
                if(S.MapId==Fog::Lab&&S.LabTravel<1.f&&(C.Serial==Fog::AccessDesk||C.Position.X>S.StreetBase().X+320))continue;
                // Closed containers are indistinguishable. A competitor cannot inspect their stock at a distance.
                const double D=FVector::Dist2D(Here,C.Position);
                if(C.Serial>=Fog::FirstDrop&&C.Serial!=S.NextFocus&&D>1150)continue;
                if(D<410&&C.ClaimedBy>=0)continue;
                if(D<(S.Level>0?840:410)&&C.bSearched&&C.Contents.IsEmpty()&&C.Extras.IsEmpty()&&!MailAt(C.Serial))
                {
                    FHitResult Block;
                    if(!GetWorld()->LineTraceSingleByChannel(Block,Here+FVector(0,0,135),C.Position+FVector(0,0,92),
                        ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(SeenCase),false,Pawn)))continue;
                }
                const bool Inner=FMath::Abs(C.Position.X)<1220&&FMath::Abs(C.Position.Y)<1680;
                const double Score=D*S.Random.FRandRange(.68f+.09f*S.Level,1.24f-.07f*S.Level)-(Inner?190+130*S.Level:0)-(C.Serial==S.NextFocus?470:0);
                if(Score<Best){Best=Score;Goal=C.Serial;}
            }
            if(Goal<0)
            {
                if(Loaded)Goal=NearestGate(Who);
                else{Who.Visited.Reset();Who.NextPlan=S.Elapsed+.55f;return;}
            }
        }
    }
    const bool Shortcut=(Expert&&Who.Switches==0)||(Who.Decision+Id)%4<=S.Level+1;
    const auto Route=FogRoom::Route(*this,Here,Goal,Shortcut);
    if(Route.Num()==0)
    {
        Who.Visited.Add(Goal);Who.NextPlan=S.Elapsed+.48f;
        ++Who.Decision;return;
    }
    Who.Target=Goal;Who.GoalStart=S.Elapsed;Who.LastMoved=S.Elapsed;Who.Watched=Here;++Who.Decision;
    Who.Actions+=AI->GetActionCount(TEXT("Interact"));
    AI->SetRoute(Route,false,S.Seed+Id*12071+Who.Decision*271);
    AI->SetInteractionStops({Route.Num()-1});
    if(Who.Decision%4==1&&Who.ToolReady<=S.Elapsed)Tool(Id);
    Who.NextPlan=S.Elapsed+.6f;
}
void AFogRun::TickPilot(FFogRunner& Who)
{
    auto& S=R();
    auto* AI=Who.Pilot.Get();
    auto* Ch=Who.Body.Get();
    if(!AI||!Ch||!Who.IsActive()||Ch->Transit.IsBusy()||Who.Activity!=EFogActivity::None)return;
    if(Who.Condition.Sim.S.Dazzle>.28)return;
    const float Since=S.Elapsed-Who.LastHit;
    if((AI->SkillRank>0||Who.bMail)&&Since>.42f-.065f*AI->SkillRank&&Since<1.32f&&
        Who.Link<=55+6*AI->SkillRank&&Who.RushReady<=S.Elapsed&&Ch->Vitals->Status.Stamina>=FFogRunner::RushCost)
    {
        if(Ch->Stance==ERidgeStance::Standing&&!Ch->Lean&&!Ch->Reach)Ch->bClose=false;
        BreakAway(Who.Id);
    }
    const float Guard=1.48f-.18f*AI->SkillRank;
    const auto Care=Who.ChooseCare(Fog::Skill(S.Level,AI->bExpert).Recovery,Since,Guard);
    const auto Treat=[&](){return Care.Item!=INDEX_NONE&&BeginCare(Who.Id,Care.Site,Care.Item);};
    if(Who.Exit!=-1)
    {
        AI->Watch();
        if(Care.bUrgent)Treat();
        return;
    }
    if(AtDesk(Who))
    {
        AI->Watch();Who.LastMoved=S.Elapsed;Who.NextPlan=S.Elapsed+.12f;
        if(Care.bUrgent)Treat();
        return;
    }
    if(Care.bUrgent&&Treat())return;
    if(Who.bMail&&!S.Line.bVerified&&Near(Who)==Fog::NextDesk(S,Who))
    {
        Use(Who.Id); Who.NextPlan=0.f;
        if(AtDesk(Who))return;
    }
    if(Who.Id==S.Line.OperatorId&&S.Elapsed>=S.Line.NextBid&&Who.Target>=0&&
        !Who.bMail&&Who.Decision>0&&Who.Link+Who.SafetyMargin()>=38&&TimeLeft()>40&&SupplyBid(Who,TimeLeft())<0)
    {
        const int32 Goal=CourierBid(Who,TimeLeft()-12);
        if(Goal>=0&&Who.Target!=Goal)Plan(Who.Id);
    }
    if(Who.Target==Fog::Forecast&&Who.Flight>0&&Who.Link+Who.SafetyMargin()>=39)
    {
        if(S.SupplyWave==Who.Flight&&S.NextFocus>=Fog::FirstDrop)
        {
            Plan(Who.Id);return;
        }
        if(S.bAnnounced&&S.SupplyWave+1==Who.Flight&&FVector::Dist2D(Ch->FootPoint(),SupplyLocation())<260.)
        {
            AI->Watch();Who.LastMoved=S.Elapsed;Who.NextPlan=S.Elapsed+.15f;return;
        }
    }
    // A count of loose cartridges does not imply a swappable magazine.
    // Empty rifles use the same physical reload / per-round job as the player.
    if(!Who.Charge&&Who.bEquipped&&Who.Bullets())
    {
        Reload(Who);
        if(Who.Activity!=EFogActivity::None)return;
    }
    if(!Who.bMail&&AttendGoal(Who))return;
    if(Who.Charge>0&&AI->SkillRank>0&&Who.Charge<=AI->SkillRank+1&&!AI->HasContact()&&Since>1.7f)
    {
        const int Spare=Who.ReadyMag();
        if(Spare>=0&&FogStore::Rounds(Who.Worn.Pouches[Spare])>Who.Charge)
        {
            Reload(Who);
            if(Who.Activity!=EFogActivity::None)return;
        }
    }
    if(!Care.bUrgent&&Treat())return;
    // Only stop to dismantle supplies if a usable dressing was produced.
    if(Since>Guard&&Who.Count(0)>Who.ProtectedCount(0)&&Who.Count(2)>Who.ProtectedCount(2))
    {
        const int Need=Who.NeededAid();
        if(Need==FogStore::CareSeal||(Need==FogStore::CareGauze&&Who.Link<65.f))
        {
            const int Before=Who.AvailableCare(FogStore::Patch);
            Recycle(Who.Id);
            if(Who.AvailableCare(FogStore::Patch)>Before)return;
        }
    }
    const FVector Here=Ch->FootPoint();
    if(FVector::DistSquared2D(Here,Who.Watched)>104*104){Who.LastMoved=S.Elapsed;Who.Watched=Here;}
    if(Who.Target>=0)
    {
        if(auto* C=S.Cache(Who.Target);C&&C->bSearched&&
            ((!Who.Visited.Contains(C->Serial)&&(!C->Contents.IsEmpty()||(C->FallenId<0&&!C->Extras.IsEmpty())))||
                (MailAt(C->Serial)&&HasCargoSpace(Who)))&&
            FVector::DistSquared2D(Here,C->Position)<=181*181&&C->ClaimedBy<0&&Near(Who)==C->Serial)
        {
            Use(Who.Id);
            if(Who.Activity==EFogActivity::PickShelf)return;
        }
    }
    if(S.Elapsed<Who.NextPlan)return;
    if(S.MapId==Fog::Lab&&!Who.Flight&&!AI->IsRacing()&&Who.Target>=0&&Who.Target<Fog::Relay&&
        FVector::DistSquared2D(Here,Spot(Who.Target))<205.*205.)
    {
        // Scan from the actual destination. The ordinary senses, damage
        // and interrupts remain active for the entire watch.
        const float Sweep=7.f+float((uint32(S.Seed)+Who.Id*7u+Who.Decision*3u)%8u);
        if(S.Elapsed<Who.GoalStart+Sweep&&TimeLeft()>60.f)
        {
            AI->Watch();
            Who.NextPlan=FMath::Min(S.Elapsed+.5f,Who.GoalStart+Sweep);return;
        }
    }
    const bool Stalled=S.Elapsed-Who.LastMoved>4.26f-.54f*AI->SkillRank||S.Elapsed-Who.GoalStart>35;
    if(Stalled&&AI->IsRacing())
    {
        ++Who.Switches;
        if(Who.Target>=0&&Who.Target<Fog::West)Who.Visited.Add(Who.Target);
        // Reroute around a changed situation. Never move a pawn to its goal to clear a blockage.
        auto Route=FogRoom::Route(*this,Here,Who.Target,false);
        if(!Route.IsEmpty()&&Who.Switches%2==1)
        {
            AI->SetRoute(Route,false,S.Seed+Who.Switches*13+Who.Id);
            AI->SetInteractionStops({Route.Num()-1});
            Who.LastMoved=Who.GoalStart=S.Elapsed;
            Who.NextPlan=S.Elapsed+.5f;
            return;
        }
    }
    if(!AI->IsRacing()||Stalled)
    {
        // A blocked or crowded pickup should not send the player back to the same stop forever.
        if(Who.Target>=0&&S.Cache(Who.Target))Who.Visited.Add(Who.Target);
        Plan(Who.Id);
    }
}
void AFogRun::BreakAway(int32 Id)
{
    auto& S=R();
    if(!bReady||S.bEnded||!S.Runners.IsValidIndex(Id)||!Local->LiveExpedition()||(!Id&&Hauling())||
        (!Id&&Local->Page!=EFogPage::Field))return;
    auto& Who=S.Runners[Id];
    auto* Body=Who.Body.Get();
    if(!Who.IsActive()||!Body||Who.RushUntil>S.Elapsed)return;
    if(Who.RushReady>S.Elapsed){Notify(Id,TEXT("急行冷却中    /    ")+Fog::Time(Who.RushReady-S.Elapsed));return;}
    if(Who.Activity!=EFogActivity::None||Body->Transit.IsBusy())
    {Notify(Id,TEXT("请先结束当前动作。"));return;}
    if(Body->Stance!=ERidgeStance::Standing||Body->Reach||Body->Lean||Body->bClose||
        !Body->GetCharacterMovement()->IsMovingOnGround())
    {Notify(Id,TEXT("站稳并收回身体后急行。"));return;}
    auto* Vitals=Body->Vitals.Get();
    if(!Vitals||Vitals->bExhausted||Vitals->Status.Stamina<FFogRunner::RushCost)
    {Notify(Id,TEXT("急行需要 18 点体力。"));return;}
    Vitals->Status.Stamina-=FFogRunner::RushCost;
    Vitals->bExhausted=Vitals->Status.Stamina<.1f;
    Who.RushUntil=S.Elapsed+2.4f;Who.RushReady=S.Elapsed+18.f;
    Body->RushRemaining=2.4f;
    SignalCue(Who,TEXT("guard"),.39f);
    if(!Id)Local->MessageEnd=0;
}

bool AFogRun::Pulse(int32 Id,bool bFollowing)
{
    auto& S=R();
    if(!bReady||S.bEnded||!S.Runners.IsValidIndex(Id)||!Local->LiveExpedition()||(!Id&&Hauling())||
        (!Id&&Local->Page!=EFogPage::Field))return false;
    auto& Who=S.Runners[Id];
    auto* Body=Who.Body.Get();
    const bool Pistol=Body&&Body->bSideOut;
    if(Pistol&&(!Who.Worn.Rank[FogStore::SideSlot]||Body->Pose.SideDraw<.99f||Body->Pose.PassingPistol()||Body->Pose.PistolReload>=0.f))return false;
    if(!Who.IsActive()||!Body||Who.Activity!=EFogActivity::None||Who.RushUntil>S.Elapsed||
        Body->bHauling||(!Pistol&&Body->UsingSidearm())||Body->HandlingKnife()||Body->Transit.IsClimb()||!Body->Pack()||(!Pistol&&!Body->Pack()->bScanner))return false;
    // Check support before the automatic cadence gate, even between shots.
    // A held trigger cannot resume on landing without a fresh press.
    if(!Body->HasWeaponSupport(Body->bSingleAim)||Body->Sprinting())return false;
    const auto Health=Who.Condition.Sim.S.Abilities();
    if(!Health.bWeapon||(Sighting()&&!LaneClear())||(Id&&Who.Condition.Sim.S.Dazzle>.28))return false;
    const bool Semi=Pistol||Who.bSemi;
    auto& Side=Who.Worn.Details[FogStore::SideSlot];
    if(bFollowing&&Semi)return false;
    if(Who.NextSignal>S.Elapsed)return !Semi&&Who.Charge>0;
    // Only the local perception callback can propose a cast. A runner
    // cannot query distant actors, spawn supplies or bypass the handoff.
    if(Id&&Who.Pilot.IsValid()&&Who.Exit<0&&Body->Clock()-Body->LastCast>5.f&&
        !Who.bMail&&!Who.bEcho&&!Body->Transit.IsBusy()&&Body->GetCharacterMovement()->IsMovingOnGround())
    {
        const float Gap=Who.Pilot->ContactRange();
        const bool Low=Gap>395&&Gap<560;
        const bool High=Gap>=760&&Gap<=1230;
        if(Low||High)
        {
            const int K=High&&Who.Worn.Pouches.Contains(FogStore::Wake)?FogStore::Wake:FogStore::Whitecap;
            if(Who.Worn.Pouches.Contains(K))
            {
                const auto Eye=Body->FieldEye();
                const auto Ahead=Body->AimHeading().Vector();
                const FCollisionQueryParams Trace(SCENE_QUERY_STAT(ThrowLane),false,Body);
                const auto Arc=Eye+Ahead*235.+FVector(0,0,Low?-63.:48.);
                if(!GetWorld()->SweepTestByChannel(Eye,Arc,FQuat::Identity,ECC_Visibility,
                    FCollisionShape::MakeSphere(11.f),Trace)&&ReadyToss(Who,K))
                {
                    Who.Toss.bStarted=true;Who.Toss.bLow=Low;
                    return false;
                }
            }
        }
    }
    if(Pistol&&FogStore::Rounds(Side.Seated)<=0)
    {
        if(!Id)Notify(0,Local->KeyName(EKeys::R)+TEXT("   手枪换匣"));
        return false;
    }
    // Let the decision tick choose between a backup and a slow reload.
    if(!Pistol&&Who.Charge<=0)return false;
    if(!Id&&!Pistol&&(Body->Pose.SwitchHands>.05f||Body->Pose.Carry<.5f||Body->Pose.Sling>.05f))return false;

    // The view only selects a destination. Animation supplies the one origin
    // used for travel, collision, visible trails and observer playback.
    auto* Active=Pistol?Body->SideFrame.Get():Body->LinkProp.Get();
    if(!Active||!Active->IsVisible())return false;
    const FVector From=Body->SignalPoint();
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(FogSignal),false,Body);
    FHitResult Hit;
    const FVector Anchor=Body->FootPoint()+FVector::UpVector*(Body->CameraZ*.83f);
    if(Body->Pose.Crowded>.06f||GetWorld()->LineTraceSingleByChannel(Hit,Anchor,From,ECC_Visibility,Q))
    {
        if(!Id&&Local->MessageEnd<GetWorld()->GetRealTimeSeconds())Notify(Id,TEXT("前方受阻"));
        return false;
    }
    // The reticle defines a fixed point in the virtual play space. No
    // camera hit or shoulder-camera position can move the source or retarget a shot.
    const int SideType=Who.Worn.Rank[FogStore::SideSlot];
    const auto Balance=Pistol?(SideType==1?FogStore::FBalance{48,86,93,80,0,85,76,51,57,4.3f,355}:
        FogStore::FBalance{42,90,92,86,0,78,70,43,64,3.7f,380}):
        FogStore::Balance(Who.Worn.Rank[FogStore::Primary],Who.Worn.Details[FogStore::Primary]);
    const bool HasPose=Body->PoseFrame>0&&GFrameCounter-Body->PoseFrame<=1;
    const FVector Direction=(!Id||HasPose)?(Body->FieldFocus()-From).GetSafeNormal():Body->WeaponHeading().Vector();
    const auto& Pose=Body->Pose;
    const float One=FMath::Max(Pose.Single,Body->bSingleAim?1.f:0.f);
    const float Brace=1.f-.19f*Pose.Crouch-.33f*Pose.Prone;
    const float Instability=1.f+.49f*Body->FieldFatigue+.17f*Pose.Stride+.43f*Pose.Slide;
    const float Aim=Pose.Focus*(1.f-One);
    const float Deviation=FMath::Lerp(.27f,.048f,Aim)*Brace*Instability*
        (1.44f-.0068f*Balance.Stability)+.75f*One+
        1.38f*float(Body->Sprinting())+1.02f*Pose.Slide;
    const float Radius=FMath::Sqrt(FMath::Square(Deviation)+FMath::Square(Balance.MOA/120.f));
    int Shell=Pistol?Side.Seated:Who.MountedSupply(FogStore::Primary);
    int64 RoundOrder=Pistol?Side.SeatedLayers:Who.LoadedLayers;
    const int Fired=FogStore::Unseat(Shell,RoundOrder);
    if(Fired==INDEX_NONE)return false;
    const FVector Forward=S.Random.VRandCone(Direction,FMath::DegreesToRadians(Radius)+Health.Spread());
#if !UE_BUILD_SHIPPING
    if(!Id&&Sighting()&&Local->bTesting&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLaneCheck")))
        Local->LaneSample(From,Direction,Forward);
#endif
    FFogPulse P;P.Source=Id;P.Travel=Forward*(100.f*Balance.Velocity);P.At=From;
    P.Family=Fired;P.Rating=Pistol?1:Who.Worn.Rank[FogStore::Primary];P.Style=Pistol?0:Who.Worn.RifleStyle();
    S.Pulses.Add(P);
    const float Support=Brace*Instability*(1.f-.13f*Aim)*(1.f+1.58f*One);
    if(!Id)Body->SeatShot();
    Body->Recoil.Fire(Balance.Vertical,Balance.Horizontal,Balance.Stability,Support,Pose.HandSide,
        Body->Clock()-Body->LastFieldSend,Id*11+P.Rating*7);
    if(Pistol){Side.Seated=Shell;Side.SeatedLayers=RoundOrder;}
    else
    {
        Who.LoadedLayers=RoundOrder;
        Who.Charge=FogStore::Rounds(Shell);
        Who.LoadedType=FogStore::Family(Shell);
    }
    // Preserve fractional frame time. A hitch must never bank several shots.
    const float Step=Balance.ShotInterval();
    const float Carry=bFollowing?FMath::Clamp(S.Elapsed-Who.NextSignal,0.f,.5f*Step):0.f;
    Who.NextSignal=S.Elapsed+Step-Carry;
    if(Id==0){++S.Sent;if(!Pistol)Who.CountView.Fired(S.Elapsed);}
    Body->LastFieldSend=Body->Clock();
    Body->FlashShot(P.Style,Fired,Step);
    FireSound(Who,From);
    return Who.Charge>0&&!Semi;
}
void AFogRun::TickPulses(float Dt)
{
    auto& S=R();
    if(ShotFX)ShotFX->Advance(Dt);
    for(int32 I=S.Trails.Num()-1;I>=0;--I)
    {
        S.Trails[I].Fade-=Dt;
        if(S.Trails[I].Fade<=0)S.Trails.RemoveAtSwap(I);
    }
    for(int32 I=S.Pulses.Num()-1;I>=0;--I)
    {
        auto& P=S.Pulses[I];
        const FVector To=P.At+P.Travel*Dt;
        FHitResult Hit;
        const auto* Source=S.Runners[P.Source].Body.Get();
        const bool Touch=GetWorld()->SweepSingleByChannel(Hit,P.At,To,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeSphere(3.5f),FCollisionQueryParams(SCENE_QUERY_STAT(FogFlight),false,Source));
        int32 Victim=-1;
        if(Touch&&Hit.GetActor())
            for(const auto& Candidate:S.Runners)
                if(Candidate.Id!=P.Source&&Candidate.IsActive()&&Candidate.Body.Get()==Hit.GetActor()){Victim=Candidate.Id;break;}
        if(!SharedRound&&P.Source!=0&&Victim!=0&&!P.bNearPlayer&&Player().IsActive()&&Player().Body.IsValid())
        {
            const auto* Me=Player().Body.Get();
            const FVector Centre=Me->GetActorLocation();
            const auto Pass=FMath::ClosestPointOnSegment(Centre,P.At,Touch?Hit.ImpactPoint:To);
            FCollisionQueryParams Cover(SCENE_QUERY_STAT(FogPressure),false,Me);
            Cover.AddIgnoredActor(Source);
            if(FVector::DistSquared(Centre,Pass)<100.*100.&&
                !GetWorld()->LineTraceTestByChannel(Centre,Pass,ECC_Visibility,Cover))
            {
                P.bNearPlayer=true;
                Player().Condition.Sim.Incoming(false);
            }
        }
        S.Trails.Add({P.At,Touch?Hit.ImpactPoint:To,UFogShotFX::TraceLife,P.Source,Victim>=0});
        if(Touch||P.Age+Dt>.255f)
        {
            const int32 SourceIndex=P.Source;
            const FVector TravelDirection=P.Travel.GetSafeNormal();
            const int32 Family=P.Family,Rating=P.Rating,Style=P.Style;
            int32 Site=INDEX_NONE;
            const auto Zone=Victim>=0?FogStore::Region(S.Runners[Victim].Body.Get(),Hit.ImpactPoint,P.Travel,&Site):EFogZone::Side;
            if(Touch)S.AgeOnContact=P.Age+Dt*Hit.Time;
            if(Touch&&Sighting())StrikePlate(Hit);
            S.Pulses.RemoveAtSwap(I);
            if(Victim>=0)
            {
                // Tag can retire the struck pawn. Check the physical viewpoint first.
                const bool Visible=Victim!=0&&ShotFX&&(!SharedRound||!S.Runners[SourceIndex].Together(S.Runners[Victim]))&&ShotFX->CanSeeStrike(Hit);
                Tag(Victim,SourceIndex,Zone,Family,Rating,Style,Site,TravelDirection);
                if(Visible&&!S.bEnded&&S.Runners.IsValidIndex(Victim))
                {
                    const auto& Target=S.Runners[Victim];
                    ShotFX->Clothing(Hit.ImpactPoint,TravelDirection,
                        Target.LastStopped>0,Target.bLastThrough);
                }
            }
            else if(Touch)
            {
                ++S.Blocks;
                if(ShotFX)ShotFX->Contact(Hit,TravelDirection);
                if(InFreightYard())StrikeReceiver(Hit);
            }
            if(S.bEnded)return;
        }
        else{P.At=To;P.Age+=Dt;}
    }
    if(ShotFX&&Local&&Local->Runner())ShotFX->Draw(S.Trails,Local->Runner()->FieldEye());
}
// A living runner gives at the struck shoulder or knee. Only the pose reacts.
// Keep the capsule, input, aim decision and actual damage independent of this.
void ARidgeCharacter::ReactToImpact(FVector Incoming,int32 Site,float Harm,float Stopped)
{
    if((Harm<=0.f&&Stopped<=0.f)||!bFieldRunner||bMannequin)return;
    using B=FFogBodyState;
    const bool Leg=Site>=B::ThighL&&Site<B::Count;
    const bool HeadHit=Site==B::Head;
    const double LimbSide=Site==B::ArmL||Site==B::ThighL||Site==B::ShinL?-1.:
        Site==B::ArmR||Site==B::ThighR||Site==B::ShinR?1.:0.;
    auto D=GetActorQuat().UnrotateVector(Incoming).GetSafeNormal2D();
    if(D.IsNearlyZero())D=FVector(-1,0,0);
    const double Strength=.26+.77*FMath::Clamp(Harm/32.f,0.f,1.f)+.18*FMath::Clamp(Stopped/40.f,0.f,1.f);
    const double Pitch=Leg?-5.5:Site==B::Abdomen?-8.:-D.X*(HeadHit?7.2:5.8);
    const double Twist=-LimbSide*D.X*(Leg?4.4:10.6)+D.Y*2.9;
    const double Roll=6.8*D.Y+LimbSide*(Leg?4.1:2.);
    // Analytic damped springs. Consecutive impacts blend instead of resetting
    // a clip or accumulating an unbounded rotation in a burst.
    auto& Bend=Pose.ImpactTurn;
    auto& Load=Pose.ImpactLoad;
    Bend.Rate=(Bend.Rate+FVector(Pitch,Twist,Roll)*(38.*Strength)).GetClampedToMaxSize(545.);
    Load.Rate=(Load.Rate+FVector(Leg?5.7:1.76,HeadHit?11.5:3.8,Leg?.4:1.4)*(34.*Strength)).GetClampedToMaxSize(411.);
}

void AFogRun::Tag(int32 Victim,int32 From,EFogZone Zone,int32 Family,int32 Rating,int32 Style,int32 Site,FVector Incoming)
{
    auto& S=R();
    if(Victim==From||!S.Runners.IsValidIndex(Victim)||!S.Runners.IsValidIndex(From)||S.bEnded)return;
    auto& Target=S.Runners[Victim];
    auto& Author=S.Runners[From];
    if(!Target.IsActive()||(SharedRound&&Author.Together(Target)))return;
    EndHaul(Victim);
    const bool Blade=Family==Fog::KnifeHit;
    const auto Result=Blade?FogStore::Absorb(Target.Worn,Zone,21,0):
        FogStore::Impact(Target.Worn,Zone,Family,Rating?Rating:Author.Worn.Rank[FogStore::Primary]);
    Target.LastZone=int(Zone);Target.LastFamily=Family;
    Target.LastDamage=Result.Damage;Target.LastStopped=Result.Stopped;Target.bLastThrough=Result.bThrough;
    if(Site==INDEX_NONE)Site=Zone==EFogZone::Head?FFogBodyState::Head:Zone==EFogZone::Limb?FFogBodyState::ArmL:FFogBodyState::Thorax;
    Target.Condition.Sim.S.HP=Target.Link;
    Target.Condition.Hit(Site,Result.Damage,Result.bThrough||Result.Stopped==0);
    if(Result.Damage>0)Target.Condition.LastSource=From;
    Target.Link=Target.Condition.Sim.S.bDead?0.f:float(Target.Condition.Sim.S.HP);
    Target.LastHit=S.Elapsed;
    if(SharedRound)
    {
        if(Target.Body.IsValid())
        {
            auto& Aid=*Target.Body->Buddy;
            Aid.Struck(Incoming.GetSafeNormal(),Site,Result.Damage,Result.Stopped);
            if(Aid.Busy())Aid.Release(*this);
        }
        if(Target.Link<=0.f){++Author.Tags;LeaveCrew(Target,EFogOutcome::Lost);}
        return;
    }
    if(Victim&&Target.Link>0.f&&Target.Body.IsValid())
    {
        if(Incoming.IsNearlyZero())
            Incoming=Target.Body->FootPoint()-(Author.Body.IsValid()?Author.Body->FootPoint():Author.LastSafe);
        Target.Body->ReactToImpact(Incoming,Site,Result.Damage,Result.Stopped);
    }
    if(Victim==0&&Target.Activity==EFogActivity::Search&&Local&&Local->Page==EFogPage::Transfer)
    {
        Local->ViewPage(EFogPage::Field);
        if(Local->bWasActive&&Target.Link>0.f)Local->SetCapture(true);
    }
    if(Target.Activity==EFogActivity::PackRounds||Target.Activity==EFogActivity::Mend||Target.Activity==EFogActivity::Search||Target.Activity==EFogActivity::Transcribe||
        Target.Activity==EFogActivity::PickShelf)Abort(Target);
    if(From==0)
    {
        ++S.Hits;
        if(Local&&Local->DebugField())
        {
            S.LastTag=S.Elapsed;
            if(Author.Body.IsValid())Author.Body->Cue(TEXT("snap"),.37f,1.48f);
        }
    }
    else ++S.AIHits;
    if(Victim==0)
    {
        S.LossAt=Author.Body.IsValid()?Author.Body->FootPoint():Author.LastSafe;
        S.RecentLoss=S.Elapsed; S.LastOpponent=From;
        SignalCue(Target,Result.Stopped>0?TEXT("block"):TEXT("impact"),.64f);
        const bool Available=Target.RushReady<=S.Elapsed&&Target.Body.IsValid()&&
            Target.Body->Vitals->Status.Stamina>=FFogRunner::RushCost;
        if(Local&&Local->DebugField())Notify(0,FString::Printf(TEXT("%s   %s −%d   %s"),*S.NameOf(From),FogStore::ZoneName(Zone),Result.Damage,
            Available?TEXT("X 急行   4 急救"):TEXT("4 急救")));
    }
    if(Target.Link<=0)
    {
        if(Target.Body.IsValid())
        {
            const FVector Source=Author.Body.IsValid()?Author.Body->FootPoint():Author.LastSafe;
            const auto Direction=(Target.Body->FootPoint()-Source).GetSafeNormal2D();
            double Strength=65.;
            if(!Blade)
            {
                const auto& Effect=FogStore::Series(Family);
                Strength=FMath::Clamp((Effect.Damage+.5*Effect.Penetration)*4.2,65.,210.);
            }
            Target.FallPush=Direction*Strength;
        }
        ++Author.Tags;
        if(!Blade&&(Style==INDEX_NONE?Author.Worn.RifleStyle():Style)==2)Author.MarkedTags=FMath::Min(3,Author.MarkedTags+1);
        if(From==0&&Local&&Local->DebugField()){S.RecentBreak=S.Elapsed;Notify(0,S.NameOf(Victim)+TEXT(" 已倒下。"));}
        Resolve(Target,EFogOutcome::Lost);
    }
}
