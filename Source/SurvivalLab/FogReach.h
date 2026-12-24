#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "FogReach.generated.h"

class AFogCabin;
class ARidgeController;
class ARidgeHUD;
class UFogVoyage;
struct FFogCamp;
class UStaticMeshComponent;
class UPointLightComponent;
namespace FogCamp { enum class Order : uint8; }

struct FFogCampScene
{
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Lids;
    TWeakObjectPtr<UStaticMeshComponent> Display;
    TWeakObjectPtr<UPointLightComponent> Indicator;
    bool bLit=false;
    float Open=0;
    bool Active()const{return !Parts.IsEmpty();}
    bool Build(AActor& Anchor,FVector At,uint8 Built);
    void Step(float Delta,bool LidOpen,bool RelayLit);
    void Clear();
};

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
    void Move(ARidgeController& PC,FVector To,float Yaw);
    void Menu(ARidgeController& PC,bool Open);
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
    FFogCampScene Site;
    enum EPlace { Clearing, Chest, Upgrades, Bench, Beacon, Transit };
    int Page=INDEX_NONE,Rev=INDEX_NONE,Column=0,Row=0;
    TArray<int32> Manifest;
    int Nearby(const AFogCabin& Cabin)const;
    void OpenCamp(AFogCabin& Cabin,int Tab);
    static constexpr int Rows=6;
    int FirstRow(int Lane,int Count)const
    {return Lane==Column?FMath::Clamp(Row-Rows/2,0,FMath::Max(0,Count-Rows)):0;}
    bool SelectCampRow(const AFogCabin& Cabin,float X,float Y);
    bool CampKey(AFogCabin& Cabin,FKey K);
    bool RunOrder(AFogCabin& Cabin,FogCamp::Order Action);
    void TransitView(ARidgeHUD& H,const AFogCabin& Cabin)const;
    int Place()const{return Page==Upgrades||Page==Transit?Chest:Page;}
    void CampView(ARidgeHUD& H,const AFogCabin& Cabin)const;
    void Prompt(ARidgeHUD& H,const AFogCabin& Cabin)const;
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    bool Active()const{return !Parts.IsEmpty();}
    bool bValid=false,bMap=false,bFromDepot=false;
    double Poll=0;
    int Selected=INDEX_NONE;
    int Here(const AFogCabin& Cabin)const;
    FVector Local(const AFogCabin& Cabin)const;
    FVector CenterWorld(const AFogCabin& Cabin,int Id)const;
    TWeakObjectPtr<class UMaterialInstanceDynamic> Ridge;
    struct FFitting { TWeakObjectPtr<class USpotLightComponent> Spot; float NightCd; };
    TArray<FFitting> Forecourt;
    float LitHour=-1.f;
    void Solar(float Hour);
    bool Build(AActor& Anchor,FVector Offset);
    void Visit(AFogCabin& Cabin);
    void Clear();
    void Leave(AFogCabin& Cabin);
    void Step(AFogCabin& Cabin);
    bool Key(AFogCabin& Cabin,FKey K);
    void Draw(ARidgeHUD& H,const AFogCabin& Cabin)const;
#if !UE_BUILD_SHIPPING
    static void Test(ARidgeController& PC);
    static void TestCamp(ARidgeController& PC);
    static void TestTransfer(ARidgeController& PC);
#endif
};
