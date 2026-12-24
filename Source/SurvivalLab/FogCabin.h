#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "FogStorage.h"
#include "FogReach.h"
#include "FogShore.h"
#include "FogCabin.generated.h"

class ARidgeController;
class ARidgeCharacter;
class UBoxComponent;
class UStaticMeshComponent;

enum class ECabinPage : uint8
{
    Room, Passage, Deck, Smith, Mess, Berth, Drawer, Inspection, Maintenance, Window, Receipt
};

// A bookmark contains no inventory, pending commands, fees or rewards.
// Page values are versioned separately from the two alternating depot saves.
USTRUCT()
struct FCabinBookmark
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) uint8 Page=0;
    UPROPERTY(SaveGame) uint8 Panel=0;
    UPROPERTY(SaveGame) int32 Site=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Row=0;
    UPROPERTY(SaveGame) int32 Yaw=0;
    UPROPERTY(SaveGame) int32 Index=INDEX_NONE;
    UPROPERTY(SaveGame) int32 RifleMount=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Socket=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Spin=0;
    UPROPERTY(SaveGame) int32 Tilt=0;
    UPROPERTY(SaveGame) int32 Section=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Pick=0;
    UPROPERTY(SaveGame) int32 Mount=0;
    UPROPERTY(SaveGame) bool bSight=false;
    UPROPERTY(SaveGame) bool bRear=false;
    UPROPERTY(SaveGame) bool bOther=false;
    UPROPERTY(SaveGame) int32 Area=0;
    UPROPERTY(SaveGame) int32 Grade=0;
    // V2: safe view state only. All progress, wear and payment stay in the ledger.
    UPROPERTY(SaveGame) int32 Scroll=0;
    UPROPERTY(SaveGame) int32 KeyGroup=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Tier=INDEX_NONE;
    UPROPERTY(SaveGame) bool bPersonal=false;
    UPROPERTY(SaveGame) bool bPlan=false;
    UPROPERTY(SaveGame) bool bPractice=false;
    UPROPERTY(SaveGame) bool bLine=false;
    UPROPERTY(SaveGame) int32 Contract=0;
    UPROPERTY(SaveGame) int32 Kit=0;
    UPROPERTY(SaveGame) int32 Device=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Group=0;
    UPROPERTY(SaveGame) int32 Order=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Material=INDEX_NONE;
    UPROPERTY(SaveGame) int32 More=0;
    UPROPERTY(SaveGame) TArray<int32> Trail;
    bool operator==(const FCabinBookmark&)const=default;
};

UCLASS()
class UFogCabinBookmarkSave final : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 Format=0;
    UPROPERTY(SaveGame) FString LedgerKey;
    UPROPERTY(SaveGame) FCabinBookmark View;
};

