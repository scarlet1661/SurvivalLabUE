#include "ClinicBody.h"
#include "ClinicControl.h"
#include "ClinicShell.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    bool MayPresent(const ARidgeCharacter& Body,const FClinicDrive& State)
    {
        return State.bAllow&&State.Slot>=0&&!State.bAction&&!Body.Transit.IsBusy()&&!Body.bFreeLook&&
            !Body.Reach&&Body.Pose.Crowded<.80f;
    }
}
void UClinicBody::ReleaseTasks()
{
    bHeldAim=false;Drive.bAim=false;
    Drive.Brake=0.;Drive.Focus=0.;Sim.S.bAim=false;
}

void UClinicBody::Raise(ARidgeCharacter& Body,bool On)
{
    if(!GetOwner()->HasAuthority()||!Rules)return;
    const bool Up=On&&bOnCourse&&MayPresent(Body,Drive);
    if(bHeldAim==Up)return;
    const auto Skills=Sim.S.Abilities();
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Up)
    {
        const bool Run=Body.Sprinting()||Body.GetVelocity().Size2D()>316.;
        StartADS=Now;Drive.Brake=Run?.26f:0.f;
        AimLength=Skills.ADSIn(Run);Drive.Measured=0;
    }
    else
    {
        StartOut=Now;Drive.Brake=0;
        AimLength=Skills.ADSOut();Drive.OutTime=0;
    }
    bHeldAim=Drive.bAim=Sim.S.bAim=Up;
    Body.ForceNetUpdate();
}

bool UClinicBody::StartReload()
{
    auto* User=Cast<ARidgeCharacter>(GetOwner());
    if(!User||!Rules||!User->HasAuthority()||!bOnCourse||!User->Record()||User->Transit.IsBusy()||!Drive.bTwoHands||Drive.Slot<0)return false;
    auto& Bag=User->Record()->Shelf->Kit;
    if(!Bag.Loaded.IsValidIndex(Drive.Slot)||Bag.Loaded[Drive.Slot]>=Bag.Profiles[Drive.Slot].Capacity)return false;
    if(Drive.bAction)
    {
        if(Drive.Phase>.30f||Drive.bFast)return false;
        Drive.bFast=true;
        ReloadAge=Drive.Phase*.96;
    }
    else
    {
        Raise(*User,false);Drive.bAction=true;Drive.bFast=false;
        Drive.bAnxious=Sim.S.Adrenaline>0.;
        ReloadAge=0.;Drive.Phase=0.;Sim.S.bActing=true;
    }
    User->ForceNetUpdate();
    return true;
}

void UClinicBody::StepWeapon(ARidgeCharacter& Body,UClinicShelf& Shelf,double Dt)
{
    auto& Bag=Shelf.Kit;
    if(!Sim.S.Alive()||!Drive.bAllow)
    {
        ReleaseTasks();
        if(!Sim.S.Alive()){Drive.Slot=-1;Sim.S.bHolding=false;}
    }
    if(Drive.bAction)
    {
        const bool Blocked=!Drive.bTwoHands||Body.Transit.IsBusy()||!Bag.Loaded.IsValidIndex(Drive.Slot);
        ReloadAge+=Dt;
        const double Duration=Drive.bFast?.96:1.64;
        Drive.Phase=Clinic::Sat(ReloadAge/Duration);
        if(Blocked||ReloadAge+1.e-6>=Duration)
        {
            if(!Blocked)
            {
                Bag.Loaded[Drive.Slot]=Bag.Profiles[Drive.Slot].Capacity;
                Shelf.Changed();
            }
            Drive.bAction=Sim.S.bActing=false;Drive.Phase=-1.f;
            Body.ForceNetUpdate();
        }
    }
    if(bHeldAim&&(!MayPresent(Body,Drive)||!bOnCourse))Raise(Body,false);
    const double Now=GetWorld()->GetRealTimeSeconds();
    Drive.Pulse=float(Clinic::Sat((Now-ShotAt)*6.));
    Drive.Kick=Drive.Pulse>=1.f?0.f:FMath::Sin(Drive.Pulse*UE_PI)*FMath::Exp(-1.4f*Drive.Pulse);
    double Remaining=Dt;
    if(Drive.Brake>0.)
    {
        const double Taken=FMath::Min(double(Drive.Brake),Remaining);
        Drive.Brake=FMath::Max(0.,Drive.Brake-Taken);
        Remaining-=Taken;
    }
    const float Before=Drive.Focus;
    Drive.Focus=Clinic::Sat(Before+(bHeldAim?1.:-1.)*Remaining/AimLength);
    if(Before<1.f&&Drive.Focus>=1.f)Drive.Measured=Now-StartADS;
    if(Before>0.f&&Drive.Focus<=0.f)Drive.OutTime=Now-StartOut;
}

