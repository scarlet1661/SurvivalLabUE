#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr float Retrieve=.49f,Unclip=.41f,LetGo=.174f,Finish=.58f;

    UStaticMeshComponent* CastPart(AFogRun& Owner,const TCHAR* Key)
    {
        auto* Model=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!ensureMsgf(Model,TEXT("Missing throwable mesh %s"),Key))return nullptr;
        auto* Part=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetStaticMesh(Model);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    }
    const TCHAR* CastName(int Kind){return Kind==FogStore::Wake?TEXT("WakeCast"):TEXT("WhiteCast");}

    // Same wrist axis correction used by the loose cartridges in FogLink.
    bool GripCast(ARidgeCharacter& Ch,FFogToss& Job)
    {
        auto* Body=Ch.GetMesh();
        if(!Body||!Body->GetSkinnedAsset())return false;
        const float Side=Ch.Pose.HandSide;
        const FName Wrist=Side>0?TEXT("Hand_R"):TEXT("Hand_L");
        const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
        const int Joint=Ref.FindBoneIndex(Wrist);
        if(Joint<0)return false;
        FQuat Rest=FQuat::Identity;
        for(int I=Joint;I>=0;I=Ref.GetParentIndex(I))
            Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
        const auto Frame=Rest.Inverse()*Ch.Pose.CastWrist().Inverse();
        if(!Job.Model->AttachToComponent(Body,FAttachmentTransformRules::KeepRelativeTransform,Wrist))return false;
        // Turn the clip away from the palm on both shoulders. The tab has
        // its own grip frame, independent of the asymmetric outer shell.
        const FQuat Shell=FRotator(0.,-Side*45.,0.).Quaternion();
        Job.Model->SetRelativeTransform(FTransform(Frame*Shell,Frame.RotateVector(-Ch.Pose.CastPalm())));
        if(!Job.Tab->AttachToComponent(Job.Model.Get(),FAttachmentTransformRules::KeepRelativeTransform))return false;
        Job.Tab->SetRelativeRotation(Shell.Inverse());
        return true;
    }
}

bool ARidgeController::TossKey(AFogRun& Run,FKey K)
{
    auto& W=Run.Player();
    auto& Job=W.Toss;
    const bool Breaker=K==EKeys::ThumbMouseButton||K==EKeys::Five;
    const bool White=K==EKeys::ThumbMouseButton2||K==EKeys::Six;
    if(Breaker||White)
    {
        const int Kind=Breaker?FogStore::Wake:FogStore::Whitecap;
        if(W.Activity==EFogActivity::Toss)
        {
            if(Job.bReleased)return true;
            const bool Same=Job.Kind==Kind;
            Run.Abort(W);
            if(Same)return true;
        }
        if(Held.Contains(EKeys::MiddleMouseButton)||Held.Contains(EKeys::LeftMouseButton)||Held.Contains(EKeys::J))return true;
        if(Run.ReadyToss(W,Kind))
        {
            Job.bLow=Held.Contains(EKeys::RightMouseButton)||Held.Contains(EKeys::K);
            bSprintLock=bTapSprint=false;
            SyncFieldAim();
        }
        return true;
    }
    if(W.Activity!=EFogActivity::Toss)return false;
    if(K==EKeys::LeftMouseButton||K==EKeys::J)
    {
        if(K==EKeys::LeftMouseButton&&!bCaptured)return false;
        Job.bStarted=true;
        return true;
    }
    if(K==EKeys::RightMouseButton||K==EKeys::K)
    {
        if(!Job.bReleased)Job.bLow=true;
        return true;
    }
    if(K==EKeys::F||K==EKeys::Escape||K==EKeys::G)
    {
        if(!Job.bReleased)Run.Abort(W);
        return true;
    }
    if(K==EKeys::MiddleMouseButton)
    {
        if(Job.bReleased)return true;
        Run.Abort(W);
        return false;
    }
    return K==EKeys::R||K==EKeys::V||K==EKeys::H||K==EKeys::Y||K==EKeys::Three||
        K==EKeys::LeftShift||K==EKeys::RightShift||K==EKeys::X||K==EKeys::Four||K==EKeys::T;
}

