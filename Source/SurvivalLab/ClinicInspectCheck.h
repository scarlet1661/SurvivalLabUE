#pragma once
#include "ClinicBoard.h"
#include "ClinicForm.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogPointerCheck.h"

#if !UE_BUILD_SHIPPING
namespace ClinicInspectCheck
{
    using Op=EClinicAction;
    using Page=EClinicPage;
    using Tap=EClinicTap;

    inline void Geometry(ARidgeController& PC)
    {
        FClinicForm Low,High,Hollow,Thin,Thick;
        Low.Cartridge(1,10);High.Cartridge(80,10);Hollow.Cartridge(80,9);
        bool Same=High.Positions.Num()==Low.Positions.Num()&&Low.Positions.Num()>0;
        for(int I=0;Same&&I<Low.Positions.Num();++I)
            Same=Low.Positions[I].Equals(High.Positions[I]*.85,1.e-5);
        PC.Require(Same,TEXT("damage uniformly scales cartridge from .85 to 1"));
        auto Tip=[](const FClinicForm& Form)
        {
            double Max=-1.;
            for(auto& V:Form.Positions)if(V.Y*V.Y+V.Z*V.Z<.00001)Max=FMath::Max(Max,V.X);
            return Max;
        };
        PC.Require(Tip(Hollow)<21.&&Tip(Hollow)>19.&&Tip(High)>22.,TEXT("P9 cavity is recessed and closes at P10"));
        FClinicForm Dark;Dark.Cartridge(80,50);
        bool Band=false;
        if(Dark.Tones.Num()==High.Tones.Num())
            for(int I=0;I<High.Tones.Num();I++)if(High.Tones[I].R>Dark.Tones[I].R+.5f)Band=true;
        PC.Require(Band,TEXT("band darkens with penetration"));
        Thin.Plate(1,1);Thick.Plate(4,200);
        PC.Require(FBox(Thick.Positions).GetSize().X>FBox(Thin.Positions).GetSize().X+2.5&&
            FClinicForm::ToneAt(1)>FClinicForm::ToneAt(2)&&FClinicForm::ToneAt(2)>FClinicForm::ToneAt(3)&&
            FClinicForm::ToneAt(3)>FClinicForm::ToneAt(4),TEXT("plate thickness and four distinct gray tiers"));
    }

