#pragma once
#include "FogRecord.h"

class AFogRun;
namespace FogService
{
    enum class EManifest : uint8 { None, Carrier, Postal, Express };
    uint8 BaseKit(int32 Id,const FFogRound& Round);
    EManifest Manifest(int32 Id,int32 Contract);
    int32 GlassStock(int32 Id,int32 Contract,int32 Level);
    int32 ExpressPlate(int32 Id,int32 Level);
    int32 LooseFitting(const FFogRound& S,int32 Id);
    FString Listing(const FFogRound& S,int32 Id);
    int32 Lead(const FFogRound& S,const FFogRunner& W,const FVector& Here,int Page,int Choice,bool Sights=false,int Mount=INDEX_NONE);
    enum class ETask : uint8 { SetFront, SetBack, FixShell, FixFront, FixBack, Finish, Make, SetSight, MakeLens, SetTail, SetPalm, SetFore, SetTrim };
    inline ETask FitTask(int32 Mount){return ETask(int32(ETask::SetTail)+Mount);}
    struct FBill
    {
        int32 Material=INDEX_NONE,Units=0,Other=INDEX_NONE,Extra=0,Fee=0;
        FString Label()const;
        bool Pay(FFogLedger& Next,FString& Reason)const;
    };
    FBill Price(ETask Task,int32 K,const FFogSpec& State,int32 Option);
    FString Style(int32 Mod);
    int32 ItemForPage(int32 Page);
    const TCHAR* Section(int32 Page);
    bool Match(int32 K,int32 Page,int32 Choice);
    // A change always targets the worn instance and the displayed physical tile.
    bool Submit(UFogVoyage& Voyage,ETask Task,int32 Slot,int32 Option,int32 Tile,int32 Revision,FString* PreviewIssue=nullptr);
    int32 FieldSocket(int32 Kind,const FFogSpec& Target);
    bool Refit(AFogRun& Run,int32 Slot,int32 Socket,const FFogTile* Incoming,FString& Result,
        int32 CacheId=INDEX_NONE,bool Preview=false,int32 RunnerId=0);
    bool ReversePlates(AFogRun& Run,FString& Result);
    bool RefitPack(AFogRun& Run,FFogGunTarget& Target,int32 Socket,const FFogTile* Incoming,FString& Result,bool Preview=false);
    bool InField(AFogRun& Run,bool Back,int32 Tile,FString& Result,bool Lens=false);
    bool PickSupply(AFogRun& Run,int32 Type,FString& Result);
    int32 CurrentModel(int32 K,const FFogSpec& State);
}
