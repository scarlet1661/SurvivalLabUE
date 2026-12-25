#include "FogRun.h"
#include "FogBuddy.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

#if !UE_BUILD_SHIPPING
// The fixture sets up wounds and positions only in a loopback-only editor
// exercise. Every successful interaction below must come from a client.
void AFogRun::RescueProbe(float Dt)
{
    auto& S=R();
    if(ProbePhase>=20||S.Runners.Num()!=2||GetNetMode()!=NM_DedicatedServer)return;
    FString Host;
    if(!FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),Host)||Host!=TEXT("127.0.0.1"))return;
    const bool Drop=FParse::Param(FCommandLine::Get(),TEXT("RidgeRescueDrop"));
    auto& Lead=S.Runners[0];auto& Mate=S.Runners[1];
    const auto Age=S.Elapsed-ProbeStamp;
    auto Fail=[this](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("FOG_RESCUE_FAIL %d %s"),ProbePhase,Why);
        ProbePhase=99;
        for(auto& W:R().Runners)if(W.Body.IsValid())W.Body->Buddy->Info.Step=99;
    };
    if(Age>24.f&&ProbePhase>0)return Fail(TEXT("server timeout"));
    if(Drop&&ProbePhase==10&&!Lead.IsActive())
    {
        if(!Mate.Body.IsValid()||!Mate.IsActive()||Mate.Condition.Sim.S.bCarried||Mate.Body->Buddy->Mark.CarriedBy>=0||
            Mate.Body->GetCharacterMovement()->MovementMode==MOVE_None||Mate.Body->Buddy->Info.Supplies!=2)
            return Fail(TEXT("disconnect left a stale tether"));
        UE_LOG(LogTemp,Display,TEXT("FOG_RESCUE_OK disconnect clock=%.3f aid=%d patient=%d"),Mate.Condition.Sim.S.Clock,Lead.Saves,Mate.Id);
        Mate.Body->Buddy->Info.Step=20;ProbePhase=20;return;
    }
    if(!Lead.Body.IsValid()||!Mate.Body.IsValid())return;
    auto* A=Lead.Body.Get();auto* B=Mate.Body.Get();
    auto& Help=*A->Buddy;auto& Hurt=*B->Buddy;
    auto& Sim=Mate.Condition.Sim;
    auto& Patient=Sim.S;
    auto Next=[&](int32 N)
    {
        ProbePhase=N;ProbeStamp=S.Elapsed;Help.Info.Step=Hurt.Info.Step=N;
        A->ForceNetUpdate();B->ForceNetUpdate();
        UE_LOG(LogTemp,Display,TEXT("FOG_RESCUE step=%d t=%.2f pos=%s / %s hp=%.2f aware=%.1f stock=%d/%d rescue=%d job=%d haul=%d leave=%.2f"),
            N,S.Elapsed,*A->FootPoint().ToCompactString(),*B->FootPoint().ToCompactString(),Patient.HP,Patient.Awareness,Help.Info.Supplies,Hurt.Info.Supplies,
            Lead.Saves,Help.Mark.Helping,Help.Mark.Pulling,Lead.Waiting);
    };
    auto Place=[this](ARidgeCharacter* Ch,double X)
    {
        const auto At=Spot(Fog::East)+FVector(X,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3.);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        CastChecked<ARidgeController>(Ch->GetController())->ClientSetLocation(At,FRotator::ZeroRotator);
    };
    switch(ProbePhase)
    {
    case 0:
        if(S.Elapsed<.7f||!A->GetNetConnection()||!B->GetNetConnection())return;
        if(S.bPractice||A->bMannequin||B->bMannequin||A==B||!Sim.S.bRaid||!Lead.Together(Mate)||
            A->GetNetConnection()==B->GetNetConnection()||Help.Info.Supplies!=2||Hurt.Info.Supplies!=2)return Fail(TEXT("field roster"));
        Place(A,-249.);Place(B,-354.);
        Patient.Parts[Clinic::LeftArm].Fracture=2;
        Sim.Wound(Clinic::LeftArm,true);Mate.Condition.Project();
        Next(1);break;
    case 1:
        if(Age<1.f||!A->GetCharacterMovement()->IsMovingOnGround()||!B->GetCharacterMovement()->IsMovingOnGround())return;
        if(UFogBuddy::Nearest(*A)!=1)return Fail(TEXT("obstructed start"));
        Help.Request(*this,EFogAidOrder::Assist,-1);
        Help.Request(*this,EFogAidOrder::Tow,0);
        Help.Request(*this,EFogAidOrder::Evacuate,0);
        if(Help.Busy()||Hurt.Busy())return Fail(TEXT("bad target accepted"));
        if(Patient.Abilities().bLeft||!Patient.Abilities().bRight)return Fail(TEXT("single arm missing"));
        Next(18);break;
    case 18:
        if(Hurt.Mark.Helping==Mate.Id&&Patient.Job.Active()&&Hurt.Info.Phase>=15)Next(19);
        break;
    case 19:
        if(Hurt.LastRequest<ProbeStamp||Patient.Job.Active())return;
        if(!Patient.Bleeding()||Hurt.Info.Supplies!=2||Mate.Saves)return Fail(TEXT("self interrupt changed stock"));
        Patient.Parts[Clinic::RightArm].Fracture=2;
        Mate.Condition.Project();
        Hurt.Request(*this,EFogAidOrder::Self,1);
        if(Patient.Job.Active()||Patient.Abilities().bLeft||Patient.Abilities().bRight)
            return Fail(TEXT("unsupported self care"));
        Next(2);break;
    case 2:
        if(Help.LastRequest<ProbeStamp||Age<.4)return;
        if(Help.Busy()||Hurt.Busy()||Patient.bCarried||!Patient.Bleeding())return Fail(TEXT("missing consent"));
        Next(3);break;
    case 3:
        if(Hurt.Mark.bAsking)
        {
            Help.Request(*this,EFogAidOrder::Assist,Mate.Id,FogStore::CareBrace,Clinic::LeftArm);
            if(Patient.Job.Active()||Help.Busy()||Help.Info.Supplies!=2)return Fail(TEXT("stale remedy consumed stock"));
            Next(4);
        }
        break;
    case 4:
        if(Help.Mark.Helping==Mate.Id&&Hurt.Bandager==Lead.Id&&Patient.Job.Active()&&Help.Info.Phase>=34)Next(5);
        break;
    case 5:
        if(Hurt.LastRequest<ProbeStamp||Patient.Job.Active()||Help.Busy())return;
        if(!Patient.Bleeding()||Help.Info.Supplies!=2||Hurt.Info.Supplies!=2||Lead.Saves!=0)return Fail(TEXT("interrupted treatment charged"));
        Next(6);break;
    case 6:
        // Observe the interruption on BOTH machines before retrying. Each sends
        // an idempotent stop after its checks, so a fast helper can't race the patient.
        if(Help.LastRequest<=ProbeStamp||Hurt.LastRequest<=ProbeStamp)return;
        if(Help.Info.Step!=21)
        {
            if(Help.Busy()||Hurt.Busy()||!Patient.Bleeding()||Help.Info.Supplies!=2||Hurt.Info.Supplies!=2)
                return Fail(TEXT("interruption acknowledgement changed treatment"));
            Help.Info.Step=21;
            A->ForceNetUpdate();
        }
        if(Lead.Saves<1)return;
        if(Patient.Bleeding()||Help.Info.Supplies!=1||Hurt.Info.Supplies!=2||Patient.Job.Active()||Help.Busy())return Fail(TEXT("wrong wound or stock"));
        Hurt.Mark.bAsking=false;
        Patient.Awareness=1.;Patient.Blackout=.85;Patient.Shock=40.;
        Next(7);break;
    case 7:
        if(Help.LastRequest<ProbeStamp||Patient.Blackout>0.)return;
        if(Help.Mark.Helping>=0||Lead.Saves!=1)return Fail(TEXT("blackout ignored"));
        Next(8);break;
    case 8:
        if(Lead.Saves<2)return;
        if(!Patient.Abilities().bAwake||Patient.Awareness<30.||Help.Info.Supplies!=1||Hurt.Info.Supplies!=2)return Fail(TEXT("wake failed"));
        Next(9);break;
    case 9:
        if(Hurt.Mark.bAsking&&Patient.bCarried&&Help.Mark.Pulling==1&&Hurt.Mark.CarriedBy==0)
        {
            ProbeStart=B->FootPoint();
            Next(10);
        }
        break;
    case 10:
        if(Drop)return;
        if(!Patient.bCarried)return Fail(TEXT("dropped during transport"));
        if(FVector::Dist2D(B->FootPoint(),ProbeStart)<85.)return;
        if(Patient.Clock<Age||Patient.Abilities().bActive||Hurt.Info.bMove)return Fail(TEXT("patient time or control"));
        Next(11);break;
    case 11:
        if(Help.Mark.Pulling>=0||Hurt.Mark.CarriedBy>=0||Patient.bCarried||Age<.5)return;
        Place(A,59.);Place(B,-46.);
        Next(12);break;
    case 12:
        if(Age>.7f&&Help.Mark.Pulling==1&&Hurt.Mark.CarriedBy==0)Next(13);
        break;
    case 13:
        if(Lead.Waiting>.8f&&Mate.Waiting==Lead.Waiting)Next(14);
        break;
    case 14:
        if(Hurt.LastRequest<ProbeStamp||Hurt.Mark.bLeaving||Help.Mark.bLeaving)return;
        if(Lead.Waiting>0||Mate.Waiting>0||S.Escaped||Patient.bExtracted||Patient.bCarried)return Fail(TEXT("cancelled extraction paid"));
        Next(15);break;
    case 15:
        if(Help.Mark.Pulling==1&&Hurt.Mark.CarriedBy==0)Next(16);
        break;
    case 16:
        if(Lead.Waiting>0&&Lead.Waiting==Mate.Waiting)Next(17);
        break;
    case 17:
        if(S.Escaped==0)return;
        if(Age+2*Dt<UFogBuddy::EvacSeconds||S.Escaped!=2||Lead.Outcome!=EFogOutcome::Evacuated||
            Mate.Outcome!=Lead.Outcome||Patient.bCarried||!Patient.bExtracted||!Lead.Condition.Sim.S.bExtracted||
            Help.Info.Bonus!=500||Hurt.Info.Bonus!=500||Lead.Saves!=3||Help.Info.Supplies!=1||Hurt.Info.Supplies!=2)
            return Fail(TEXT("paired settlement"));
        UE_LOG(LogTemp,Display,TEXT("FOG_RESCUE_OK pair=2 duration=%.3f clock=%.3f support=%d"),Age+Dt,Patient.Clock,Lead.Saves);
        Next(20);break;
    }
}

