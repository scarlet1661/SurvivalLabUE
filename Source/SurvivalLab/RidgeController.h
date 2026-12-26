#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "RidgeTypes.h"
#include "FogStyle.h"
#include "FogStorage.h"
#include "FogDuty.h"
#include "FogScreen.h"
#include "FogLanding.h"
#include "FogFirst.h"
#include "RidgeController.generated.h"
class ARidgeCharacter;
class AFogRun;
class AFogCabin;
class UFogVoyage;
enum class EFogPage : uint8;
struct FFogStepProbe;
struct FFogTurnProbe;

// An item action belongs to one physical tile (including its cell and wear),
// never to the first object with an equal label.
enum class EFogItemPlace : uint8 { None, Pack, Pocket, Outfit, Vault, Cache, Locker };
enum class EFogItemOp : uint8
{
    Inspect, Strip, Reload, Equip, First, Second, Take, MoveQuick, Stow, Use, Ready, Protect, Unprotect,
    Switch, Service, Return, Discard, DiscardPack, Back, Recipe, Split, Unseat, ToPack, Offer, Guide
};
struct FFogItemLine
{
    EFogItemOp Op;
    EFogGlyph Mark;
    FString Label;
    FString Hint;
    bool Enabled=true;
    bool Risk()const{return Op==EFogItemOp::Discard||Op==EFogItemOp::DiscardPack||Op==EFogItemOp::Offer;}
    bool Separate()const{return Risk()||Op==EFogItemOp::Unseat||Op==EFogItemOp::Strip;}
};
struct FFogItemMenu
{
    EFogItemPlace Place=EFogItemPlace::None;
    FFogTile Tile;
    int32 Index=INDEX_NONE,Container=INDEX_NONE,Active=INDEX_NONE;
    FVector2D At=FVector2D::ZeroVector;
    TArray<FFogItemLine> Lines;
    bool Expanded=false,bHome=false,bSide=false;
    static constexpr float Width=236.f, Header=56.f, Step=35.f;
    FVector2D Origin=FVector2D::ZeroVector,Extent=FVector2D::ZeroVector;
    void PlaceNear(float ScreenWidth,float ScreenHeight)
    {
        const double End=bSide?FMath::Min(ScreenWidth-10.,(ScreenWidth-1298.)*.5+1022.):ScreenWidth-10.;
        const double Right=Origin.X+Extent.X+8.;
        At.X=FMath::Clamp(Right+Width<=End?Right:Origin.X-Width-8.,10.,FMath::Max(10.,End-Width));
        At.Y=FMath::Clamp(Origin.Y,10.,FMath::Max(10.,ScreenHeight-Height()-10.));
    }
    bool Open()const{return Place!=EFogItemPlace::None;}
    float Top()const{return Header+(!Expanded||bSide?0.f:FogStore::IsMag(Tile.Kind)?85.f:73.f);}
    float Height()const{return Top()+Lines.Num()*Step+6.f;}
    bool Inside(FVector2D P)const
    {
        const auto D=P-At;
        return D.X>=0&&D.X<Width&&D.Y>=0&&D.Y<Height();
    }
    int32 Row(FVector2D P)const
    {
        const int32 I=FMath::FloorToInt((P.Y-At.Y-Top())/Step);
        if(!Inside(P)||!Lines.IsValidIndex(I))return INDEX_NONE;
        // The separator itself is a dead strip, even when clicking quickly.
        if(Lines[I].Separate()&&P.Y-At.Y-Top()-I*Step<5.)return INDEX_NONE;
        return I;
    }
};

