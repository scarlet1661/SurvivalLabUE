#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FogPoint.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
struct FFogCache;

// Stable indices are also used by the map, the objectives and same-session suspension.
UCLASS()
class SURVIVALLAB_API AFogPoint : public AActor
{
    GENERATED_BODY()
public:
    AFogPoint();
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) int32 NodeId=-1;
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) FString Caption;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMeshComponent> Frame;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMeshComponent> Lid;
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMesh> BundleAsset;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Inserts;
    void SetOpening(float Fraction);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Tray;
    float LidOpen=0;
    void ShowStock(const FFogCache& Cache,bool Loose,bool Reveal=true);
    void CopyCase(const AFogPoint& Other);
};
