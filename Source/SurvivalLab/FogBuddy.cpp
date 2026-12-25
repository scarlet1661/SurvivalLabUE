#include "FogBuddy.h"
#include "Algo/Count.h"
#include "FogRun.h"
#include "FogParty.h"
#include "FogWatch.h"
#include "FogFieldFocus.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "ClinicBody.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

UFogBuddy::UFogBuddy()
{
    SetIsReplicatedByDefault(true);
    TowLocation=FVector::ZeroVector;
}
void UFogBuddy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UFogBuddy,Mark);
    DOREPLIFETIME(UFogBuddy,TowLocation);
    DOREPLIFETIME_CONDITION(UFogBuddy,Info,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFogBuddy,Cargo,COND_OwnerOnly);
}
AFogRun* UFogBuddy::Field(const UObject* Object)
{
    auto* World=Object?Object->GetWorld():nullptr;
    if(!World||World->GetNetMode()==NM_Standalone||!World->GetGameInstance())return nullptr;
    auto* V=World->GetGameInstance()->GetSubsystem<UFogVoyage>();
    auto* Run=V?V->ActiveRun.Get():nullptr;
    return Run&&Run->GetWorld()==World&&Run->SharedRound?Run:nullptr;
}
namespace
{
    FFogRunner* Member(AFogRun& Run,int32 Id)
    {
        auto& All=Run.R().Runners;
        if(!All.IsValidIndex(Id))return nullptr;
        auto& W=All[Id];
        return W.IsActive()&&W.Body.IsValid()&&W.Body->GetController()&&W.Body->Pack()?&W:nullptr;
    }
    bool Reachable(ARidgeCharacter& From,ARidgeCharacter& To)
    {
        const auto Here=From.FootPoint(),There=To.FootPoint();
        if(&From==&To||FVector::Dist2D(Here,There)>177.||FMath::Abs(Here.Z-There.Z)>76.)return false;
        FCollisionQueryParams Test(SCENE_QUERY_STAT(FogRescue),false,&From);
        Test.AddIgnoredActor(&To);
        return !From.GetWorld()->LineTraceTestByChannel(From.FieldEye(),To.GetActorLocation(),ECC_Visibility,Test)&&
            !From.GetWorld()->LineTraceTestByChannel(Here+FVector(0,0,38),There+FVector(0,0,38),ECC_Pawn,Test);
    }
    int32 Gate(const AFogRun& Match,const FFogRunner& W)
    {
        const bool Armed=W.Body->Buddy->Mark.bArmed;
        const int32 Id=FFogStock::Gate(Match,*W.Body.Get(),Armed);
        return Armed||Id==INDEX_NONE||Match.Open(Id,W)?Id:INDEX_NONE;
    }
}
namespace
{
    int32 ReachableMate(ARidgeCharacter& Body,double& Best,bool& InNeed)
    {
        const auto& Me=Body.Buddy->Mark;
        const auto Feet=Body.FootPoint();
        const auto View=Body.AimHeading();
        int32 Target=INDEX_NONE;
        for(TActorIterator<ARidgeCharacter> It(Body.GetWorld());It;++It)
        {
            auto* Mate=*It;
            if(!Mate->Buddy||!Mate->Record()||Mate==&Body)continue;
            const auto& Peer=Mate->Buddy->Mark;
            if(Peer.Crew<0||Peer.Crew!=Me.Crew||Peer.Id<0||Peer.Outcome||!Reachable(Body,*Mate))continue;
            const bool Hurt=Peer.bDown||Peer.bAsking;
            const double Cost=FogFieldFocus::Rank(Feet,View,Mate->FootPoint())-(Hurt?38.:0.);
            if(Cost<Best||(Cost==Best&&Peer.Id<Target)){Best=Cost;Target=Peer.Id;InNeed=Hurt;}
        }
        return Target;
    }
}

int32 UFogBuddy::Nearest(ARidgeCharacter& Body)
{
    double Best=MAX_dbl;
    bool InNeed=false;
    return ReachableMate(Body,Best,InNeed);
}

