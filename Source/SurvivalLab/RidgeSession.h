#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "RidgeTypes.h"
#include "RidgeSession.generated.h"

class ARidgeCharacter;
class ARidgeController;
class USceneComponent;

UCLASS()
class SURVIVALLAB_API ARidgeBarrier : public AActor
{
    GENERATED_BODY()
public:
    ARidgeBarrier();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Barrier) TObjectPtr<class UBoxComponent> Shape;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category=Barrier) FVector HalfSize=FVector(50,50,50);
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category=Barrier) int32 Lane=-1;
    virtual void OnConstruction(const FTransform& T) override;
};

UCLASS(ClassGroup=Ridge, meta=(BlueprintSpawnableComponent))
class SURVIVALLAB_API URidgePack : public UActorComponent
{
    GENERATED_BODY()
public:
    URidgePack();
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Kit) int32 Capacity=20;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Kit) float MaxKg=17.f;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Kit) TArray<uint8> Items;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Kit) int32 CargoCells=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Kit) float CargoKg=0;
    // In raids this slot is an equipped visual, never a stored inventory item.
    UPROPERTY(Replicated) bool bSeparateHands=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Kit) bool bScanner=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Kit) bool bLeftHand=false;
    UFUNCTION(BlueprintPure,Category=Kit) int32 Pieces(ERidgeItem Item) const;
    UFUNCTION(BlueprintPure,Category=Kit) float Kg() const;
    UFUNCTION(BlueprintPure,Category=Kit) int32 Occupied() const;
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Kit) bool Change(ERidgeItem Item,int32 Num);
    UFUNCTION(BlueprintPure,Category=Kit) static FString Label(ERidgeItem Item);
    static int32 Cells(ERidgeItem Item);
    static float Mass(ERidgeItem Item);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class SURVIVALLAB_API ARidgePlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    ARidgePlayerState();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Session) TObjectPtr<URidgePack> Pack;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<class UClinicShelf> Shelf;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) int32 LaneBits=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) int32 Finishes=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) bool bSupplied=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) bool bServiced=false;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) float StartTimeSeconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) float BestSeconds=0;
    UPROPERTY(Replicated,BlueprintReadOnly,Category=Session) float LastSeconds=0;
    UFUNCTION(BlueprintPure,Category=Session) int32 Passed()const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class SURVIVALLAB_API ARidgeStation : public AActor
{
    GENERATED_BODY()
public:
    ARidgeStation();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    void CollectVisual();
    bool HasReader()const{return Leaves[0]&&Leaves[1];}
private:
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Leaves[2];
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Catches[2];
    float CabinetTime=0.f;
public:
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Station) ERidgeStation Kind=ERidgeStation::Supply;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category=Station) float Range=165;
    UFUNCTION(BlueprintPure,Category=Station) FString Prompt(const ARidgeCharacter* Visitor)const;
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Station) bool Activate(ARidgeCharacter* Visitor);
};

UCLASS()
class SURVIVALLAB_API ARidgeGymMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARidgeGymMode();
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& Error) override;
    virtual APlayerController* Login(UPlayer* Connecting,ENetRole Remote,const FString& Portal,
        const FString& Options,const FUniqueNetIdRepl& UniqueId,FString& Error) override;
    virtual void Logout(AController* Exiting) override;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Ridge) TSubclassOf<ARidgeCharacter> TrainingPartner;
    virtual void BeginPlay() override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Controller) override;
    int32 NextStart=0;
};

UCLASS(ClassGroup=Ridge,meta=(BlueprintSpawnableComponent))
class SURVIVALLAB_API URidgeVitals : public UActorComponent
{
    GENERATED_BODY()
public:
    URidgeVitals();
    UPROPERTY(Replicated, BlueprintReadOnly,Category=Condition) FRidgeCondition Status;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category=Condition) float SprintDrain=8.f;
    UPROPERTY(Replicated, BlueprintReadOnly,Category=Condition) bool bExhausted=false;
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Condition) void Exercise(float Effort,float Dt);
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Condition) void ResetDrill();
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category=Condition) bool Assist(ERidgeItem Item);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
