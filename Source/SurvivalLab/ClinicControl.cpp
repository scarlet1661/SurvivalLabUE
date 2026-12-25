#include "ClinicControl.h"
#include "ClinicBoard.h"
#include "ClinicAudit.h"
#include "ClinicShell.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UClinicControl::UClinicControl(){SetIsReplicatedByDefault(true);}
void UClinicControl::BeginPlay(){Super::BeginPlay();}
void UClinicControl::EndPlay(const EEndPlayReason::Type Why)
{
    if(auto* Self=Target(true);Self&&Self->GetOwner()->HasAuthority())
    {
        Self->Sim.Inspect(false);
        Self->ReleaseTasks();
    }
    if(Board)Board->Release();
    Super::EndPlay(Why);
}

void UClinicControl::Open(EClinicPage Panel)
{
    if(!Here())return;
    auto& PC=*CastChecked<ARidgeController>(GetOwner());
    if(PC.bMenu||PC.bHelp||Panel==Page)return;
    if(Page==EClinicPage::Closed)
    {
        bWasCaptured=PC.bCaptured;
        PC.ResetHeld();
        PC.Runner()->Cue(TEXT("unzip"),.24f);
    }
    SpawnBoard();
    Page=Panel;
    if(Board)Board->SwitchPage();
    bTrigger=false;Feedback.Reset();
    PC.bBag=Page!=EClinicPage::Closed;
    PC.bHealth=Page==EClinicPage::Care;
    PC.SetCapture(!PC.bBag&&bWasCaptured);
    if(!PC.bBag)PC.Runner()->Cue(TEXT("zip"),.24f);
    Send(EClinicAction::Page,int(Page));SyncPage();
}

void UClinicControl::TrackFocus(bool Active)
{
    bVisible=Active;
    if(!Active)bTrigger=false;
    SyncPage();
}
void UClinicControl::SyncPage()
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    if(!PC||!PC->IsLocalController()||!Locker()||!Target(true)||!Target(true)->InTraining())return;
    if(Page!=EClinicPage::Closed&&(!PC->bBag||!Here()))
    {
        Page=EClinicPage::Closed;
        if(Board)Board->SwitchPage();
        if(Here())Send(EClinicAction::Page,int(Page));
    }
    const bool Active=bVisible&&!PC->bHelp&&!PC->bMenu&&Here()&&!PC->bChangingWorld;
    if(Active!=bSeen){bSeen=Active;Send(EClinicAction::Live,Active?1:0);}
    if(!bTrigger||!Active||Page!=EClinicPage::Closed)return;
    const auto* Personal=Target(true);
    const auto& Load=Locker()->Kit.Loaded;
    const int Slot=Personal->Drive.Slot;
    if(!PC->bCaptured||Slot<0||Slot>1||!Load.IsValidIndex(Slot)||!Load[Slot]||
       !Personal->Drive.bAllow||Personal->Drive.bAction){bTrigger=false;return;}
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Now>=RepeatAt)
    {
        Send(EClinicAction::Fire);
        RepeatAt=Now+(Slot==0?.10:.085);
    }
}

bool UClinicControl::Here()const
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    const auto* Body=PC?PC->Runner():nullptr;
    return Body&&Body->Clinical&&Body->Clinical->InTraining()&&!Body->bFieldRunner&&!PC->InFog()&&PC->Page==EFogPage::Field;
}
UClinicShelf* UClinicControl::Locker()const
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    auto* Pawn=PC?PC->Runner():nullptr;
    return Pawn&&Pawn->Record()?Pawn->Record()->Shelf.Get():nullptr;
}
UClinicBody* UClinicControl::Target(bool Player)const
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    auto* Person=PC?PC->Runner():nullptr;
    auto* Patient=Person&&!Player?Person->Partner():Person;
    return Patient?Patient->Clinical.Get():nullptr;
}
void UClinicControl::Answer_Implementation(const FString& Result)
{
    Feedback=Result;NoteUntil=GetWorld()->GetRealTimeSeconds()+3.4;
}
void UClinicControl::Send(EClinicAction Action,int A,int B,int C,int D)
{
    FClinicOrder Order;Order.Action=Action;Order.A=A;Order.B=B;Order.C=C;Order.D=D;
    Issue(Order);
}
void UClinicControl::Issue(FClinicOrder Order)
{
    if(!Here()&&Order.Action!=EClinicAction::Live)return;
    auto* Shelf=Locker();
    if(!Shelf)return;
    Order.Revision=Shelf->Revision;
    Order.Sequence=++Next;
    ServerIssue(Order);
}