FogFieldFocus::FFocus FogFieldFocus::Crew(const AFogRun& Run,ARidgeCharacter& Body)
{
    FFocus Selected;
    const auto& Aid=*Body.Buddy;
    const auto& Me=Aid.Mark;
    if(Aid.Busy()||(Aid.Cargo.Copy>0&&Aid.Cargo.Copy<100))return Selected;
    double Best=MAX_dbl;
    bool Urgent=false;
    Selected.Mate=ReachableMate(Body,Best,Urgent);
    // A boarding pad stays usable in a group. Looking at a teammate who
    // needs help takes priority over it. An active tow is handled above.
    if(FFogStock::Gate(Run,Body,Me.bArmed)>=0)
    {
        if(!Urgent||(Me.bArmed&&Best>145.))Selected.Mate=INDEX_NONE;
        return Selected;
    }
    if(!Me.bArmed)return Selected;
    const auto Feet=Body.FootPoint();
    const auto View=Body.AimHeading();
    const int Site=FFogStock::Nearby(Run,Body);
    if(Site>=0)
    {
        const double Price=Rank(Feet,View,Run.Spot(Site));
        if(Price<Best){Best=Price;Selected.Mate=INDEX_NONE;Selected.Crate=Site;}
    }
    const auto* Room=UFogParty::Get(Body.GetWorld());
    if(Room&&Room->Brief.CanFile()&&!Room->Brief.Log.Pending()&&Room->Brief.Log.Target()==Room->Field&&
        Aid.Cargo.Copy==0&&Run.NearWatch(Body)&&Rank(Feet,View,FogWatch::Desk(Room->Field).Dial())<Best)
    {
        Selected.Mate=Selected.Crate=INDEX_NONE;
        Selected.bDesk=true;
    }
    return Selected;
}

namespace
{
    FFogAidPreview PlanAid(const FFogRunner& Medic,FFogRunner& Patient)
    {
        FFogAidPreview Result;
        const bool Own=&Medic==&Patient;
        auto& S=Patient.Condition.Sim.S;
        const auto Hands=Medic.Condition.Sim.S.Abilities();
        if(!Hands.bActive||(Own?(!Hands.bLeft&&!Hands.bRight):!Hands.bReload)||!S.Alive()||S.Busy())return Result;
        if(!Own&&S.Abilities().bAwake&&!Patient.Body->Buddy->Mark.bAsking)return Result;
        TGuardValue<bool> Assist(S.bHelp,!Own);
        // Same choice for the hint and for the authoritative, revalidated action.
        for(int32 Item:{FogStore::Patch,FogStore::CareBrace})
        {
            if(Item==FogStore::CareBrace&&!Own&&!S.Abilities().bAwake)break;
            if(!Medic.Worn.Pouches.Contains(Item))continue;
            int32 Score=-1;
            for(int32 Part=0;Part<FFogBodyState::Count;++Part)
            {
                int32 Found=INDEX_NONE;
                const int32 Danger=Patient.Condition.Danger(Part);
                if(Danger<=Score||Patient.Condition.Treatment(Item,Part,Found)<0)continue;
                Result.Patient=Patient.Id;Result.Item=Item;Result.Region=Part;Score=Danger;
            }
            if(Score>=0)return Result;
        }
        if(!Own&&!S.Abilities().bAwake&&S.HP>=20.)
        {
            Result.Patient=Patient.Id;
            if(S.Blackout<=0.)Result.Item=FFogAidPreview::Wake;
        }
        return Result;
    }
}

void UFogBuddy::Order_Implementation(EFogAidOrder Action,int32 Target)
{
    if(Action==EFogAidOrder::Assist||Action==EFogAidOrder::Self)return;
    ReceiveOrder(Action,Target,-1,-1);
}

void UFogBuddy::ConfirmAid_Implementation(int32 Target,int32 PreviewItem,int32 PreviewRegion)
{
    ReceiveOrder(Target==INDEX_NONE?EFogAidOrder::Self:EFogAidOrder::Assist,Target,PreviewItem,PreviewRegion);
}

