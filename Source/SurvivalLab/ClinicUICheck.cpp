#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "ClinicCanvas.h"
#include "ClinicRig.h"
#include "ClinicInspectCheck.h"
#include "ClinicShell.h"
#include "Components/InstancedStaticMeshComponent.h"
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
        FClinicRecord Sample=Sim;
        Sample.HP=80.;Sample.Confusion=10.;Sample.Shock=55.;Sample.Fatigue=70.;Sample.Food=Sample.Water=20.;
        Require(FClinicCanvas::Indicators(Sample).IsEmpty(),TEXT("no warnings at exact global boundaries"));
        auto& Limb=Sample.Parts[3];
        Limb.Trauma=120.;Limb.Fracture=2;Limb.bLocked=true;Limb.Health=0.;
        Limb.Wounds.SetNum(3);
        Limb.Wounds[0].bHeavy=Limb.Wounds[1].bHeavy=Limb.Wounds[0].bSwollen=true;
        Require(Sample.Flags(3)==TEXT("0 H2 B1 F2 S1 锁"),TEXT("zero integrity still shows independent stacked conditions"));
        Limb.bLost=true;
        Require(Sample.Flags(3).StartsWith(TEXT("×"))&&!Sample.Flags(3).Contains(TEXT("F")),
            TEXT("missing limb uses cross and excludes fracture"));
        Limb.bLost=false;
        Sample.HP=79.;Sample.Confusion=11.;Sample.Shock=56.;Sample.Fatigue=71.;Sample.Food=Sample.Water=19.;
        Sample.bGlobalLock=Sample.bSeated=true;Sample.Job.Item=0;
        Sample.Alcohol=Sample.Painkiller=Sample.Cigarette=Sample.Overdrive=Sample.Assisted=Sample.Booster=1.;
        Sample.Blackout=Sample.Fear=Sample.Dizziness=1.;
        const auto All=FClinicCanvas::Indicators(Sample);
        TSet<FString> UniqueTags;
        for(const auto& Flag:All)if(Flag.Tag[0]&&Flag.Hint[0]&&Flag.Count>0)UniqueTags.Add(FString(Flag.Tag));
        Require(UniqueTags.Num()==24&&All[0].Count==2&&All[1].Count==1&&All[2].Count==1,
            TEXT("24 distinct named conditions have nonempty tips and count wounds versus broken limbs"));
        Sample.bUnknown=true;
        Require(FClinicCanvas::Indicators(Sample).IsEmpty(),TEXT("concealment hides every condition"));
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
    auto* DummyMesh=Runner()->Partner()->GetMesh();
    const auto* GearRig=Patient->Rig.Get();
    auto TapAt=[&](FVector2D At)
    {
        const auto P=Ui->Absolute(At);
        FogProbe::ProbePointer(GetWorld(),P,EProbe::Down,P);
        FogProbe::ProbePointer(GetWorld(),P,EProbe::Up,P);
    };
    if(Stage>=557){ClinicInspectCheck::Step(*this,*Ui,*Store,Sim,Click,TapAt);return;}
    auto PickLeg=[&]()
    {
        FClinicContact Site;
        const auto* Rules=GetWorld()->GetSubsystem<UClinicRules>();
        if(!Rules||!Rules->Shell||!Rules->Shell->At(*DummyMesh,Sim,Clinic::LeftThigh,Clinic::Leg,Site))
        {
            Require(false,TEXT("leg surface available for orbit pick"));return;
        }
        const auto Relative=Site.World-Ui->LookFrom;
        const auto Axes=Ui->CameraAxis.Quaternion();
        TapAt({616.+(Relative|Axes.GetAxisY())*392./Ui->ScreenSpan,394.-(Relative|Axes.GetAxisZ())*392./Ui->ScreenSpan});
    };
    auto LogTab=[&](int Tab)
    {
        for(const auto& Hit:Ui->Controls)if(Hit.Tap==EClinicTap::Log&&Hit.A==Tab)
        {
            const auto Point=Ui->Absolute(Hit.Center());
            FogProbe::ProbePointer(GetWorld(),Point,EProbe::Down,Point);
            FogProbe::ProbePointer(GetWorld(),Point,EProbe::Up,Point);
            return;
        }
        Require(false,TEXT("history tab exists"));
    };
    // Start at 7 with a selected dressing. Confirm every region once and return to 7.
    if(Stage>=110&&Stage<=127)
    {
        const int Part=(8+(Stage-110)/2)%9;
        const FString Where=FString::Printf(TEXT(" on region %d"),Part);
        if(Stage%2==0)
        {
            const auto* Key=Ui->Find(Op::SelectPart,Part);
            Require(Ui->Tip==Part&&Key&&Key->Hint.Contains(TEXT("功能"))&&Ui->Labels.Contains(Key->Hint),
                TEXT("arrow previews the actual region and exact status in the footer")+Where);
            Require(Sim.Selection==(Part+8)%9,TEXT("pending focus keeps original treatment target")+Where);
            if(Part==0)TakeFrame(TEXT("care-20-focus"));
            BenchTaps.Add(Part%2?EKeys::Enter:EKeys::SpaceBar);
        }
        else
        {
            Require(Sim.Selection==Part&&!Sim.Job.Active()&&Carry.Num()==1&&!Carry[0].bReserved&&Carry[0].Count==2,
                TEXT("key confirms region without using the selected medicine")+Where);
            if(Stage==127){Advance(11);return;}
            BenchTaps.Add(EKeys::Down);
        }
        Advance();return;
    }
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
        for(int I=0;I<9;++I)
        {
            const auto* PartKey=Ui->Find(Op::SelectPart,I);
            int Hits=0;
            if(PartKey)for(const auto& Hit:Ui->Controls)
                if(Hit.Is(Op::SelectPart,I)&&Hit.Hint==PartKey->Hint&&Hit.Hint.Contains(Store->Rules->Regions[I].Label)&&
                    Hit.Hint.Contains(TEXT("疼痛"))&&Hit.Hint.Contains(TEXT("创伤")))++Hits;
            Require(Hits>1,FString::Printf(TEXT("body and tag share named status %d"),I));
        }
        Require(Ui->Labels.Contains(TEXT("实验与重置"))&&Ui->Labels.Contains(TEXT("模拟命中"))&&
            !Ui->Find(Op::Test)&&!Ui->Labels.ContainsByPredicate([](const FString& L)
            {return L.Contains(TEXT("项通过"))||L.Contains(TEXT("项失败"))||L.Contains(TEXT("/Game/"))||L.Contains(TEXT("坐标"));}),
            TEXT("first panel points to reset without audit details"));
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
        BenchTaps.Add(EKeys::Down);Advance(110);return;
    case 11:
        Require(Carry.Num()&&Ui->Item==Carry[0].Serial,TEXT("patient page selects the owned stack"));
        Require(Ui->Labels.ContainsByPredicate([](const FString& Label)
            {return Label.Contains(TEXT("人偶 · "))&&Label.Contains(TEXT("训练"))&&Label.Contains(TEXT("×1"));}),
            TEXT("training patient, item and supply before confirmation"));
        TakeFrame(TEXT("care-07-selected"));TabTo(Panel::Gear);Advance(131);return;
    case 131:
        Check(Panel::Gear);
        Require(!Sim.Job.Active()&&Carry.Num()&&Ui->Item==Carry[0].Serial,TEXT("selected stack retained across targets"));
        BenchTaps.Add(EKeys::Enter);Advance(132);return;
    case 132:
        Check(Panel::Care);
        Require(!Sim.Job.Active()&&Carry.Num()&&!Carry[0].bReserved&&Carry[0].Count==2,TEXT("gear Enter previews without using"));
        Click(Op::Packed,Ui->Item);Advance(12);return;
    case 12:
        Require(Sim.Job.Active()&&Carry.Num()&&Carry[0].bReserved&&Carry[0].Count==2,TEXT("in treatment, reserved and not spent"));
        Require(Ui->Labels.ContainsByPredicate([](const FString& Label){return Label.Contains(TEXT("训练药品 ×1 · 已预留"));}),
            TEXT("treatment shows reserved training stack"));
        Require(Ui->Labels.Contains(TEXT("停止处置 · 不扣药品")),TEXT("stopping a reservation shows no medicine charge"));
        TakeFrame(TEXT("care-08-treat"));Click(Op::Cancel);break;
    case 13:
        Require(!Sim.Job.Active()&&Carry.Num()&&!Carry[0].bReserved&&Carry[0].Count==2,TEXT("cancel without consuming"));
        Require(Bay->Feedback.Contains(TEXT("人偶"))&&Bay->Feedback.Contains(TEXT("左小腿"))&&
            Bay->Feedback.Contains(TEXT("绷带"))&&Bay->Feedback.Contains(TEXT("训练药品未扣")),TEXT("cancel receipt only for this training stack"));
        TakeFrame(TEXT("care-08-cancelled"));
        BenchTaps.Add(EKeys::Tilde);Advance(133);return;
    case 133:
        Check(Panel::Self);
        Require(Bay->Feedback.IsEmpty()&&!Ui->Find(Op::Packed,Ui->Item)&&!Sim.Job.Active(),
            TEXT("no stale treatment receipt or dose on self"));
        BenchTaps.Add(EKeys::B);Advance(134);return;
    case 134:
        Check(Panel::Care);
        Require(Ui->Item==Carry[0].Serial&&!Carry[0].bReserved&&Bay->Feedback.IsEmpty(),TEXT("reopen same stack after stop"));
        Click(Op::Packed,Ui->Item);Advance(14);return;
    case 14:
        if(Sim.Job.Active()&&Elapsed<9.f)return;
        Require(!Sim.Bleeding()&&Carry.Num()&&Carry[0].Count==1&&!Carry[0].bReserved,TEXT("completed treatment consumes exactly one"));
        TabTo(Panel::Recovery);break;
    case 15:
        Check(Panel::Recovery);TakeFrame(TEXT("care-09-recovery"));TabTo(Panel::Supply);break;
    case 16:
        Check(Panel::Supply);
        Require(Ui->Labels.Contains(TEXT("仅扣训练 CR · 开始即扣费，手动取消不退")),TEXT("no field wallet on service page"));
        TakeFrame(TEXT("care-10-supply"));TabTo(Panel::History);break;
    case 17:
        Check(Panel::History);TakeFrame(TEXT("care-11-log"));
        Require(Sim.Treated.Num()&&Sim.Events.Contains(Sim.Treated[0])&&Ui->Labels.Contains(Sim.Treated[0]),
            TEXT("same time-stamped treatment is visible in events"));
        LogTab(1);Advance(170);return;
    case 170:
        Require(Ui->Tab==1&&Sim.Treated.Num()&&Ui->Labels.Contains(Sim.Treated[0]),TEXT("treatment log opens newest first"));
        LogTab(2);Advance();return;
    case 171:
        Require(Ui->Tab==2&&Ui->Labels.ContainsByPredicate([](const FString& L){return L.Contains(TEXT("已闭合"));}),
            TEXT("closed wound status remains visible"));
        Click(Op::SelectWound,7);Advance();return;
    case 172:
        Require(Sim.Selection==7&&Sim.Parts[7].Wounds.Num()==1&&Sim.WoundId==Sim.Parts[7].Wounds[0].Id,
            TEXT("history selects the exact wound id"));
        TabTo(Panel::Lab);Advance(18);return;
    case 18:
        Click(Op::SimNear);break;
    case 19:
        Require(Human.bUnknown&&!Sim.bUnknown,TEXT("incoming round conceals only player readings"));
        BenchTaps.Add(EKeys::Tilde);break;
    case 20:
        Check(Panel::Self);
        Require(Human.bUnknown&&Human.bInspecting&&!Ui->Find(Op::Packed,Ui->Item),TEXT("read only inspection underway"));
        Require(!Ui->Controls.ContainsByPredicate([](const FClinicHot& Hit){return Hit.Tap==EClinicTap::Part&&!Hit.Hint.EndsWith(TEXT("未知"));}),
            TEXT("hidden patient has no numeric tooltip"));
        Require(Ui->Labels.Contains(TEXT("检查中"))&&!Ui->Labels.Contains(TEXT("未发现异常"))&&
            !Ui->Labels.Contains(TEXT("完整")),TEXT("inspection cannot imply an uninjured body"));
        TakeFrame(TEXT("care-12-unknown"));break;
    case 21:
        if(Human.bUnknown&&Elapsed<2.f)return;
        Require(!Human.bUnknown&&!Sim.Bleeding(),TEXT("continuous inspection reveals readings without treating"));
        Require(Ui->Labels.ContainsByPredicate([](const FString& Label){return Label.StartsWith(TEXT("生命流失"))&&Label.EndsWith(TEXT("/ 分"));}),
            TEXT("training presents losses per minute after inspection"));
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
    case 26:
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSheet")))
        {
            Check(Panel::Gear);TabTo(Panel::Course);Advance(96);return;
        }
        Click(Op::Slot,0);break;
    case 96:
        Check(Panel::Course);TakeFrame(TEXT("care-course-items"));TabTo(Panel::Gear);Advance(97);return;
    case 97:
        Check(Panel::Gear);Click(Op::Slot,0);Advance(27);return;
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
        TakeFrame(TEXT("care-19-revive"));TabTo(Panel::Range);break;
    case 39:Click(Op::Pose,0);break;
    case 40:TapAt({580,645});break;
    case 41:
    case 42:
    {
        const auto Across=DummyMesh->GetSocketLocation(TEXT("Arm_R"))-DummyMesh->GetSocketLocation(TEXT("Arm_L"));
        Require((Ui->CameraAxis.Vector()|Across)*(Stage==41?1.:-1.)>10.,
            Stage==41?TEXT("left preset faces the patient's left arm"):TEXT("right preset faces the patient's right arm"));
        if(Stage==41){TapAt({645,645});break;}
        TapAt({515,645});break;
    }
    case 43:
    {
        Require(FMath::Abs(Ui->Orbit)==180.f,TEXT("back preset"));
        const auto From=Ui->Absolute({600.,350.}),To=Ui->Absolute({671.,378.});
        FogProbe::ProbePointer(GetWorld(),From,EProbe::Down,From);
        FogProbe::ProbePointer(GetWorld(),To,EProbe::Move,From);
        FogProbe::ProbePointer(GetWorld(),To,EProbe::Up,To);
        Require(FogProbe::ProbePointer(GetWorld(),To,EProbe::WheelUp,To),TEXT("mouse wheel routed through the captured viewport"));
        break;
    }
    case 44:
        Require(FMath::Abs(Ui->Orbit-135.27f)<2.f&&FMath::Abs(Ui->Pitch-15.68f)<2.f&&Sim.Marks.IsEmpty(),
            TEXT("drag orbits without firing a shot"));
        Require(Ui->Zoom>1.1f,TEXT("wheel over capture zooms in"));
        TapAt({450,645});break;
    case 45:
        Require(Ui->Orbit==0.f&&Ui->Pitch==0.f&&Ui->Zoom==1.f,TEXT("front preset resets zoom and pitch"));
        PickLeg();break;
    case 46:
        Require(!Ui->bDirect&&Sim.Selection==Clinic::LeftThigh&&Sim.Marks.IsEmpty(),TEXT("clicking rendered thigh selects only"));
        TapAt({955,289});break;
    case 47:
        Require(Ui->bDirect,TEXT("direct impact enabled"));
        PickLeg();break;
    case 48:
        Require(Sim.Marks.Num()==1&&Sim.Marks[0].Region==Clinic::LeftThigh&&GearRig&&GearRig->Rim&&
            GearRig->Rim->GetInstanceCount()==1&&!Sim.LastImpact.IsEmpty(),TEXT("same pick adds a visible contact and report"));
        Require(Sim.LastImpact.Contains(TEXT("部位损失"))&&!Sim.LastImpact.Contains(TEXT("("))&&Ui->Labels.Contains(Sim.LastImpact),
            TEXT("live feedback gives local damage without world position"));
        TakeFrame(TEXT("clinic-mark-stand"));Click(Op::Pose,1);break;
    case 49:
    {
        if(Elapsed<.95)return;
        FTransform Dot;
        if(Sim.Marks.Num()==1&&GearRig&&GearRig->Rim&&GearRig->Rim->GetInstanceTransform(0,Dot,true))
        {
            const auto& Mark=Sim.Marks[0];
            const auto Current=DummyMesh->GetSocketTransform(Mark.Bone).TransformPosition(Mark.Local);
            Require(FVector::Dist(Current,Mark.World)>5.&&FVector::Dist(Current,Dot.GetLocation())<1.,
                TEXT("dot moves with actual skin throughout crouch"));
        }
        else Require(false,TEXT("surviving contact available on crouch"));
        TakeFrame(TEXT("clinic-mark-crouch"));TabTo(Panel::History);Advance(320);return;
    }
    case 320:
        Check(Panel::History);
        Require(Ui->Labels.ContainsByPredicate([](const FString& L){return L.StartsWith(TEXT("坐标    X"));})&&
            Ui->Labels.ContainsByPredicate([](const FString& L){return L.StartsWith(TEXT("骨骼    "));})&&
            Sim.Events.ContainsByPredicate([&](const FString& L){return L.Contains(TEXT("    ("))&&Ui->Labels.Contains(L);}),
            TEXT("history preserves detailed event, location and bone"));
        TakeFrame(TEXT("teach-history"));TabTo(Panel::Lab);break;
    case 321:
        Check(Panel::Lab);Click(Op::Test);break;
    case 322:
        Require(Ui->Labels.ContainsByPredicate([](const FString& L){return L.StartsWith(TEXT("病例检查"))&&L.Contains(TEXT(" 0 项失败"));}),
            TEXT("audit totals remain available at experiment desk"));
        TakeFrame(TEXT("teach-audit"));TapAt({901,651});break;
    case 323:
        Require(Ui->Confirm==0&&Ui->Labels.Contains(TEXT("确认重置")),TEXT("experiment reset explains scope before changing state"));
        TakeFrame(TEXT("teach-reset"));TapAt({527,445});break;
    case 324:
        Require(Ui->Confirm<0&&Sim.Marks.Num()==1,TEXT("cancel preserves the original patient"));
        TabTo(Panel::Range);break;
    case 325:
        Require(!Ui->Labels.ContainsByPredicate([](const FString& L){return L.Contains(TEXT("项通过"))||L.Contains(TEXT("项失败"));}),
            TEXT("leaving experiment removes its diagnostic result"));
        TabTo(Panel::Lab);Advance(50);return;
    case 50:Click(Op::Wound);break;
    case 51:
        Require(GearRig&&!GearRig->NextDrop.IsEmpty()&&Sim.Bleeding(),TEXT("open wound creates emitter on rig"));
        Click(Op::Particles);break;
    case 52:
        Require(!Sim.bMarks&&GearRig&&GearRig->NextDrop.IsEmpty()&&GearRig->Flecks.IsEmpty()&&Sim.Marks.Num()==1,
            TEXT("particle toggle stops ongoing effects without clearing mark"));
        Click(Op::Particles);break;
    case 53:
        Require(Sim.bMarks&&GearRig&&!GearRig->NextDrop.IsEmpty(),TEXT("particles resume only for open wounds"));
        Click(Op::Clear);break;
    case 54:
        Require(Sim.Marks.IsEmpty()&&GearRig&&GearRig->Rim&&GearRig->Rim->GetInstanceCount()==0&&
            !GearRig->NextDrop.IsEmpty(),TEXT("clear removes only impact pins"));
        Click(Op::Hide);break;
    case 55:
        Require(Sim.bHidden&&GearRig&&GearRig->Flecks.IsEmpty()&&GearRig->NextDrop.IsEmpty(),
            TEXT("hidden patient leaves no frozen particles"));
        Click(Op::Hide);break;
    case 56:
        Require(!Sim.bHidden&&GearRig&&!GearRig->NextDrop.IsEmpty(),TEXT("visible patient resumes current wounds"));
        Advance(557);return;
    default:EndBench();return;
    }
    Advance();
}
#endif
