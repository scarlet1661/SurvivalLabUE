#include "ClinicAudit.h"

void Clinic::Audit(const FClinicTuning& Tables,TFunctionRef<void(bool,const TCHAR*)> Test)
{
    auto Near=[](double A,double B){return FMath::Abs(A-B)<.00001;};
    auto Run=[](FClinicSim& State,double Time,FClinicBag* Items=nullptr)
    {
        State.bExamVisible=false;
        State.S.bPaused=false;
        while(Time>1.e-8)
        {
            const double T=FMath::Min(Time,4.);
            State.Run(T,Items);Time-=T;
        }
    };
    FClinicSim P,D;
    P.Start(Tables,false,21);
    D.Start(Tables,true,74);
    auto& S=D.S;
    FClinicBag Storage;Storage.Reset(Tables);
    Test(P.S.HP==100&&P.S.Credit==0&&P.S.Points==0&&Storage.Items.IsEmpty()&&Storage.Slot<0&&
        Storage.Size(0)==FIntPoint(4,1)&&!Storage.Plate,TEXT("empty training session, four pockets, zero credit"));
    Test(S.Selection==LeftThigh&&S.Credit==5000&&S.Points==-1&&S.Weight()==0.&&S.Pads.Num()==13&&S.Parts.Num()==9&&
        S.Parts[0].Maximum==25&&S.Parts[1].Maximum==85&&S.Parts[2].Maximum==70&&S.Parts[3].Maximum==60&&
        S.Parts[6].Maximum==40&&S.Parts[7].Maximum==25,TEXT("dummy and all nine regional maxima"));
    P.Incoming(false);
    const auto Hidden=P.Snapshot();
    Test(P.S.HP==100&&P.S.Drain()==0.&&Hidden.HP==-1&&Hidden.bUnknown&&Hidden.Flags(3)==TEXT("未知")&&
        Hidden.Events.IsEmpty()&&Hidden.Marks.IsEmpty()&&Hidden.Adrenaline==30,TEXT("a miss hides global values, labels, events and marks"));
    P.Inspect(true);P.RealTime(.9,true);P.Inspect(false);P.RealTime(.5,true);
    Test(P.Snapshot().bUnknown&&P.Snapshot().Inspection==0.,TEXT("leave inspection at 0.9 seconds to cancel"));
    P.Inspect(true);P.RealTime(.99,true);
    Test(P.Snapshot().bUnknown,TEXT("reopening does not inherit old time"));
    P.RealTime(.01,true);
    Test(!P.Snapshot().bUnknown&&P.Snapshot().HP==100&&P.S.Adrenaline>27,TEXT("one full second reveals a clear result before expiration"));
    P.Rolls={.45};
    P.Incoming(true);
    Test(P.S.HP==92&&P.S.Parts[RightArm].Health==52&&P.S.Drain()==24&&S.HP==100&&!S.Bleeding()&&
        P.Snapshot().bUnknown&&P.Snapshot().Inspection==0.,TEXT("hit applies once to player only and restarts the visible check"));
    bool Clean=true;
    for(const auto& Part:P.Snapshot().Parts)Clean&=Part.Wounds.IsEmpty()&&Part.Maximum==0.&&Part.Health==0.&&Part.Trauma==0.;
    Test(Clean,TEXT("concealed copy has zero readings and wounds for every target"));
    P.RealTime(.7,true);P.Incoming(false);P.RealTime(.99,true);
    Test(P.Snapshot().bUnknown,TEXT("new attack resets an inspection underway"));
    P.RealTime(.01,true);
    Test(P.Snapshot().HP==92&&P.Snapshot().Parts[RightArm].Wounds.Num()==1,TEXT("show the actual current readings"));
    P.Reset();P.Incoming(false);P.RealTime(29.,true);P.Incoming(false);P.RealTime(29.99,true);
    Test(P.Snapshot().bUnknown,TEXT("miss at second 29 extends reveal beyond second 58"));
    P.RealTime(.01,true);
    Test(!P.Snapshot().bUnknown&&P.S.Adrenaline<1.e-8,TEXT("independent real-time reveal at second 59 while paused"));
    P.Reset();P.Land(1.4);
    Test(P.S.HP==98&&P.S.Parts[7].Health==24.&&P.S.Parts[8].Health==24.&&!P.S.Bleeding()&&!P.Snapshot().bUnknown,TEXT("landing split evenly without incoming attack"));
    P.Land(99.);Test(P.S.HP==89.,TEXT("landing loss is capped"));
    P.Reset();Storage.EquipPlate(1);P.PlayerFrag(0.,false,Storage);
    Test(Storage.Front==72&&Storage.Rear==80&&P.S.HP==91&&P.S.Parts[1].Health==76&&!P.S.Bleeding(),TEXT("standard absorbs 8 of 17 on matching face only"));
    Storage.EquipPlate(2);P.PlayerFrag(0.,true,Storage);
    Test(Storage.Front==120&&Storage.Rear==108&&P.S.HP==86,TEXT("slate saves 12 of 17 from rear"));
    P.Reset();P.PlayerFrag(4.3,false,Storage);
    Test(P.S.HP==100&&P.Snapshot().bUnknown,TEXT("plate can absorb all without suppressing adrenaline"));
    P.Flash(0.,1.);Test(Near(P.S.Dazzle,2.65)&&!P.S.Bleeding(),TEXT("flash glare never creates a wound"));
    P.S.HP=1.;P.Incoming(true);
    Test(P.S.bDead&&P.Snapshot().HP==0&&!P.Snapshot().bUnknown,TEXT("death ends concealment immediately"));
    D.Reset();
    auto* W=D.Wound(2,true);
    const int Id=W->Id;
    D.Wound(2,true);
    Test(S.Drain()==300.&&S.Parts[2].Wounds.Last().Id>Id,TEXT("two independent fresh heavy wounds give 300 per minute"));
    D.Wound(3,false);
    S.Parts[2].Wounds.Last().bBleeding=false;
    Test(S.Drain()==174.,TEXT("one heavy and one light give 174"));
    auto& Heavy=S.Parts[2].Wounds[0];
    Heavy.Age=24.;
    Test(S.Drain()==294.,TEXT("heavy caps after 24 seconds"));
    Heavy.bBleeding=false;
    Test(Heavy.Rate()==0.&&S.Drain()==24.,TEXT("only the closed wound stops losing blood"));
    Heavy.Age=1199.99;D.Rolls={.18,.31};
    D.Step(.01);
    Test(Heavy.bSwollen&&Heavy.bRolled&&D.Rolls.Num()==1,TEXT("a closed heavy wound can still swell at twenty minutes"));
    D.RollSwelling(Heavy);
    Test(D.Rolls.Num()==1,TEXT("swelling is checked once"));
    Heavy.bBleeding=true;
    Test(D.StartJob(Clinic::Splash,2,Id),TEXT("splash selected heavy wound"));
    Run(D,4.);
    Test(Heavy.bProtected&&!Heavy.bSwollen&&Heavy.bBleeding,TEXT("splash protects without closing"));
    D.Reset();D.Wound(LeftArm,false);
    D.Step(.04);
    Test(Near(S.HP,99.984)&&Near(S.Parts[0].Health,25.-.016*.0035*25.)&&
         Near(S.Parts[3].Health,60.-.016*.0035*60.-.08*.016),TEXT("systemic and local loss use summed minute rates"));
    D.Reset();S.Parts[Belly].Health=0.;S.Food=S.Water=0.;
    Test(S.Drain()==35.,TEXT("empty abdomen plus starvation and dehydration"));
    D.Reset();S.Speed=60;S.bPaused=false;D.Run(.1);
    Test(Near(S.Clock,4.)&&Near(D.Debt,2.),TEXT("bounded accelerated catch-up"));
    D.Run(0.);
    Test(Near(S.Clock,6.)&&Near(D.Debt,0.),TEXT("remaining time debt is conserved"));
    D.Reset();D.Manual=5.;D.Run(0.);D.Run(0.);
    Test(S.bPaused&&Near(S.Clock,5.),TEXT("manual five seconds does not unpause"));

    FClinicContact C;
    C.Region=Chest;C.Surface=Front;
    auto Arm=[&]()
    {
        D.Reset();S.Ricochet=0.;
        S.Pads[Front].Tier=3;S.Pads[Front].bOn=S.Pads[Rear].bOn=true;
        D.Rolls={.99,.99,.99};
    };
    Arm();auto Impact=D.Impact(C,29,40);
    Test(Impact.bBlocked&&Near(Impact.Loss,2.6)&&Near(S.Pads[Front].Current,71.)&&S.Pads[Rear].Current==80.&&
        !S.Bleeding()&&S.Parts[Chest].Fracture==0&&Near(S.Parts[Chest].Trauma,2.08),TEXT("29 stops at tier 3 and costs nine durability plus 2.6 local"));
    Arm();Impact=D.Impact(C,30,40);
    Test(!Impact.bBlocked&&Near(Impact.Residual,15.)&&Near(Impact.Loss,31.2)&&S.Pads[Front].Current==71.&&
        S.Pads[Rear].Current==80.&&S.HP==100.,TEXT("30 passes at equality leaving 15 and costs 31.2 local only"));
    Arm();S.bThrough=true;D.Impact(C,30,40);
    Test(S.Pads[Rear].Current==73.&&Near(S.Parts[Chest].Health,53.8),TEXT("opposite face half damage wears armor once"));
    Arm();S.Pads[Front2].bOn=true;D.Impact(C,35,40);
    Test(S.Pads[Front].Current==71.&&S.Pads[Front2].Current==51.&&Near(S.Parts[Chest].Health,82.4),TEXT("second layer stops after first layer passes"));
    Arm();S.Pads[Front].Current=.4;S.Pads[Rear].bOn=false;
    Impact=D.Impact(C,1,40);
    Test(Impact.bBlocked&&S.Pads[Front].Current==0&&S.Weight()==0.,TEXT("last positive durability protects then removes weight without underflow"));
    Arm();C.Surface=Skin;D.Impact(C,0,40);
    Test(S.Pads[Front].Current==80&&S.Parts[Chest].Health==45,TEXT("bare surface bypasses armor"));
    D.Reset();D.Rolls.Init(.99,40);
    C.Region=LeftThigh;D.Wound(LeftCalf,false);S.Parts[LeftArm].Health=1.;
    D.Impact(C,5,56);
    Test(S.Parts[LeftThigh].Health==0.&&!S.Parts[LeftThigh].bLost&&S.Parts[LeftArm].Health==0.&&
        S.Parts[RightArm].Health==58.&&S.Parts[RightArm].Trauma==0.,TEXT("single pass excess cannot ricochet through other parts"));
    D.Impact(C,5,2);
    Test(S.Parts[LeftThigh].bLost&&S.Parts[LeftThigh].Rate()==150.&&S.Parts[LeftCalf].bLost&&
        S.Parts[LeftCalf].Wounds.IsEmpty()&&S.Valid(RightCalf)&&!D.Impact(C,1,1).bValid,TEXT("repeat impact removes matching thigh and calf, preserves primary bleeding"));
    D.Reset();C.Region=Head;D.Impact(C,10,30);
    Test(S.bDead&&S.Awareness==0.&&!S.Abilities().bAlive,TEXT("head fatality"));
    D.Reset();C.Region=Chest;D.Impact(C,10,70);D.Impact(C,10,18);
    Test(S.bDead,TEXT("thorax fatality"));
    D.Reset();C.Region=Belly;D.Impact(C,10,70);
    Test(!S.bDead&&S.Parts[Belly].bLocked&&S.Parts[Belly].Fracture==0,TEXT("abdominal loss is survivable and cannot fracture"));
    D.Reset();C.Region=RightArm;D.Rolls={.1,.1};
    D.Impact(C,30,20);
    Test(S.Parts[RightArm].Fracture==1&&S.Parts[RightArm].Rate()==150,TEXT("independent fracture and heavy bleed"));
    D.Reset();C.Region=Head;C.Surface=Helmet;S.Pads[Helmet].bOn=true;S.Ricochet=100;
    D.Rolls={.5,.3,.4,.5,.6,.009};D.Impact(C,50,70);
    Test(S.bArmed&&S.Painkiller==120&&S.Pads[Helmet].Current==61&&S.Parts[0].Health==25,TEXT("one percent rare branch costs four and arms the chain"));
    D.Rolls={.6,.499};D.Impact(C,50,70);
    Test(!S.bArmed&&S.Overdrive==90&&S.Clarity==100&&S.Dizziness==0&&S.Composure==100,TEXT("positive armed branch under one half"));
    S.bArmed=true;D.Rolls={.4,.5};D.Impact(C,50,70);
    Test(!S.bArmed&&S.Overdrive==0.&&S.Blackout==20.&&!S.bDead&&!S.Abilities().bAwake,TEXT("negative armed branch creates temporary blackout"));

    D.Reset();S.Parts[LeftArm].Fracture=2;
    Test(S.Function(LeftArm)==0.&&!S.Abilities().bReload&&S.Abilities().bRight,TEXT("a full integrity broken arm cannot reload"));
    Test(D.StartJob(Splint,LeftArm,-1),TEXT("first splint"));Run(D,5.);
    Test(S.Parts[LeftArm].Fracture==1&&!S.Abilities().bLeft,TEXT("first application leaves fracture"));
    D.StartJob(Splint,LeftArm,-1);Run(D,5.);
    Test(S.Parts[LeftArm].Fracture==0&&S.Abilities().bLeft,TEXT("second application restores structure"));
    D.Reset();S.Parts[LeftArm].Fracture=S.Parts[RightArm].Fracture=2;
    Test(!S.Abilities().bWeapon&&!S.Abilities().bAim&&!S.Abilities().bReload&&!D.StartJob(Splint,LeftArm,-1),
        TEXT("no solo treatment and no crosshair with both arms unusable"));
    S.bHelp=true;
    Test(D.StartJob(Splint,LeftArm,-1),TEXT("assistant overrides failed arms for treatment"));
    S.Parts[LeftArm].Fracture=0;Run(D,5.);
    Test(S.Credit==5000,TEXT("invalidated splint returns payment"));
    D.Reset();S.Parts[LeftCalf].Fracture=1;
    Test(S.Abilities().bLimp&&S.Abilities().Speed==.55&&!S.Abilities().bWalk,TEXT("limp with strong opposite leg"));
    S.Parts[LeftCalf].bLost=true;
    Test(S.Abilities().bCrawl&&!S.Abilities().bLimp&&S.Abilities().Speed==.3,TEXT("missing leg segment forces crawl"));
    D.Reset();S.Fatigue=65;
    Test(!S.Abilities().bSprint&&S.Abilities().bWalk,TEXT("strict fatigue threshold"));
    S.Fatigue=98.;
    Test(!S.Abilities().bMove&&!S.Abilities().bWeapon,TEXT("exhaustion prevents move and weapon"));
    D.Reset();S.Parts[Chest].Fracture=2;S.Parts[Chest].Health=42.5;
    Test(S.Oxygen()==61&&!S.Abilities().bSprint&&S.Abilities().bWalk,TEXT("low oxygen prevents sprint"));
    D.Reset();S.Awareness=25.;
    Test(S.Abilities().bAwake&&S.Abilities().bActive,TEXT("awareness equality is awake"));
    S.Awareness=9.;S.bHelp=true;S.Blackout=1.;
    Test(!D.Assist()&&!S.bDead,TEXT("timed blackout cannot be bypassed"));
    S.Blackout=0.;
    Test(D.Assist()&&S.Awareness==30.&&S.HP==100.,TEXT("assistance changes awareness only"));
    S.Awareness=0.;
    Test(D.Carry(true)&&D.Extraction(),TEXT("carry permits unconscious extraction"));
    Run(D,15.);
    Test(S.bExtracted&&S.Credit==5500&&Near(S.Clock,15.)&&!D.Extraction(),TEXT("reward once and stop clock at 15 seconds"));
    D.Reset();D.Extraction();Run(D,.2);
    Test(S.Extract>14.,TEXT("extraction does not disqualify its own mobility"));
    S.Blackout=1.;Run(D,.2);
    Test(S.Extract==0.&&!S.bExtracted,TEXT("loss of consciousness without carry interrupts exit"));

    D.Reset();S.HP=25.;S.Parts[Belly].Health=17.5;D.LockCheck();
    Test(!S.bGlobalLock&&!S.Parts[Belly].bLocked,TEXT("equality at 25 percent does not lock"));
    S.HP=24.;S.Parts[Belly].Health=17.4;D.LockCheck();Run(D,1.);
    Test(S.bGlobalLock&&S.Parts[Belly].bLocked&&S.HP==24.&&S.Parts[Belly].Health==17.4,TEXT("ordinary recovery cannot clear locks"));
    S.Booster=2.;Run(D,3.);
    Test(S.Booster==0.&&S.HP==24.&&S.Parts[Belly].Health==17.4,TEXT("enhancer expires without unlocking critical parts"));
    D.Reset();S.HP=24.;D.LockCheck();
    Test(!D.Station(),TEXT("station rejects standing"));
    S.bSeated=true;S.Seat=.99;
    Test(D.Station()&&S.Credit==2500&&S.Station==30.,TEXT("pay once at a seated station"));
    Test(!D.StartJob(Booster,5,-1)&&D.StartJob(Relief,5,-1),TEXT("concurrent whitelist while transfusing"));
    Run(D,30.);
    Test(Near(S.HP,84.)&&Near(S.Restored,60.)&&Near(S.Assisted,90.)&&S.Station==0.&&!S.bGlobalLock&&S.Painkiller>0.,
        TEXT("24 to 84 exactly in thirty seconds and 90 seconds of support"));
    Run(D,1.);
    Test(Near(S.HP,84.5),TEXT("post-station global recovery starts only after completion"));
    D.Reset();S.HP=44.;S.bSeated=true;S.Seat=1.;D.Wound(LeftArm,false);
    Test(!D.Station(),TEXT("active bleeding blocks station"));
    S.Parts[LeftArm].Wounds[0].bBleeding=false;
    D.Station();Run(D,2.);D.Wound(RightArm,false);
    Test(S.Station==0.&&S.Assisted==0.&&S.Credit==2500&&Near(S.HP,48.),TEXT("fresh bleed interrupts without losing restored points or refunding"));
    D.Reset();S.Parts[Head].Health=19;S.Parts[Chest].Health=71;
    S.Assisted=10;S.Food=.18;S.Water=.24;
    D.Recover(1.);
    Test(Near(S.Parts[Head].Health,20.)&&S.Parts[Chest].Health==71.&&Near(S.Food,0.)&&Near(S.Water,0.),
        TEXT("one point of budget is consumed in fixed body order"));
    D.Reset();S.Parts[Belly].Health=0.;D.LockCheck();S.Assisted=30.;S.HP=50.;
    D.Recover(1.);
    Test(Near(S.Parts[Belly].Health,1.2)&&S.HP==50.,TEXT("assisted local exception does not grant global regeneration"));
    D.Wound(3,true);D.Recover(1.);
    Test(Near(S.Parts[Belly].Health,1.2),TEXT("any open wound stops all regeneration"));

    D.Reset();Storage.Reset(Tables);
    Test(Storage.Collect(Tables,Water)&&!Storage.Collect(Tables,Water)&&Storage.Items[0].bTurn&&Storage.Grams(Tables)==550,TEXT("finite shelf plus 1x2 rotation into a four-wide pocket"));
    Test(!Storage.Place(Tables,Storage.Items[0].Serial,0,3,false)&&!Storage.Place(Tables,Storage.Items[0].Serial,0,3,true),TEXT("cannot spill over a pocket edge"));
    Storage.Resize(Tables,1,3);
    const int Bottle=Storage.Items[0].Serial;
    Test(Storage.Place(Tables,Bottle,1,35,false)&&Storage.At(Tables,1,41)==Bottle&&!Storage.Resize(Tables,1,2)&&Storage.Pack==3,
        TEXT("filled bottom half remains selectable and prevents downsizing"));
    Test(Storage.Resize(Tables,2,3)&&Storage.Size(2)==FIntPoint(4,4)&&Storage.Resize(Tables,3,1)&&Storage.Size(3)==FIntPoint(2,2),
        TEXT("independent pack, rig and secure case"));
    for(int K=0;K<5;++K)Storage.Collect(Tables,Bandage,K>0);
    const int Roll=Storage.Items[1].Serial;
    Test(Storage.Items.Num()==3&&Storage.Items[1].Count==4&&Storage.Items[2].Count==1,TEXT("stacks cap at four"));
    Test(Storage.Place(Tables,Roll,2,0,false,true)&&Storage.Find(Roll)->Count==2&&Storage.Items.Last().Count==2,TEXT("split moves half the units to the rig"));
    Test(Storage.Place(Tables,Storage.Items.Last().Serial,1,Storage.Find(Roll)->Cell,false)&&Storage.Find(Roll)->Count==4,TEXT("combine compatible stacks"));
    const int First=D.Wound(LeftArm,false)->Id;
    const int Second=D.Wound(LeftArm,false)->Id;
    int Region=0,Picked=-1;
    Test(!S.Match(Bandage,Region,Picked,true)&&S.Match(Bandage,Region,Picked,false)&&Region==LeftArm&&Picked==First,TEXT("invalid explicit drop rejected, automatic search finds a valid wound"));
    Test(!D.StartJob(Bandage,LeftArm,Second,&Storage,Bottle)&&!Storage.Find(Bottle)->bReserved,TEXT("wrong supply rejected without reservation"));
    Test(D.StartJob(Bandage,LeftArm,Second,&Storage,Roll)&&Storage.Find(Roll)->bReserved&&
        !D.StartJob(Bandage,LeftArm,First,&Storage,Roll)&&!Storage.Discard(Roll)&&!Storage.Transfer(Tables,Roll),
        TEXT("reject duplicate use, moving or discarding the reserved stack"));
    D.Interrupt(&Storage,TEXT("测试取消"));
    Test(Storage.Find(Roll)->Count==4&&!Storage.Find(Roll)->bReserved&&S.Credit==5000,TEXT("packed cancellation releases unused stock"));
    Test(!S.Treated.IsEmpty()&&S.Treated[0].Contains(TEXT("人偶"))&&S.Treated[0].Contains(TEXT("未扣药")),
         TEXT("training history distinguishes a cancelled reservation"));
    D.StartJob(Bandage,LeftArm,Second,&Storage,Roll);S.Selection=1;S.WoundId=-1;
    Run(D,3.,&Storage);
    Test(S.Parts[LeftArm].Wound(First)->bBleeding&&!S.Parts[LeftArm].Wound(Second)->bBleeding&&
        Storage.Find(Roll)->Count==3&&S.Credit==5000,TEXT("capture exact ID; changing selection cannot redirect payment or treatment"));
    Test(!S.Treated.IsEmpty()&&S.Treated[0].Contains(TEXT("完成 · 药品 −1")),TEXT("treatment history marks actual consumption"));
    D.StartJob(Bandage,LeftArm,First);D.Interrupt(nullptr,TEXT("取消"));
    Test(S.Credit==4900&&S.Parts[LeftArm].Wound(First)->bBleeding,TEXT("clinic cancellation is paid at start"));
    Test(!S.Treated.IsEmpty()&&S.Treated[0].Contains(TEXT("已扣100 CR")),TEXT("training history keeps the paid cancellation price"));
    S.Credit=99;
    Test(!D.StartJob(Bandage,LeftArm,First)&&S.Credit==99,TEXT("insufficient funds"));
    S.Credit=100;S.Confusion=S.Dizziness=100;
    D.StartJob(Bandage,LeftArm,First);Run(D,3.);
    Test(S.Job.Active()&&S.Job.Remaining>1.9,TEXT("confusion and dizziness slow treatment"));
    S.Parts[LeftArm].Fracture=S.Parts[RightArm].Fracture=2;Run(D,.04);
    Test(!S.Job.Active()&&S.Credit==0,TEXT("loss of both arms interrupts work"));
    D.Reset();S.Pads[0].bOn=true;S.Pads[0].Current=14.;S.Credit=377;S.Clock=21.;S.HP=0.;D.DeathCheck();
    D.RealTime(4.,true);D.RealTime(12.,false);
    Test(S.bDead&&S.AutoRemaining==1.,TEXT("revival countdown pauses outside of visible training"));
    D.RealTime(1.,true);
    Test(S.HP==100&&S.Stance==2&&S.Pads[0].Current==14.&&S.Pads[0].bOn&&S.Credit==377&&S.Clock==21.,TEXT("revive retains configured armor and progress"));
    D.Reset(true);Test(S.Pads[0].bOn&&S.Pads[0].Current==65&&S.Clock==0.,TEXT("training reset repairs existing configuration"));
    D.Reset();Test(!S.Pads[0].bOn&&S.Credit==5000&&Storage.Find(Roll)&&P.S.bDead,TEXT("medical reset restores defaults without touching player or inventory"));
    for(int I=0;I<105;++I)S.Report(FString::FromInt(I),true);
    Test(S.Events.Num()==100&&S.Treated.Num()==100&&S.Events[0].EndsWith(TEXT("104"))&&S.Treated.Last().EndsWith(TEXT("5")),TEXT("both logs bounded, newest first"));
    Storage.Reset(Tables);
    Test(Storage.Items.IsEmpty()&&Storage.Size(1)==FIntPoint::ZeroValue&&Storage.OnShelf[0]==1,TEXT("new session clears gear and restores a finite shelf"));
}