void UFogBuddy::ReceiveOrder(EFogAidOrder Action,int32 Target,int32 PreviewItem,int32 PreviewRegion)
{
    auto* Run=Field(this);
    if(!Run||!Run->HasAuthority()||!Run->bReady||Run->R().bEnded||(Mark.bArmed&&!Info.bLive))return;
    if(auto* Me=Member(*Run,Mark.Id);Me&&Me->Body.Get()==GetOwner()&&Me->Body->IsPlayerControlled())
    {
        if(Action!=EFogAidOrder::Stop&&Run->R().Elapsed-LastRequest<.12f)return;
        LastRequest=Run->R().Elapsed;
        Request(*Run,Action,Target,PreviewItem,PreviewRegion);
    }
}

void UFogBuddy::Request(AFogRun& Run,EFogAidOrder Action,int32 Target,int32 PreviewItem,int32 PreviewRegion)
{
    auto& Me=Run.R().Runners[Mark.Id];
    auto* Ch=Me.Body.Get();
    auto& Self=Me.Condition.Sim.S;
    auto Deny=[Ch](const TCHAR* Text){Ch->ClientNotice(Text);};
    if(Action==EFogAidOrder::Stop)
    {
        Release(Run);
        return;
    }
    if(Action==EFogAidOrder::Permit&&Self.Alive())
    {
        if(const auto* Party=UFogParty::Get(GetWorld());Party&&Party->bOpposed)return;
        Mark.bAsking=!Mark.bAsking;
        if(!Mark.bAsking)Release(Run);
        Deny(Mark.bAsking?TEXT("已呼叫队友协助"):TEXT("已取消协助"));
        return;
    }
    if(!Self.Abilities().bActive||Ch->Transit.IsBusy()||!Ch->GetCharacterMovement()->IsMovingOnGround()||
        Mark.Helping>=0||Bandager>=0||Mark.bLeaving||Me.Activity!=EFogActivity::None)return;
    if(Action==EFogAidOrder::Evacuate)
    {
        const int GateId=Gate(Run,Me);
        if(GateId<0||!Self.Abilities().bMove)
            return Deny(Mark.bArmed?TEXT("请进入东侧或西侧撤离区"):TEXT("请进入东侧撤离区"));
        auto* Patient=Member(Run,Mark.Pulling);
        if(Mark.Pulling>=0&&(!Patient||!Patient->Condition.Sim.S.bCarried||
            Patient->Body->Buddy->Mark.CarriedBy!=Me.Id||Gate(Run,*Patient)!=GateId))
            return Deny(TEXT("请将伤员一起带进撤离区"));
        auto Begin=[GateId](FFogRunner& W)
        {
            W.Body->Buddy->LeavingAt=GateId;
            W.Exit=GateId;W.Waiting=0;
            W.Condition.Sim.S.bAim=false;
            W.Body->Buddy->Mark.bLeaving=true;
            W.Body->bClose=false;
        };
        Begin(Me);
        if(Patient)Begin(*Patient);
        return;
    }
    const bool Own=Action==EFogAidOrder::Self;
    const auto Hands=Self.Abilities();
    if(Mark.Pulling>=0||Self.Busy())return;
    if(Own?(!Hands.bLeft&&!Hands.bRight):!Hands.bReload)return Deny(TEXT("手臂受伤，无法操作"));
    auto* Patient=Member(Run,Own?Me.Id:Target);
    if(!Patient||(!Own&&(!Me.Together(*Patient)||!Reachable(*Ch,*Patient->Body.Get()))))
        return Deny(TEXT("靠近同组队友并保持视线"));
    auto* Other=Patient->Body->Buddy.Get();
    auto& Sim=Patient->Condition.Sim;
    auto& S=Sim.S;
    if(!S.Alive()||S.Busy()||S.bCarried||Other->Mark.Pulling>=0||Other->Mark.Helping>=0||Other->Bandager>=0||
       Other->Mark.bLeaving||Patient->Activity!=EFogActivity::None||Patient->Body->Transit.IsBusy()||
       !Patient->Body->GetCharacterMovement()->IsMovingOnGround())
        return Deny(TEXT("伤员正在行动"));
    if(!Own&&S.Abilities().bAwake&&!Other->Mark.bAsking)
        return Deny(TEXT("请队友按 H 同意协助"));
    if(Action==EFogAidOrder::Tow)
    {
        S.bHelp=true;
        if(!Sim.Carry(true)){S.bHelp=false;return;}
        Other->Mark.CarriedBy=Me.Id;
        Mark.Pulling=Patient->Id;
        Ch->bClose=false;
        auto* Body=Patient->Body.Get();
        Body->bClose=false;
        Body->Stance=ERidgeStance::Prone;Body->OnRep_Stance();
        Body->GetCharacterMovement()->StopMovementImmediately();
        Body->GetCharacterMovement()->DisableMovement();
        Other->TowLocation=Body->GetActorLocation();
        Ch->bHauling=true;
        Body->ForceNetUpdate();Ch->ForceNetUpdate();
        return;
    }
    if(!Own&&Action!=EFogAidOrder::Assist)return;
    const auto Plan=PlanAid(Me,*Patient);
    if(!Plan.For(Patient->Id))
    {
        if(Plan.Patient==Patient->Id)return; // A live wake timer replaces stale notices.
        return Deny(TEXT("没有适用的急救操作"));
    }
    if(Plan.Item!=PreviewItem||Plan.Region!=PreviewRegion)
        return Deny(TEXT("伤势或快取已变化，请核对后重试"));
    S.bHelp=!Own;
    if(Plan.Item==FFogAidPreview::Wake)WakeTime=1.6f;
    else
    {
        Treatment=Plan.Item;Site=Plan.Region;Cell=Me.Worn.Pouches.IndexOfByKey(Treatment);
        auto& Job=S.Job;
        Job.Item=Patient->Condition.Treatment(Treatment,Site,Wound);
        Job.Region=Site;Job.WoundId=Wound;
        Job.Total=Job.Remaining=FogStore::Product(Treatment).Time*.83;
    }
    AidStoppedUntil=Other->AidStoppedUntil=-1.;
    // A free wake can follow immediately. It must not replace the receipt
    // for the dressing before the other player has seen its cost.
    if(Plan.Item!=FFogAidPreview::Wake)
    {
        AidDoneUntil=Other->AidDoneUntil=-1.;
        Info.RecentAid=Other->Info.RecentAid=Plan;
        Other->Info.bOwnSupply=Own;
        Info.bOwnSupply=true;
    }
    Ch->bClose=false;
    Mark.Helping=Patient->Id;Other->Bandager=Me.Id;
    Ch->ForceNetUpdate();Patient->Body->ForceNetUpdate();
}