    inline void Step(ARidgeController& PC,UClinicBoard& Ui,UClinicShelf& Shelf,const FClinicRecord& S,
        TFunctionRef<void(Op,int)> Click,TFunctionRef<void(FVector2D)> TapAt)
    {
        const auto& Kit=Shelf.Kit;
        const auto& Profile=Kit.Profiles[Kit.Profile];
        const auto& Front=S.Pads[Clinic::Front];
        const auto& Part=S.Parts[S.Selection];
        const auto* Wound=Part.Wound(S.WoundId);
        auto Tab=[&](Page P){Click(Op::Page,int(P));};
        auto Press=[&](Tap Kind,int Id)
        {
            for(const auto& Hit:Ui.Controls)if(Hit.Tap==Kind&&Hit.A==Id)
            {
                TapAt(Hit.Center());return;
            }
            PC.Require(false,FString::Printf(TEXT("missing inspector button %d/%d at %d"),int(Kind),Id,PC.Stage));
        };
        auto Set=[&](Op What,int Value)
        {
            for(const auto& Hit:Ui.Controls)if(Hit.Tap==Tap::Track&&Hit.Action==What)
            {
                const double T=double(Value-Hit.B)/(Hit.C-Hit.B);
                const auto From=Ui.Absolute(Hit.Center());
                const auto To=Ui.Absolute({Hit.Bounds.Min.X+T*Hit.Bounds.GetSize().X+(T==0.?-2.:T==1.?2.:0.),Hit.Center().Y});
                FogProbe::ProbePointer(PC.GetWorld(),From,FogProbe::EProbe::Down,From);
                FogProbe::ProbePointer(PC.GetWorld(),To,FogProbe::EProbe::Move,From);
                FogProbe::ProbePointer(PC.GetWorld(),To,FogProbe::EProbe::Up,To);
                return;
            }
            PC.Require(false,FString::Printf(TEXT("missing slider %d at %d"),int(What),PC.Stage));
        };
        auto Check=[&](bool Pass,const TCHAR* Label)
        {
            PC.Require(Pass,FString::Printf(TEXT("inspector %d %s"),PC.Stage,Label));
        };
        switch(PC.Stage-500)
        {
        case 57:Geometry(PC);Press(Tap::Confirm,0);break;
        case 58:Check(Ui.Confirm==0,TEXT("partial reset requires confirmation"));Press(Tap::Reset,0);break;
        case 59:Check(!S.Bleeding()&&S.bPaused&&!Kit.Items.IsEmpty(),TEXT("patient reset keeps personal stock"));Tab(Page::Armor);break;
        case 60:Press(Tap::Plate,Clinic::Front);break;
        case 61:
            Check(Ui.Armor==Clinic::Front&&!Ui.bShell,TEXT("plate list selects armor"));
            PC.TakeFrame(TEXT("inspect-00-angle"));
            Press(Tap::DetailAngle,0);break;
        case 62:Set(Op::Grade,1);break;
        case 63:Set(Op::Maximum,1);break;
        case 64:Click(Op::TurnPad,Clinic::Front);break;
        case 65:
            Check(Front.bOn&&Front.Tier==1&&Front.Maximum==1&&Ui.PartYaw==0.f,TEXT("thin front face, equipped"));
            PC.TakeFrame(TEXT("inspect-01-front"));Press(Tap::DetailAngle,90);break;
        case 66:
            Check(Ui.PartYaw==90.f,TEXT("thin edge"));PC.TakeFrame(TEXT("inspect-02-thin"));
            Set(Op::Grade,4);break;
        case 67:Set(Op::Maximum,200);break;
        case 68:
            Check(Front.Tier==4&&Front.Maximum==200&&Front.Current==1.,TEXT("tier and thickness don't replenish durability"));
            PC.TakeFrame(TEXT("inspect-03-thick"));Set(Op::Durability,0);break;
        case 69:Press(Tap::DetailAngle,180);break;
        case 70:
            Check(!Front.Protects()&&Front.bOn&&Ui.PartYaw==180.f,TEXT("damaged reverse"));
            PC.TakeFrame(TEXT("inspect-04-back"));Click(Op::Repair,0);break;
        case 71:Press(Tap::DetailAngle,0);break;
        case 72:
            Check(Front.Protects()&&Front.Current==200.,TEXT("repair button restores full configured durability"));
            PC.TakeFrame(TEXT("inspect-05-tier4"));Press(Tap::Detail,1);break;
        case 73:
            Check(Ui.bShell&&FMath::Abs(Ui.PartYaw)>45.f,TEXT("shows full cartridge profile on opening"));
            PC.TakeFrame(TEXT("inspect-06-default"));Click(Op::Profile,1);break;
        case 74:
            Check(Kit.Profile==1,TEXT("ammo slot one"));
            Press(Tap::DetailAngle,90);break;
        case 75:Set(Op::Damage,1);break;
        case 76:Set(Op::Pen,9);break;
        case 77:Set(Op::Ricochet,17);break;
        case 78:
            Check(Profile.Damage==1&&Profile.Pen==9&&S.Ricochet==17&&Ui.PartYaw==90.f,TEXT("hollow side view with minimum D"));
            PC.TakeFrame(TEXT("inspect-07-small"));Set(Op::Damage,80);break;
        case 79:
            Check(Profile.Damage==80&&Profile.Pen==9,TEXT("max D retains P"));PC.TakeFrame(TEXT("inspect-08-large"));
            Press(Tap::DetailAngle,0);break;
        case 80:
            Check(Ui.PartYaw==0.f&&Ui.Labels.Contains(TEXT("空心尖")),TEXT("hollow tip selected"));PC.TakeFrame(TEXT("inspect-09-hollow"));
            Set(Op::Pen,10);break;
        case 81:
            Check(Profile.Pen==10&&Ui.Labels.Contains(TEXT("实心尖")),TEXT("solid at boundary"));PC.TakeFrame(TEXT("inspect-10-solid"));
            Press(Tap::DetailAngle,180);break;
        case 82:
            Check(Ui.PartYaw==180.f,TEXT("base angle"));PC.TakeFrame(TEXT("inspect-11-base"));
            Press(Tap::DetailAngle,90);break;
        case 83:Set(Op::Pen,50);break;
        case 84:PC.TakeFrame(TEXT("inspect-12-band"));Press(Tap::Spin,0);break;
        case 85:
        {
            Check(Ui.bSpin&&Ui.PartYaw>91.f,TEXT("auto orbit advances"));
            const auto P=Ui.Absolute({622.,323.}),Q=Ui.Absolute({697.,375.});
            FogProbe::ProbePointer(PC.GetWorld(),P,FogProbe::EProbe::Down,P);
            FogProbe::ProbePointer(PC.GetWorld(),Q,FogProbe::EProbe::Move,P);
            FogProbe::ProbePointer(PC.GetWorld(),Q,FogProbe::EProbe::Up,Q);break;
        }
        case 86:
            Check(!Ui.bSpin&&Ui.PartYaw<80.f&&Ui.PartPitch>20.f&&S.Marks.IsEmpty()&&Profile.Pen==50&&Profile.Damage==80,
                TEXT("manual orbit stops spin and cannot cause or change a hit"));
            Press(Tap::Spin,0);break;
        case 87:Press(Tap::Plate,Clinic::Rear);break;
        case 88:
            Check(!Ui.bSpin&&!Ui.bShell&&Ui.PartYaw==19.f&&Ui.PartPitch==9.f&&Ui.Armor==Clinic::Rear,TEXT("armor has own stable initial view"));
            Click(Op::Profile,2);break;
        case 89:Check(Kit.Profile==2,TEXT("ammo slot two"));Click(Op::Profile,0);break;
        case 90:Tab(Page::Lab);break;
        case 91:Check(Kit.Profile==0&&S.bPaused,TEXT("ammo slot zero"));Set(Op::Health,1);break;
        case 92:Check(S.HP==1.&&S.bGlobalLock,TEXT("HP 1 locks"));Set(Op::Health,25);break;
        case 93:Check(S.HP==25.&&!S.bGlobalLock,TEXT("HP 25 unlocks"));Set(Op::Health,100);break;
        case 94:Click(Op::SelectPart,Clinic::LeftArm);break;
        case 95:Check(S.HP==100&&S.Selection==Clinic::LeftArm,TEXT("choose arm"));Set(Op::Integrity,1);break;
        case 96:Check(Part.Maximum==1.&&Part.Health==1.,TEXT("minimum integrity"));Set(Op::Integrity,200);break;
        case 97:Check(Part.Maximum==200.&&Part.Health==200.,TEXT("maximum integrity preserves fraction"));Click(Op::Break,0);break;
        case 98:Check(Part.Fracture==1,TEXT("fracture"));Click(Op::Break,0);break;
        case 99:Check(Part.Fracture==2,TEXT("break"));Click(Op::Destroy,0);break;
        case 100:Check(Part.bLocked&&Part.Health==0.&&!Part.bLost,TEXT("zero and lock, still present"));Set(Op::Integrity,97);break;
        case 101:Check(Part.Health==0.&&Part.Maximum==97.,TEXT("zero stays zero"));Click(Op::Wound,0);break;
        case 102:Check(Wound&&!Wound->bHeavy&&Wound->bBleeding,TEXT("light wound"));Click(Op::Wound,1);break;
        case 103:Check(Wound&&Wound->bHeavy&&Part.Wounds.Num()==2,TEXT("heavy wound"));Click(Op::Swell,0);break;
        case 104:Check(Wound&&Wound->bSwollen&&Wound->bRolled,TEXT("force swelling"));Click(Op::Wound,1);break;
        case 105:Click(Op::Age,0);break;
        case 106:Check(Wound&&Wound->Age>=1200.&&Wound->bRolled,TEXT("one-time check after aging"));Click(Op::Bounce,0);break;
        case 107:Check(!S.bArmed&&S.Dizziness>0,TEXT("ordinary bounce"));Click(Op::Bounce,1);break;
        case 108:Check(S.bArmed&&S.Painkiller>0,TEXT("rare bounce"));Click(Op::Bounce,2);break;
        case 109:Check(!S.bArmed&&S.Overdrive>0,TEXT("positive chain"));Click(Op::Bounce,3);break;
        case 110:Check(S.Blackout>0&&S.Overdrive==0.,TEXT("negative chain"));Click(Op::Auto,0);break;
        case 111:Check(!S.bAuto,TEXT("auto revive off"));Click(Op::Auto,0);break;
        case 112:Press(Tap::Confirm,1);break;
        case 113:Check(S.bAuto&&Ui.Confirm==1,TEXT("auto revive on"));Press(Tap::Reset,1);break;
        case 114:Check(Front.bOn&&Front.Current==200.&&!S.Bleeding()&&S.Clock==0.,TEXT("keep armor only"));Click(Op::Speed,60);break;
        case 115:Check(S.Speed==60,TEXT("60x"));Click(Op::Speed,20);break;
        case 116:Check(S.Speed==20,TEXT("20x"));Click(Op::Speed,5);break;
        case 117:Check(S.Speed==5,TEXT("5x"));Click(Op::Speed,1);break;
        case 118:Check(S.Speed==1&&S.bPaused,TEXT("1x paused"));Click(Op::Step,0);break;
        case 119:Check(FMath::IsNearlyEqual(S.Clock,5.,.01)&&S.bPaused,TEXT("exact five second step"));Click(Op::Pause,0);break;
        case 120:Check(S.Clock>5.&&!S.bPaused,TEXT("play"));Click(Op::Pause,0);break;
        case 121:Check(S.bPaused,TEXT("pause"));Click(Op::Test,0);break;
        case 122:Check(PC.Bay->Feedback.Contains(TEXT("0 项失败"))&&!Kit.Items.IsEmpty()&&Front.Current==200.,
            TEXT("independent audit completes without using inventory"));Click(Op::Grip,0);break;
        case 123:Check(PC.Runner()->Partner()->Mirrored==PC.Runner(),TEXT("mirror"));Click(Op::Grip,0);break;
        case 124:Check(!PC.Runner()->Partner()->Mirrored,TEXT("stop mirror"));Click(Op::Walk,1);break;
        case 125:Check(S.Gait!=EClinicGait::Rest,TEXT("walk"));Click(Op::Walk,0);break;
        case 126:Check(S.Gait==EClinicGait::Rest,TEXT("stop walk"));Click(Op::SimHit,0);break;
        case 127:Check(PC.Bay->Target(true)->Sim.S.Bleeding()&&!S.Bleeding(),TEXT("direct hit affects only player"));Click(Op::Pulse,1);break;
        case 128:
            Check(PC.Bay->Target(true)->Sim.S.Dazzle>0,TEXT("flash exercise"));
            Click(Op::Pulse,0);break;
        case 129:Check(PC.Bay->Target(true)->Sim.S.HP<92.,TEXT("pulse exercise"));Press(Tap::Confirm,2);break;
        case 130:Check(Ui.Confirm==2,TEXT("full reset requires confirmation"));Press(Tap::Cancel,0);break;
        case 131:Check(Ui.Confirm<0&&!Kit.Items.IsEmpty(),TEXT("cancel preserves stock"));Press(Tap::Confirm,2);break;
        case 132:Press(Tap::Reset,2);break;
        case 133:Check(Kit.Items.IsEmpty()&&Kit.Slot==-1&&!Front.bOn&&PC.Bay->Target(true)->Sim.S.HP==100.,
            TEXT("full reset clears training gear, armor and health"));PC.EndBench();return;
        default:PC.EndBench();return;
        }
        PC.Advance();
    }
}
#endif
