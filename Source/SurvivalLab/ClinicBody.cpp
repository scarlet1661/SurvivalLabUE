#include "ClinicBody.h"
#include "ClinicControl.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "RidgeSession.h"
#include "ClinicRig.h"
#include "Components/CapsuleComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

UClinicShelf::UClinicShelf(){SetIsReplicatedByDefault(true);}
void UClinicShelf::BeginPlay()
{
    Super::BeginPlay();
    if(auto* Tuned=GetWorld()->GetSubsystem<UClinicRules>();Tuned&&Tuned->bReady&&Tuned->bTraining)
    {
        Rules=&Tuned->Data;
        if(GetOwner()->HasAuthority())Kit.Reset(*Rules);
    }
}
void UClinicShelf::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UClinicShelf,Kit,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UClinicShelf,Revision,COND_OwnerOnly);
}
void UClinicShelf::Changed()
{
    ++Revision;
    GetOwner()->ForceNetUpdate();
}
int32 UClinicShelf::SupplyGrams()const{return Rules?Kit.Grams(*Rules):0;}
bool UClinicShelf::Take(int32 Kind)
{
    if(!Rules||!GetOwner()->HasAuthority()||!Kit.Collect(*Rules,Kind))return false;
    Changed();return true;
}

UClinicBody::UClinicBody(){SetIsReplicatedByDefault(true);}
void UClinicBody::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UClinicBody,Exam);
    DOREPLIFETIME(UClinicBody,Drive);
    DOREPLIFETIME(UClinicBody,Carrier);
    DOREPLIFETIME(UClinicBody,DeathHit);
    DOREPLIFETIME(UClinicBody,Medic);
}

void UClinicBody::BeginPlay()
{
    Super::BeginPlay();
    auto* Tuned=GetWorld()->GetSubsystem<UClinicRules>();
    auto* Body=Cast<ARidgeCharacter>(GetOwner());
    if(!Body||!Tuned||!Tuned->bReady||!Tuned->bTraining)return;
    Rules=&Tuned->Data;
    Spawn=Body->GetActorTransform();
    LatestClock=GetWorld()->GetRealTimeSeconds();
    Peak=Body->FootPoint().Z;
    if(Body->HasAuthority())
    {
        Sim.Start(*Rules,Body->bMannequin,FMath::Rand());
        Publish();
    }
}

void UClinicBody::EndPlay(const EEndPlayReason::Type Why)
{
    if(HasBegunPlay()&&GetOwner()->HasAuthority()&&Rules&&Sim.S.Job.Active())
    {
        Sim.Interrupt(ReservedBag(),TEXT("训练结束"));SyncReservation();
    }
    if(Rig)Rig->Clear();
    Super::EndPlay(Why);
}

void UClinicBody::OnRep_Exam(){NewObservation(Exam);}

FClinicBag* UClinicBody::ReservedBag()const{return Reserved.IsValid()?&Reserved->Kit:nullptr;}
void UClinicBody::SyncReservation()
{
    if(Sim.S.Job.Active())return;
    if(auto* Shelf=Reserved.Get())Shelf->Changed();
    Reserved.Reset();Medic=nullptr;
}

void UClinicBody::ProjectMobility(const FClinicRecord& S)
{
    const auto A=S.Abilities();
    Drive.bReady=true;
    Drive.bMobile=A.bMove;Drive.bRun=A.bSprint;
    Drive.bWalk=A.bWalk;Drive.bClimb=A.bMove&&A.bWalk&&(A.bLeft||A.bRight);
    Drive.bJump=A.bMove&&A.bWalk;
    Drive.bLimp=A.bLimp||A.bInjured;
    Drive.bCrawl=!A.bWalk&&!A.bLimp&&A.bCrawl;
    Drive.bCollapsed=!A.bAwake&&!S.bCarried;
    Drive.bAllow=A.bWeapon&&A.bRight;
    Drive.bHasArm=A.bLeft||A.bRight;
    Drive.bTwoHands=A.bReload;
    Drive.Lost=0;
    if(S.bDummy)for(int I=3;I<S.Parts.Num();++I)if(S.Parts[I].bLost)Drive.Lost|=1<<I;
    Drive.Blur=S.Blur();Drive.Dazzle=S.Dazzle;
    Drive.Darkness=A.bAwake?FMath::Clamp((70.-S.Awareness)/80.,0.,.85):.97f;
    Drive.Sway=A.Sway();
}