UCLASS()
class SURVIVALLAB_API ARidgeController : public APlayerController
{
    GENERATED_BODY()
public:
    ARidgeController();
    UFUNCTION(Client,Reliable) void ClientVisitSite(int32 Spot,uint8 Fixtures,bool Lamp,bool South);
    UFUNCTION(Client,Reliable) void ClientEndVisit();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<class UClinicControl> Bay;
    virtual void BeginPlay()override;
    virtual void SetupInputComponent()override;
    virtual void UpdateHiddenComponents(const FVector& View,TSet<FPrimitiveComponentId>& Hidden)override;
    bool ActionSight(const ARidgeCharacter* RivalBody,const FVector& Eye)const;
    virtual void PlayerTick(float Dt)override;
    virtual void TickActor(float Dt,ELevelTick Kind,FActorTickFunction& Fn)override;
    ERidgeCamera TrainingView=ERidgeCamera::Follow;
    bool bTrainingZoom=false;
    bool bFogCheck=false;
    FString StrideData;
    void StrideBench();
    void ClimbBench();
    void StepBench();
    void TurnBench(bool InCabin);
    // Only for placement-assisted cases. Natural routes and UI checks use player input.
    bool GetBenchKit();
    TOptional<FVector> AfterPickup;
    void GateBench();
    void ContestBench();
    virtual void UpdateRotation(float Dt)override;
    void ApplyLook(float Dt);
    virtual void OnUnPossess() override;
    virtual void OnPossess(APawn* InPawn) override;
    UFUNCTION(BlueprintPure,Category=Ridge) ARidgeCharacter* Runner()const;
    UFUNCTION(BlueprintCallable,Category=Ridge) void ViewCycle();
    UFUNCTION(BlueprintCallable,Category=Ridge) void ToggleBag();
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetMenu(bool Open);
    UFUNCTION(BlueprintCallable,Category=Ridge) void Notice(const FString& Text);
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetCapture(bool On);
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetMix(float Level);
    UFogVoyage* Voyage()const;
    AFogRun* Fog()const;
    EFogPage Page{};
    bool bChangingWorld=false;
    bool bStartDepot=false;
    UPROPERTY(Transient) TObjectPtr<AFogCabin> Quarters;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> NewsAudio;
    UPROPERTY(Transient) TObjectPtr<class UFogOrigin> PersonalStory;
    float NewsAt=-1;
    bool bNewsPaused=false,bAway=false,bReplaying=false,bNewsCapture=false;
    bool FirstReel()const;
    void PlayNews(bool Replay);
    void StepNews(float Dt);
    void CloseNews(bool Mark);
    void NewsFocus(bool Away);
    void NewsKey(FKey K);
    void NewsBench();
    void CabinBench();
    void LaneBench();
    void LaneSample(const FVector& Start,const FVector& Axis,const FVector& Shot);
    int32 Choice=0,ShelfTop=0;
    int32 ShelfGroup=0;
    FString ShelfProfile;
    FFogTile ShelfMark;
    FString ShelfLabel()const;
    bool ShelfMatches(int32 Kind)const;
    void RestoreShelf(int32& Top,int32 Lines,bool Select);
    bool ShelfKey(FKey K,int32& Top,int32 Lines,bool Drawer);
    EFogPage ServiceReturn{},PanelReturn{};
    int32 ServiceRow=0,ServiceTier=2,ServicePage=0,ServicePick=0,ServiceTile=INDEX_NONE;
    int32 ServiceRevision=INDEX_NONE,ServiceCount=0,ServiceIndex=0;
    FFogTile ServicePiece;
    int32 ServiceSearch=INDEX_NONE;
    bool bRearPlate=false,bSightPage=false,bTrySight=false;
    int32 ServiceMount=FogStore::FrontEnd;
    FogStore::ECalibre ServiceCalibre=FogStore::ECalibre::Light;
    bool bOtherService=false;
    FString ServiceNote;
    FFogGunTarget GunTarget;
    int32 GunSocket=FFogGunTarget::Well,GunChoice=INDEX_NONE;
    TArray<FFogTile> GunStock;
    bool OpenRifle(int32 Row,int32 Mount=INDEX_NONE);
    void GunList(int32 Socket);
    bool GunInput(FKey Key,int32 Hit=INDEX_NONE);
    bool GunOpen()const{return GunTarget.Revision>=0;}
    float GunYaw=0,GunTilt=0;
    FVector2D GunGrab{},GunOrigin{};
    bool bGunDrag=false;
    void MoveRifle(FVector2D Point);
    void OpenService(int32 Item=INDEX_NONE,int32 Target=INDEX_NONE);
    void SelectService(int32 Group,int32 Option,int32 Preferred=INDEX_NONE);
    bool ServiceKey(FKey Key);
    int32 WorkGroup=0,WorkPending=-1,WorkRevision=-1;
    int32 WorkMaterial=INDEX_NONE,WorkMore=0;
    TArray<int32> WorkTrail;
    void FollowOrder(int32 Id);
    bool bProcessMissing=false;
    int32 SaleItem=-1,SaleRow=-1,SaleRevision=-1;
    int32 OfferRow=INDEX_NONE,OfferRevision=INDEX_NONE;
    bool bSelling=false,bConsigning=false;
    void SelectOffer(int32 Row);
    bool MerchantKey(FKey K);
    TArray<int32> WorkOrders()const;
    void OpenOrder(int32 Id);
    bool WorkKey(FKey K);
    void CancelReview();
    void StopPlayback();
    FFogDutyPage DutyPage;
    bool DutyKey(FKey K);
    void DutyTest();
    void StreetTest();
    bool PassageTest(const FString& Route);
    TArray<FVector> StreetSteps;
#if !UE_BUILD_SHIPPING
    int32 StreetLook=0;
    float StreetLookTime=-1.f;
#endif
    bool NightKey(FKey K);
    void TickPlayback();
    void DeskSound(const FName Id);
    TWeakObjectPtr<class UAudioComponent> PlaybackVoice;
    int32 ReplyLine=-1;
    double ReplyUntil=0.;
    int32 UpgradeTo=2;
    int32 BagPick=INDEX_NONE,WearPick=INDEX_NONE;
    FFogTile VaultPick;
    int32 SearchId=INDEX_NONE,SearchPick=INDEX_NONE;
    bool LiveExpedition()const;
    bool bItemInfo=false;
    bool LiveKit()const;
    int32 CompareTier=0,PendingPin=INDEX_NONE;
    bool bInspectFit=false,bFitDrag=false,bFitMoved=false,bEditOther=false;
    float FitYaw=0,FitGrabYaw=0;
    FVector2D FitGrab=FVector2D::ZeroVector;
    void BeginFitDrag(FVector2D At,int32 Pin=INDEX_NONE);
    void MoveFitDrag(FVector2D At,bool Release=false);
    int32 ReservePick=INDEX_NONE;
    int32 CareSite=1,CarePick=FogStore::Patch;
    void MarkCare(int32 Site);
    double RemedyDown=-1.;
    FVector2D RemedyOffset=FVector2D::ZeroVector;
    int32 RemedyItem=INDEX_NONE;
    bool RemedyOpen()const;
    void TrackRemedy(FVector2D Counts,int32 Scroll=0);
    void EndRemedy(bool Use);
    bool UseCare(int32 Site,int32 Item,int32 Index=INDEX_NONE,bool Pocket=false);
    bool OutfitKey(FKey K);
    int32 OutfitCount(int32 Kind)const;
    int32 BestOutfit(int32 Slot)const;
    bool FieldOutfitKey(FKey K);
    bool InspectOutfit(FKey K);
    bool HasFitDetail()const;
    bool AtFittingDesk()const;
    // Keep the calling panel, its cursor, selection and transaction intact.
    TSharedPtr<struct FFogBodyState> PersonalVitals;
    bool bPersonalCapture=false;
    bool PersonalKey(FKey Key);
    bool OpenPersonal();
    void FocusFitting(bool Stock);
    void PickRow(int32 I);
    bool FieldBagKey(FKey K);
    bool QuickKey(FKey K);
    void SyncFitting();
    void StoresBench();
    void StagingBench();
    void RifleBenchCheck();
    bool CheckSpoils();
    void InspectBench();
    void ViewPage(EFogPage NewPage);
    void OpenLocker();
    bool FogKey(FKey K);
    void Deploy();
    void RestoreAppearance();
    void CycleAppearance();
    FString AppearanceFile()const;
    bool DebugField()const;
    bool bCompass=true;
    bool bLargePrint=false;
    bool bReduceMotion=false;
    bool bDepartureHints=true;
    FFogFirst FirstSteps;
    int32 PreviewField=0;
    FString DepartureReason;
    void CompassSetting(bool Toggle);
    UPROPERTY(BlueprintReadOnly,Category=Ridge) int32 ViewDegrees=80;
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetViewDegrees(int32 Angle);
    bool ViewKey(FKey K);
    float LensDegrees(float AtDefault)const;
    void StepSensitivity(bool Increase,bool ShowValue=false);
    bool SaveDisplay();
    bool bSettingsUnsaved=false;
    FFogScreen VideoSheet;
    bool SettingsInput(FKey Key);
    void StepMix(float Step);
    double OverviewFirst=-1.,OverviewEnd=-1.;
    void MapDoubleTap();
    bool OverviewVisible()const;
    bool InFog()const;
    void Key(FKey Button);
    void KeyUp(FKey Button);
    void ForwardInput(float A);
    void SideInput(float A);
    void YawInput(float A);
    void PitchInput(float A);
    void Hotkey(FKey Button);
    bool CrewKey(FKey Key);
    bool bLeaveCrew=false;
    void RescueBench();
    bool TossKey(AFogRun& Run,FKey K);
    void SyncFieldAim();
    void PressTrigger(AFogRun& Run,FKey K);
    void ApplyAxes(float Dt);
    void ResetHeld();
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    // Game keys are mapped before UE accumulates movement axes. Buttons in
    // menus and desk shortcuts still address the logical operation directly.
    TMap<FKey,FKey> FieldBindings,PressedBindings;
    bool bPointerHints=false;
    FString GridDragHint()const;
    FKey AwaitingKey,SwapFrom,SwapWith,SwapPhysical;
    void CancelKeyExchange();
    int32 KeyGroup=INDEX_NONE;
    FString KeyFeedback;
    bool bRestoreKeys=false;
    void LoadBindings();
    bool SaveBindings(const TMap<FKey,FKey>& Proposed);
    void KeyPanelAction(int32 Command);
    bool BindingEvent(const FInputKeyEventArgs& Event,FKey& Out);
    FString KeyName(FKey Action)const;
    bool EditingKeys()const;
    FVector2D PointerDownAt{-1.,-1.},PointerUpAt{-1.,-1.};
    void OnClick();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool bCaptured=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) bool bMenu=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) bool bBag=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) bool bHelp=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) bool bHealth=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) bool bSprintLock=false;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) float Sensitivity=1;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) float Volume=1;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) int32 Selected=0;
    UPROPERTY(BlueprintReadOnly,Category=Ridge) FString Message;
    float MessageEnd=0;
    bool bTapSprint=false;
    bool bWDown=false;
    float LastW=-1;
    float Forward=0;
    float Side=0;
    float CaptureTime=-1;
    FVector2D MouseAccum=FVector2D::ZeroVector;
    FVector2D RemainingLook=FVector2D::ZeroVector;
    bool bHeadTurn=false;
    TSet<FKey> Held;
    bool bLiveTrigger=false;
    FDelegateHandle FocusLost, Reactivate;
    void LostFocus();
    void RegainFocus();
    bool bWasActive=false;
    bool bTesting=false;
    void ClinicBench();
    void ClinicUIBench();
    void Bench(float Dt);
    int32 Stage=0,Subtest=0;
    float Elapsed=0,Overall=0;
    float MaxZ=0;
    int32 Checks=0,Fails=0;
    TArray<FKey> BenchTaps;
    int32 SamplePatches=0;
    FVector ProbeOrigin=FVector::ZeroVector;
    bool bObserved=false;
    bool bMouseSpace=false;
    void Require(bool OK,const FString& Label);
    void TakeFrame(const FString& Stem);
    void EndBench();
    void NetworkBench();
    void MovementBench();
    void ReelBench();
    void PortraitBench();
    void InputBench();
    void AudioBench();
    void RivalBench();
    void FogBench();
    void WatchBench();
    void FabricationBench();
    void ServiceBench();
    void VisorBench();
    void WatchSaveBench();
    void WatchRouteBench();
    void CareerBench();
    void DisplayBench();
    void FieldKitBench();
    void FallenBench();
    void AcousticBench();
    void HandsBench();
    void MotionBench();
    TSharedPtr<FFogStepProbe> StepProbe;
    TSharedPtr<FFogTurnProbe> TurnProbe;
    void AmmoBench();
    void BladeBench();
    void ShotBench();
    bool CycleAudio(bool Start);
    void PilotAidBench();
    void TossBench();
    bool PackCaseForBench();
    TWeakObjectPtr<class UStaticMeshComponent> KitWall;
    TWeakObjectPtr<class UStaticMeshComponent> KitBlock;
    float KitPeak=0,KitMin=0;
    uint16 ThumbSamples=0;
    TArray<FTransform> KitReference;
    FTransform KitHand=FTransform::Identity;
    FVector KitOrigin=FVector::ZeroVector;
    void LineBench();
    void LineContestBench();
    void LineWalkBench();
    void LineCircuitBench();
    void BasinBench();
    void RouteBench(bool Profile);
    void Inject(FKey Button,bool Down);
    void InjectLook(float X,float Y,int32 Samples=1);
    TArray<float> FrameTimes;
    double ClockProbe=0;
    void Advance(int32 Next=-1);
};

