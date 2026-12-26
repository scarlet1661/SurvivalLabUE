#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FogPath.h"
#include "FogRecord.h"
#include "FogShare.h"
#include "FogFieldFeed.h"
#include "FogCircuit.h"
#include "FogRun.generated.h"

class ARidgeController;
class AFogPoint;
class UStaticMeshComponent;
enum class EFogItemPlace : uint8;
namespace FogLossTime
{
    inline constexpr float BlackAt=1.26f;
    inline constexpr float ReportAt=3.18f;
}

USTRUCT()
struct FFogTether
{
    GENERATED_BODY()
    int32 TowId=INDEX_NONE;
    FName TowBone=NAME_None;
    FVector TowPoint=FVector::ZeroVector;
    double TowLength=0;
    float TowAge=0,TowProgress=0;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TowWeb;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TowHook;
};

// All transforms below belong to the local presentation. Neither the drive clock
// nor the camera can move a pawn or decide an extraction.
struct FFogVehicle
{
    enum EKind : uint8 { Platform, Coach, Rail, Ferry };
    EKind Kind=Platform;
    TWeakObjectPtr<UStaticMeshComponent> Body,Door[2],Bridge,Chain;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Wheels;
    bool IsTrain()const{return Kind==Rail;}
};

struct FFogRide
{
    FFogVehicle Stops[4]; // west, east, relay (no vehicle), train
    int32 Index=INDEX_NONE;
    float Age=0,Walk=0,DoorTime=0,PullTime=0,End=0,Stroke=0,Metres=0;
    TArray<TWeakObjectPtr<AActor>> Occluders;
    FVector Seat=FVector::ZeroVector,Start=FVector::ZeroVector;
    FRotator Facing=FRotator::ZeroRotator;
    FTransform Station=FTransform::Identity,Vehicle=FTransform::Identity;
    FVector Eye=FVector::ZeroVector;
    FRotator Gaze=FRotator::ZeroRotator;
    bool Showing()const{return Index!=INDEX_NONE&&Age<End;}
};

// The standalone round is authoritative. Human and AI issue identical requests.
UCLASS()
class SURVIVALLAB_API AFogRun : public AActor
{
    GENERATED_BODY()
public:
    AFogRun();
    virtual void BeginPlay()override;
    virtual void Tick(float Dt)override;
    virtual void EndPlay(const EEndPlayReason::Type Reason)override;