void UClinicBody::Publish(bool Urgent)
{
    if(!Rules||!GetOwner()->HasAuthority())return;
    SyncReservation();
    const auto& S=Sim.S;
    ProjectMobility(S);
    if(!Urgent&&LatestClock<NextReport&&Exam.bDead==S.bDead&&Exam.bUnknown==(Sim.RevealAt>=0.))return;
    if(Exam.bDead!=S.bDead)
    {
        DeathHit=FClinicContact();
        if(S.bDead&&Sim.RealNow-Sim.LastHitReal<=.45)DeathHit=Sim.LastHit;
        if(S.bDead&&DeathHit.Ticket==0)DeathHit.Velocity=GetOwner()->GetVelocity();
    }
    Exam=Sim.Snapshot();
    NextReport=LatestClock+(Exam.bInspecting?.033:.10);
    if(Urgent)GetOwner()->ForceNetUpdate();
    OnRep_Exam();
}

bool UClinicBody::ApplyContact(FClinicContact Hit,int32 Penetration,int32 Damage)
{
    if(!GetOwner()->HasAuthority()||!Rules||!Sim.S.bDummy)return false;
    const FClinicHit Result=Sim.Impact(Hit,Penetration,Damage,ReservedBag());
    if(!Result.bValid)return false;
    Publish();return true;
}

bool UClinicBody::UseItem(UClinicShelf* Shelf,int32 ItemId,int32 Region,int32 WoundId,int32 Serial)
{
    if(!Rules||!GetOwner()->HasAuthority()||!Shelf||Shelf->GetWorld()!=GetWorld()||Shelf->Rules!=Rules)return false;
    auto* Staff=Cast<ARidgePlayerState>(Shelf->GetOwner());
    if(!Staff||!Sim.StartJob(ItemId,Region,WoundId,&Shelf->Kit,Serial))return false;
    Medic=Staff;
    if(Serial){Reserved=Shelf;Shelf->Changed();}
    Publish();return true;
}

void UClinicBody::RefitPatient(bool KeepPlates)
{
    if(!Rules||!GetOwner()->HasAuthority()||!Sim.S.bDummy)return;
    Sim.Reset(KeepPlates,false,ReservedBag());
    Carrier=nullptr;
    if(auto* Body=Cast<ARidgeCharacter>(GetOwner()))
    {
        Body->Mirrored=nullptr;
        Body->SetActorHiddenInGame(false);
        Body->Stance=ERidgeStance::Standing;Body->OnRep_Stance();
        Body->SetActorTransform(Spawn,false,nullptr,ETeleportType::TeleportPhysics);
        Body->GetCharacterMovement()->StopMovementImmediately();
    }
    ReleaseTasks();
    Publish();
}

void UClinicBody::OnCourseVisible(bool On)
{
    if(!Rules||!GetOwner()->HasAuthority())return;
    bOnCourse=On;
    if(!On)ReleaseTasks();
}

bool UClinicBody::Seen()const
{
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        const auto* PC=Cast<ARidgeController>(It->Get());
        const auto* Body=PC?PC->Runner():nullptr;
        if(!Body||!Body->Clinical||!Body->Clinical->bOnCourse)return false;
        if(PC->IsLocalController()&&(PC->bMenu||PC->bHelp||PC->bBag||PC->Page!=EFogPage::Field))return false;
    }
    return !Sim.S.bHidden;
}

void UClinicBody::TouchDown(double Bottom)
{
    if(!Rules||!GetOwner()->HasAuthority()||Sim.S.bDummy)return;
    if(!bGround)Sim.Land((Peak-Bottom)/100.);
    bGround=true;Peak=Bottom;
    Publish();
}

