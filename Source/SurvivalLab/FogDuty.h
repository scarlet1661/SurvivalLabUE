#pragma once
#include "CoreMinimal.h"
#include "FogDuty.generated.h"

namespace FogDuty
{
    enum EWay:uint8 { Aboard, Declared, Buried };
    enum EScreen:uint8 { Closed, Duty, Match, Plans, CheckPlan };
    enum EAction:uint8 { Meet, Compare, Choose, IssuePass };
    inline constexpr int Access=2;
    struct FSlip
    {
        int32 Post,Number,Minute;
        FString Caption()const;
        bool Matches(const FSlip& B)const{return Post==B.Post&&Number==B.Number&&Minute==B.Minute;}
    };
    const TCHAR* Greeting(uint8 Arrival);
}

// A personal log and the officer's permissions are different from the relief inventory.
// Keep the last verified return, not the wall clock, as the limit on repeat requests.
USTRUCT()
struct FFogDuty
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid Member;
    UPROPERTY(SaveGame) uint8 Arrival=0;
    UPROPERTY(SaveGame) uint8 Way=0;
    UPROPERTY(SaveGame) int32 Checked=0;
    UPROPERTY(SaveGame) int32 LastReturn=-1;
    UPROPERTY(SaveGame) int32 LostAt=-1;
    UPROPERTY(SaveGame) bool bWarrant=false;
    bool Met()const{return Member.IsValid();}
    bool Valid(int32 Returns)const;
    bool Empty()const;
    FString Digest()const;
    int32 Trust()const{return FMath::Clamp(Checked-FMath::Max(0,LostAt),0,3);}
    bool CanCheck(int32 Returns)const{return Met()&&Returns>LastReturn;}
    bool Cleared()const{return Met()&&Trust()>=FogDuty::Access;}
    bool CanShip()const{return Way==FogDuty::Declared&&Cleared();}
    bool ExtraKit()const{return Cleared()&&Way!=FogDuty::Buried;}
    bool CanChoose()const{return Met()&&Checked>0&&bWarrant&&Way==FogDuty::Aboard;}
    // Investigation can take longer. Once complete, none of the four commissions are excluded.
    static int AvailableEndings(bool InvestigationComplete){return InvestigationComplete?4:0;}
    FogDuty::FSlip Original()const;
    FogDuty::FSlip Copy(int Row)const;
    bool Decide(uint8 Choice);
};

struct FFogDutyPage
{
    uint8 Screen=FogDuty::Closed;
    int32 Row=-1,Revision=-1;
};
