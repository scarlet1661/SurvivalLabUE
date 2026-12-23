#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "FogBrief.generated.h"

class ARidgeController;
class ARidgeHUD;
class AFogRun;
class ARidgeCharacter;
struct FFogSlip;
struct FFogRunner;

// Local only. The authority authenticates a visit, never a character's reason for it.
USTRUCT()
struct FFogBriefRecord
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid Reader;
    UPROPERTY(SaveGame) uint8 Path=0;
    UPROPERTY(SaveGame) uint8 Step=0;
    UPROPERTY(SaveGame) FGuid First;
    UPROPERTY(SaveGame) FGuid Second;
    bool Pending()const{return Step==1||Step==3;}
    int Target()const;
    bool Valid()const;
    bool operator==(const FFogBriefRecord& B)const
    {return Reader==B.Reader&&Path==B.Path&&Step==B.Step&&First==B.First&&Second==B.Second;}
};

UCLASS()
class UFogPrivateNotes final : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FFogBriefRecord Record;
};

struct FFogBrief
{
    FFogBriefRecord Log;
    FString Tag,Alert;
    bool bOpen=false,bHearing=false,bBlocked=false;
    FGuid Retry;
    void Load(ARidgeController& PC);
    void Collect(ARidgeController& PC,const FFogSlip& Slip);
    void Update(ARidgeController& PC);
    bool CanFile()const{return !bBlocked&&Log.Valid();}
    bool Input(ARidgeController& PC,FKey Key);
    void View(ARidgeHUD& H,ARidgeController& PC)const;
    void Field(ARidgeHUD& H,ARidgeController& PC,AFogRun& Run)const;
    FString Caller()const;
    FString Message()const;
    static void Start(AFogRun& Run,FFogRunner& Runner);
    static void Tick(AFogRun& Run,FFogRunner& Runner,float Dt);
private:
    bool Advance(ARidgeController& PC,FGuid Trip=FGuid());
};
