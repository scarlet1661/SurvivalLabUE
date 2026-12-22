#pragma once
#include "FogRecord.h"

namespace Fog
{
    struct FContract
    {
        const TCHAR* Name;
        const TCHAR* Text;
        int32 Reward;
        int32 Ammo=INDEX_NONE;
    };
    struct FRecipe
    {
        const TCHAR* Name;
        const TCHAR* Effect;
        int32 A,Qty,B,Level;
    };
    enum EModule : int32 { Carrier, Scope, Spare, Coupler };
    struct FLineJob
    {
        const TCHAR* Title;
        const TCHAR* Brief;
        const TCHAR* Unlock;
        int32 Field,Desk,Price,Express;
        float Seconds;
    };
    float FogFront(const FFogRound& S);
    float WeatherChange(const FFogRound& S);
    bool Quiet(const FFogRound& S);
    const FLineJob& LineJob(int32 Leg);
    int32 LineLeg(const FFogLedger& L,int32 Map);
    int32 LineNode(const FFogRound& S);
    int32 NextDesk(const FFogRound& S,const FFogRunner& W);
    int32 LinePay(const FFogRound& S);
    FString LineHint(const FFogRound& S,const FFogRunner& W);
    FString LineDetail(const FFogRound& S,const FFogRunner& W);
    void PayLine(FFogRound& S,const FFogRunner& W);
    int32 Area(const FVector& At);
    const TCHAR* District(int32 AreaId,int32 Map=0);
    const TCHAR* DistrictAt(const FVector& Here,int32 Map);
    const TCHAR* Sponsor(int32 Id);
    const FContract& ContractInfo(int32 Line,int32 Chapter);
    const FRecipe& Recipe(int32 Device);
    int32 Requested(const FFogLedger& L);
    int32 Offer(const FFogLedger& L);
    bool Fulfilled(int32 Guild,int32 Chapter,const FFogRunner& Who,int32 Difficulty,int32 Exit);
    FString Status(const FFogRound& S,const FFogRunner& Who);
    FString Condition(const FFogRound& S);
    void Award(FFogRound& S,const FFogRunner& Who);
    int32 EarnedAmmo(const FFogRound& S);
    FString AmmoSource(int32 Family);
    bool Intro(const FFogLedger& Ledger,int32 Map);
}