void UClinicBody::CheckVitals(ARidgeCharacter& Body,float Dt)
{
    const double Now=GetWorld()->GetRealTimeSeconds();
    const double RealDt=FMath::Max(0.,Now-LatestClock);
    LatestClock=Now;
    auto& S=Sim.S;
    const bool Dummy=Body.bMannequin;
    if(!Dummy&&!Body.Record())return;
    if(Dummy)
    {
        if(Reserved.IsStale()||(!Medic&&S.Job.Active()))Sim.Interrupt(ReservedBag(),TEXT("施助者已离场"));
        UpdateDoll(Body);
    }
    else
    {
        const double Z=Body.FootPoint().Z;
        if(Body.GetCharacterMovement()->IsFalling())
        {
            if(bGround)Peak=Z;
            bGround=false;Peak=FMath::Max(Peak,Z);
        }
        else {Peak=Z;bGround=true;}
        const bool Moving=Body.GetVelocity().Size2D()>8.;
        S.Gait=!Moving?EClinicGait::Rest:Body.Sprinting()?EClinicGait::Sprint:
            Body.Stance==ERidgeStance::Prone?EClinicGait::Crawl:EClinicGait::Walk;
        S.Stance=int(Body.Stance);
        if(Moving)S.bPaused=false;
        auto& Kit=Body.Record()->Shelf->Kit;
        if(Kit.Plate)
        {
            for(int I:{Clinic::Front,Clinic::Rear})
            {
                auto& Pad=S.Pads[I];Pad.bOn=true;
                Pad.Maximum=Kit.Plate==2?120:80;Pad.Tier=Kit.Plate==2?4:3;
                Pad.Current=I==Clinic::Front?Kit.Front:Kit.Rear;
                Pad.Nominal=3.;
            }
        }
        else S.Pads[Clinic::Front].bOn=S.Pads[Clinic::Rear].bOn=false;
    }
    Sim.RealTime(RealDt,Dummy&&S.bDead?Seen():bOnCourse);
    if(S.bDummy||!S.bDead)Sim.Run(Dt,ReservedBag());
    if(!Dummy&&Body.Record())StepWeapon(Body,*Body.Record()->Shelf,RealDt);
    if(!S.bCarried)Carrier=nullptr;
    Publish(Exam.Job.Active()!=S.Job.Active()||Exam.bDead!=S.bDead||Exam.bExtracted!=S.bExtracted||Exam.bHidden!=S.bHidden);
}

void UClinicBody::UpdateDoll(ARidgeCharacter& Body)
{
    auto& S=Sim.S;
    if(S.bCarried&&!IsValid(Carrier))Sim.Carry(false);
    if(S.bCarried)
    {
        Body.GetCharacterMovement()->DisableMovement();
        Body.SetActorLocationAndRotation(Carrier->GetActorLocation()-Carrier->GetActorForwardVector()*26.+FVector(0,0,64),
            Carrier->GetActorRotation()+FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
    }
    else if(S.bHidden||S.bDead)Body.GetCharacterMovement()->DisableMovement();
    else if(Body.GetCharacterMovement()->MovementMode==MOVE_None)Body.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    if(S.bHidden!=Body.IsHidden())Body.SetActorHiddenInGame(S.bHidden);
    if(S.bHidden||S.bCarried||S.bDead)Body.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    else if(Body.GetCapsuleComponent()->GetCollisionEnabled()==ECollisionEnabled::NoCollision)
        Body.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void UClinicBody::Update(ARidgeCharacter& Body,float Dt)
{
    if(!Rules||Body.bFieldRunner||(!Body.bMannequin&&!Body.Record()))return;
    if(Body.HasAuthority())CheckVitals(Body,Dt);
    if(!Operational())return;
    if(Body.bMannequin)
    {
        const auto Target=Drive.bCollapsed||Drive.bCrawl||Exam.bCarried?ERidgeStance::Prone:ERidgeStance(FMath::Clamp(Exam.Stance,0,2));
        if(Body.HasAuthority()&&!Exam.bDead&&Body.Stance!=Target){Body.Stance=Target;Body.OnRep_Stance();}
    }
    else if((Drive.bCollapsed||Drive.bCrawl)&&Body.Stance!=ERidgeStance::Prone&&!Body.Transit.IsBusy()&&Body.HasAuthority())
    {
        Body.Stance=ERidgeStance::Prone;Body.OnRep_Stance();
    }
    if(GetNetMode()!=NM_DedicatedServer)
    {
        if(!Body.bMannequin&&!Body.bFitting)DrawKit(Body);
        if(Body.bMannequin)UpdateRig(Body,Dt);
    }
}
