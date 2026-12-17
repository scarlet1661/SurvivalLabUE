#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ClinicSim.h"
#include "ClinicBody.generated.h"

class ARidgeCharacter;
class ARidgeController;

// Course props belong to URidgePack. A clinic stack is a separate, finite
// session item which can be reserved by exactly one treatment on one body.
UCLASS(BlueprintType,Blueprintable,ClassGroup=Ridge,meta=(BlueprintSpawnableComponent))
class SURVIVALLAB_API UClinicShelf : public UActorComponent
{
    GENERATED_BODY()
public:
    UClinicShelf();
    virtual void BeginPlay()override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) FClinicBag Kit;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) int32 Revision=0;
    UFUNCTION(BlueprintPure,Category=Training) int32 SupplyGrams()const;
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Training) bool Take(int32 Kind);
    void Changed();
    const FClinicTuning* Rules=nullptr;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicDrive
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bReady=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bMobile=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bRun=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bWalk=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bClimb=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bLimp=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bCrawl=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bCollapsed=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAim=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAction=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAllow=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bTwoHands=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bAnxious=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bFast=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bHasArm=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bJump=true;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Slot=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Shot=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Lost=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Focus=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Phase=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Measured=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float OutTime=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Brake=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Sway=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Dazzle=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Blur=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Darkness=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Kick=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float Pulse=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) float ArmWeight=0;
};

UCLASS(BlueprintType,Blueprintable,ClassGroup=Ridge,meta=(BlueprintSpawnableComponent))
class SURVIVALLAB_API UClinicBody : public UActorComponent
{
    GENERATED_BODY()
public:
    UClinicBody();
    virtual void BeginPlay()override;
    virtual void EndPlay(const EEndPlayReason::Type Why)override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    UPROPERTY(ReplicatedUsing=OnRep_Exam,BlueprintReadOnly,Category=Training) FClinicRecord Exam;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) FClinicDrive Drive;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) TObjectPtr<ARidgeCharacter> Carrier;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) TObjectPtr<class ARidgePlayerState> Medic;
    UFUNCTION(BlueprintPure,Category=Training) bool InTraining()const{return Rules!=nullptr;}
    UFUNCTION(BlueprintPure,Category=Training) FClinicAbility Abilities()const{return Exam.Abilities();}
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Training) bool UseItem(UClinicShelf* Shelf,int32 ItemId,int32 Region,int32 WoundId,int32 Serial);
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Training) bool ApplyContact(FClinicContact Hit,int32 Penetration,int32 Damage);
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Training) void RefitPatient(bool KeepPlates);
    UFUNCTION(BlueprintImplementableEvent,Category=Training) void NewObservation(const FClinicRecord& Report);
    UFUNCTION() void OnRep_Exam();
    void Update(ARidgeCharacter& Body,float Dt);
    void ProjectMobility(const FClinicRecord& S);
    void Publish(bool Urgent=true);
    void CheckVitals(ARidgeCharacter& Body,float Dt);
    void StepWeapon(ARidgeCharacter& Body,UClinicShelf& Shelf,double Dt);
    void DrawKit(ARidgeCharacter& Body);
    void Raise(ARidgeCharacter& Body,bool On);
    bool StartReload();
    bool Fire(ARidgeCharacter& Body);
    void ReleaseTasks();
    void TouchDown(double Bottom);
    void OnCourseVisible(bool On);
    bool Seen()const;
    void UpdateDoll(ARidgeCharacter& Body);
    void UpdateRig(ARidgeCharacter& Body,float Dt);
    void SyncReservation();
    void SupplyPulse(ARidgeCharacter& Body,bool Flash);
    FClinicBag* ReservedBag()const;
    UPROPERTY(Replicated) FClinicContact DeathHit;
    bool Operational()const{return Rules&&Drive.bReady;}
    const FClinicTuning* Rules=nullptr;
    FClinicSim Sim;
    TWeakObjectPtr<UClinicShelf> Reserved;
    FTransform Spawn;
    double LatestClock=0.,NextReport=0.,Peak=0.,StartADS=0.,StartOut=0.,AimLength=.35,ReloadAge=0.,ShotAt=-100.,NextPulse=0.;
    bool bGround=true,bHeldAim=false,bOnCourse=true,bAimMeasured=false,bFallen=false,bRecoverNeeded=false;
    int LastWeapon=-1,SeenShots=0,LastLost=0;
    double FlashAge=0.;
    UPROPERTY(Transient) TObjectPtr<class UClinicRig> Rig;
};