void UFogBuddy::Release(AFogRun& Run)
{
    auto& Rows=Run.R().Runners;
    if(!Rows.IsValidIndex(Mark.Id))return;
    const int32 Partner=Mark.Pulling>=0?Mark.Pulling:Mark.CarriedBy>=0?Mark.CarriedBy:Mark.Helping>=0?Mark.Helping:Bandager;
    auto& W=Rows[Mark.Id];
    if(W.Body.Get()!=GetOwner())return;
    auto& Sim=W.Condition.Sim;
    if(Bandager>=0&&Sim.S.Job.Active())
    {
        Sim.Interrupt(nullptr,TEXT("协助中断"));
        AidStoppedUntil=Run.R().Elapsed+1.8;
        if(auto* Helper=Member(Run,Bandager))Helper->Body->Buddy->AidStoppedUntil=AidStoppedUntil;
    }
    if(Sim.S.bCarried)Sim.Carry(false);
    if(Mark.CarriedBy>=0)
    {
        W.Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        W.Body->GetCharacterMovement()->bForceNextFloorCheck=true;
    }
    W.Body->bHauling=false;
    Sim.S.bHelp=false;
    W.Exit=INDEX_NONE;W.Waiting=0;
    Mark.bLeaving=false;
    Mark.CarriedBy=Mark.Pulling=Mark.Helping=Bandager=INDEX_NONE;
    WakeTime=0;Treatment=Site=Wound=Cell=INDEX_NONE;
    W.Body->ForceNetUpdate();
    if(Partner!=W.Id&&Rows.IsValidIndex(Partner)&&Rows[Partner].Body.IsValid())
    {
        auto* Peer=Rows[Partner].Body->Buddy.Get();
        if(Peer->Mark.Pulling==W.Id||Peer->Mark.CarriedBy==W.Id||
            Peer->Mark.Helping==W.Id||Peer->Bandager==W.Id)Peer->Release(Run);
    }
}

