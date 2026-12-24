#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "RidgeTypes.h"
#include "RidgeCharacter.generated.h"

class URidgePack;
class URidgeVitals;
class ARidgePlayerState;
class ARidgeStation;
class USoundWave;
class ARidgeController;

// Short-lived field visuals. No inventory objects, hit boxes or gameplay RNG.
struct FRidgeCaseFlight
{
    FVector Speed=FVector::ZeroVector,Spin=FVector::ZeroVector;
    float Age=-1.f,Release=0.f;
    int32 Bounces=0;
};
struct FRidgeShotWake
{
    FQuat Aim=FQuat::Identity;
    FVector Tip=FVector::ZeroVector,Port=FVector::ZeroVector;
    float Start=-1.f,Power=0.f,Seed=0.f;
};

enum class ERidgeApproach : uint8 { None,Jump,Grip };

UCLASS()
class SURVIVALLAB_API URidgeMotion : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual float GetMaxSpeed() const override;
    virtual void PhysCustom(float DeltaTime,int32 Iterations) override;
    virtual float GetMaxAcceleration() const override;
    virtual void CalcVelocity(float Dt,float Grip,bool Fluid,float Decel) override;
    virtual bool DoJump(bool Replay,float Dt) override;
    virtual float BoostAirControl(float Dt,float Control,const FVector& Input) override;
    virtual bool IsValidLandingSpot(const FVector& At,const FHitResult& Hit) const override;
    FVector PlatformIn=FVector::ZeroVector;
};

