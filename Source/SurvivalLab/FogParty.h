#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InputCoreTypes.h"
#include "FogVisit.h"
#include "FogShare.h"
#include "FogBrief.h"
#include "FogParty.generated.h"

class ARidgeController;
class ARidgeCharacter;
class ARidgeHUD;
class AFogRun;
struct FFogRunner;

// Only session coordination outlives travel. Game state lives on the field server.
UCLASS()
class UFogParty final : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    static UFogParty* Get(const UWorld* World);
    static constexpr int Limit=4;
    enum ERole { Offline, Owner, Guest };
    ERole Role=Offline;
    bool bChoose=false,bPasted=false,bOpposed=false,bLive=false;
    bool bClosing=false,bReadyView=false;
    int32 Field=0;
    FString Hint;
    FFogCard Card;
    FFogPouchView Loot;
    FFogBrief Brief;
    TArray<FString> Addresses;
    int32 Adapter=0;
    double Expires=0.;
    void Clear();
    bool Input(ARidgeController& PC,FKey K);
    bool Screen(ARidgeHUD& H,ARidgeController& PC)const;
    void Update(ARidgeController& PC);
    void Depart(ARidgeController& PC);
    bool Allows(const FString& Options)const;
    void Admitted(ARidgeController& PC);
    void Left(AController* PC);
    bool Assemble(AFogRun& Match);
    void Arm(FFogRunner& W);
    FString Encode()const;
    bool Preview(const FString& Text);
    bool Active()const{return Role!=Offline;}
    void Renew();
#if !UE_BUILD_SHIPPING
    void Test(ARidgeController& PC);
    bool TradeTest(ARidgeController& PC);
    bool BriefTest(ARidgeController& PC);
#endif
private:
    void Open(ARidgeController& PC);
    void Start(ARidgeController& PC);
    int Seats()const;
};
