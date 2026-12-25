#pragma once
#include "CoreMinimal.h"
#include "FogShotFX.generated.h"

class AFogRun;
class UProceduralMeshComponent;
class UStaticMeshComponent;
struct FFogTrace;

// Local presentation only. The round owns the hit, its time, and its result.
UCLASS(Transient)
class UFogShotFX final : public UObject
{
    GENERATED_BODY()
public:
    static constexpr float TraceLife=.086f;
    void Prepare(AFogRun& Host);
    void RegisterSurface(UStaticMeshComponent* Part);
    bool CanSeeStrike(const FHitResult& Hit)const;
    void Contact(const FHitResult& Hit,FVector Direction);
    void Clothing(FVector Point,FVector Direction,bool Protected,bool Through);
    void Advance(float Dt);
    void Draw(const TArray<FFogTrace>& Trails,FVector Eye);
#if !UE_BUILD_SHIPPING
    friend class ARidgeController;
#endif
private:
    struct FChip
    {
        FVector At,Speed,Axis;
        FQuat Spin;
        float Scale,Rate,Life,Age;
    };
    struct FPuff
    {
        FVector At,Speed;
        FColor Tint;
        float Width,Life,Age,Angle;
    };
    struct FSpark
    {
        FVector At,Speed;
        float Life,Age;
    };
    static constexpr int MaxScars=64,MaxChips=32,MaxPuffs=36,MaxSparks=32;
    UPROPERTY() TObjectPtr<AFogRun> Run;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Scars;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Smoke;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Glints;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Surfaces;
    TArray<FChip> Chips;
    TArray<FPuff> Puffs;
    TArray<FSpark> Sparks;
    FRandomStream Grain{67139};
    int32 NextScar=0;
    bool bReady=false;
    void Puff(FVector At,FVector Speed,FColor Tint,float Radius,float Life);
    void Spark(FVector At,FVector Speed);
    UStaticMeshComponent* Part(TArray<TObjectPtr<UStaticMeshComponent>>& Pool,int Index);
};