UCLASS(Blueprintable, Transient)
class SURVIVALLAB_API USilverMotion : public UAnimInstance
{
    GENERATED_BODY()
public:
    // Only used by the non-pawn display stand. Never edits the action pose.
    FRidgePose DisplayPose;
    bool bDisplay06=false;
    // Game thread only. Post-physics inventory updates can already be one frame ahead.
    const FRidgePose& EvaluatedPose()const;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    bool ReportSolveCost()const;
#endif
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

UCLASS()
class SURVIVALLAB_API ARidgeCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ARidgeCharacter(const FObjectInitializer& O);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void CalcCamera(float Dt, FMinimalViewInfo& Out) override;
    virtual void FaceRotation(FRotator NewControlRotation,float DeltaTime=0.f) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Motion) FRidgeMovementSpec Spec;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UFogBuddy> Buddy;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Condition) TObjectPtr<URidgeVitals> Vitals;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<class UClinicBody> Clinical;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Ridge) TObjectPtr<USkeletalMesh> BodyAsset;
    // The default mesh belongs to the player blueprint. The optional look is
    // loaded only on selection and never attached to the rescue mannequin.
    UPROPERTY(EditDefaultsOnly, Category=Ridge) TSoftObjectPtr<USkeletalMesh> SilverLook;
    bool SetSilverLook(bool bEnable);
    bool IsSilver()const{return BodyAsset && BodyAsset.Get()==SilverLook.Get();}
    void BindAppearance();
    UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> ShadowBody;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkeletalMeshComponent>> ShadowHeadgear;
    void RefreshShadowPose();
    void TickFitting();
    void PositionDepotFigure();
    TOptional<FTransform> DepotMeshHome;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Audio) TMap<FName,TObjectPtr<USoundWave>> Sounds;
    UPROPERTY(BlueprintReadOnly,Category=Motion) FRidgePose Pose;
    uint64 PoseFrame=0;
    UPROPERTY(ReplicatedUsing=OnRep_Stance,BlueprintReadOnly,Category=Motion) ERidgeStance Stance=ERidgeStance::Standing;
    UPROPERTY(ReplicatedUsing=OnRep_Transit,BlueprintReadOnly,Category=Motion) FRidgeTransit Transit;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) bool bSprint=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) bool bWalk=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) int32 Lean=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) int32 Reach=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) bool bSlow=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Motion) bool bQuickDrop=false;
    UPROPERTY(Replicated,EditDefaultsOnly,BlueprintReadOnly,Category=Training) bool bMannequin=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Training) TObjectPtr<ARidgeCharacter> Mirrored;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> ArmIndicator;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> LegIndicator;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> AmbientLoop;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> IrisSurface;
    int32 LastDrillMask=-1;
    void RefreshIndicators();
    UPROPERTY(BlueprintReadOnly, Category=Camera) ERidgeCamera View=ERidgeCamera::Follow;
    static constexpr float HeadTurn=62.f;
    static constexpr float GlanceDown=36.f;
    static constexpr float GlanceUp=38.f;
    UPROPERTY(BlueprintReadOnly,Category=Camera) float FreeYaw=0;
    UPROPERTY(BlueprintReadOnly,Category=Camera) float FreePitch=0;
    UPROPERTY(BlueprintReadOnly,Category=Camera) bool bFreeLook=false;
    UPROPERTY(BlueprintReadOnly,Category=Camera) bool bClose=false;

    UFUNCTION(BlueprintPure,Category=Ridge) ARidgePlayerState* Record()const;
    UFUNCTION(BlueprintPure,Category=Ridge) URidgePack* Pack()const;
    // Only the temporary gunnery deck uses a detached inventory. Never
    // overwrite the player's training kit to stage a loadout preview.
    UPROPERTY(Transient) TObjectPtr<URidgePack> TrialKit;
    UFUNCTION(BlueprintPure,Category=Ridge) ARidgeStation* Nearest(float Extra=0.f)const;
    UFUNCTION(BlueprintPure,Category=Ridge) ARidgeCharacter* Partner()const;
    UFUNCTION(BlueprintPure,Category=Ridge) float Clock()const;
    UFUNCTION(BlueprintPure,Category=Motion) bool Sprinting()const;
    bool HasWeaponSupport(bool OneHand)const;
    bool CanPointOnLedge()const;
    UFUNCTION(BlueprintPure,Category=Motion) bool CanTraverse(FRidgeTransit& Plan)const;
    ERidgeApproach ProbeLedge(FRidgeTransit& Plan)const;
    virtual void OnMovementModeChanged(EMovementMode Previous,uint8 PreviousCustom=0)override;
    void StartOrdinaryJump();
    TOptional<double> LaunchFloor;
    UFUNCTION(BlueprintCallable,Category=Motion) bool SetPosture(ERidgeStance NewStance,bool Quick);
    UFUNCTION(BlueprintCallable,Category=Motion) void PressShift();
    UFUNCTION(BlueprintCallable,Category=Motion) void PressProne();
    UFUNCTION(BlueprintCallable,Category=Motion) void Space(bool Down);
    UFUNCTION(BlueprintCallable,Category=Motion) void MoveAxes(float Forward,float Side);
    UFUNCTION(BlueprintCallable,Category=Motion) void Modifiers(bool WantsSprint,bool WantsWalk,int32 Tilt,int32 Lunge,bool Slow);
    UFUNCTION(BlueprintCallable,Category=Motion) void ResetCamera();
    UFUNCTION(BlueprintCallable,Category=Ridge) void Say(const FString& Text);
    UFUNCTION(BlueprintCallable,Category=Ridge) void Cue(FName Name,float Gain=.25f,float Rate=1.f)const;
    UFUNCTION(BlueprintCallable,Category=Ridge) void UseLocal();
    UFUNCTION(Server,Reliable) void ServerUse();
    UFUNCTION(Server,Reliable) void ServerItem(ERidgeItem Item, bool Drop);
    UFUNCTION(Server,Reliable) void ServerResetLane(int32 Lane);
    UFUNCTION(Server,Reliable) void ServerMirror();
    UFUNCTION(Server,Reliable) void ServerHand();
    UFUNCTION(Server,Reliable) void ServerCameraRig(bool bEquip);
    UFUNCTION(Server,Reliable) void ServerStance(ERidgeStance Desired,bool Quick);
    UFUNCTION(Server,Reliable) void ServerModifiers(bool WantsSprint,bool WantsWalk,int8 Tilt,int8 Side,bool Slow);
    UFUNCTION(Server,Reliable) void ServerTraverse();
    UFUNCTION(Server,Reliable) void ServerBurst(ERidgeAction Kind);
    UFUNCTION(Client,Reliable) void ClientNotice(const FString& Text);
    UFUNCTION(Client,Reliable) void ClientSetPosture(ERidgeStance Value);
    UFUNCTION(NetMulticast,Unreliable) void MulticastCollect(ARidgeStation* UsedStation=nullptr);
    UFUNCTION() void OnRep_Stance();
    UFUNCTION() void OnRep_Transit();
    UFUNCTION(BlueprintImplementableEvent,Category=Motion) void OnLaneComplete(int32 CourseLane);
    UFUNCTION(BlueprintImplementableEvent,Category=Motion) void OnPostureChanged(ERidgeStance Value);
    UFUNCTION(BlueprintImplementableEvent,Category=Ridge) void OnStationUsed(ERidgeStation StationType);
    bool PlayBurst(ERidgeAction Kind);
    void AdvanceTransit(float Dt);
    void FinishTransit(bool Success);
    void UpdatePose(float Dt);
    void ComputeLedgePose(FRidgePose& P)const;
    void UpdateFootwork(float Dt,const FVector& Delta,bool bMoving,bool bGround,float TurnRate);
    void TurnFitting(FRidgePose& Show,float Dt);
    FName StepSound(FVector Floor,int32 Index,const AActor* Support=nullptr)const;
    void ReactToImpact(FVector Incoming,int32 Site,float Harm,float Stopped);
    void Footfall(bool bShuffle,FVector Floor,const AActor* Support=nullptr);
    void UpdateCapsule();
    bool bHoldingSpace=false;
    bool bConsumedSpace=false;
    bool bGrabInFlight=false;
    bool bFollowJumpGrip=false;
    bool bBraceSound=false;
    float HeldFor=0;
    float LastRequest=-1.f;
    float LastUse=-1.f;
    float LastBurst=-10.f,KneeSpeed=0.f;
    FPlane KneeSurface=FPlane(FVector::ZeroVector,FVector::UpVector);
    FRotator KneeEntry=FRotator::ZeroRotator;
    float LastLaneReset=-1.f;
    float LastLand=-1.f;
    float LastJump=-1.f;
    TWeakObjectPtr<ARidgeStation> LastReader;
    float LastInteract=-1.f;
    // Match-only appearance. The training inventory and the mannequin are independent.
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> LinkProp;
    bool bFieldRunner=false,bWearingPack=false,bRangeSafe=false,bHauling=false;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> KnifeProp;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AidProp;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AidDetail;
    FTransform AidInFingers=FTransform::Identity;
    FVector AidSeat=FVector::ZeroVector;
    void RefreshAidDetail();
    void BeginFieldAid(int32 Kind,int32 Site);
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> HipShell;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> HipBelt;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SideFrame;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SideSlide;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SideBase;
    bool bSideOut=false,bSideMag=false;
    bool UsingSidearm()const{return bSideOut||Pose.SideDraw>0.f;}
    void FitSidearm(int32 Tier,bool HasMagazine);
    void PlaceSidearm(bool Moved=false);
    void HolsterSidearm();
    bool bKnifeOut=false,bReturnFromKnife=false;
    bool HandlingKnife()const{return bKnifeOut||bReturnFromKnife;}
    bool AttachKnife();
    void StowKnife();
    bool bFitting=false,bPreviewPrimary=false,bWearingRig=false,bFrontGrip=false,bWideGuard=false;
    float StandYaw=0,StandTwist=0;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> MagazineProp;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> HandMagazine;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> LooseUnit;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> PalmUnits;
    void ShowPacking(int32 Style,const FTransform& Feed);
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMesh>> MagazineModels;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMesh>> RoundModels;
    int32 WornMagazine=-1,IncomingMagazine=-1;
    bool bReturningMagazine=false;
    int32 WornMask=-2,WornCode=-2;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkeletalMeshComponent>> Wearables;
    float ExertionScale=1,FieldMass=0;
    float LoadFraction()const;
    UPROPERTY(Transient) TObjectPtr<USkeletalMesh> PatrolMesh;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Slung;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> SlungMagazine;
    int32 SlungModel=INDEX_NONE,SlungLoad=INDEX_NONE;
    int32 LayerStamp=0;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> HeldLayers;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> OtherLayers;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> CarryBands;
    void DressOutfit(const struct FFogEquipment& Outfit,bool Preview=false,int32 OtherSupply=-2,int32 HeldSupply=-2);
    void ClearSlung();
    void Dress(int32 Code,bool Preview=false);
    void GearCue(int32 PreviousAppearance)const;
    void ItemCue(int32 Kind,bool SetDown=false)const;
    void BindFieldProp();
    void RefreshFieldProp();
    FVector SignalPoint()const;
    UPROPERTY(Transient) TObjectPtr<class UProceduralMeshComponent> SightGlass;
    UPROPERTY(Transient) TObjectPtr<class UProceduralMeshComponent> FlameMesh;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> SightMaterial;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FlameMaterial;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> FlameLight;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> ActionFill;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> SkyReturn;
    void UpdateSkyReturn();
    void UpdateGlass(const FVector& Eye);
    void PrepareFlame();
    void FlashShot(int32 Tip,int32 Family,float Interval);
    void PrepareActionParts();
    void CycleAction(int32 Family,float Interval,float Seed);
    void AdvanceAction(float Dt);
    void UpdateWake();
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SlideProp;
    UPROPERTY(Transient) TObjectPtr<class UProceduralMeshComponent> WakeMesh;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMesh>> SpentModels;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> SpentCases;
    TArray<FRidgeCaseFlight> Flights;
    FRidgeShotWake Wakes[4];
    int32 LastEjected=INDEX_NONE;
    uint32 Ejections=0;
    uint32 CaseContacts=0;
    float SlideSeconds=.08f;
    void UpdateFlame();
    float FlameStrength=0.f;
    uint64 FlameFrame=0;
    FRidgeRecoil Recoil;
    void SeatShot();
    uint64 ShotFrame=MAX_uint64;
    FVector ShotKick=FVector::ZeroVector,ShotView=FVector::ZeroVector;
    FRotator WeaponHeading()const;
    FVector SightDrift()const;
    float BodyTurnSpeed()const;
    void TurnHead(float YawDelta,float PitchDelta);
    FVector FieldEye()const;
    FVector FieldFocus()const;
    bool CanFrameAction(const FVector& Eye,FVector& Offset)const;
    void FieldCamera(float Dt,FMinimalViewInfo& Out);
    float AimZoom()const;
    float ScopeBlend()const;
    bool bSingleAim=false,bActionView=true;
    float ActionMix=0,ActionDistance=0,LastCast=-10;
    FVector ActionOffset=FVector::ZeroVector;
    float LastFieldSend=-10.f,RushRemaining=0.f;
    float FieldMotionScale=1.f,FieldRaiseScale=1.f,FieldFatigue=0.f;
    float FieldSteadiness=1.f;
    float FreeBlend=0;
    float CameraZ=154;
    float EyeHeightOffset=0;
    FVector PrevFeet=FVector::ZeroVector,PrevGroundVelocity=FVector::ZeroVector;
    float PrevYaw=0;
    float TurnOffset=0;
    struct FFootContact
    {
        FVector World=FVector::ZeroVector;
        FVector Release=FVector::ZeroVector;
        FVector Offset=FVector::ZeroVector;
        float Heading=0,FromYaw=0,Pitch=0,FromPitch=0,Bend=0,FromBend=0;
        float Start=0,Duration=0,Progress=0,Duty=.6f,LastPhase=1;
        bool bPlanted=true,bWideStep=false;
        void Lift(float Seconds,bool Wide);
        bool Land(float Dt,const FVector& Target,float Yaw,float TurnRate);
    };
    FFootContact Contact[2];
    FFootContact FitFeet[2];
    float LastSpeed=0;
    int NextSupport=1;
    float LastStep=0;
    // The pump district is standalone. All contestants share this terrain factor.
    float WadeDrag=0;
    int32 Sole=0;
    float IdleOffset=0;
    bool bInitialPose=true;
    bool bNoStanceUntilLand=false;
    bool bCueBed=false;
    FVector FootPoint()const;
    float TransitAlpha()const;
    FRotator AimHeading()const;
    FVector TransitPoint(float Alpha)const;
    float DeltaUp=0;
    FRotator LastHeading=FRotator::ZeroRotator;
    FVector LastCam=FVector::ZeroVector;
    float StepReach=0;
};
