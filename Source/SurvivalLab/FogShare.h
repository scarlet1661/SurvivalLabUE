#pragma once
#include "CoreMinimal.h"
#include "FogRecord.h"
#include "FogShare.generated.h"

class AFogRun;
class UFogBuddy;
class ARidgeCharacter;
class ARidgeController;
class ARidgeHUD;

UENUM()
enum class EFogTrade : uint8 { Inspect, Close, Take, Return, Copy, CancelCopy };

USTRUCT()
struct FFogFind
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Tag=0;
    UPROPERTY(SaveGame) int32 Kind=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Price=0;
    UPROPERTY(SaveGame) int32 Origin=INDEX_NONE;
    UPROPERTY(SaveGame) FFogSpec State;
    bool operator==(const FFogFind& B)const{return Tag==B.Tag&&Kind==B.Kind&&Price==B.Price&&Origin==B.Origin&&State==B.State;}
};

// Only the currently visible rows and the owner's bag cross the wire.
USTRUCT()
struct FFogManifest
{
    GENERATED_BODY()
    UPROPERTY() int32 Site=INDEX_NONE;
    UPROPERTY() int32 Visit=0;
    UPROPERTY() int32 Count=0;
    UPROPERTY() uint8 Progress=0;
    UPROPERTY() uint8 Copy=0; // Only the interacting pawn receives this progress.
    UPROPERTY() TArray<FFogFind> Shelf;
    UPROPERTY() TArray<FFogFind> Bag;
    int32 Sum()const;
    void Close(){Site=INDEX_NONE;Progress=Count=0;Shelf.Reset();}
};

USTRUCT()
struct FFogSlip
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid Trip;
    UPROPERTY(SaveGame) int32 Map=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Gate=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Award=0;
    UPROPERTY(SaveGame) int32 Witness=-1;
    UPROPERTY(SaveGame) TArray<FFogFind> Kept;
    bool Valid()const;
    bool operator==(const FFogSlip& B)const
    {return Trip==B.Trip&&Map==B.Map&&Gate==B.Gate&&Award==B.Award&&Witness==B.Witness&&Kept==B.Kept;}
};

UCLASS()
class UFogLastSortie final : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FFogSlip Bill;
};

// An entry has one physical owner throughout this sortie. A returned piece
// gets a fresh request tag, even if its shelf position and type are unchanged.
struct FFogStock
{
    struct FArticle
    {
        FFogFind Row;
        float Reveal=0;
        int32 Holder=INDEX_NONE;
        bool bSettled=false;
    };
    struct FCase
    {
        TArray<FArticle> Stock;
        float Elapsed=0,Duration=0;
    };
    TArray<FCase> Cases;
    TSet<int32> Finished;
    int32 NextTag=1;
    FGuid Trip;
    void Tick(AFogRun& Run,float Dt);
    void Trade(AFogRun& Run,FFogRunner& W,EFogTrade Op,int32 Target,int32 Visit);
    int32 Finish(AFogRun& Run,FFogRunner& W,EFogOutcome Outcome);
    void Refresh(AFogRun& Run,int32 Site);
    static int32 Nearby(const AFogRun& Run,const ARidgeCharacter& Ch);
    static int32 Gate(const AFogRun& Run,const ARidgeCharacter& Ch,bool West=true);
    static void Weigh(FFogRunner& W);
};

struct FFogPouchView
{
    int32 Selected=0,BagSelected=0,LastVisit=0,PanelSite=-1;
    bool bBag=false,bBrowse=false,bReceipt=false;
    int32 Line=0;
    bool bWantClose=false;
    TArray<FFogFind> Shown;
    float Lid=0;
    FFogSlip Last;
    bool bSaved=false;
    void Read(ARidgeController& PC);
    void Settle(ARidgeController& PC,const FFogSlip& Receipt);
    bool Input(ARidgeController& PC,FKey K);
    bool Screen(ARidgeHUD& H,ARidgeController& PC)const;
    void Sync(ARidgeController& PC);
};
