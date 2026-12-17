#pragma once
#include "CoreMinimal.h"
#include "ClinicRules.h"
#include "ClinicBag.generated.h"

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicStack
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Serial=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Kind=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Count=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 CaseId=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Cell=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bTurn=false;
    UPROPERTY(BlueprintReadOnly,Category=Training) bool bReserved=false;
    FIntPoint Span(const FClinicTuning& Rules)const;
};

USTRUCT(BlueprintType)
struct SURVIVALLAB_API FClinicBag
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicStack> Items;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<int32> OnShelf;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<int32> Loaded;
    UPROPERTY(BlueprintReadOnly,Category=Training) TArray<FClinicProfile> Profiles;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 NextSerial=1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Pack=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Rig=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 CaseGrade=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Slot=-1;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Profile=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Plate=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Front=0;
    UPROPERTY(BlueprintReadOnly,Category=Training) int32 Rear=0;
    void Reset(const FClinicTuning& Rules);
    FIntPoint Size(int CaseId)const;
    int At(const FClinicTuning& Rules,int CaseId,int Cell,int Ignore=0)const;
    bool Fits(const FClinicTuning& Rules,const FClinicStack& Stack,int Ignore=0)const;
    bool Resize(const FClinicTuning& Rules,int CaseId,int Grade);
    int Grams(const FClinicTuning& Rules)const;
    FClinicStack* Find(int Serial);
    const FClinicStack* Find(int Serial)const;
    bool Collect(const FClinicTuning& Rules,int Kind,bool Extra=false);
    bool Place(const FClinicTuning& Rules,int Serial,int CaseId,int Cell,bool Turn,bool Split=false);
    bool Transfer(const FClinicTuning& Rules,int Serial,bool Split=false);
    bool Release(int Serial,bool Consume);
    bool Discard(int Serial);
    bool EquipPlate(int Grade);
    int Absorb(int Damage,bool Back);
    int AutoCell(const FClinicTuning& Rules,const FClinicStack& Stack,int CaseId,int Ignore=0)const;
};