void UClinicControl::ServerIssue_Implementation(FClinicOrder Order)
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    auto* Body=PC?PC->Runner():nullptr;
    auto* Shelf=Locker();
    if(!Body||Body->bFieldRunner||!Body->Clinical||!Body->Clinical->InTraining()||!Shelf||!Shelf->Rules||
       Shelf->GetOwner()!=Body->Record()||Order.Sequence<=0||uint32(Order.Sequence)!=Latest+1)return;
    ++Latest;
    // Only the owning connection may act on its session inventory. The target
    // is resolved here, never accepted as an object sent over the network.
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(LastOrder+1.<Now){Count=0;LastOrder=Now;}
    if(++Count>80&&Order.Action!=EClinicAction::Page&&Order.Action!=EClinicAction::Live&&Order.Action!=EClinicAction::Stop)return;
    auto* Patient=Body->Partner();
    if(!Patient||!Patient->bMannequin||!Patient->Clinical||!Patient->Clinical->Operational())return;
    using Act=EClinicAction;
    if((Order.Action>=Act::Packed&&Order.Action<=Act::Discard&&Order.Action!=Act::Cancel)||
        Order.Action==Act::Slot||Order.Action==Act::CharacterPlate)
        if(Order.Revision!=Shelf->Revision){Answer(TEXT("物品状态已更新，请重新选择"));return;}
    if(!Process(Order,*Body,*Patient,*Shelf))Answer(TEXT("当前条件不允许这项操作"));
}