UCLASS()
class SURVIVALLAB_API ARidgeHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD()override;
    virtual void BeginPlay()override;
    virtual void EndPlay(const EEndPlayReason::Type Reason)override;
    // Runtime captures of native meshes only. The rack is independent of field physics.
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> Rack;
    UPROPERTY(Transient) TArray<TObjectPtr<class UTextureRenderTarget2D>> Views;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> Closeup;
    UPROPERTY(Transient) TObjectPtr<AActor> Studio;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> DetailLens;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Samples;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> TryLens;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> TryObject;
    int32 TrySample=-1;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> BenchLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BenchSurface;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BenchShade;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> ServiceMat;
    void BenchCloth(float X,float Y,float W,float H);
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> BenchProp;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> BenchStockMask;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> BenchMag;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> BenchLayers;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> StandFrontPieces;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> StandRearPieces;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> StandBands;
    bool bDeskPinned=false,bDeskCapturePending=false;
    int32 DeskId=-1,DeskCode=-1,DeskLoad=-1,DeskYaw=0,DeskTilt=0,StandStamp=-1,FitStamp=-1;
    int32 OnscreenCount=INDEX_NONE,OnscreenModel=INDEX_NONE,OnscreenTicks=0;
    FString OnscreenFeed;
    void Vignette(float X,float Y,float W,float H,FLinearColor Tone);
    void DeskModel(int32 Id,const FFogSpec& Spec,int Load,float X,float Y,float W,float H);
    int32 LastSample=-1;
    int32 LastTurn=-1000;
    UPROPERTY(Transient) TArray<TObjectPtr<class USceneCaptureComponent2D>> PendingDisplays;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> RackSurface;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> SectionSurface;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> RoundLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> RoundSurface;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> RoundProp;
    int32 RoundKind=INDEX_NONE;
    FVector2D RoundAt{},RoundSize{},RoundGrab{},RoundStart{},RoundAngle{25,13},CapturedAngle{};
    bool bRoundGrab=false;
    void InspectRound(int32 Family,float X,float Y,float W,float H);
    void RotateRound(FVector2D At);
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CloseSurface;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> HealthSurface;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> HealthLens;
    TWeakObjectPtr<ARidgeCharacter> LastSubject;
    int32 LastCondition=-1;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> FitLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FitSurface;
    TWeakObjectPtr<USkeletalMesh> FitBody;
    UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> Stand;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkeletalMeshComponent>> StandLayers;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StandItem;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StandMagazine;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StandKnife;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> StandPacking;
    int32 StandCode=-3,StandMagazineCode=-3,FitMagazineCode=-3;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StandSlung;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StandSlungMagazine;
    int32 StandOther=-3,StandOtherLoad=-3,FitOther=-3,FitOtherLoad=-3;
    FVector2D OtherPin=FVector2D::ZeroVector,SidePin=FVector2D::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StandSide;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StandSlide;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StandBase;
    int32 StandShort=-1,FitShort=-1;
    TArray<FVector2D> LivePins,RegionPins,RegionJoints;
    float LiveSpan=0;
    bool bRegionsHorizontal=false;
    uint64 StandFrame=0;
    bool PrepareStand(ARidgeCharacter* Ch);
    int32 FitCode=-3,FitDetail=-1;
    float FitAzimuth=0;
    bool bShelteredFit=false;
    double LastFitDraw=-1.;
    FVector FitOrigin=FVector::ZeroVector;
    void OutfitSubject(ARidgeController* PC,float CX,float CY,float D,FVector2D* Anchor);
    void HealthModel(ARidgeCharacter* Body,float X,float Y,float H);
    bool bRackFramed=false;
    TArray<TWeakObjectPtr<class UTexture2D>> RackRequests;
    void BuildDisplays();
    void FinishDisplays();
    void Model(int32 Index,float X,float Y,float D,int32 Load=INDEX_NONE);
    void TileModel(int32 Index,float X,float Y,float W,float H,bool Turned,bool MuzzleUp=false,int32 Load=INDEX_NONE);
    void PrimaryCard(const FFogEquipment& Outfit,const struct FFogRunner* W,int32 Card,float X,float Y,float D,float H,bool Focus,bool Target,bool Plan=false);
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> Symbols;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> TideChart;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> ReadoutFalloff;
    void ChartPrint(float X,float Y,float W,float H,float Alpha,float Row=.5f,float Column=.5f);
    void LedgerLeaf(float X,float Y,float W,float H,FLinearColor Base,FLinearColor Edge,float Alpha=.12f);
    void StepPaper(EFogPage Page);
    float Highlight(float X,float Y,bool Inside);
    float OpenPaper=0.f;
    FFogLanding ItemSignals;
    void DrawArrivalMark(FFogLanding::EArea Area,const FFogTile& Item,float X,float Y,float W,float H);
    void ActionTrack(float X,float Y,float W,float H,float Progress,FLinearColor InkColor);
    struct FHotEdge {FVector2D Position;float Light;bool Seen;};
    TArray<FHotEdge,TInlineAllocator<6>> HotEdges;
    int32 SheetId=INDEX_NONE;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> RidgePlan;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> BasinPlan;
    UPROPERTY(Transient) TObjectPtr<class UFont> DispatchFont;
    void SetupArtwork();
    double TypeWidth(const FString& Text,float Size,EFogFace Face)const;
    void Type(const FString& Text,float X,float MidY,float W,float Size,FLinearColor Color,
              EFogFace Face=EFogFace::Text,float Align=0.f);
    void Glyph(EFogGlyph Icon,float X,float Y,float D,FLinearColor Tint);
    void Scenic(int32 Id,float X,float Y,float W,float H,float Bias=.5f);
    void GearArt(int32 Id,float X,float Y,float D);
    bool Over(float X,float Y,float W,float H)const;
    void Meter(float X,float Y,float W,float H,float Amount,FLinearColor Tone,int32 Steps=1);
    void KeyTag(float X,float MidY,float W,const FString& Text,bool Bright=false);
    void Plate(float X,float Y,float W,float H,FLinearColor Tint,float Cut=10.f);
    void Controls(float X,float Y,float W,ARidgeController* PC);
    void KeyPanel(ARidgeController* PC);
    void Preferences(ARidgeController* PC,AFogRun* Run);
    void ScreenPanel(ARidgeController* PC);
    void NavBar(ARidgeController* PC,float X,float Y,float W);
    void StatusBand(float X,float Y,float W,const FString& S,FLinearColor Color);
    void StockArt(int32 Kind,float X,float Y,float Size);
    struct FHotspot{FVector2D P,Size; FKey Key; int32 Index=-1; bool bNav=false,bPin=false;};
    TArray<FHotspot> Buttons;
    FFogItemMenu ItemMenu;
    int32 IndexItem=INDEX_NONE,IndexOrigin=INDEX_NONE;
    int32 IndexPair=INDEX_NONE;
    // Search belongs to the current overlay. Keep the original page and its
    // selection intact, even when returning through a repeated dependency.
    struct FSourceStep
    {
        int Item=INDEX_NONE,Order=INDEX_NONE,Map=0,FirstUse=0;
    };
    TArray<FSourceStep> SourcePath;
    void LookUp(const struct FFogLedger& Book,int Item,int Order=INDEX_NONE);
    bool SourceKey(ARidgeController* PC,FKey Key,int Pick=INDEX_NONE);
    void DrawSources(ARidgeController* PC);
    bool OpenIndex(ARidgeController* PC,int32 Kind=INDEX_NONE);
    bool IndexKey(ARidgeController* PC,FKey Key);
    void DrawIndex(ARidgeController* PC);