bool AFogRun::ReadyToss(FFogRunner& Who,int Kind,int32 Exact)
{
    auto* Ch=Who.Body.Get();
    if(!FogStore::IsCast(Kind)||!bReady||Sighting()||R().bEnded||R().bAway||!Ch||!Who.IsActive()||
        Who.Activity!=EFogActivity::None||Ch->Transit.IsBusy()||Ch->bReturningMagazine||Ch->Pose.SwitchHands>.02f||
        Ch->bHauling||Ch->HandlingKnife()||Ch->UsingSidearm()||Ch->bSingleAim||Ch->bFreeLook||Who.RushUntil>R().Elapsed||
        !Who.Condition.Sim.S.Abilities().bReload)
    {Notify(Who.Id,TEXT("双手空闲后可准备投掷物。"));return false;}
    const int Slot=Exact==INDEX_NONE?Who.Worn.Pouches.IndexOfByKey(Kind):Exact;
    if(!Who.Worn.Pouches.IsValidIndex(Slot)||Who.Worn.Pouches[Slot]!=Kind)
    {
        Notify(Who.Id,Who.BagPieces(Kind)?TEXT("先把投掷物移入口袋或胸挂。"):
            FogStore::Label(Kind)+TEXT("    快取区没有存货"));
        return false;
    }
    const auto Grid=Who.Worn.PocketGrid();
    if(Grid.Tiles.Num()!=Who.Worn.Pouches.Num())return false;
    Who.Worn.PocketCells.Reset();
    for(const auto& Item:Grid.Tiles)Who.Worn.PocketCells.Add(Item.Cell);
    auto& Job=Who.Toss;
    Job={};
    Job.Kind=Kind;Job.Slot=Slot;
    Job.Cell=Who.Worn.PocketCells[Slot];
    Job.Model=CastPart(*this,CastName(Kind));
    Job.Tab=CastPart(*this,TEXT("PullTab06"));
    if(!Job.Model.IsValid()||!Job.Tab.IsValid()||!GripCast(*Ch,Job))
    {StopToss(Who);Notify(Who.Id,TEXT("投掷物模型未就绪。"));return false;}
    Job.Heading=Ch->AimHeading();
    Who.CountView.Stop();
    Ch->Pose.CastTop=Kind==FogStore::Wake?3.35f:5.02f;
    Who.Activity=EFogActivity::Toss;
    Who.ActivityTime=Who.ActivityLeft=Retrieve+Unclip+LetGo;
    SignalCue(Who,TEXT("haulcloth"),.26f);
    return true;
}

void AFogRun::StopToss(FFogRunner& Who)
{
    auto& Job=Who.Toss;
    if(Job.Model.IsValid())Job.Model->DestroyComponent();
    if(Job.Tab.IsValid())Job.Tab->DestroyComponent();
    Job={};
    if(Who.Body.IsValid())
    {
        auto& P=Who.Body->Pose;
        P.CastTop=P.TabDraw=0;
        P.Pinch=P.Wind=P.PitchOut=P.OpenPalm=P.Underarm=0.f;
    }
}

