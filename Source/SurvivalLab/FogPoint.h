#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FogStorage.h"
#include "FogPoint.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
struct FFogCache;
namespace LabStock {struct FBay;}
enum class EFogFixture : uint8 { Freight, Clinic, Archive, Luggage, Workshop };

// Stable indices are also used by the map, the objectives and same-session suspension.
UCLASS()
class SURVIVALLAB_API AFogPoint : public AActor
{
    GENERATED_BODY()
public:
    AFogPoint();
    static FVector CaseHalf(){return FVector(34,47,33);}
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) int32 NodeId=-1;
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) FString Caption;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMeshComponent> Frame;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMeshComponent> Lid;
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category=Fog) TObjectPtr<UStaticMesh> BundleAsset;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Inserts;
    // Same order as the visible meshes. Grid cells can move after a transfer.
    TArray<FFogTile> ExposedItems;
    void SetOpening(float Fraction);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Tray;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Panels;
    EFogFixture Fixture=EFogFixture::Freight;
    const TCHAR* FixtureName()const;
    FVector ShellHalf()const;
    bool FitHousing(FFogCache& Cache,int Map,int Delivery,const FVector& Base);
    float LidOpen=0;
    void ShowStock(const FFogCache& Cache,bool Loose,bool Reveal=true);
    void CopyCase(const AFogPoint& Other);
    // An eliminated runner becomes a single physical container. The pawn and
    // controller are released immediately, gear follows this pose until taken.
    UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> Falling;
    UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> Rest;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkeletalMeshComponent>> WornLayers;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FallenProp;
    UStaticMeshComponent* ShowSeated(UStaticMeshComponent* Parent,int32 Shell);
    float FallAge=0,StillTime=0;
    bool bTowed=false;
    bool WakeFall(const FFogCache& C);
    TWeakObjectPtr<class ARidgeBarrier> CaseWall;
    bool FindCaseWall(const FFogCache& C);
    TWeakObjectPtr<class ARidgeBarrier> LabFixture;
    int32 PickingCell=INDEX_NONE;
    const LabStock::FBay* DisplayShelf=nullptr;
    bool DisplayLab(FFogCache& Cache,const FVector& Floor,bool Fresh);
    bool MoveCase(FFogCache& C,FVector At,FQuat Rotation);
    bool TowStep(FFogCache& C,FVector Delta);
    void SetFallenProp(class USkinnedMeshComponent* Leader,const FFogCache& C);
    void BeginFall(FFogCache& C,class ARidgeCharacter& Who,const FVector& Push);
    void FollowFall(FFogCache& C,float Dt);
    void ShowRemains(const FFogCache& C);
};