void UClinicBody::DrawKit(ARidgeCharacter& Body)
{
    const int Index=Drive.Slot;
    if(Index>=0)
    {
        Body.BindFieldProp();
        if(!Body.LinkProp)return;
        if(LastWeapon!=Index)
        {
            if(Body.IsLocallyControlled()&&Body.IsPlayerControlled())
            {
                Body.View=ERidgeCamera::Eye;
                Body.bClose=false;
            }
            const TCHAR* Name=Index==0?TEXT("HillShade"):Index==1?TEXT("LineLink"):TEXT("TideStone");
            auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
            if(ensure(Shape))Body.LinkProp->SetStaticMesh(Shape);
            Body.WornMagazine=0;
        }
        if(SeenShots!=Drive.Shot)
        {
            SeenShots=Drive.Shot;
            Body.LastFieldSend=Body.Clock();
            Body.Cue(TEXT("send"),.48f,Index==2?1.19f:Index==1?1.07f:.94f);
        }
    }
    if(LastWeapon>=0&&Index<0)
    {
        Body.Pose.ReloadPhase=-1;
        Body.Pose.ExchangeOld=Body.Pose.ExchangeNew=INDEX_NONE;
        Body.RefreshFieldProp();
    }
    LastWeapon=Index;
}

bool UClinicBody::Fire(ARidgeCharacter& Body)
{
    if(!Body.HasAuthority()||!Rules||!bOnCourse||!Body.Record()||!MayPresent(Body,Drive)||Body.Sprinting()||Drive.Brake>0)return false;
    const auto Time=GetWorld()->GetRealTimeSeconds();
    auto* Shelf=Body.Record()->Shelf.Get();
    auto& Kit=Shelf->Kit;
    const int I=Drive.Slot;
    if(I!=Kit.Slot||!Kit.Loaded.IsValidIndex(I)||Kit.Loaded[I]<=0||Time-ShotAt<(I==0?.10:I==1?.085:.165))return false;
    auto* Doll=Body.Partner();
    if(!Doll)return false;
    // The sight picks a convergence point. Check the segment to the muzzle
    // first, then trace only from the actual attachment to that point.
    const auto& Profile=Kit.Profiles[I];
    const FVector Eye=Body.FieldEye();
    const FVector Muzzle=Body.LinkProp&&Body.LinkProp->IsVisible()?Body.SignalPoint():
        Body.Pose.AccessoryTransform(Body.GetMesh(),Body.GetActorQuat()).TransformPosition({46.,0.,8.});
    const auto Aim=Body.FieldFocus();
    const double Base=(.009+Sim.S.Abilities().Spread())*(Body.Stance==ERidgeStance::Prone?.48:Body.Stance==ERidgeStance::Low?.72:1.);
    const double Spread=Base*(I==2?1.27:I==1?.90:1.)*(1.-.96*Drive.Focus);
    const auto Ray=Sim.Stream.VRandCone((Aim-Muzzle).GetSafeNormal(),float(Spread));
    FCollisionQueryParams Trace(SCENE_QUERY_STAT(ClinicRange),true,&Body);Trace.AddIgnoredActor(Doll);
    FHitResult Cover;
    const bool Obstructed=GetWorld()->LineTraceSingleByChannel(Cover,Eye,Muzzle,ECC_Visibility,Trace);
    ShotAt=Time;--Kit.Loaded[I];Drive.Shot++;
    Shelf->Changed();Body.ForceNetUpdate();
    auto& Patient=*Doll->Clinical;
    if(Obstructed||Doll->IsHidden()||!Patient.Sim.S.Alive())return true;
    FVector End=Muzzle+Ray*30000.;
    if(GetWorld()->LineTraceSingleByChannel(Cover,Muzzle,End,ECC_Visibility,Trace))End=Cover.ImpactPoint;
    FClinicContact Hit;
    if(GetWorld()->GetSubsystem<UClinicRules>()->Shell->Touch(*Doll->GetMesh(),Muzzle,End,Patient.Sim.S,Hit))
    {
        Patient.Sim.S.Selection=Hit.Region;Patient.Sim.S.Surface=Hit.Surface;Patient.Sim.S.WoundId=-1;
        Patient.ApplyContact(Hit,Profile.Pen,Profile.Damage);
    }
    return true;
}