void AFogRun::ProgressToss(FFogRunner& Who,float Dt)
{
    auto& T=Who.Toss;
    auto* Ch=Who.Body.Get();
    auto& P=Ch->Pose;
    const auto& Pockets=Who.Worn;
    if(!T.bFlying&&(!T.Model.IsValid()||!T.Tab.IsValid()||!Pockets.Pouches.IsValidIndex(T.Slot)||
        Pockets.Pouches[T.Slot]!=T.Kind||!Pockets.PocketCells.IsValidIndex(T.Slot)||Pockets.PocketCells[T.Slot]!=T.Cell||
        !Who.Condition.Sim.S.Abilities().bReload||Ch->Transit.IsBusy()))
    {Abort(Who);return;}

    if(Who.Id&&!T.bFlying)
    {
        if(Who.Condition.Sim.S.Dazzle>.28){Abort(Who);return;}
        // Same pull, sling, visible telegraph and release timing as manual input.
        // The hand aims at the last observed heading, never a hidden location.
        if(T.Age>=Retrieve+Unclip+.115f)T.bReleased=true;
    }

    // Lock to the heading on release, after this frame's mouse samples have
    // reached the camera. Time-weight angular speed instead of counting events.
    if(!T.bLocked)
    {
        const auto Aim=Ch->AimHeading();
        const auto Delta=(Aim-T.Heading).GetNormalized();
        const float Speed=FVector2D(Delta.Yaw,Delta.Pitch).Size()/FMath::Max(Dt,.001f);
        T.Flick=FMath::Lerp(T.Flick,FMath::Clamp((Speed-35.f)/355.f,0.f,1.f),1.f-FMath::Exp(-Dt*14.f));
        T.Heading=Aim;
        T.bLocked=T.bReleased;
    }
    T.Age+=Dt;
    const float Step=FMath::Min(Dt,FMath::Max(T.Age-Retrieve,0.f));
    const float Pull=T.Pull;
    if(T.bStarted)T.Pull=FMath::Min(Unclip,T.Pull+Step);
    if(Pull<.245f&&T.Pull>=.245f)SignalCue(Who,TEXT("haulclip"),.32f,1.32f);
    if(T.bReleased&&T.Pull>=Unclip)T.Swing+=FMath::Max(0.f,Step-(Unclip-Pull));
    P.Fetch=FMath::SmoothStep(.19f,Retrieve,T.Age)*(1.f-FMath::SmoothStep(.25f,Finish,T.Swing));
    P.Pinch=FMath::SmoothStep(0.f,.18f,T.Pull)*(1.f-FMath::SmoothStep(.30f,.41f,T.Pull));
    P.Wind=FMath::SmoothStep(.278f,Unclip,T.Pull);
    P.PitchOut=FMath::SmoothStep(0.f,.224f,T.Swing);
    P.OpenPalm=FMath::SmoothStep(.11f,.183f,T.Swing);
    P.Underarm=FMath::FInterpConstantTo(P.Underarm,T.bLow?1.f:0.f,Dt,8.f);
    Who.ActivityLeft=FMath::Max(0.f,Who.ActivityTime-FMath::Min(Retrieve,T.Age)-T.Pull-T.Swing);
    if(!T.bFlying)
    {
        P.TabDraw=FMath::SmoothStep(.18f,.30f,T.Pull);
        // The hand sockets have already been evaluated when the field clock
        // advances in PostPhysics. Keep the moving ring on that same sample.
        const auto* Motion=Cast<USilverMotion>(Ch->GetMesh()->GetAnimInstance());
        const auto& Held=Motion?Motion->EvaluatedPose():P;
        if(!T.Model->IsVisible()&&T.Age>=.345f&&Held.Fetch>=.43f)T.Model->SetVisibility(true,true);
        T.Tab->SetRelativeLocation(T.Tab->GetRelativeRotation().RotateVector(Held.TabLocation()));
        if(Held.TabDraw>=1.f)T.Tab->SetVisibility(false);
        // At 30 Hz the field clock can cross LetGo while the rendered
        // fingers are still closed. Bound the wait for off-screen poses.
        if(T.Swing<LetGo||(Held.OpenPalm<.82f&&T.Swing<.215f))return;
        const FVector Eye=Ch->FieldEye(),Hand=T.Model->GetComponentLocation();
        FHitResult Obstacle;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(TossClearance),false,Ch);
        const bool Blocked=GetWorld()->SweepSingleByChannel(Obstacle,Eye,Hand,FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(4.f),Q);
        if(Blocked||!FMath::IsFinite(Hand.SizeSquared())||FVector::DistSquared(Eye,Hand)>122*122)
        {
            Abort(Who);Notify(Who.Id,TEXT("手前有阻挡    投掷物已收回"));return;
        }
        auto& Shot=R().Flights.AddDefaulted_GetRef();
        Shot.Author=Who.Id;Shot.Kind=T.Kind;Shot.At=Hand;Shot.Spin=T.Model->GetComponentRotation();
        auto Heading=T.Heading.GetNormalized();
        Heading.Pitch=FMath::Clamp(Heading.Pitch+(T.bLow?-6.:13.),-79.,79.);
        const float Power=FMath::Lerp(T.bLow?520.f:1050.f,T.bLow?1100.f:1950.f,T.Flick);
        Shot.Velocity=Heading.Vector()*Power+Ch->GetVelocity()*.42f;
        Shot.Fuse=T.Kind==FogStore::Wake?2.85f:1.62f;
        Shot.Model=T.Model;
        T.Tab->DestroyComponent();T.Tab.Reset();
        Shot.Model->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        T.Model.Reset();T.bFlying=true;
        Who.Worn.RemovePocket(T.Slot);
        Ch->LastCast=Ch->Clock();
        SignalCue(Who,TEXT("haulcloth"),.35f,1.24f);
        ApplyCargo(Who);
    }
    if(T.Swing>=Finish){StopToss(Who);Who.ClearAction();}
}

