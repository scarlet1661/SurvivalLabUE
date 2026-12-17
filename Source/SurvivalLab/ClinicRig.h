#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ClinicSim.h"
#include "ClinicRig.generated.h"

class ARidgeCharacter;
class UClinicBody;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class USkeletalMeshComponent;

UCLASS()
class UClinicRig final : public UObject
{
    GENERATED_BODY()
public:
    struct FSpeck
    {
        FVector At,Velocity;
        float Left=0;
        bool bBlocked=false;
    };
    UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Worn;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Rim;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Fill;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Dust;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Sparks;
    UPROPERTY(Transient) TObjectPtr<class UPhysicsAsset> Previous;
    uint32 Fit=0;
    int32 Lost=0,Ticket=0,Burst=0,Count=0;
    double Age=0;
    bool bFallen=false;
    FTransform Home;
    TArray<FSpeck> Flecks;
    TMap<int,double> NextDrop;
    FRandomStream Wind{171};
    void Update(ARidgeCharacter& Body,UClinicBody& State,float Dt);
    void Wear(ARidgeCharacter& Body,const FClinicRecord& Report);
    void Injury(ARidgeCharacter& Body,const FClinicRecord& Report,float Dt);
    void Fall(ARidgeCharacter& Body,const FClinicContact& Hit);
    void Restore(ARidgeCharacter& Body);
    void Clear();
    static FVector Location(const USkeletalMeshComponent& Skin,const FClinicRecord& Report,const FClinicContact& Hit);
};
