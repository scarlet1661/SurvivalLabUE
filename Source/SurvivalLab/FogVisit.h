#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InputCoreTypes.h"
#include "FogVisit.generated.h"

class ARidgeController;
class ARidgeHUD;
class AFogCabin;

// The card contains one private LAN endpoint and a single-use random invitation.
// No player ledger or character profile is carried between the two machines.
struct FFogCard
{
    FString Address;
    FGuid Token;
    FString Encode()const;
    static bool Decode(const FString& Text,FFogCard& Out);
    static TArray<FString> LocalAddresses(UWorld& World);
};

UCLASS()
class UFogVisit final : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    enum ESide { Off, Resident, Visitor };
    static UFogVisit* Get(const UWorld* World);
    static FVector Base();
    bool Together(const UWorld* World)const;
    bool Eligible(ARidgeController& PC)const;
    void OnShip(ARidgeController& PC);
    bool OfferKey(AFogCabin& Cabin,FKey Key);
    void DrawOffer(ARidgeHUD& H,const AFogCabin& Cabin)const;
    void Step(ARidgeController& PC);
    bool Key(ARidgeController& PC,FKey Input);
    void Draw(ARidgeHUD& H,const ARidgeController& PC)const;

    bool Allows(const FString& Options)const;
    void Arrived(ARidgeController& Player,const FString& Options);
    void Gone(AController* Controller);
    void Receive(ARidgeController& PC,int32 Spot,uint8 Fixtures,bool Lamp,bool South);
    void Home(ARidgeController& PC);
    ESide Side=Off;
    bool bOffer=false;
    bool bEntered=false;
    bool bPanel=false;
    int32 Lot=INDEX_NONE;
    uint8 Built=0;
    bool bLit=false;
    FFogCard Card;
    TWeakObjectPtr<ARidgeController> Guest;
    bool bGranted=false;
    TWeakObjectPtr<AFogCabin> Ground;
    FString Notice;
#if !UE_BUILD_SHIPPING
    void Test(ARidgeController& PC);
#endif
private:
    FGuid Landholder;
    double Expires=0;
    double RequestUntil=0;
    FString Caller;
    TArray<FString> Addresses;
    int32 Adapter=0;
    bool bLeaving=false;
    double ClosingAt=0;
    double RefusedAt=0;
    double HintUntil=0;
    bool bHostChoice=false;
    bool bSouth=false;
    void Invite();
    bool Preview(const FString& Text);
    void Confirm(AFogCabin& Cabin);
    void Decide(ARidgeController& PC,bool Accept);
    void EndGuest(ARidgeController& PC);
    void Show(ARidgeController& PC,bool Open);
    bool Assemble(ARidgeController& PC);
    void ResetVisit();
};