// Fixed maximum step keeps bounces, flight time and cover checks consistent
// at the common 30/60/120 Hz client rates. Impacts never detonate a prop.
void AFogRun::TickFlights(float Dt)
{
    auto& S=R();
    for(int I=S.Flights.Num()-1;I>=0;--I)
    {
        auto& Shot=S.Flights[I];
        const bool White=Shot.Kind==FogStore::Whitecap;
        auto Play=[&](FName Key,float Gain,float Rate)
        {
            if(auto* Wave=FieldSounds.FindRef(Key).Get())
                UGameplayStatics::PlaySoundAtLocation(this,Wave,Shot.At,FRotator::ZeroRotator,
                    Gain,Rate,0.f,ReportFalloff);
        };
        if(Shot.Age<Shot.Fuse)
        {
            if(!Shot.Model.IsValid()||Shot.Model->GetOwner()!=this)
            {
                Shot.Model=CastPart(*this,CastName(Shot.Kind));
                if(Shot.Model.IsValid())Shot.Model->SetVisibility(true);
            }
            FCollisionQueryParams Checks(SCENE_QUERY_STAT(CastFlight),false);
            if(S.Runners.IsValidIndex(Shot.Author))Checks.AddIgnoredActor(S.Runners[Shot.Author].Body.Get());
            float Left=FMath::Min(Dt,Shot.Fuse-Shot.Age);
            while(Left>.000001f&&!Shot.bResting)
            {
                const float Step=FMath::Min(Left,1.f/120.f);
                Left-=Step;
                const FVector Gravity(0,0,GetWorld()->GetGravityZ());
                const FVector Next=Shot.At+Shot.Velocity*Step+Gravity*(.5f*Step*Step);
                Shot.Velocity+=Gravity*Step;
                Shot.Spin+=FRotator(513,193,147)*Step;
                FHitResult Hit;
                if(!GetWorld()->SweepSingleByChannel(Hit,Shot.At,Next,FQuat::Identity,ECC_Pawn,
                   FCollisionShape::MakeSphere(3.65f),Checks))
                {
                    Shot.At=Next;
                    continue;
                }
                const auto N=Hit.Normal.GetSafeNormal();
                Shot.At=Hit.Location+N*(.18+Hit.PenetrationDepth);
                const double Speed=Shot.Velocity|N;
                if(Speed<0)
                {
                    Shot.Velocity=.68*(Shot.Velocity-N*Speed)-N*(Speed*.36);
                    ++Shot.Bounces;
                    if(Speed< -90.)Play(TEXT("casthit"),FMath::Clamp(float(-Speed*.00047),.062f,.27f),White?1.54f:1.19f);
                }
                if(N.Z>.73&&Shot.Velocity.SizeSquared()<75.*75.)
                {
                    Shot.Velocity=FVector::ZeroVector;
                    Shot.Spin.Pitch=90.;
                    Shot.bResting=true;
                }
            }
            if(Shot.Model.IsValid())Shot.Model->SetWorldLocationAndRotation(Shot.At,Shot.Spin);
            Shot.Age+=Dt;
            if(Shot.Age<Shot.Fuse)continue;
            if(Shot.Model.IsValid())Shot.Model->DestroyComponent();
            Shot.Model.Reset();
            Play(White?TEXT("flashcast"):TEXT("wakecast"),.84f,1.f);
            auto* Light=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(true);
            Light->SetLightColor(White?FLinearColor(.78f,.87f,1.f):FLinearColor(1.f,.54f,.25f));
            Light->SetAttenuationRadius(White?750.f:530.f);
            Light->SetWorldLocation(Shot.At+FVector(0,0,8));
            Light->RegisterComponent();
            Shot.Light=Light;
            Burst(Shot);
            if(S.bEnded)
            {
                Light->DestroyComponent();
                return;
            }
        }
        else Shot.Age+=Dt;
        const float Fade=1.f-FMath::Clamp((Shot.Age-Shot.Fuse)/.19f,0.f,1.f);
        if(Shot.Light.IsValid())Shot.Light->SetIntensity((White?69000.f:41000.f)*Fade*Fade);
        if(Fade<=0)
        {
            if(Shot.Light.IsValid())Shot.Light->DestroyComponent();
            S.Flights.RemoveAtSwap(I);
        }
    }
}

