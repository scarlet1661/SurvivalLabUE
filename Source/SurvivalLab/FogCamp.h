#pragma once
#include "CoreMinimal.h"
#include "FogStorage.h"
#include "FogCamp.generated.h"

struct FFogLedger;

namespace FogCamp
{
    enum Module : uint8 { Lookout=1, Rack=2, Tools=4, Mast=8 };
    enum class Order : uint8 { Pitch, Secure, Expand, Work, Relay, Gauze, Shells, Redeem, Service, Store, Take, Fly, Sign, Recall, Settle };
    // Spend materials and store the result under a single ledger revision.
    struct FOffer
    {
        const TCHAR* Title;
        int Fee;
        uint8 Add;
        const TCHAR* Benefit;
        int Input=INDEX_NONE;
        int Output=INDEX_NONE;
        int Yield=1;
    };
    const FOffer& Offer(Order Action);
    FString Price(Order Action);
    constexpr int Columns=5, PowerMax=8, Rate=35;
    constexpr int64 Interval=900;
    bool Prepare(FFogLedger& Draft,FGuid Owner,int Lot,Order Action,int Row,int64 Now,FString& Problem);
}

// A waybill keeps each physical item out of both stores until signed or returned.
// Member and route are verified against the same personal duty record on load.
USTRUCT()
struct FFogTransfer
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid Member;
    UPROPERTY(SaveGame) int32 Fund=0;
    UPROPERTY(SaveGame) int32 Delivered=0;
    UPROPERTY(SaveGame) int64 Due=0;
    UPROPERTY(SaveGame) TArray<FFogTile> Freight;
    // Original ship placements only. Freight owns the single copy of each item.
    UPROPERTY(SaveGame) TArray<FIntPoint> ReturnCells;

    bool Issued()const{return Member.IsValid();}
    bool Flying()const{return !Freight.IsEmpty();}
    bool Valid(const FFogLedger& L)const;
    FString Digest()const;
    static bool Issue(FFogLedger& L,FString& Why);
    static TArray<int32> Manifest(const FFogLedger& L);
    static bool Act(FFogLedger& L,FogCamp::Order Job,int64 Now,FString& Why);
};

// The title remains in the shared land register. Only this owner's ledger stores
// the improvements and their contents. No item is mirrored on a ship shelf.
USTRUCT()
struct FFogCamp
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid Member;
    UPROPERTY(SaveGame) int32 Lot=INDEX_NONE;
    UPROPERTY(SaveGame) uint8 Built=0;
    UPROPERTY(SaveGame) TArray<FFogTile> Cargo;
    UPROPERTY(SaveGame) int64 LastRelay=0;
    UPROPERTY(SaveGame) int32 Pending=0;
    UPROPERTY(SaveGame) int32 Power=0;

    bool Pitched()const{return Member.IsValid();}
    bool Home(FGuid Who,int At)const{return Pitched()&&Member==Who&&Lot==At;}
    bool Has(FogCamp::Module M)const{return (Built&M)!=0;}
    int Capacity()const{return Has(FogCamp::Rack)?30:15;}
    int Buffer()const{return Has(FogCamp::Lookout)?6:3;}
    bool Valid()const;
    FString Digest()const;
    void Receive(int64 Now);
    bool Stow(int Kind,const FFogSpec& State);
};
