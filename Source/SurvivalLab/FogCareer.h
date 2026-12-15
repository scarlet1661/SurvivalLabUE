#pragma once
#include "FogRecord.h"

namespace Fog
{
    struct FContract
    {
        const TCHAR* Name;
        const TCHAR* Text;
        int32 Reward;
    };
    struct FRecipe
    {
        const TCHAR* Name;
        const TCHAR* Effect;
        int32 A,Qty,B,Level;
    };
    enum EModule : int32 { Carrier, Scope, Spare, Coupler };
    int32 Area(const FVector& At);
    const TCHAR* District(int32 AreaId,int32 Map=0);
    const TCHAR* Sponsor(int32 Id);
    const FContract& ContractInfo(int32 Line,int32 Chapter);
    const FRecipe& Recipe(int32 Device);
    int32 Requested(const FFogLedger& L);
    int32 Offer(const FFogLedger& L);
    bool Fulfilled(int32 Guild,int32 Chapter,const FFogRunner& Who,int32 Difficulty,int32 Exit);
    FString Status(const FFogRound& S,const FFogRunner& Who);
    FString Condition(const FFogRound& S);
    void Award(FFogRound& S,const FFogRunner& Who);
    bool Intro(const FFogLedger& Ledger,int32 Map);
}
