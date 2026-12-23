#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "FogReach.generated.h"

class AFogCabin;
class ARidgeController;
class ARidgeHUD;
class UFogVoyage;

// A deed is permanent. A write to a new lot must never overwrite an older deed.
UCLASS()
class UFogLandTitle : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Lot=INDEX_NONE;
    UPROPERTY() FGuid Owner;
};

namespace FogReach
{
    constexpr int Plots=18;
    constexpr double Side=1600.;
    FVector Center(int Id);
    int Locate(FVector Feet);
    FString Name(int Id);
    bool Adjoins(int A,int B);
    FGuid Member(const ARidgeController& PC);
    FString Area(const UFogVoyage& V);
    struct FBook
    {
        FGuid Owners[Plots]{};
        int Mine(FGuid Owner)const;
        bool Free(int Id)const;
        bool Read(const FString& Base);
        bool Reserve(const FString& Base,int Id,FGuid Owner);
    private:
        bool ReadLocked(const FString& Base);
    };
}

struct FFogReach
{
    FogReach::FBook Book;
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    bool Active()const{return !Parts.IsEmpty();}
    bool bValid=false,bMap=false;
    double Poll=0;
    int Selected=INDEX_NONE;
    int Here(const AFogCabin& Cabin)const;
    FVector Local(const AFogCabin& Cabin)const;
    FVector CenterWorld(const AFogCabin& Cabin,int Id)const;
    bool Build(AActor& Anchor,FVector Offset);
    void Visit(AFogCabin& Cabin);
    void Clear();
    void Leave(AFogCabin& Cabin);
    void Step(AFogCabin& Cabin);
    bool Key(AFogCabin& Cabin,FKey K);
    void Draw(ARidgeHUD& H,const AFogCabin& Cabin)const;
#if !UE_BUILD_SHIPPING
    static void Test(ARidgeController& PC);
#endif
};
