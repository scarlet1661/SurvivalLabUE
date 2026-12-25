#pragma once
#include "FogRecord.h"

namespace FogCamp
{
    // The clearing, the contract desk and the final debit use the same recipe.
    inline FString PitchBlock(const FFogLedger& L,FGuid Owner)
    {
        const auto& Cost=Offer(Order::Pitch);
        const bool Own=L.Duty.Way==FogDuty::Buried;
        if(L.Camp.Pitched())return TEXT("营地已建好");
        if(Own&&(!L.Transfer.Issued()||L.Transfer.Fund!=Cost.Fee||L.Transfer.Member!=Owner))
            return TEXT("先到值班角找班长 · T 办理自建");
        if(L.Returns<1)return TEXT("先成功撤离 1 次");
        if(!Own&&L.Credits<Cost.Fee)return FString::Printf(TEXT("余额还差 %d CR"),Cost.Fee-L.Credits);
        if(!L.HasStored(Cost.Input,{}))return TEXT("舰上储物柜缺 1 只纤维线轴");
        return {};
    }
}