void AFogRun::Burst(const FFogFlight& Shot)
{
    auto& S=R();
    // The local player is resolved last. Ending the mission must not suppress
    // other casualties from the very same event.
    for(int I=S.Runners.Num()-1;I>=0;--I)
    {
        auto& W=S.Runners[I];
        auto* Ch=W.Body.Get();
        if(!W.IsActive()||!Ch||!W.Condition.Sim.S.Alive())continue;
        const FVector ToEye=Shot.At-Ch->FieldEye();
        if(ToEye.SizeSquared()>880.*880.)continue;
        const FCollisionQueryParams Cover(SCENE_QUERY_STAT(CastCover),false,Ch);
        auto Sees=[&](FVector At)
        {
            return !GetWorld()->LineTraceTestByChannel(Shot.At,At,ECC_Visibility,Cover);
        };
        if(Shot.Kind==FogStore::Whitecap)
        {
            if(!Sees(Ch->FieldEye()))continue;
            const double Facing=ToEye.GetSafeNormal()|Ch->AimHeading().Vector();
            W.Condition.Sim.Flash(ToEye.Size()*.01,Facing);
            if(I==0&&W.Condition.Sim.S.Dazzle>.25)FieldCue(TEXT("searing"),.12f,.97f);
            continue;
        }
        const auto Chest=Ch->GetMesh()->GetSocketLocation(TEXT("Chest"));
        const auto Legs=Ch->FootPoint()+FVector(0,0,24);
        const FVector Out=Chest-Shot.At;
        const double Range=FVector::Distance(Legs,Shot.At);
        if(Range>=540.)continue;
        const bool Upper=Sees(Chest),Lower=Sees(Legs);
        if(!Upper&&!Lower)continue;
        const float Force=FMath::Clamp(1.f-float(Range/540.),0.f,1.f);
        const int Shock=FMath::CeilToInt(142.f*Force*Force+18.f*Force);
        const auto Bearing=Out.GetSafeNormal2D();
        const double Facing=-(Bearing|Ch->GetActorForwardVector());
        const auto Zone=Facing>.5?EFogZone::Front:Facing<-.5?EFogZone::Back:EFogZone::Side;
        FFogImpact Vest;
        if(Upper)Vest=FogStore::Absorb(W.Worn,Zone,FMath::RoundToInt(Shock*.34f),1);
        const int Hurt=Lower?FMath::CeilToInt(Shock*.66f):0;
        if(!Vest.Damage&&!Hurt&&!Vest.Stopped)continue;
        W.LastZone=int(Upper?Zone:EFogZone::Limb);W.LastFamily=-2;
        W.LastDamage=Vest.Damage+Hurt;W.LastStopped=Vest.Stopped;W.bLastThrough=Vest.bThrough;
        const int LegSite=(Bearing|Ch->GetActorRightVector())>0?FFogBodyState::ThighL:FFogBodyState::ThighR;
        W.Condition.Sim.S.HP=W.Link;
        if(Upper)W.Condition.Hit(FFogBodyState::Thorax,Vest.Damage,Vest.bThrough||!Vest.Stopped);
        if(Hurt>0)W.Condition.Hit(LegSite,Hurt,true);
        W.Link=W.Condition.Sim.S.bDead?0.f:float(W.Condition.Sim.S.HP);
        if(I&&W.Link>0.f)Ch->ReactToImpact(Bearing,Hurt>Vest.Damage?LegSite:FFogBodyState::Thorax,W.LastDamage,W.LastStopped);
        W.LastHit=S.Elapsed;
        if(W.LastDamage>0)W.Condition.LastSource=Shot.Author;
        if(!I)
        {
            EndHaul();
            S.LossAt=Shot.At;S.RecentLoss=S.Elapsed;S.LastOpponent=Shot.Author?Shot.Author:INDEX_NONE;
            if(W.Activity==EFogActivity::Search&&Local->Page==EFogPage::Transfer)
            {
                Local->ViewPage(EFogPage::Field);
                if(Local->bWasActive&&W.Link>0.f)Local->SetCapture(true);
            }
        }
        if(W.Activity!=EFogActivity::None)Abort(W);
        SignalCue(W,TEXT("impact"),.42f);
        if(W.Link>0)continue;
        W.FallPush=(Bearing+FVector(0,0,.21))*(72.f+161.f*Force);
        if(I!=Shot.Author&&S.Runners.IsValidIndex(Shot.Author))++S.Runners[Shot.Author].Tags;
        Resolve(W,EFogOutcome::Lost);
    }
}