void UClinicBody::SupplyPulse(ARidgeCharacter& Body,bool Flash)
{
    if(!Body.HasAuthority()||!Rules||!Body.Record()||GetWorld()->GetRealTimeSeconds()<NextPulse)return;
    auto* Dummy=Body.Partner();
    if(!Dummy)return;
    NextPulse=GetWorld()->GetRealTimeSeconds()+.35;
    const auto Axis=Body.AimHeading().Vector().GetSafeNormal2D();
    const auto Eye=Body.FieldEye();
    const auto At=Body.FootPoint()+Axis*195.+FVector(0,0,43);
    FCollisionQueryParams Trace(SCENE_QUERY_STAT(ClinicPulse),false,&Body);
    Trace.AddIgnoredActor(Dummy);
    FHitResult Stop;
    const FVector Origin=GetWorld()->LineTraceSingleByChannel(Stop,Eye,At,ECC_Visibility,Trace)?
        Stop.ImpactPoint+Stop.ImpactNormal*4.:At;
    for(auto* Who:{&Body,Dummy})
    {
        auto* W=Who->Clinical.Get();
        if(!W||!W->Sim.S.Alive()||Who->IsHidden())continue;
        const FVector Aim=Who==&Body?Eye:Who->GetMesh()->GetSocketLocation(TEXT("Chest"));
        const FVector From=Origin-Aim;
        if(FMath::Abs(From.Z)>=320.||GetWorld()->LineTraceTestByChannel(Origin,Aim,ECC_Visibility,Trace))continue;
        const double Dist=From.Size2D()/100.;
        if(Flash)W->Sim.Flash(Dist,From.GetSafeNormal()|Who->AimHeading().Vector());
        else if(Who==&Body)
        {
            auto* Shelf=Body.Record()->Shelf.Get();
            W->Sim.PlayerFrag(Dist,(From|Who->GetActorForwardVector())<0.,Shelf->Kit);
            Shelf->Changed();
        }
        else
        {
            FClinicContact Touch;
            const int Side=(From|Who->GetActorRightVector())>=0.?1:0;
            for(int Region:{5+Side,7+Side,3+Side,2,1})
                if(GetWorld()->GetSubsystem<UClinicRules>()->Shell->At(*Who->GetMesh(),W->Sim.S,Region,Clinic::Skin,Touch))break;
            Touch.Incoming=-From.GetSafeNormal();Touch.Velocity=Who->GetVelocity();
            W->Sim.DummyFrag(Dist,Side!=0,Touch,W->ReservedBag());
        }
        W->Publish();
    }
}
