#pragma once
#include "CoreMinimal.h"
#include "ClinicBag.h"
#include "ClinicSim.generated.h"

UENUM(BlueprintType)
enum class EClinicGait : uint8 { Rest, Walk, Limp, Crawl, Sprint };

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicContact
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) FName Bone;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector Local=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector World=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector Incoming=FVector::ForwardVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector LocalNormal=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector Velocity=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Region=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Surface=13;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Ticket=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bBlocked=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Force=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Time=-10;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicWound
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Id=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Region=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Age=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bHeavy=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bBleeding=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bProtected=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bSwollen=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bRolled=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) FClinicContact Contact;
    double Rate()const{return bBleeding?(bHeavy?FMath::Min(270.,150.+5.*Age):24.):0.;}
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicPart
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) double Health=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Maximum=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Trauma=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Fracture=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bLost=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bLocked=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicWound> Wounds;
    // Portion of the current deficit caused by whole-body drain. Used only
    // to distinguish a local wound from a general loss of condition in raids.
    double SystemicLoss=0.;
    double Ratio()const{return Maximum>0.?Health/Maximum:0.;}
    double Rate()const;
    int Swollen()const;
    void Lose(double Amount);
    FClinicWound* Wound(int Id);
    const FClinicWound* Wound(int Id)const;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicPad
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Tier=1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Maximum=1;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Current=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Nominal=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bOn=false;
    bool Protects()const{return bOn&&Current>0.;}
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicJob
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Item=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Region=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 WoundId=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Stack=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Paid=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Remaining=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Total=0;
    bool Active()const{return Item>=0;}
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicAbility
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAlive=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAwake=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bActive=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bBusy=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bLeft=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bRight=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bWalk=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bLimp=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bCrawl=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bSprint=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bMove=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bWeapon=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAim=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bReload=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bInjured=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Handling=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Speed=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Oxygen=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Weight=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Weak=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Strong=0;
    double Deficit()const{return 100.-Handling;}
    double ADSIn(bool Sprint)const{return (Sprint?.62:.35)*(1.+.022*Deficit());}
    double ADSOut()const{return .22*(1.+.012*Deficit());}
    double Spread()const{return .027*Clinic::Sat(Deficit()/100.);}
    double Sway()const{return .8+.18*Deficit();}
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicRecord
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicPart> Parts;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicPad> Pads;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicContact> Marks;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FString> Events;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FString> Treated;
    UPROPERTY(BlueprintReadOnly,Category=Training) FClinicJob Job;
    UPROPERTY(BlueprintReadOnly,Category=Training) FString Cause;
    UPROPERTY(BlueprintReadOnly,Category=Training) FString StationNote;
    UPROPERTY(BlueprintReadOnly,Category=Training) FString LastImpact;
    UPROPERTY(BlueprintReadOnly,Category=Training) EClinicGait Gait=EClinicGait::Rest;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Credit=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Points=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Speed=1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Selection=5;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 WoundId=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Surface=13;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Stance=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Revives=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Clock=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double HP=100;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Food=100;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Water=100;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Awareness=100;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Clarity=100;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Shock=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Fatigue=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Fear=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Dizziness=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Confusion=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Composure=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Dazzle=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Painkiller=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Alcohol=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Cigarette=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Overdrive=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Blackout=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Assisted=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Booster=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Station=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Restored=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Extract=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Seat=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Adrenaline=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Inspection=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) double Ricochet=25;
    UPROPERTY(BlueprintReadOnly,Category=Training) double AutoRemaining=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bDummy=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bRaid=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bUnknown=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bInspecting=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bPaused=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bDead=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bExtracted=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bCarried=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bSeated=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bHelp=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bGlobalLock=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bArmed=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAuto=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bHidden=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bThrough=false;
    UPROPERTY(BlueprintReadOnly,Category=Training,meta=(ScriptName="ShowMarks")) bool bMarks=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAim=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bHolding=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bActing=false;
    bool Alive()const{return !bDead&&!bExtracted;}
    bool Valid(int I)const{return Parts.IsValidIndex(I)&&!Parts[I].bLost;}
    bool Ready()const{return Parts.Num()==Clinic::RegionCount&&Pads.Num()==Clinic::Skin;}
    bool Busy()const{return Job.Active()||Extract>0.||Station>0.;}
    bool Bleeding()const;
    double Drain()const;
    double Weight()const;
    double Pain(int I)const;
    double Function(int I)const;
    double Oxygen()const;
    double Blur()const
    {
        // In the field even a healthy sustained run lowers awareness a little.
        // Only loss of clarity severe enough to dim the view should defocus it.
        if(!bRaid)return .035*Dizziness+.015*(100.-Awareness)+(Alcohol>0.?1.5:0.);
        const double Faint=.035*FMath::Max(0.,70.-Awareness);
        return .035*Dizziness+Faint+1.5*FMath::SmoothStep(0.,1.,Alcohol);
    }
    double WorkSpeed()const{return FMath::Clamp(1.-.004*Confusion-.003*Dizziness,.25,1.);}
    FClinicAbility Abilities()const;
    FString Status()const;
    FString Flags(int Region)const;
    FString StationBlock(bool Start=true)const;
    FString Reject(int Item,int Region,int WoundId,bool Packed=false)const;
    bool Match(int Item,int& Region,int& WoundId,bool Explicit=false)const;
    void Report(const FString& Note,bool Treatment=false);
};



