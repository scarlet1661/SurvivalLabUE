#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "FogShore.generated.h"

class ARidgeHUD;
class ARidgeController;
class UFogOrigin;
class UCanvas;

// One immutable receipt per personal conversation. No match or economy writes.
UCLASS()
class UFogShoreStamp : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() FGuid Owner;
    UPROPERTY() uint8 Route=0;
    UPROPERTY() uint8 Port=0;
    UPROPERTY() uint8 Site=0;
    bool Matches(const UFogOrigin& Story,uint8 Expected)const;
};

struct FFogShore
{
    uint8 Site=0,Route=0,Heard=0;
    bool bPersonal=false,bPaused=false,bFailed=false,bReadOnly=false;
    float Time=0;
    static constexpr float Sentence=4.5f,Duration=Sentence*4;
    bool Active()const{return Site>0;}
    bool Open()const{return Active()&&Route&&(Site==1||Heard>=1);}
    bool Complete()const{return Time>=Duration;}
    const TCHAR* Title()const;
    const TCHAR* Line()const;
    const TCHAR* Guidance()const;
    void Visit(ARidgeController& PC);
    void Key(ARidgeController& PC,FKey K);
    void Tick(ARidgeController& PC,float Delta);
    void Draw(ARidgeHUD& H,UCanvas* Surface)const;
#if !UE_BUILD_SHIPPING
    static void Test(ARidgeController& PC);
#endif
private:
    FGuid Owner;
    uint8 Port=0;
    bool Save(ARidgeController& PC)const;
};