    UPROPERTY(Transient) TObjectPtr<UFogVoyage> Voyage;
    UPROPERTY(Transient) TObjectPtr<ARidgeController> Local;
    UPROPERTY(Transient) TObjectPtr<class UFogShotFX> ShotFX;
    void PrepareShotFX();
    UPROPERTY(Transient) TMap<int32,TObjectPtr<AFogPoint>> Points;
    UPROPERTY(Transient) TObjectPtr<AFogPoint> Parcel;
    // The receipt is final before the fall starts. Only the presentation clock
    // runs until the debrief, including when the hit arrived inside a menu.
    float LossAge=-1.f,LossSide=1.f;
    // UI time continues while the finished round is paused. Nothing in the
    // reveal drives settlement, input gates or saved state.
    double BookStart=-1.;
    float ReportAge()const;
    FVector LossEye=FVector::ZeroVector,LossHead=FVector::ZeroVector,LossChest=FVector::ZeroVector;
    FRotator LossLook=FRotator::ZeroRotator;
    FFogCache LossPose;
    UPROPERTY(Transient) TObjectPtr<AFogPoint> LossBody;
    bool ShowingLoss()const{return LossAge>=0.f&&LossAge<FogLossTime::ReportAt;}
    void BeginLoss();
    void TickLoss(float Dt);
    void LossCamera(struct FMinimalViewInfo& Shot)const;
    FFogRide Ride;
    void BeginRide(int32 Gate);
    void TickRide(float Dt);
    void FinishRide();
    bool RideCamera(FMinimalViewInfo& Shot)const;
    FFogPath Path;
    FFogCircuit Circuit;
    TWeakObjectPtr<class AStaticMeshActor> Water[2];
    TWeakObjectPtr<class UMaterialInstanceDynamic> WaterSkin[2];
    int32 WakeCursor[2]={};
    TArray<int32> LastFootfall;
    TWeakObjectPtr<class UStaticMeshComponent> BasinDrains;
    TWeakObjectPtr<class UMaterialInstanceDynamic> EbbTrace;
    bool FitBasinDrains();
    void TickTide();
    // Roads 04 and 05 share the North Ridge datum and a single tide clock.
    TWeakObjectPtr<class ULevelStreamingDynamic> Levee;
    TWeakObjectPtr<class AStaticMeshActor> LeveeCanal;
    TWeakObjectPtr<class UMaterialInstanceDynamic> CanalSkin;
    bool bLeveeOpen=false,bLeveeFailed=false;
    double LeveeStarted=0;
    static FVector BayAt(){return FVector(0,18700,-128);}
    static FVector CampusAt(){return FVector(17900,21100,0);}
    FVector BayOrigin()const;
    bool OpenLevee();
    bool AdmitLevee(ULevel* Level);
    bool WaterCover(const FVector& At,float& OutHeight)const;
    TWeakObjectPtr<class ULevelStreamingDynamic> Wharf;
    bool bWharfOpen=false,bWharfFailed=false;
    double WharfStarted=0;
    TWeakObjectPtr<class ULevelStreamingDynamic> Court;
    bool bCourtOpen=false,bCourtFailed=false;
    double CourtStarted=0;
    bool OpenFootway(bool School);
    bool OpenWharf(){return OpenFootway(false);}
    bool OpenCourt();
    bool AdmitCourt(ULevel* Level);
    bool AdmitWharf(ULevel* Level);
    void TickSupply();
    TWeakObjectPtr<ULevelStreamingDynamic> Underpass;
    TMap<int32,TWeakObjectPtr<AFogPoint>> OtherWing;
    double PassageSince=0.;
    bool bWalkOpen=false,bWalkFault=false;
    bool OpenUnderpass();
    bool CheckUnderpass(ULevel* Level);
    void BindWing(int32 Area);
    void TickUnderpass();
    bool HasWalkHistory()const{return R().Districts.Contains(Fog::Lab)||R().Districts.Contains(Fog::Hall)||R().bFromHall;}
    UPROPERTY(Transient) TObjectPtr<class ARidgeBarrier> LabDoors[2];
    struct FStoreGate
    {
        FVector Origin=FVector::ZeroVector;
        TWeakObjectPtr<class UBoxComponent> Curtain;
        TArray<TWeakObjectPtr<class UBoxComponent>> Buttons;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Slats;
        TWeakObjectPtr<UStaticMeshComponent> Edge;
        double Gap=235.;
        bool Moving=false,Rising=false;
        void Apply(double Height);
    };
    FStoreGate SouthCurtain;
    bool MountStore(ULevel& Level,double Shift);
    bool OpenStreetShops(ULevel& Level,double Shift);
    void TickStore(float Dt);
    int FacingGateControl()const;
    FString GateControlText(int Control)const;
    void GateControlKey(int Control);
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> ShaftDoors[2];
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> ShaftSignals[4];
    int32 ShaftSignal=0;
    float ShaftGap=0.f;
    void ShowLabLift(float Dt);
    void BuildLab();
    void ReadAccess(int Id,int Serial);
    void TickLab(float Dt);
    void BuildWatch(int Map);
    void BuildRepairRoom(int Map);
    void StockRepairRoom();
    void TickWatch();
    bool CanReachWatch()const;
    bool NearWatch(const ARidgeCharacter& Body)const;
    float WatchDuration()const{return R().MapId?1.32f:1.16f;}
    void GuideHand(ARidgeCharacter& Body,float Phase);
    FString WatchPrompt()const;
    bool Transcribe();
    void WriteNote(bool Grounded);
    void HearStation();
    void NoteSearch();
    void ProgressSearch(FFogRunner& W,float Dt);
    void ProgressShelf(FFogRunner& W,float Dt);
    void GatherAtCase(FFogRunner& Who,int32 Index);
    void LeaveSearch(int32 Serial);
    void PlayStation(FName Id,float Gain,bool Voice=true);
    void MoveWatch(float Amount);
    void CancelWatch();
    float WatchMotion=-1;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Weathering;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WatchFloat;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WatchDial;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WatchMark;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> WatchWork;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> PumpSound;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WatchFixture;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StopPlates[3];
    UPROPERTY(Transient) TMap<FName,TObjectPtr<class USoundWave>> WatchAudio;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> WatchVoice;
    void Admit();
    void ChooseCourier();
    int32 SupplyBid(const FFogRunner& W,float Reserve)const;
    int32 Seats()const;
    FVector SupplyLocation()const;
    int32 RestockKind(const FFogRunner& Who)const;
    int32 RestockBid(const FFogRunner& Who,float Reserve)const;
    int32 RivalContract(FFogRunner& Who,float Reserve);
    bool AttendGoal(FFogRunner& Who);
    bool SwapItem(FFogRunner& Who,FFogCache& Bin,int32 Index);
    TArray<FVector> Hint;
    TOptional<FVector> NextTurn;
    float NextHint=0;
    bool bReady=false;
    bool bLabChoice=false;
    bool bLabUnavailable=false;
    const TCHAR* PassageBlocker()const;
    const TCHAR* LabGateBlocker()const;
#if !UE_BUILD_SHIPPING
    bool CheckPassageBlocks();
    bool CheckPendingArrival();
#endif
    bool AtLabAccess()const;
    bool PassageFocused()const;
    bool PassageKey(FKey Key);
    bool bMapFault=false,bFaultShown=false;
    static bool EnterSighting(ARidgeController* PC);
    // Per visit, never carried over to a live raid.
    int32 LaneZero=25;
    bool Sighting()const{return SightingRound.IsValid();}
    bool LaneClear()const;
    int32 SightingSupply()const;
    void SupplySighting();
    bool Hauling(int32 RunnerId=0)const{const auto* T=Tethers.Find(RunnerId);return T&&T->TowId!=INDEX_NONE;}
    int32 FindGrip(FVector& At,FName& Bone,int32 RunnerId=0)const;
    // A pending grip owns no physics handle, item, or hand.
    int32 GripSite=INDEX_NONE;
    FName GripJoint=NAME_None;
    float GripTime=0.f;
    static constexpr float GripDelay=.23f;
    void ArmGrip();
    void UpdateGrip(float Dt);
    void BeginHaul(int32 RunnerId=0,int32 Expected=INDEX_NONE);
    void EndHaul(int32 RunnerId=0);
    FFogRound& R()const{return SharedRound?*SharedRound:Sighting()?*SightingRound:Voyage->Round;}
    TUniquePtr<FFogRound> SharedRound;
    FFogStock PartyStock;
    void StockField();
    void StepCrew(float Dt);
    void RegisterCrew(ARidgeCharacter* Body);
    void DrawCrew(float Dt);
    void LeaveCrew(FFogRunner& W,EFogOutcome Outcome);
#if !UE_BUILD_SHIPPING
    void RescueProbe(float Dt);
    int32 ProbePhase=0;
    float ProbeStamp=0;
    FVector ProbeStart=FVector::ZeroVector;
#endif
    FFogRunner& Player()const{return R().Runners[0];}
    AFogPoint* Node(int32 Id)const;
    FVector Spot(int32 Id)const;
    FString PlaceName(int32 Id)const;
    int32 Near(const FFogRunner& Who,bool bIncludeExits=true,bool Inspect=false)const;
    int32 NearestGate(const FFogRunner& Who)const;
    int32 Objective()const;
    int32 Assignment()const;
    FString OrderBrief()const;
    FString ParcelBrief()const;
    int32 ParcelGate(const FFogRunner& W)const;
    void SyncOrderStep();
    // Local transition history only. A reconstructed round starts fresh.
    FFogFieldFeed FieldFeed;
    int32 LastOrder=INDEX_NONE,LastOrderStep=0,LastParcel=INDEX_NONE;
    bool HadOrderItem=false;
#if !UE_BUILD_SHIPPING
    int32 OrderReceipt=0;
#endif
    int32 LineTarget(const FFogRunner& W)const;
    bool MailAt(int32 Id)const;
    bool TakeTile(int32 Id,const FFogTile& From,const FFogTile* Destination,bool Wear,bool Quick,int32 Mount=INDEX_NONE,int32 Pocket=INDEX_NONE);
    bool ReturnTile(int32 Id,const FFogTile& Destination,int32 BagTile,int32 QuickSlot,int32 WearSlot);
    bool ToFallenPocket(int32 Id,int32 Cell,const FFogTile& Unit,int32 Search,int32 BagIndex,int32 Ready);
    bool Reposition(int32 Id,const FFogTile& From,const FFogTile& To);
    bool EquipFound(int32 NodeId,uint8 Requested);
    bool ChangeWear(int32 Kind,int32 Container=INDEX_NONE,bool Stow=false,int32 BagTile=INDEX_NONE,
        const FFogTile* Target=nullptr,bool Ground=false,const FFogTile* Selected=nullptr,int32 Mount=INDEX_NONE);
    void CarryLimit(const FFogRunner& Who,int32& Space,float& Kg)const;
    bool CollectExtra(int32 NodeId,int32 Kind,bool Wear=false,const FFogTile* Selected=nullptr,int32 Pocket=INDEX_NONE);
    bool ReleaseExtra(int32 Kind,int32 Container=INDEX_NONE,int32 QuickSlot=INDEX_NONE,int32 BagTile=INDEX_NONE,const FFogTile* Place=nullptr);
    bool StackPacket(int32 Id,EFogItemPlace Src,FFogTile From,EFogItemPlace Dest,FFogTile To={});
    bool SplitPacket(FFogTile From,bool Bag);
    bool MoveReserve(int32 Kind,int32 Index,int32 BagTile=INDEX_NONE,const FFogTile* Drop=nullptr,int32 Pocket=INDEX_NONE);
    int32 ReorderReserve(int32 From,int32 Cell);
    bool LoadMag(FFogRunner& Who);
    bool SelectPrimary(bool FromMenu);
    void ExchangePrimaries(FFogRunner& Who);
    void Reload(FFogRunner& Who);
    void Abort(FFogRunner& Who);
    bool UnloadMag(FFogRunner& Who,int32 Pocket,int32 Bag);
    bool FillMag(FFogRunner& Who,int32 Pocket=INDEX_NONE,int32 Bag=INDEX_NONE,int32 Preferred=INDEX_NONE);
    bool BeginPacking(FFogRunner& W,bool Auto,int32 Target=INDEX_NONE,int32 Source=INDEX_NONE,
        bool BagTarget=false,bool BagSource=false,int32 Preferred=INDEX_NONE);
    void StopPacking(FFogRunner& W);
    void ProgressPacking(FFogRunner& W,float Dt);
    bool PrepareSwap(FFogRunner& W,int Index,const FFogTile* PackSource=nullptr);
    bool RefitMagazine(int32 Slot,const FFogTile* Source,bool Pocket,FString& Result,bool Preview=false);
    bool TradePackMag(FFogRunner& W,const FFogTile& T,int32 Old,int64 Order,FString& Result,bool Preview);
    bool StartMagazine(FFogRunner& W,int32 Pocket,const FFogTile* PackSource=nullptr);
    bool StepSwap(FFogRunner& W,float Phase);
    void RestoreSwap(FFogRunner& W);
    bool ReadyAmmo(FFogRunner& Who,int32 K,int32 Pocket=INDEX_NONE);
    bool SortBag(FFogRunner& Who);
    bool FitBag(const FFogRunner& Who,FFogGrid& Grid,bool Sort=false)const;
    bool FitsExtra(const FFogRunner& Who,int32 Kind)const;
    void UpdateCapacity(FFogRunner& Who);
    void StockPack(FFogRunner& Who);
    bool HasLoad(const FFogRunner& W)const;
    void Track(int32 Mode,int32 Mark=-1,bool Manual=false);
    void RefreshRoute();
    bool TakeMail(FFogRunner& W,int32 NodeId);
    void LeaveMail(FFogRunner& W);
    void RegisterLine(FFogRunner& W,int32 Desk);
    void TickLine(float Dt);
    int32 CourierBid(FFogRunner& W,float Reserve)const;
    bool AtDesk(const FFogRunner& W)const;
    bool HasCargoSpace(const FFogRunner& W)const;
    void FireSound(FFogRunner& Source,FVector From);
    bool CaseSound(const FHitResult& Hit,float Speed,uint32 Take)const;
    void RemoteCue(const ARidgeCharacter& Source,const ARidgeCharacter& Listener,USoundWave* Wave,float Gain,float Rate)const;
    void FieldCue(FName Sound,float Volume=1.f,float Pitch=1.f)const;
    void MountStations();
    void SetUpScene();
    void AnimateScene(float Dt);
    void SkyTravel(float Dt);
    void ShowSeal();
    void UpdateStations(float Dt);
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Passes;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Holds;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Frames;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RelaySigns[2];
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TrainLeaves[2];
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Meters;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cradle;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Clasp;
    float DoorGap[3]={-1.f,-1.f,-1.f};
    UPROPERTY(Transient) TMap<FName,TObjectPtr<class USoundWave>> FieldSounds;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> RotorSound;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> AirSound;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Waybill;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Lift;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AirTaxi;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> TaxiLine;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> TaxiHoist;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AirSignals[2];
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> TaxiFans;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Sling;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Hook;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Fans;
    TWeakObjectPtr<class UExponentialHeightFogComponent> Valley;
    TWeakObjectPtr<class UDirectionalLightComponent> Sun;
    TWeakObjectPtr<class UDirectionalLightComponent> Fill;
    TWeakObjectPtr<class USkyLightComponent> Horizon;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FieldSky;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FarLand;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FieldGlazing;
    TWeakObjectPtr<UStaticMeshComponent> Dome;
    UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> YardLamps;
    TArray<float> IndoorPower;
    TArray<float> NightPower;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ShoreParts;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> ShoreEffects;
    void PrepareNight(TFunctionRef<UStaticMeshComponent*(const TCHAR*)> Make);
    void LightWatch(float Day);
    bool CrewMarker(const FFogRunner& Observer,const FFogRunner& Subject,const FVector& Eye,FVector& Out)const;
    float SolarHour=-1.f;
#if !UE_BUILD_SHIPPING
    float PreviewHour=-1.f;
#endif
    float BladeAngle=0,SceneBlend=-1;
    int32 SealMount=-999;
    bool bArrivalSound=false;
    void Recycle(int32 Id);
    bool TakeOne(FFogRunner& Who,int32 Item);
    bool Stow(int32 Item,int32 BagTile=INDEX_NONE,const FFogTile* Place=nullptr);
    bool CanLeaveHome(const FFogRunner& Who)const;
    FString Prompt()const;
    bool OnBoardingPad(int32 Gate,const FFogRunner& Who)const;
    bool OnBoardingPad(int32 Gate,const ARidgeCharacter& Body)const;
    FString BoardingInterruption()const;
    bool GateReady(int32 Gate,const FFogRunner& Who)const;
    FString GateNote(int32 Gate,const FFogRunner& Who,bool Nearby=false)const;
    float GateTime(int32 Id)const;
    bool Open(int32 Gate,const FFogRunner& Who)const;
    void Use(int32 Id,bool Inspect=false);
    int32 AimPiece(const AFogPoint& Site,const FFogCache& Bin,double& Score)const;
    FString PickupPrompt(int32 Id)const;
    void Pickup(int32 Id);
    mutable int32 PreviewSite=INDEX_NONE;
    mutable FFogTile PreviewItem;
    mutable uint64 PreviewFrame=0;
    // Initial view of a single magazine, valid only during a continuous deck preview.
    mutable FVector DeckPreviewEye{},DeckPreviewFeet{},DeckPreviewAxis{};
    bool SameDeckAim(int32 Id,const FFogTile& Item,const FVector& Feet,const FVector& Axis)const;
    void Action(int32 Id,EFogActivity Kind,int32 ExactMag=INDEX_NONE);
    bool BeginCare(int32 Id,int32 Site=INDEX_NONE,int32 Item=INDEX_NONE,int32 Index=INDEX_NONE,bool Pocket=false);
    void FinishCare(FFogRunner& W);
    void BreakAway(int32 Id);
    void SignalCue(const FFogRunner& Source,FName Key,float Volume,float Pitch=1.f)const;
    // False cuts a held trigger until the next press, including on the last round.
    bool Pulse(int32 Id,bool bFollowing=false);
    void ToggleKnife(int32 Id=0);
    void ToggleSidearm(int32 Id=0);
    bool ExchangeSideMag(int32 Pocket=INDEX_NONE,bool Remove=false,int32 Id=0,const FFogTile* PackSource=nullptr);
    void TickSidearm(float Dt,int32 Id=0);
    void SwingKnife(int32 Id=0);
    void Tool(int32 Id);
    bool ReadyToss(FFogRunner& Who,int Kind,int32 Exact=INDEX_NONE);
    void SendHome(bool bKeep);
    void EndRound(EFogOutcome Outcome);
    bool Settle();
    bool Protect(int32 Item,bool RemoveOnly=false,int32 BagTile=INDEX_NONE,
        const FFogTile* Place=nullptr,int32 VaultTile=INDEX_NONE);
    void Remove(int32 Item,int32 BagTile=INDEX_NONE);
    void ApplyCargo(FFogRunner& Who);
    bool CanTake(const FFogRunner& Who,int32 Item)const;
    void Plan(int32 Id);
    void Tag(int32 Victim,int32 From,EFogZone Zone=EFogZone::Front,int32 Family=0,int32 Rating=0,int32 Style=INDEX_NONE,int32 Site=INDEX_NONE,
        FVector Incoming=FVector::ZeroVector);
    float TimeLeft()const{return R().Limit-R().Elapsed;}
    bool EnterFreightYard(ULevel& Chunk);
    bool LeaveFreightYard();
    bool InFreightYard()const{return FreightRoom.IsValid();}
    bool FacingReceiver()const;
    void StrikeReceiver(const FHitResult& Hit);
    struct FShopLeaf
    {
        TWeakObjectPtr<UStaticMeshComponent> Face,Lever;
        TWeakObjectPtr<class UBoxComponent> Panel,Grip;
        FTransform Pin;
        double Hand=1;
        FTransform Pose(double Fraction) const;
    };
    struct FShopDoor
    {
        TArray<FShopLeaf> Leaves;
        double Fraction=1.,Age=0.;
        bool Opening=false,Moving=false,Holding=false;
    };
    // 0/1 service shed, 2/3 shopfronts, 4..7 Tiger receiving, sorting and customs.
    static constexpr int SchoolDoor=8;
    FShopDoor ShopDoors[SchoolDoor+1];
    bool FitSchool(ULevel& Chunk,FVector Origin);
    void FitShopDoor(AActor& DoorHost,const FTransform& Frame,int Slot,int Map,bool Single);
    bool FitTiger(ULevel& Chunk,FVector Offset);
    int FacingShopDoor() const;

private:
    void BuildShopDoors(int Map);
    void TickShopDoors(float Dt);
    void TouchShopDoor(int Index);
    struct FFreightDoor
    {
        TWeakObjectPtr<UStaticMeshComponent> Leaf;
        TArray<TWeakObjectPtr<class UBoxComponent>> Panels;
        FTransform Hinge;
        double Side=0,Angle=0;
        bool Fold=false,Moving=false;
    };
    FFreightDoor FreightDoors[4];
    TWeakObjectPtr<AActor> FreightRoom;
    TWeakObjectPtr<class UBoxComponent> ReceiverHit;
    TWeakObjectPtr<UStaticMeshComponent> ReceiverDial;
    void SaveFreightDoors(int Map,int Base);
    bool MakeFreightDoors(AActor& Host,const FTransform& Frame,int Map,int Base);
    void BuildFreightDoors(int Map);
    int FacingFreightDoor() const;
    void TickFreightDoors(float Dt);
    // UI only, never carried to another raid.
    FString BoardingStop;
    float BoardingStopUntil=-1.f;
    void ProgressToss(FFogRunner& Who,float Dt);
    void StopToss(FFogRunner& Who);
    void TickFlights(float Dt);
    void Burst(const FFogFlight& Item);
    void TickHaul(float Dt,int32 RunnerId=0);
    UPROPERTY(Transient) TMap<int32,FFogTether> Tethers;
    TUniquePtr<FFogRound> SightingRound;
    TSharedPtr<struct FSightingEntry> SightingEntry;
    void LeaveSighting();
    TArray<TWeakObjectPtr<ARidgeCharacter>> Gunners;
    TArray<TWeakObjectPtr<class UBoxComponent>> Gongs;
    float Swing[3]={}, SwingRate[3]={};
    void TickSighting(float Dt);
    bool KnifeReady(int32 Id=0)const;
    void TickKnife(float Dt,int32 Id=0);
    void KnifeContact(int32 Id=0);
    void StrikePlate(const FHitResult& Hit);
    void LoadFieldSounds();
    UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> ReportFalloff;
    UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> FootFalloff;
    void Prepare();
    void MakeCache(int32 Id,const FVector& At);
    void SetUp(FFogRunner& Who,ARidgeCharacter* Body,bool bRestore);
    void RestorePilot(int32 Id,bool bRestore);
    AFogPoint* PlaceDrop(FFogCache& Cache);
    void FinishSearch(FFogRunner& Who,int32 Single=-1);
    void Stamp(FFogRunner& Who,const FFogCache& Cache);

    void Notify(int32 Id,const FString& Text);
    void TickRound(float Dt);
    void TickRunner(FFogRunner& Who,float Dt);
    void TickPilot(FFogRunner& Who);
    bool PilotHands(FFogRunner& Who,float Dt);
    bool PilotGrip(FFogRunner& Who,float Dt,bool Available);
    bool FitFind(FFogRunner& Who,FFogCache& Case);
    void TickPulses(float Dt);
    void TickTransport();
    void Resolve(FFogRunner& Who,EFogOutcome Status);
    void Drop(FFogRunner& Who);
};
