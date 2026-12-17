#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ClinicBody.h"
#include "ClinicControl.generated.h"

UENUM(BlueprintType)
enum class EClinicPage : uint8 { Closed, Gear, Self, Care, Range, Armor, Recovery, Supply, Lab, History, Course };

UENUM(BlueprintType)
enum class EClinicAction : uint8
{
    None, Page, SelectPart, SelectWound, Apply, PickImpact, SimHit, SimNear, Profile, Fire, Aim, Reload,
    Slot, CharacterPlate, Pulse, Damage, Pen, TurnPad, Grade, Maximum, Durability, Repair,
    Ricochet, Through, Particles, Clear, Wound, Break, Destroy, Age, Swell, Bounce, Health, Integrity,
    Buy, Packed, Cancel, Pickup, Extra, Resize, Transfer, Split, Move, Discard, Pause, Speed, Step, Pose,
    Station, Assist, Carry, Help, Evacuate, Reset, Revive, Auto, Hide, Ahead, Test, Live, Walk, Stop, Surface, Grip
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicOrder
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) EClinicAction Action=EClinicAction::None;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 A=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 B=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 C=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 D=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Revision=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Sequence=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector Start=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category=Training) FVector Axis=FVector::ZeroVector;
};


UCLASS(BlueprintType,Blueprintable,ClassGroup=Ridge,meta=(BlueprintSpawnableComponent))
class SURVIVALLAB_API UClinicControl : public UActorComponent
{
    GENERATED_BODY()
public:
    UClinicControl();
    virtual void BeginPlay()override;
    virtual void EndPlay(const EEndPlayReason::Type Why)override;
    UPROPERTY(Transient,BlueprintReadOnly,Category=Training) TObjectPtr<class UClinicBoard> Board;
    UPROPERTY(BlueprintReadOnly,Category=Training) EClinicPage Page=EClinicPage::Closed;
    UPROPERTY(BlueprintReadOnly,Category=Training) FString Feedback;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 FocusedPart=5;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 SelectedSupply=0;
    UFUNCTION(BlueprintCallable,Category=Training) void Open(EClinicPage Panel);
    UFUNCTION(BlueprintCallable,Category=Training) void Issue(FClinicOrder Order);
    UFUNCTION(Server,Reliable) void ServerIssue(FClinicOrder Order);
    UFUNCTION(Client,Reliable) void Answer(const FString& Result);
    UFUNCTION(BlueprintPure,Category=Training) UClinicBody* Target(bool Player)const;
    UFUNCTION(BlueprintPure,Category=Training) UClinicShelf* Locker()const;
    bool Key(FKey Key,bool Down);
    void Send(EClinicAction Action,int A=0,int B=0,int C=0,int D=0);
    bool Process(const FClinicOrder& O,ARidgeCharacter& Self,ARidgeCharacter& Doll,UClinicShelf& Shelf);
    void TrackFocus(bool Active);
    void SyncPage();
    bool Here()const;
    void SpawnBoard();
    bool bVisible=true,bWasCaptured=false;
    EClinicPage RemotePage=EClinicPage::Closed;
    uint32 Next=0,Latest=0;
    double RepeatAt=0.,NoteUntil=0.,LastAudit=-10.;
    bool bTrigger=false;
    bool bSeen=true;
    double LastOrder=0.;
    int32 Count=0;
};