void ARidgeController::RescueBench()
{
    auto* Ch=Runner();auto* Link=Ch->Buddy.Get();
    const auto& Me=Link->Mark;
    const auto& Report=Link->Info;
    if(Report.Step==99){Require(false,TEXT("server refused rescue proof"));EndBench();return;}
    if(Overall>65){Require(false,FString::Printf(TEXT("field timeout %d owner %d"),Stage,Me.Id));EndBench();return;}
    if(Me.Id<0||!Report.Step)return;
    const bool Lead=Me.Id==0;
    const bool Drop=FParse::Param(FCommandLine::Get(),TEXT("RidgeRescueDrop"));
    const bool Render=FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
    if(Stage!=int(Report.Step))
    {
        Advance(Report.Step);
        UE_LOG(LogTemp,Display,TEXT("FOG_RESCUE_CLIENT id=%d step=%d stock=%d help=%d tow=%d rider=%d"),
            Me.Id,Stage,Report.Supplies,Me.Helping,Me.Pulling,Me.CarriedBy);
    }
    if(Stage==20)
    {
        if(Elapsed<.75f)return;
        if(Drop)Require(!Lead&&Me.CarriedBy<0&&Report.bMove&&Ch->GetCharacterMovement()->MovementMode!=MOVE_None,
            TEXT("carrier disconnect releases real patient and movement"));
        else
        {
            Require(Me.Outcome==uint8(EFogOutcome::Evacuated)&&Report.Bonus==500&&!Me.bLeaving,TEXT("15 seconds paid once on both owners"));
            Require(Report.Rescues==(Lead?3:0)&&Report.Supplies==(Lead?1:2)&&Me.CarriedBy<0&&Me.Pulling<0,TEXT("independent rescue counts and finite supplies"));
        }
        EndBench();return;
    }
    ARidgeCharacter* Other=nullptr;
    for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
        if(*It!=Ch&&It->Buddy->Mark.Id==1-Me.Id)Other=*It;
    if(!Other)return;
    const auto& Peer=Other->Buddy->Mark;
    if(Stage==10&&Lead&&!Drop)
    {
        SetControlRotation(FRotator::ZeroRotator);
        Forward=1;
    }
    else Forward=0;
    auto Capture=[&](const TCHAR* Name)
    {
        if(Render)TakeFrame((Lead?FString(TEXT("aid-")):FString(TEXT("patient-")))+Name);
    };
    if(Stage==9&&Lead&&!Peer.bAsking)return;
    if(Stage==17&&Elapsed<3.f)return;
    if(bObserved||Elapsed<(Stage==7?.055f:Stage==12?.55f:Stage==10?.39f:.19f))return;
    bObserved=true;
    switch(Stage)
    {
    case 1:
        Require(InFog()&&UFogBuddy::Field(this)&&!Fog()&&GetNetMode()==NM_Client&&
            Ch->GetLocalRole()==ROLE_AutonomousProxy&&Other->GetLocalRole()==ROLE_SimulatedProxy&&
            !Ch->bMannequin&&!Other->bMannequin,TEXT("two field characters with distinct player controllers"));
        Require(Report.Supplies==2&&Other->Buddy->Info.Tick==0&&Other->Buddy->Info.Supplies==0,TEXT("owner only health and supplies"));
        SetControlRotation(FRotator(-22.,Lead?180.:0.,0.));
        break;
    case 18:
        if(!Lead)
        {
            Require(Report.Personal.For(Me.Id)&&Report.Personal.Item==FogStore::Patch&&Report.Personal.Region==Clinic::LeftArm,
                TEXT("self preview shows own kit and actual arm"));
            Capture(TEXT("self"));Hotkey(EKeys::B);
        }
        else Require(!Report.Assistance.For(Peer.Id),TEXT("no treatment details before consent"));
        break;
    case 19:
        Require((Lead?Peer.Helping:Me.Helping)==1&&Report.Supplies==2,TEXT("one good arm can start personal aid"));
        if(!Lead)Hotkey(EKeys::X);
        break;
    case 2:
        Require(UFogBuddy::Nearest(*Ch)==1-Me.Id,TEXT("teammate reachable without a wall"));
        if(Lead)Hotkey(EKeys::V);
        break;
    case 3:if(!Lead)Hotkey(EKeys::H);break;
    case 4:
        if(Lead)
        {
            Require(Report.Assistance.For(Peer.Id)&&Report.Assistance.Item==FogStore::Patch&&Report.Assistance.Region==Clinic::LeftArm,
                TEXT("correct consenting patient, item and region before G"));
            Capture(TEXT("offer"));Hotkey(EKeys::G);
        }
        break;
    case 5:
        Require(Report.Region==Clinic::LeftArm&&Report.ActiveItem==FogStore::Patch&&!Report.bAidStopped,
            TEXT("both players identify the same active remedy without an old warning"));
        Require(Report.Bandager==(Lead?-1:0)&&Report.Phase>0&&Report.Supplies==2,TEXT("care started with no early charge"));
        if(Render)
        {
            auto* Medic=Lead?Ch:Other;
            Require(Medic->Pose.Aid.bActive&&Medic->Pose.Aid.Site==UFogBuddy::PartnerCare&&
                Medic->AidProp&&Medic->AidProp->IsVisible()&&Medic->Pose.Aid.Blend>.65f,
                TEXT("real remedy in the treating hand on both screens"));
            const int Worn=(1<<FogStore::Pack)|(1<<FogStore::Helmet)|(1<<FogStore::Vest)|(1<<FogStore::Rig);
            Require(Ch->WornMask>=0&&Other->WornMask>=0&&(Ch->WornMask&Worn)==Worn&&(Other->WornMask&Worn)==Worn,
                TEXT("both participants wear field kit and helmets"));
        }
        Capture(TEXT("bandage"));
        if(!Lead)Hotkey(EKeys::X);
        break;
    case 6:
        Require(Report.bAidStopped&&!Report.bAidDone&&Report.ActiveItem<0&&Report.Phase==0&&
            Report.RecentAid.Patient==1&&Report.RecentAid.Region==Clinic::LeftArm&&
            Report.RecentAid.Item==FogStore::Patch&&Report.bOwnSupply==Lead,
            TEXT("interruption clears progress and never leaves a current item"));
        Require(Report.Supplies==2&&Report.Bandager<0&&(Lead||Report.bBleed),TEXT("interruption preserves wound and resources"));
        Capture(TEXT("stopped"));Hotkey(EKeys::X);
        break;
    case 21:
        Require(Lead&&Report.Assistance.For(Peer.Id),TEXT("helper can retry after both clients acknowledged stop"));
        if(Lead){Hotkey(EKeys::G);Hotkey(EKeys::G);}
        break;
    case 7:if(Lead)Hotkey(EKeys::G);break;
    case 8:
        Require(!Report.bBleed&&Report.Supplies==(Lead?1:2)&&(Lead?Peer.bDown:Me.bDown),TEXT("only the rescuer spent one dressing before wake"));
        Require(Report.bAidDone&&!Report.bAidStopped&&Report.RecentAid.Patient==1&&Report.RecentAid.Region==Clinic::LeftArm&&
            Report.RecentAid.Item==FogStore::Patch&&Report.bOwnSupply==Lead,TEXT("both receipts identify patient, site and actual payer"));
        if(Lead)
        {
            Require(Report.Assistance.For(Peer.Id)&&Report.Assistance.Item==FFogAidPreview::Wake,TEXT("wake explicitly costs no supply"));
            Capture(TEXT("wake"));Hotkey(EKeys::G);
        }
        else Capture(TEXT("receipt"));
        break;
    case 9:
        Require(!(Lead?Peer.bDown:Me.bDown)&&(Lead||Report.Awareness>=30),TEXT("recover consciousness without dummy"));
        Hotkey(Lead?EKeys::V:EKeys::H);break;
    case 10:
        Require(Lead?Me.Pulling==1:Me.CarriedBy==0&&!Report.bMove,TEXT("physical towing with patient movement locked"));
        if(Render)
        {
            const auto* Strap=&(Lead?Ch:Other)->Buddy->Strap;
            Require(Strap->TowId==1&&Strap->TowWeb&&Strap->TowHook&&Strap->TowWeb->IsVisible()&&
                Strap->TowHook->IsVisible()&&FVector::Dist(Strap->TowHook->GetComponentLocation(),
                (Lead?Other:Ch)->GetMesh()->GetSocketLocation(TEXT("Chest")))<23.,TEXT("both screens attach a live rescue strap to the patient"));
        }
        Capture(TEXT("haul"));
        if(Lead&&Drop)EndBench();
        break;
    case 11:if(Lead)Hotkey(EKeys::V);break;
    case 12:if(Lead)Hotkey(EKeys::V);break;
    case 13:if(Lead)Hotkey(EKeys::F);break;
    case 14:
        Require(Me.bLeaving&&Report.Phase>0&&!Report.Bonus,TEXT("joint extraction is interruptible"));
        if(!Lead)Hotkey(EKeys::X);
        break;
    case 15:
        Require(!Me.bLeaving&&!Me.Outcome&&!Report.Bonus&&Report.Phase==0,TEXT("cancelling pays neither player"));
        if(Lead)Hotkey(EKeys::V);
        break;
    case 16:if(Lead)Hotkey(EKeys::F);break;
    case 17:
        Require(Me.bLeaving&&Report.Phase>12&&Report.Phase<85&&!Report.Bonus,TEXT("paired extraction progress on both clients"));
        Capture(TEXT("evac"));break;
    }
}
#endif
