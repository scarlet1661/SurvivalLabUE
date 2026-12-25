#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FogFreightSpan.generated.h"

class ULevelStreamingDynamic;
struct FStreamableHandle;
class UBoxComponent;

// Only the persistent level owns the runner and round, even across the freight gate.
UCLASS(NotPlaceable,Transient)
class AFogFreightSpan final : public AActor
{
    GENERATED_BODY()
public:
    AFogFreightSpan();
    static constexpr double GateX=14900.;
    static constexpr double TigerX=20500.;
    // The span's transform is the North Ridge datum in either source map.
    bool FromTiger() const { return GetActorLocation().X< -1.; }
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    bool IsOpen() const;
    bool IsFailed() const { return Failed; }
    bool IsPending() const { return Pending; }
    bool HasChunk() const { return West.IsValid(); }
    double LoadMs=0.,ReadyMs=0.;
    int32 Requests=0;

private:
    void StartStream();
    void AdmitLevel();
    TSharedPtr<FStreamableHandle> Preload;
    void LockBack();
    bool CanEnter() const;
    TWeakObjectPtr<ULevelStreamingDynamic> West;
    UPROPERTY() TObjectPtr<UBoxComponent> Block;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Door;
    float Lift=0.f,Age=0.f,ReadyFor=0.f;
    double StartSeconds=0.;
    bool Failed=false,Pending=false,Admitted=false,Warned=false;
};