namespace
{
    bool Relocate(ARidgeCharacter& Self,ARidgeCharacter& Doll)
    {
        const auto Facing=Self.GetActorForwardVector();
        auto* World=Self.GetWorld();
        const auto Shape=FCollisionShape::MakeCapsule(Doll.Spec.Radius,Doll.Spec.StandingHeight*.5f);
        FCollisionQueryParams Trace(SCENE_QUERY_STAT(ClinicPlace),false,&Self);
        Trace.AddIgnoredActor(&Doll);
        for(double D:{285.,238.,170.,118.})
        {
            const auto Foot=Self.FootPoint()+Facing*D;
            FHitResult Hit;
            if(!World->LineTraceSingleByChannel(Hit,Foot+FVector(0,0,69),Foot-FVector(0,0,106),ECC_Visibility,Trace)||
                Hit.ImpactNormal.Z<.83)continue;
            auto Target=Hit.ImpactPoint+FVector(0,0,Doll.Spec.StandingHeight*.5+3.);
            if(World->SweepTestByChannel(Self.FootPoint()+FVector(0.,0.,Doll.Spec.StandingHeight*.5+3.),Target,
                FQuat::Identity,ECC_Pawn,Shape,Trace)||World->OverlapBlockingTestByChannel(Target,FQuat::Identity,ECC_Pawn,Shape,Trace))continue;
            Target.Z+=Doll.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-Doll.Spec.StandingHeight*.5;
            Doll.GetCharacterMovement()->StopMovementImmediately();
            return Doll.SetActorLocationAndRotation(Target,(-Facing).Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        }
        return false;
    }
}

bool UClinicControl::Process(const FClinicOrder& O,ARidgeCharacter& Self,ARidgeCharacter& Doll,UClinicShelf& Shelf)
{
    if(!Self.HasAuthority()||!Doll.HasAuthority())return false;
    auto& Runner=*Self.Clinical;
    auto& Patient=*Doll.Clinical;
    auto& Sim=Patient.Sim;
    auto& S=Sim.S;
    auto& Bag=Shelf.Kit;
    const auto& Tables=*Shelf.Rules;
    auto* Shell=GetWorld()->GetSubsystem<UClinicRules>()->Shell.Get();
    using Act=EClinicAction;
    const int A=O.A,B=O.B,C=O.C,D=O.D;
    auto Publish=[&](){Patient.Publish();return true;};
    auto Update=[&](bool OK=true){if(OK)Shelf.Changed();return OK;};
    auto& Profile=Bag.Profiles[Bag.Profile];
    auto ChangeSlot=[&](int To)
    {
        if(To< -1||To>=Bag.Profiles.Num()||Runner.Drive.bAction)return false;
        Runner.ReleaseTasks();
        Bag.Slot=To;
        if(To>=0)Bag.Profile=To;
        Self.Pack()->bScanner=false;
        Runner.Drive.Slot=To;
        Runner.Sim.S.bHolding=To>=0;
        Runner.Publish();
        return Update();
    };
    auto Clock=[&]()
    {
        Runner.OnCourseVisible(bSeen&&RemotePage==EClinicPage::Closed);
        Runner.Sim.Inspect(bSeen&&RemotePage==EClinicPage::Self);
        Runner.Publish();
    };
    switch(O.Action)
    {
    case Act::Page:
        if(A<0||A>int(EClinicPage::Course))return false;
        RemotePage=EClinicPage(A);Clock();return true;
    case Act::Live:bSeen=A!=0;Clock();return true;
    case Act::SimNear:
    case Act::SimHit:
        if(!Runner.Sim.S.Alive())return false;
        Runner.Sim.Incoming(O.Action==Act::SimHit);
        Runner.Publish();Answer(TEXT("遭到攻击   伤情未知"));return true;
    case Act::Pulse:
        if(!Runner.Sim.S.Alive())return false;
        Runner.SupplyPulse(Self,A!=0);return true;
    case Act::Slot:return ChangeSlot(A);
    case Act::CharacterPlate:return Update(Bag.EquipPlate(A));
    case Act::Profile:
        if(!Bag.Profiles.IsValidIndex(A))return false;
        if(Bag.Slot>=0)return ChangeSlot(A);
        Bag.Profile=A;return Update();
    case Act::Damage:Profile.Damage=FMath::Clamp(A,1,80);return Update();
    case Act::Pen:Profile.Pen=FMath::Clamp(A,0,50);return Update();
    case Act::Aim:Runner.Raise(Self,A!=0);return true;
    case Act::Reload:return Runner.StartReload();
    case Act::Fire:Runner.Fire(Self);return true;
    case Act::Stop:Runner.ReleaseTasks();return true;
    case Act::Pickup:
    case Act::Extra:return Update(Bag.Collect(Tables,A,O.Action==Act::Extra));
    case Act::Resize:return Update(Bag.Resize(Tables,A,B));
    case Act::Transfer:
    case Act::Split:return Update(Bag.Transfer(Tables,A,O.Action==Act::Split));
    case Act::Move:return Update(Bag.Place(Tables,A,B,C,(D&1)!=0,(D&2)!=0));
    case Act::Discard:return Update(Bag.Discard(A));
    case Act::Test:
    {
        if(GetWorld()->GetRealTimeSeconds()<LastAudit+2.)return false;
        LastAudit=GetWorld()->GetRealTimeSeconds();
        int Total=0,Errors=0;
        Clinic::Audit(Tables,[&](bool Good,const TCHAR* Name){Total++;if(!Good){Errors++;UE_LOG(LogTemp,Error,TEXT("Clinic check failed %s"),Name);}});
        Answer(FString::Printf(TEXT("病例检查   %d 项通过   %d 项失败"),Total-Errors,Errors));
        return true;
    }
    case Act::Reset:
        if(Patient.Medic&&Patient.Medic!=Self.Record())return false;
        if(A<0||A>2)return false;
        Patient.RefitPatient(A==1);
        if(A==2)
        {
            Runner.ReleaseTasks();Runner.Sim.Reset(false);
            Runner.Drive=FClinicDrive();
            Bag.Reset(Tables);
            Shelf.Changed();
            auto* Record=Self.Record();
            Record->Pack->Items.Init(0,int(ERidgeItem::Count));
            Record->Pack->bLeftHand=Record->Pack->bScanner=false;
            Record->Pack->CargoCells=0;Record->Pack->CargoKg=0;
            Record->LaneBits=Record->Finishes=0;
            Record->bServiced=Record->bSupplied=false;
            Record->StartTimeSeconds=Record->BestSeconds=Record->LastSeconds=0;
            Self.Vitals->Status=FRidgeCondition();Self.Vitals->bExhausted=false;
            Doll.Vitals->ResetDrill();
            Self.ServerResetLane(-1);
            Runner.bGround=true;Runner.Peak=Self.FootPoint().Z;Clock();
        }
        return true;
    case Act::Auto:S.bAuto=!S.bAuto;return Publish();
    case Act::Revive:
        if(!S.bDead)return false;
        Sim.Reset(true,true,Patient.ReservedBag());Doll.Mirrored=nullptr;return Publish();
    case Act::SelectPart:
        if(!S.Parts.IsValidIndex(A))return false;
        S.Selection=A;S.Surface=Clinic::Face(A);S.WoundId=-1;return Publish();
    case Act::Surface:
        if(!Clinic::Covers(S.Selection,A))return false;
        S.Surface=A;return Publish();
    case Act::SelectWound:
        if(!S.Parts.IsValidIndex(A)||!S.Parts[A].Wound(B))return false;
        S.Selection=A;S.Surface=Clinic::Face(A);S.WoundId=B;return Publish();
    case Act::Clear:S.Marks.Reset();return Publish();
    case Act::Particles:S.bMarks=!S.bMarks;return Publish();
    default:break;
    }
    if(!S.Alive())return false;
    auto& Part=S.Parts[S.Selection];
    auto* Wound=Part.Wound(S.WoundId);
    switch(O.Action)
    {
    case Act::PickImpact:
    case Act::Apply:
    {
        FClinicContact Contact;
        if(O.Action==Act::PickImpact)
        {
            if(O.Start.ContainsNaN()||O.Axis.ContainsNaN()||FVector::DistSquared(O.Start,Doll.GetActorLocation())>1200.*1200.||
               !O.Axis.IsUnit(.01)||!Shell->Touch(*Doll.GetMesh(),O.Start,O.Start+O.Axis*1790.,S,Contact))return false;
            S.Selection=Contact.Region;S.Surface=Contact.Surface;S.WoundId=-1;
            if(!A)return Publish();
        }
        else if(!Shell->At(*Doll.GetMesh(),S,S.Selection,S.Surface,Contact))return false;
        return Patient.ApplyContact(Contact,Profile.Pen,Profile.Damage);
    }
    case Act::Repair:for(auto& Pad:S.Pads)Pad.Current=Pad.Maximum;break;
    case Act::TurnPad:
    case Act::Grade:
    case Act::Maximum:
    case Act::Durability:
    {
        if(!S.Pads.IsValidIndex(A))return false;
        auto& Pad=S.Pads[A];
        if(O.Action==Act::TurnPad)Pad.bOn=!Pad.bOn;
        if(O.Action==Act::Grade)Pad.Tier=FMath::Clamp(B,1,4);
        if(O.Action==Act::Maximum){Pad.Maximum=FMath::Clamp(B,1,200);Pad.Current=FMath::Min(Pad.Maximum,Pad.Current);}
        if(O.Action==Act::Durability)Pad.Current=FMath::Clamp(double(B),0.,Pad.Maximum);
        break;
    }
    case Act::Ricochet:S.Ricochet=FMath::Clamp(A,0,100);break;
    case Act::Through:S.bThrough=!S.bThrough;break;
    case Act::Wound:
    {
        FClinicContact Hit;
        if(!Shell->At(*Doll.GetMesh(),S,S.Selection,S.Surface,Hit)||!Sim.Wound(S.Selection,A!=0,&Hit))return false;
        S.bPaused=false;break;
    }
    case Act::Break:
        if(Part.bLost||Part.Fracture>=2)return false;
        ++Part.Fracture;break;
    case Act::Destroy:
        if(Part.bLost)return false;
        Part.Health=0.;Part.bLocked=true;break;
    case Act::Age:
        if(!Wound)return false;
        Wound->Age=FMath::Max(Wound->Age,1200.);Sim.RollSwelling(*Wound);break;
    case Act::Swell:
        if(!Wound||Wound->bProtected||!Wound->bHeavy||Wound->bSwollen)return false;
        Wound->bSwollen=Wound->bRolled=true;break;
    case Act::Bounce:
        if(A<0||A>3)return false;
        Sim.Bounce(A);break;
    case Act::Health:S.HP=FMath::Clamp(A,1,100);S.bGlobalLock=S.HP<25.;break;
    case Act::Integrity:
    {
        const double Ratio=Part.Ratio();
        Part.Maximum=FMath::Clamp(A,1,200);Part.Health=Part.Maximum*Ratio;break;
    }
    case Act::Buy:
    case Act::Packed:
    {
        int Item=A,Region=B,Id=C;
        const bool Stock=O.Action==Act::Packed;
        if(Stock)
        {
            auto* Unit=Bag.Find(A);
            if(!Unit||Unit->bReserved)return false;
            Item=Unit->Kind;
        }
        if(S.bUnknown||!S.Match(Item,Region,Id,!Stock||D!=0))return false;
        return Patient.UseItem(&Shelf,Item,Region,Id,Stock?A:0);
    }
    case Act::Cancel:
        if(!S.Job.Active()||Patient.Medic!=Self.Record())return false;
        Answer(TEXT("人偶 · ")+Tables.Regions[S.Job.Region].Label+TEXT(" · ")+Tables.Remedies[S.Job.Item].Label+
            (S.Job.Stack?FString(TEXT("    已中断，训练药品未扣")):FString::Printf(TEXT("    已中断，%d 训练 CR 不退"),S.Job.Paid)));
        Sim.Interrupt(Patient.ReservedBag(),TEXT("手动停止"));break;
    case Act::Pause:S.bPaused=!S.bPaused;break;
    case Act::Speed:
        if(A!=1&&A!=5&&A!=20&&A!=60)return false;
        S.Speed=A;break;
    case Act::Step:if(Sim.Manual>5.)return false;Sim.Manual+=5.;break;
    case Act::Pose:
        if(A<0||A>3||S.bCarried)return false;
        if(S.Station>0.&&A!=3)Sim.StopStation(TEXT("离座"));
        S.bSeated=A==3;S.Stance=S.bSeated?0:A;
        S.bPaused=false;Doll.Mirrored=nullptr;S.Gait=EClinicGait::Rest;break;
    case Act::Walk:
        if(S.Station>0.)Sim.StopStation(TEXT("移动"));
        S.bSeated=false;S.bPaused=false;
        S.Gait=A&&S.Abilities().bMove?EClinicGait::Walk:EClinicGait::Rest;break;
    case Act::Station:
        if(S.Station>0.)Sim.StopStation(TEXT("手动中断"));
        else if(!Sim.Station())return false;
        break;
    case Act::Help:
        S.bHelp=!S.bHelp;
        if(!S.bHelp&&S.bCarried)Sim.Carry(false);
        break;
    case Act::Carry:
        if((S.bCarried&&Patient.Carrier!=&Self)||!Sim.Carry(!S.bCarried))return false;
        Patient.Carrier=S.bCarried?&Self:nullptr;Doll.Mirrored=nullptr;break;
    case Act::Assist:if(!Sim.Assist())return false;break;
    case Act::Evacuate:
        if(S.Extract>0.)Sim.EndExtraction(TEXT("手动中止"));
        else if(!Sim.Extraction())return false;
        break;
    case Act::Hide:if(S.bCarried)return false;S.bHidden=!S.bHidden;break;
    case Act::Ahead:
        if(S.bCarried||!Relocate(Self,Doll))return false;
        S.bHidden=false;break;
    case Act::Grip:Self.ServerMirror();break;
    default:return false;
    }
    Sim.DeathCheck(Patient.ReservedBag());
    return Publish();
}