#if !UE_BUILD_SHIPPING
    bool AuditIndex(const ARidgeController* PC)const;
    int32 LitEquipmentSlot=INDEX_NONE;
#endif
    bool OpenItemMenu(ARidgeController* PC,FVector2D Point);
    bool OpenLockerMenu(ARidgeController* PC,FVector2D Point);
    void ChooseItemAction(ARidgeController* PC,int32 Row);
    bool ItemShortcut(ARidgeController* PC,FVector2D Point);
    void PackingBar(const struct FFogPacking& Work,float Progress,float X,float Y,float W,float H);
    int32 AmmoTrack(int32 Shell,const FFogSpec& Spec,float X,float Y,float W,float H,bool Inspect=false);
    void MagazineCard(int K,const FFogSpec& Spec,const FString& Parent,float X,float Y,bool Turned);
    void MagazineSample(int32 Family,float X,float Y,float W,float H);
    void RoundDetail(int32 Family,float X,float Y,float W,float H);
    void PrepareSections();
    void RenderItemMenu(ARidgeController* PC);
    bool ItemMenuKey(ARidgeController* PC,FKey Key);
    bool ItemMenuClick(ARidgeController* PC,FVector2D Point);
    bool DispatchClick(float X,float Y,bool Context=false);
    FVector2D BoardAt=FVector2D::ZeroVector;
    float CellSide=0,BoardMinY=0,BoardMaxY=0;
    FVector2D ShelfAt=FVector2D(-1,-1);
    static constexpr int ShelfPage=19;
    static constexpr float ShelfSpan=360.f;
    static constexpr float ShelfCell=ShelfSpan/FogStore::DepotWidth;
    bool ScrollShelf(ARidgeController* PC,FKey K);
    void DrawShelf(ARidgeController* PC,const FFogGrid& Grid,float X,float Y,int Row,bool Interactive);
    FFogGrid Board{1,0};
    FFogGrid StagedBag{1,0};
    FVector2D StagedAt=FVector2D::ZeroVector;
    float StagedSide=0;
    int32 DragPacked=INDEX_NONE;
    int32 StagedCell(FVector2D Point)const;
    bool StageDrag(ARidgeController* PC,FVector2D Point,bool Preview);
    void StageGrid(ARidgeController* PC,float X,float Y,float Span);
    EFogPage BoardPage{};
    FFogGrid SearchBoard{1,0};
    TArray<FFogTile> SearchItems;
    struct FBodyHit{FVector2D Pos,Size;int32 Pick;};
    TArray<FBodyHit> BodyHits;
    int32 FallenPickAt(FVector2D Point)const;
    int32 FallenPocketAt(FVector2D Point)const;
    FVector2D FallenPocketOrigin=FVector2D::ZeroVector;
    float FallenPocketSide=0;
    int32 FallenPocketWidth=0,FallenPocketCount=0;
    void FallenPanel(ARidgeController* PC,AFogRun* Run,float X,float Y);
    bool FallenSubject(class AFogPoint* Point,float X,float Y,float Width,float Height,FVector2D* Pins);
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> FallenLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FallenSurface;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> GroundLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> GroundSurface;
    TWeakObjectPtr<class USkinnedMeshComponent> CapturedBody;
    uint32 CapturedOutfit=0;
    FVector2D SearchAt=FVector2D::ZeroVector;
    float SearchSide=0;
    int32 SearchSerial=INDEX_NONE,DragSearch=INDEX_NONE;
    FFogSpec DragSpec;
    int32 SearchCellAt(FVector2D Point)const;
    bool ReleaseSearch(ARidgeController* PC,FVector2D Point);
    void DrawSearchDrag(ARidgeController* PC);
    void SearchPanel(ARidgeController* PC,AFogRun* Run,float X,float Y);
    int32 DragIndex=INDEX_NONE;
    FFogTile DragPart;
    int32 PartSource=INDEX_NONE;
    bool bPartOnSecond=false;
    bool RefitDrag(ARidgeController* PC,FVector2D Point,bool Preview);
    int32 DragQuick=INDEX_NONE,DragWear=INDEX_NONE,DragKind=INDEX_NONE;
    FVector2D DiscardAt=FVector2D::ZeroVector;
    bool OverDiscard(FVector2D Point)const;
    FVector2D QuickAt=FVector2D::ZeroVector;
    float QuickWidth=0,QuickSide=0;
    TArray<FVector2D> PocketSites;
    int32 PocketCellAt(FVector2D Point)const;
    void DrawPockets(ARidgeController* PC,const FFogEquipment& Rig,float X,float Y,float Length,float RowsHeight);
    bool OverQuick(FVector2D Point)const;
    FVector2D SafeAt=FVector2D::ZeroVector;
    float SafeSide=0;
    FFogGrid SafeBoard{1,0};
    int32 SafeCellAt(FVector2D Point)const;
    FFogTile SafeDrop(int32 Kind,int32 Hovered)const;
    bool Dragging()const{return DragSearch!=INDEX_NONE||DragIndex!=INDEX_NONE||DragQuick!=INDEX_NONE||DragWear!=INDEX_NONE||DragPacked!=INDEX_NONE;}
    FIntPoint GrabCell=FIntPoint::ZeroValue;
    bool bTurnTile=false;
    bool BeginDrag(ARidgeController* PC,FVector2D Point);
    bool PackDrag(ARidgeController* PC,FVector2D Point,bool Preview);
    void ReleaseDrag(ARidgeController* PC,FVector2D Point);
    void CancelDrag(){bRoundGrab=false;DragPart={};PartSource=INDEX_NONE;DragPacked=DragSearch=DragIndex=DragQuick=DragWear=DragKind=INDEX_NONE;DragSpec={};}
    int32 DropAt(FVector2D Point)const;
    int32 WearSlotAt(FVector2D Point,int32 Kind)const;
    bool AtWearSlot(FVector2D Point,int32 Kind)const{return WearSlotAt(Point,Kind)!=INDEX_NONE;}
    void DrawGrid(ARidgeController* PC,const FFogGrid& Grid,float X,float Y,float Side,int Selected,
        FLinearColor Tint,bool Interactive=true,int32 BaseCells=INDEX_NONE,int32 First=0,int32 Visible=0);
    void DrawTile(const FFogTile& Tile,int WidthInCells,float X,float Y,float Side,bool Selected,bool Hover,bool Drifting,
        float ClipTop=0,float ClipBottom=0);
    void Stockroom(ARidgeController* PC);
    void Outfit(ARidgeController* PC);
    void Armory(ARidgeController* PC);
    int32 MarketStamp=INDEX_NONE;
    void Market(ARidgeController* PC);
    void MedicineStock(ARidgeController* PC,float X,float Y);
    void Panel(float X,float Y,float W,float H,FLinearColor C);
    void Label(const FString& Text,float X,float Y,float Size,FLinearColor Color,bool Centre=false);
    void Ink(float X1,float Y1,float X2,float Y2,FLinearColor Color,float Thick=1.f);
    void Box(float X,float Y,float W,float H,const FString& Text,FKey Key,bool Active=false);
    void DrawNews(ARidgeController* PC);
    void CabinUI(AFogCabin* Space);
    void PersonalCard(ARidgeController* PC);
    void DrawerUI(AFogCabin* Space);
    void DeckUI(AFogCabin* Space);
    void SquadView(ARidgeController* PC,ARidgeCharacter* Ch);
    bool DrawFog(ARidgeController* PC,ARidgeCharacter* Ch);
    void EnterFog(ARidgeController* PC);
    void Depot(ARidgeController* PC);
    void Departure(ARidgeController* PC);
    void Itinerary(ARidgeController* PC);
    void WorkDesk(ARidgeController* PC);
    void RecipeLink(float X,float Y,float W,int32 Id,const FString& Name);
    void SupplyPlates(int Item,int Have,int Need,float X,float Y,float W,float AreaX,float AreaY,float AreaWidth);
    void MaterialUses(ARidgeController* PC,float X,float Y,int32 Material,int32 Current);
    void DutyDesk(ARidgeController* PC);
    void NightDesk(ARidgeController* PC);
    void TryView(int32 SampleId,int32 VariantId,float X,float Y,float W,float H);
    void NightScene(int32 Bits,float X,float Y,float W,float H);
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> BerthLens;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BerthSurface;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> BerthObjects;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> TunerLight;
    int32 BerthState=-1;
    void LinePlan(ARidgeController* PC);
    void LineDisplay(ARidgeController* PC,AFogRun* Run);
    void DirectionCue(ARidgeController* PC,AFogRun* Run);
    void DistrictMap(ARidgeController* PC,AFogRun* Run);
    void StreetMap(ARidgeController* PC,AFogRun* Run);
    void StreetPlan(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full);
    // The photo is only used in the depot. A raid retains only its own floor plan.
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> DistrictImage;
    int32 ImageSite=INDEX_NONE;
    bool bFloorImage=false;
    UTexture2D* SiteImage(int32 Map,bool Floor);
    void ChartMargin(AFogRun* Run,float X,float Y,float W,float Gap,float Bottom,float K);
    void ChartArrow(FVector2D P,float Heading,bool Full,bool Lost);
    void ChartPath(const TArray<FVector>& Path,FVector2D Centre,float K,FVector Here,bool Planned,bool Full);
    void ChartBeacon(FVector2D P,bool Full,bool Arrived);
    void StreetCard(int Map,float X,float Y,float W,float H);
    void LossTransition(AFogRun* Run);
    void ReturnBook(ARidgeController* PC,AFogRun* Run);
    void Wash(float X,float Y,float W,float H,FLinearColor A,FLinearColor B,bool Vertical=false);
    void Mark(float X,float Y,float D,FLinearColor Tint);
    void CargoIcon(int32 Id,float X,float Y,float D,FLinearColor Tint);
    void SelectRow(float X,float Y,float W,float H,int32 Item,int32 ChoiceIndex);
    void PaperWindow(float X,float Y,float W,float H,const FString& Name,const FString& Code);
    void FogField(ARidgeController* PC,AFogRun* Run);
    void FieldVitals(ARidgeController* PC,AFogRun* Run);
    void FieldOverview(ARidgeController* PC,AFogRun* Run);
    void FieldOrders(ARidgeController* PC,AFogRun* Run);
    void KitTabs(ARidgeController* PC,float X,float Y);
    void FieldKit(ARidgeController* PC,AFogRun* Run);
    void HealthView(ARidgeController* PC,AFogRun* Run,float X,float T);
    void DrawRemedies(ARidgeController* PC,AFogRun* Run);
    void HealthSupply(ARidgeController* PC,AFogRun* Run,float R,float T);
    void RifleDesk(ARidgeController* PC);
    FFogTile LastRifle;
    int32 LastRifleRevision=INDEX_NONE,LastRifleSlot=INDEX_NONE;
    bool RifleTap(ARidgeController* PC,FVector2D Point,int32 Row,int32 Mount=INDEX_NONE);
    double LastRifleClick=-10.;
    FVector2D LastRiflePoint{};
    void ServiceDesk(ARidgeController* PC,AFogRun* Run);
    void PouchStrip(ARidgeController* PC,AFogRun* Run,float B,float TopY,float Length);
    void QuickPanel(ARidgeController* PC,AFogRun* Run,float B,float T,float Length);
    void FogInventory(ARidgeController* PC,AFogRun* Run);
    void FogMap(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool bFull);
    void FogMenu(ARidgeController* PC,AFogRun* Run);
    void ActionButton(float X,float Y,float W,float H,const FString& Text,FKey Key);
    void BagView(ARidgeController* PC,ARidgeCharacter* Ch);
    void Guide(ARidgeController* PC,ARidgeCharacter* Ch);
    void InField(ARidgeController* PC,ARidgeCharacter* Ch);
    bool ShowLedge(ARidgeCharacter* Ch,float Y);
    TWeakObjectPtr<ARidgeCharacter> HintOwner;
    FRidgeTransit HintLedge;
    bool bHintJump=false;
    float HintUntil=-1;
    float Scale=1,Width=0,Height=0,Left=0,Top=0;
    bool bReadLarge=false;
    float ReadSize(float Size)const
    {
        // Enlarge captions and body copy without growing titles or moving controls.
        return bReadLarge&&Size>=13.f&&Size<22.f?FMath::Min(22.f,Size+2.f):Size;
    }
    FVector2D CursorPos=FVector2D(-1,-1);
};
