#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "RidgeTypes.h"
#include "RidgeController.generated.h"
class ARidgeCharacter;

UCLASS()
class SURVIVALLAB_API ARidgeController : public APlayerController
{
    GENERATED_BODY()
public:
    ARidgeController();
    virtual void BeginPlay()override;
    virtual void SetupInputComponent()override;
    virtual void PlayerTick(float Dt)override;
    virtual void UpdateRotation(float Dt)override;
    void ApplyLook();
    virtual void OnUnPossess() override;
    virtual void OnPossess(APawn* InPawn) override;
    UFUNCTION(BlueprintPure,Category=Ridge) ARidgeCharacter* Runner()const;
    UFUNCTION(BlueprintCallable,Category=Ridge) void ViewCycle();
    UFUNCTION(BlueprintCallable,Category=Ridge) void ToggleBag();
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetMenu(bool Open);
    UFUNCTION(BlueprintCallable,Category=Ridge) void Notice(const FString& Text);
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetCapture(bool On);
    UFUNCTION(BlueprintCallable,Category=Ridge) void SetMix(float Level);
    void Key(FKey Button);
    void KeyUp(FKey Button);
    void ForwardInput(float A);
    void SideInput(float A);
    void YawInput(float A);
    void PitchInput(float A);
    void Hotkey(FKey Button);
    void ApplyAxes(float Dt);
    void ResetHeld();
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
    TSet<FKey> Held;
    FDelegateHandle FocusLost, Reactivate;
    void LostFocus();
    void RegainFocus();
    bool bWasActive=false;
    bool bTesting=false;
    void Bench(float Dt);
    int32 Stage=0;
    int32 Subtest=0;
    float Elapsed=0;
    float Overall=0;
    float MaxZ=0;
    int32 Checks=0;
    int32 Fails=0;
    FVector ProbeOrigin=FVector::ZeroVector;
    bool bObserved=false;
    bool bMouseSpace=false;
    void Require(bool OK,const FString& Label);
    void TakeFrame(const FString& Stem);
    void EndBench();
    void NetworkBench();
    void MovementBench();
    void ReelBench();
    void InputBench();
    void AudioBench();
    void RivalBench();
    void RouteBench(bool Profile);
    void Inject(FKey Button,bool Down);
    void InjectLook(float X,float Y);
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
    struct FHotspot{FVector2D P,Size; FKey Key;};
    TArray<FHotspot> Buttons;
    bool DispatchClick(float X,float Y);
    void Panel(float X,float Y,float W,float H,FLinearColor C);
    void Label(const FString& Text,float X,float Y,float Size,FLinearColor Color,bool Centre=false);
    void Ink(float X1,float Y1,float X2,float Y2,FLinearColor Color,float Thick=1.f);
    void Box(float X,float Y,float W,float H,const FString& Text,FKey Key,bool Active=false);
    void BagView(ARidgeController* PC,ARidgeCharacter* Ch);
    void Guide(ARidgeController* PC,ARidgeCharacter* Ch);
    void InField(ARidgeController* PC,ARidgeCharacter* Ch);
    float Scale=1,Width=0,Height=0,Left=0,Top=0;
    FVector2D CursorPos=FVector2D(-1,-1);
};