void UFogBuddy::Step(AFogRun& Run,FFogRunner& W,float Dt)
{
    auto& State=W.Condition.Sim.S;
    auto* Body=W.Body.Get();
    const auto Ability=State.Abilities();
    const bool Free=Ability.bActive&&!Body->Transit.IsBusy()&&Body->GetCharacterMovement()->IsMovingOnGround();
    if(Mark.CarriedBy>=0)
    {
        auto* Hauler=Member(Run,Mark.CarriedBy);
        if(!State.bCarried||!Hauler||Hauler->Body->Buddy->Mark.Pulling!=W.Id)Release(Run);
        return;
    }
    if(Bandager>=0&&Bandager!=W.Id)
    {
        auto* Aid=Member(Run,Bandager);
        if(!Aid||Aid->Body->Buddy->Mark.Helping!=W.Id)Release(Run);
        return;
    }
    if(Mark.Helping>=0)
    {
        auto* Hurt=Member(Run,Mark.Helping);
        if(!Hurt||!Free||(Hurt==&W?!(Ability.bLeft||Ability.bRight):!Ability.bReload)||Hurt->Body->Buddy->Bandager!=W.Id||
            (!W.Together(*Hurt)&&Hurt!=&W)||Hurt->Body->Transit.IsBusy()||
            (Hurt!=&W&&!Reachable(*Body,*Hurt->Body.Get())))return Release(Run);
        auto& Sim=Hurt->Condition.Sim;
        auto& S=Sim.S;
        if(WakeTime>0)
        {
            if(!S.Alive()||S.Blackout>0||S.HP<20||S.Awareness>=25)return Release(Run);
            if((WakeTime-=Dt)>0)return;
            if(Sim.Assist())++W.Saves;
        }
        else
        {
            auto& Job=S.Job;
            if(!Job.Active()||!S.Alive()||!W.Worn.Pouches.IsValidIndex(Cell)||W.Worn.Pouches[Cell]!=Treatment||
               Job.Region!=Site||Job.WoundId!=Wound)return Release(Run);
            if(Job.Remaining>0.)return;
            int32 Where=Site,Target=Wound;
            if(S.Match(Job.Item,Where,Target,true)&&Where==Site&&Target==Wound)
            {
                W.Worn.RemovePocket(Cell);
                Sim.Complete(nullptr);
                Hurt->Condition.Project();
                Run.ApplyCargo(W);
                AidDoneUntil=Hurt->Body->Buddy->AidDoneUntil=Run.R().Elapsed+2.3;
                if(Hurt!=&W)++W.Saves;
            }
        }
        Release(Run);return;
    }
    FFogRunner* Rider=Member(Run,Mark.Pulling);
    if(Mark.Pulling>=0)
    {
        if(!Free||!Ability.bReload||!Rider||Rider->Body->Buddy->Mark.CarriedBy!=W.Id||!W.Together(*Rider)||
            !Rider->Condition.Sim.S.bCarried)return Release(Run);
        auto* Patient=Rider->Body.Get();
        // Tow along the actual travelled path. A short sweep on the live prone
        // capsule and floor test keep the patient out of walls, pits and crates.
        const FVector Gap=Body->FootPoint()-Patient->FootPoint();
        const double Length=Gap.Size2D();
        if(Length>177.||Length<52.||!Reachable(*Body,*Patient))return Release(Run);
        if(!Mark.bLeaving&&Length>93.)
        {
            const FVector Feet=Patient->FootPoint()+Gap.GetSafeNormal2D()*FMath::Min(Length-93.,Dt*215.);
            FCollisionQueryParams Test(SCENE_QUERY_STAT(RescueGround),false,Body);
            Test.AddIgnoredActor(Patient);
            FHitResult Floor;
            if(!GetWorld()->LineTraceSingleByChannel(Floor,Feet+FVector(0,0,31),Feet-FVector(0,0,32),ECC_Pawn,Test)
               ||Floor.ImpactNormal.Z<.71)return Release(Run);
            FHitResult Block;
            Patient->SetActorLocation(Floor.ImpactPoint+FVector(0,0,Patient->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.),true,&Block);
            if(Block.IsValidBlockingHit()&&Block.ImpactNormal.Z<.7&&Length>135.)return Release(Run);
            Patient->Buddy->TowLocation=Patient->GetActorLocation();
        }
    }
    if(!Mark.bLeaving)return;
    if(!Free||!Ability.bMove||Gate(Run,W)!=W.Exit||(Rider&&(!Rider->Body->Buddy->Mark.bLeaving||Gate(Run,*Rider)!=W.Exit)))
        return Release(Run);
    W.Waiting+=Dt;
    if(Rider)Rider->Waiting=W.Waiting;
    if(W.Waiting<EvacSeconds)return;
    Release(Run);
    if(Rider){++W.Saves;Run.LeaveCrew(*Rider,EFogOutcome::Evacuated);}
    Run.LeaveCrew(W,EFogOutcome::Evacuated);
}
void UFogBuddy::Report(AFogRun& Run,FFogRunner& W)
{
    auto& S=W.Condition.Sim.S;
    Mark.bDown=!S.Abilities().bAwake;
    Mark.Outcome=uint8(W.Outcome);
    if(Mark.bArmed)
    {
        Info.Ammo=W.Charge;
        Info.Spares=0;
        for(int K:W.Worn.Pouches)if(FogStore::IsMag(K)&&FogStore::Rounds(K)>0)++Info.Spares;
        Info.Defeats=FMath::Min(W.Tags,255);
    }
    const int32 Tick=FMath::FloorToInt(Run.R().Elapsed*10.f);
    Info.bUnexamined=W.Condition.Obscured()||S.bUnknown;
    Info.bAidStopped=AidStoppedUntil>Run.R().Elapsed;
    Info.bAidDone=AidDoneUntil>Run.R().Elapsed;
    if(Busy()||W.Activity!=EFogActivity::None)
    {
        Info.Personal={};Info.Assistance={};
    }
    else if(Tick!=Info.Tick)
    {
        Info.Personal=PlanAid(W,W);
        Info.Assistance={};
        if(auto* Mate=Member(Run,Nearest(*W.Body.Get()));Mate&&W.Together(*Mate)&&Mate->Body->Buddy->Bandager<0&&!Mate->Body->Buddy->Mark.bLeaving)
            Info.Assistance=PlanAid(W,*Mate);
    }
    Info.Tick=Tick;
    Info.HP=FMath::CeilToInt(S.HP);
    Info.Awareness=FMath::RoundToInt(S.Awareness);
    Info.Supplies=Algo::Count(W.Worn.Pouches,FogStore::Patch);
    Info.bBleed=S.Bleeding();
    Info.bWake=S.Blackout<=0.&&S.HP>=20.&&Mark.bDown&&!Mark.Outcome;
    Info.bMove=S.Abilities().bMove;
    Info.Rescues=W.Saves;
    Info.Bandager=Bandager;
    // Release clears a cancelled hold. Retain the accepted stop only in
    // the private report sent to the withdrawn rider (including a tow).
    Info.Gate=W.Outcome==EFogOutcome::Evacuated?LeavingAt:W.Exit;
    Info.Bonus=S.bExtracted?int32(S.Credit):0;
    const auto& Care=Mark.Helping>=0?Run.R().Runners[Mark.Helping].Condition.Sim.S.Job:S.Job;
    Info.Region=Care.Active()?Care.Region:-1;
    const auto* Medic=Member(Run,Mark.Helping>=0?W.Id:Bandager);
    Info.ActiveItem=Medic?Medic->Body->Buddy->Treatment:INDEX_NONE;
    const float Progress=Mark.bLeaving?W.Waiting/EvacSeconds:WakeTime>0.f?1.f-WakeTime/1.6f:
        Care.Active()?float(1.-Care.Remaining/FMath::Max(.01,Care.Total)):0.f;
    Info.Phase=FMath::Clamp(FMath::RoundToInt(100*Progress),0,100);
    Mark.Remedy=Mark.Helping>=0?Treatment:INDEX_NONE;
    Mark.Gesture=Mark.Helping>=0?uint8(Info.Phase):0;
    Mark.bWorkingAtDesk=!Mark.Outcome&&!Mark.bDown&&W.Activity==EFogActivity::Transcribe;
}
