#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "ClinicBoard.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ClinicControl.h"
#include "FogPointerCheck.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::ClinicUIBench()
{
    using Panel=EClinicPage;
    using Op=EClinicAction;
    using FogProbe::EProbe;
    if(Elapsed<(Stage==0?.6:.34))return;
    auto* Patient=Bay->Target(false);
    auto* Person=Bay->Target(true);
    auto* Store=Bay->Locker();
    if(!Patient||!Person||!Store||!Patient->Exam.Ready()||!Person->Exam.Ready())return;
    const auto& Sim=Patient->Exam;
    const auto& Human=Person->Exam;
    const auto& Carry=Store->Kit.Items;
    if(Stage==0)
    {
        Require(Bay->Here()&&Sim.bDummy&&!Human.bDummy&&Person!=Patient,TEXT("independent patients in original training"));
        BenchTaps.Add(EKeys::Tab);Advance();return;
    }
    auto* Ui=Bay->Board.Get();
    if(!Ui){Require(false,TEXT("real bag has UMG host"));EndBench();return;}
    auto Click=[&](Op Code,int A=0)
    {
        const auto* Key=Ui->Find(Code,A);
        const auto Label=FString::Printf(TEXT("click %d / %d at stage %d"),int(Code),A,Stage);
        if(!Key||!Key->bEnabled){Require(false,Label+TEXT(" missing or unavailable ")+Bay->Feedback);return;}
        const auto Point=Ui->Absolute(Key->Center());
        auto* World=GetWorld();
        const bool Down=FogProbe::ProbePointer(World,Point,EProbe::Down,Point);
        const bool Up=FogProbe::ProbePointer(World,Point,EProbe::Up,Point);
        Require(Down&&Up,Label);
    };
    auto Check=[&](Panel To)
    {
        Require(Ui->bReady&&bBag&&Bay->Page==To&&Ui->Labels.Num()>8&&Ui->CanvasTarget&&Ui->Controls.Num()>5,
            FString::Printf(TEXT("UMG target %d (got %d) at %d"),int(To),int(Bay->Page),Stage));
    };
    auto TabTo=[&](Panel To){Click(Op::Page,int(To));};
    switch(Stage)
    {
    case 1:
        Check(Panel::Gear);TakeFrame(TEXT("care-01-kit"));Click(Op::Pickup,1);break;
    case 2:
        Require(Carry.Num()==1&&Carry[0].Kind==1&&Carry[0].Count==1,TEXT("single click obtains one dressing"));
        Click(Op::Extra,1);break;
    case 3:
        Require(Carry.Num()==1&&Carry[0].Count==2,TEXT("second dressing in same stack"));
        TakeFrame(TEXT("care-02-shelf"));BenchTaps.Add(EKeys::F7);break;
    case 4:
        Check(Panel::Range);Require(Ui->Scene&&Ui->ScreenSpan>0,TEXT("actual patient scene rendered"));
        TakeFrame(TEXT("care-03-range"));Click(Op::SelectPart,7);break;
    case 5:
        Require(Sim.Selection==7,TEXT("silhouette selects lower left leg"));TabTo(Panel::Armor);break;
    case 6:
        Check(Panel::Armor);Require(!Sim.bThrough,TEXT("penetration simulation initially off"));
        TakeFrame(TEXT("care-04-armor"));Click(Op::Through);break;
    case 7:
        Require(Sim.bThrough,TEXT("penetration simulation enabled from armor page"));
        TabTo(Panel::Lab);break;
    case 8:
        Check(Panel::Lab);TakeFrame(TEXT("care-05-lab"));Click(Op::Wound);break;
    case 9:
        Require(Sim.Parts[7].Wounds.Num()==1&&Sim.Bleeding()&&!Human.Bleeding(),TEXT("one injury on chosen limb of doll only"));
        BenchTaps.Add(EKeys::B);break;
    case 10:
        Check(Panel::Care);TakeFrame(TEXT("care-06-choose"));
        if(Carry.Num())
        {
            for(const auto& Item:Ui->Controls)
                if(Item.Tap==EClinicTap::Item&&Item.A==Carry[0].Serial)
                {
                    const auto Pos=Ui->Absolute(Item.Center());
                    FogProbe::ProbePointer(GetWorld(),Pos,EProbe::Down,Pos);
                    FogProbe::ProbePointer(GetWorld(),Pos,EProbe::Up,Pos);break;
                }
        }
        break;
    case 11:
        Require(Carry.Num()&&Ui->Item==Carry[0].Serial,TEXT("patient page selects the owned stack"));
        TakeFrame(TEXT("care-07-selected"));Click(Op::Packed,Ui->Item);break;
    case 12:
        Require(Sim.Job.Active()&&Carry.Num()&&Carry[0].bReserved&&Carry[0].Count==2,TEXT("in treatment, reserved and not spent"));
        TakeFrame(TEXT("care-08-treat"));Click(Op::Cancel);break;
    case 13:
        Require(!Sim.Job.Active()&&Carry.Num()&&!Carry[0].bReserved&&Carry[0].Count==2,TEXT("cancel without consuming"));
        Click(Op::Packed,Ui->Item);break;
    case 14:
        if(Sim.Job.Active()&&Elapsed<9.f)return;
        Require(!Sim.Bleeding()&&Carry.Num()&&Carry[0].Count==1&&!Carry[0].bReserved,TEXT("completed treatment consumes exactly one"));
        TabTo(Panel::Recovery);break;
    case 15:
        Check(Panel::Recovery);TakeFrame(TEXT("care-09-recovery"));TabTo(Panel::Supply);break;
    case 16:
        Check(Panel::Supply);TakeFrame(TEXT("care-10-supply"));TabTo(Panel::History);break;
    case 17:
        Check(Panel::History);TakeFrame(TEXT("care-11-log"));TabTo(Panel::Lab);break;
    case 18:
        Click(Op::SimNear);break;
    case 19:
        Require(Human.bUnknown&&!Sim.bUnknown,TEXT("incoming round conceals only player readings"));
        BenchTaps.Add(EKeys::Tilde);break;
    case 20:
        Check(Panel::Self);
        Require(Human.bUnknown&&Human.bInspecting&&!Ui->Find(Op::Packed,Ui->Item),TEXT("read only inspection underway"));
        TakeFrame(TEXT("care-12-unknown"));break;
    case 21:
        if(Human.bUnknown&&Elapsed<2.f)return;
        Require(!Human.bUnknown&&!Sim.Bleeding(),TEXT("continuous inspection reveals readings without treating"));
        TakeFrame(TEXT("care-13-self"));BenchTaps.Add(EKeys::Tab);break;
    case 22:
        Require(!bBag&&Bay->Page==Panel::Closed&&!Ui->bReady&&!Ui->CanvasTarget,TEXT("close releases widget resources"));
        TakeFrame(TEXT("care-14-course"));break;
    case 23:
        BenchTaps.Add(EKeys::B);break;
    case 24:
        Check(Panel::Care);Require(Carry.Num()&&Carry[0].Count==1,TEXT("reopen keeps remaining physical stock"));
        Click(Op::Ahead);break;
    case 25:
        Require(FVector::Dist2D(Runner()->GetActorLocation(),Patient->GetOwner()->GetActorLocation())<310.,TEXT("place the actual patient ahead"));
        TabTo(Panel::Gear);break;
    case 26:Click(Op::Slot,0);break;
    case 27:
        Require(Person->Drive.Slot==0&&Store->Kit.Loaded[0]==30,TEXT("equip from the gear panel"));
        BenchTaps.Add(EKeys::Tab);break;
    case 28:
        SetControlRotation((Runner()->Partner()->GetMesh()->GetSocketLocation(TEXT("Chest"))-Runner()->FieldEye()).Rotation());
        Bay->Send(Op::Aim,1);break;
    case 29:
        if(Person->Drive.Focus<1.f&&Elapsed<1.4f)return;
        Require(Runner()->View==ERidgeCamera::Eye&&Runner()->Pose.bEyePose&&Runner()->LinkProp&&Runner()->LinkProp->IsVisible(),
            TEXT("training weapon model visible in first person"));
        Require(Person->Drive.Focus>.99f&&Person->Drive.Measured>.30f&&Person->Drive.Measured<.48f,TEXT("first person raises and measures aim"));
        TakeFrame(TEXT("care-15-aim"));Bay->Send(Op::Fire);break;
    case 30:
        Require(Store->Kit.Loaded[0]==29&&Person->Drive.Shot==1&&Sim.Marks.Num()==1&&Sim.Selection==Sim.Marks[0].Region,TEXT("fire from muzzle into actual patient triangles"));
        Bay->Send(Op::Aim,0);BenchTaps.Add(EKeys::R);break;
    case 31:
        Require(Person->Drive.bAction&&Person->Drive.bAnxious&&!Person->Drive.bFast&&Person->Drive.Phase>.1f,TEXT("sampled pressure on reload"));
        TakeFrame(TEXT("care-16-hands"));Hotkey(EKeys::R);break;
    case 32:
        Require(Person->Drive.bAction&&Person->Drive.bAnxious&&Person->Drive.bFast&&Person->Drive.Phase>.48f,TEXT("quick upgrade retains progress and anxiety"));
        break;
    case 33:
        if(Person->Drive.bAction&&Elapsed<1.)return;
        Require(!Person->Drive.bAction&&Store->Kit.Loaded[0]==30,TEXT("quick magazine finishes at full count"));
        BenchTaps.Add(EKeys::F7);break;
    case 34:
        TakeFrame(TEXT("care-17-impact"));Click(Op::SelectPart,0);break;
    case 35:TabTo(Panel::Lab);break;
    case 36:Click(Op::Destroy);break;
    case 37:
        if(!Patient->bFallen&&Elapsed<1.)return;
        Require(Sim.bDead&&Patient->bFallen,TEXT("fatal head loss starts skeletal simulation"));
        TakeFrame(TEXT("care-18-fall"));Click(Op::Revive);break;
    case 38:
        Require(!Sim.bDead&&!Patient->bFallen&&Sim.Revives==1&&Sim.Stance==2,TEXT("revive on same rig prone"));
        TakeFrame(TEXT("care-19-revive"));EndBench();return;
    default:EndBench();return;
    }
    Advance();
}
#endif