// The solo embarkation room shares the loaded training world. Leaving it
// restores the original start and camera. No multiplayer pawn is teleported.
UCLASS()
class AFogCabin final : public AActor
{
    GENERATED_BODY()
public:
    AFogCabin();
    bool Open(ARidgeController* Controller);
#if WITH_EDITOR
    static void FinishEntrySurface(UStaticMesh* Mesh,FName SurfaceSlot);
#endif
    void Board(bool On);
    void ResumePage();
    void TrackPage(bool Flush=false);
    void ClearPage();
#if !UE_BUILD_SHIPPING
    void BookmarkBench();
#endif
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void BoardSound(bool On);
    void PlayFitting(FName Key,float Gain,float Rate=1.f);
    void SoundStep(float Dt);
    void WheelAudio(bool On);
    UPROPERTY(Transient) TMap<FName,TObjectPtr<class USoundWave>> CabinSounds;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> EngineBed;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> SeaBed;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> WheelSound;
    float InsideGain=0,WaterGain=0;
    bool Route(FKey K);
    void Step(float Delta);
    void Show(ECabinPage Next);
    void OpenLocker();
    int32 Target()const;
    const TCHAR* Title(int32 Index)const;
    bool Inside()const{return bAboard;}
    friend struct FFogReach;
    FFogReach Reach;
    bool bPartyFromCabin=false;
    void DrawDestinations(ARidgeHUD& H,float X,float Y,float Span)const;
    FFogShore Shore;
    ECabinPage Panel=ECabinPage::Room;
    float Aperture=0.f;
    bool bOpening=false,bAboard=false,bReady=false;
    int32 Site=INDEX_NONE;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> SeaSurface;
    UPROPERTY(Transient) TObjectPtr<class ULocalLightComponent> PortLight;
    float CloseLook=0.f,SeaTime=0.f,Swell=0.f;
    void Coast(float Delta);
    bool OpenCoast(UStaticMeshComponent* Sea,TFunctionRef<UStaticMeshComponent*(const TCHAR*)> Mesh);
    void BoardCoast(bool On);
    void UpdateCoast();
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Escort;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BridgeGlass;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> MastLamps;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CoastFire;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CoastSmoke;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CoastLand;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CoastSky;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> OriginalSky;
    TWeakObjectPtr<UStaticMeshComponent> SkyPanel;
    TWeakObjectPtr<class UExponentialHeightFogComponent> SeaMist;
    TWeakObjectPtr<class USkyLightComponent> SkyFill;
    struct FPortLamp
    {
        TWeakObjectPtr<class UDirectionalLightComponent> Light;
        float Intensity;
        FRotator Rotation;
        FColor Color;
    };
    TArray<FPortLamp> SeaLights;
    float SolarHour=-1.f,LastShelter=-1.f;
    // The deck and shore use the outdoor exposure. Blend back to it as
    // the eye passes the lip of the porthole, even when the clock is still.
    float Shelter()const
    {
        return bAboard&&DeckShift<0&&!Reach.Active()?1.f-FMath::SmoothStep(.38f,.96f,CloseLook):0.f;
    }
    FLinearColor SavedAir;
    float SavedFill=0,Daylight=-1.f;
#if !UE_BUILD_SHIPPING
    float PreviewHour=-1.f;
#endif
    void Porthole(struct FMinimalViewInfo& Out)const;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkeletalMeshComponent>> Crew;
    float HallFocus=0,CounterFocus=0,CrewRate=1;
    double CrewTime=0;
    bool OpenCrossing();
    void CrossingStep(float Dt);
    void CrossingCamera(FMinimalViewInfo& Out)const;
    float RestTime=-1.f;
    bool bAfterLoss=false;
    bool Resting()const{return RestTime>=0.f;}
    void BeginRest(bool Wake);
    void RestStep(float Dt);
    void LeaveBerth();
    void BerthCamera(struct FMinimalViewInfo& Out)const;
    float BerthFade()const;
    FString Hint;
    float MessageUntil=0;
    UPROPERTY() TObjectPtr<ARidgeController> PC;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Door;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RadioScale;
    UPROPERTY() TObjectPtr<UBoxComponent> Latch;
    bool DrawerKey(FKey K);
    bool DrawerPointer(bool Down,FVector2D At);
    int32 DrawerTop=0,DepotTop=0,CarryFrom=-1,GrabCell=-1,CapturedRev=-1;
    FFogTile InHand;
    FIntPoint Offset=FIntPoint::ZeroValue;
    bool bTurning=false,bPressed=false;
    void CancelCarry();
    void RefreshContents();
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Exhibits;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DisplayStands;
    int32 ExhibitRevision=INDEX_NONE;
    UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> DeckParts;
    UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> DeckLamps;
    void LightDeck();
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Needles;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Witness;
    void ShowValve(int32 Id,float Phase,bool Checked);
    int32 DeckShift=INDEX_NONE,Valve=INDEX_NONE;
    float Stroke=0;
    bool BeginShift();
    int32 ValveTarget()const;
    bool DeckKey(FKey K);
    void DeckStep(float Dt);
    bool SettleShift();
    void LeaveDeck();
    void ClearDeck();
    FTransform Home;
    FRotator Look;
private:
    bool CapturePage(FCabinBookmark& Out)const;
    bool ApplyPage(const FCabinBookmark& Saved);
    void WritePage();
    FCabinBookmark LastPage,PendingPage;
    int32 LastPageRevision=INDEX_NONE,PendingRevision=INDEX_NONE;
    double PageChangedAt=0;
    bool bTrackPage=false,bPagePending=false;
    void Use(int32 Index);
    void Go(FKey Shortcut);
    void Tell(const FString& Text);
    void DoorStep(float Dt);
    bool MenuKey(FKey K);
    bool bEntering=false;
    float PassTime=0;
};
