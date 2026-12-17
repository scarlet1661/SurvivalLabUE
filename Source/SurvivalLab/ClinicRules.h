#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Subsystems/WorldSubsystem.h"
#include "ClinicRules.generated.h"

namespace Clinic
{
    enum ERegion { Head, Chest, Belly, LeftArm, RightArm, LeftThigh, RightThigh, LeftCalf, RightCalf, RegionCount };
    enum EItem { Splint, Bandage, ClampWrap, Relief, Food, Water, Tobacco, Drink, Splash, Cleanse, Booster, ItemCount };
    enum ESurface { Helmet, Front, Front2, Front3, Rear, Rear2, Rear3, AbdFront, AbdRear, Side, Shoulder, Foot, Leg, Skin };
    inline double Sat(double X){return FMath::Clamp(X,0.,1.);}
    inline double Limit(double X){return FMath::Clamp(X,0.,100.);}
    int Face(int Region,bool Back=false);
    bool Covers(int Region,int Surface);
    FString Time(double Seconds);
}

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicRemedy : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) FString Label;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Cost=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 CellsX=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 CellsY=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Grams=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) double Duration=0;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicArmorRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) FString Label;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Tier=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Maximum=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) double Mass=0;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicProfile : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) FString Label;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Pen=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Damage=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Capacity=0;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicZoneRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) FString Label;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category=Training) int32 Maximum=0;
};

struct FClinicTuning
{
    TArray<FClinicRemedy> Remedies;
    TArray<FClinicArmorRow> Armor;
    TArray<FClinicProfile> Profiles;
    TArray<FClinicZoneRow> Regions;
};

UCLASS()
class SURVIVALLAB_API UClinicRules : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer)const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection)override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<UDataTable> Remedies;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<UDataTable> Armor;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<UDataTable> Profiles;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category=Training) TObjectPtr<UDataTable> Regions;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bReady=false;
    bool bTraining=false;
    FClinicTuning Data;
    TSharedPtr<struct FClinicShell> Shell;
};