struct FClinicHit
{
    bool bValid=false,bBlocked=false,bBounce=false;
    double Residual=0,Loss=0;
};

// Each authoritative actor owns one simulation. The server publishes only
// Snapshot(), which never serializes a concealed patient's private record.
struct FClinicSim
{
    FClinicRecord S;
    const FClinicTuning* Rules=nullptr;
    FRandomStream Stream;
    TArray<double> Rolls;
    FClinicContact LastHit;
    int32 NextWound=1,NextMark=1;
    double SwellingDelay=1200.;
    double Debt=0,Manual=0,RealNow=0,RevealAt=-1,ExamAt=-1,LastHitReal=-100;
    bool bExamVisible=false;
    void Start(const FClinicTuning& Tuning,bool Dummy,int Seed);
    void Reset(bool KeepArmor=false,bool Revive=false,FClinicBag* Inventory=nullptr);
    void Run(double Dt,FClinicBag* Inventory=nullptr,bool FollowClock=false);
    void Step(double Dt,FClinicBag* Inventory=nullptr);
    void RealTime(double Dt,bool Visible);
    void Inspect(bool Visible);
    void Incoming(bool Hit);
    void DamagePlayer(double Amount,int Region);
    void Land(double FallMetres);
    void PlayerFrag(double Distance,bool Behind,FClinicBag& Bag);
    void Flash(double Distance,double Facing);
    void DummyFrag(double Distance,bool Right,const FClinicContact& Contact,FClinicBag* Bag=nullptr);
    void RecordImpact(FClinicContact Contact,bool Blocked,double Damage,double Pen);
    void Mental(double Dt);
    void Bounce(int Forced=-1);
    void Metabolize(double Dt);
    void Recover(double Dt);
    void LockCheck();
    void DeathCheck(FClinicBag* Bag=nullptr,bool FromDrain=false);
    void RollSwelling(FClinicWound& Wound);
    FClinicHit Impact(FClinicContact Contact,double Pen,double Damage,FClinicBag* Bag=nullptr);
    FClinicWound* Wound(int Region,bool Heavy,const FClinicContact* Contact=nullptr);
    bool StartJob(int Item,int Region,int WoundId,FClinicBag* Bag=nullptr,int Stack=0);
    void Interrupt(FClinicBag* Bag,const FString& Reason);
    void Complete(FClinicBag* Bag);
    bool Station();
    void StopStation(const FString& Reason);
    bool Carry(bool On);
    bool Assist();
    bool Extraction();
    void EndExtraction(const FString& Why);
    double Roll();
    FClinicRecord Snapshot()const;
};
