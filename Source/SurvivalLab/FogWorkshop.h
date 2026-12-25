#pragma once
#include "FogRecord.h"

// Material flow is intentionally shallow. A piece of kit can require processed
// parts; each of those is made from raw goods. A pin can therefore show the
// exact remaining shopping list without counting its components twice.
namespace FogWorks
{
    inline constexpr int Rack=1,Loom=2;
    inline constexpr int First=100,RawCount=4,EquipCount=5,BuildCount=2;
    inline constexpr int Jobs=RawCount+EquipCount+BuildCount, Last=First+Jobs;
    inline constexpr int Salvage=200;
    inline constexpr int Medical=FogWatch::MedicalOrders;
    constexpr int MedicalJob(int K){return FogStore::IsCare(K)?Medical+K-FogStore::FirstCare:INDEX_NONE;}
    constexpr bool IsMedical(int Job){return Job>=Medical&&Job<Medical+FogStore::EndCare-FogStore::FirstCare;}
    struct FInput
    {
        int Kind=-1;
        int Count=0;
    };
    struct FJob
    {
        int Id=-1;
        FString Name,Effect;
        int Output=-1,Amount=1,Improvement=0,Cost=0;
        TArray<FInput> Inputs;
        bool IsSalvage()const{return Id>=Salvage;}
        bool Usable()const{return Id>=0&&!Inputs.IsEmpty();}
        int ValueIn()const;
        int ValueOut()const;
        int Model()const;
        FString Missing(const FFogLedger& L)const;
    };
    struct FMaterial
    {
        int Kind=INDEX_NONE;
        int Nominal=0;
        int Used=0;
        TArray<int> Feeds;
    };
    // Columns share one node per raw material, even when several parts use it.
    TArray<FMaterial> Materials(const FFogLedger& L,const FJob& Job);
    TArray<int> Destinations(const FFogLedger& L,int Item,int Except);
    FJob Plan(const FFogLedger& L,int Key);
    // Build one quote for missing components only. No transient goods are ever
    // placed into the warehouse or credited to a second order.
    FJob Combine(const FFogLedger& L,const FJob& Original);
    int Recycle(int K);
    int ComponentJob(int K);
    int Need(const FFogLedger& L,int Kind,const FFogRunner* Bag=nullptr);
    int Held(const FFogLedger& L,int Kind,const FFogRunner* Bag=nullptr);
    FString ShortGoal(const FFogLedger& L,const FFogRunner* Bag=nullptr,int Match=INDEX_NONE,bool Practice=false);
    int NextLead(const FFogLedger& L,const FFogRound& S,const FFogRunner& W,const FVector& Here);
    FString SiteCodes(int K,int Map);
    FString Supply(int K,int Map);
    FString Uses(int K);
    // Optional overflow stacks never carry the guaranteed clinical, fitting,
    // dispatch or express manifests. Two maps share the same shipping IDs.
    inline constexpr int Overflow[]={13,15,18,22,23,26,30,31,33,34};
    inline bool Rotating(int Id)
    {
        for(int Stop:Overflow)if(Stop==Id)return true;
        return false;
    }
    int Specialty(int CacheId);
    // Preview works on a copy; the same transaction is recalculated after confirmation.
    bool Preview(const UFogVoyage& V,const FJob& Job,FFogLedger& Next,FString& Reason);
}
