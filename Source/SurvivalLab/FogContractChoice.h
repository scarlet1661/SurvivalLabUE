#pragma once
#include "FogCareer.h"

namespace Fog
{
    // A sponsor stays signed between raids. Its current chapter follows the paid ledger.
    struct FContractPick
    {
        int32 Guild;
        int32 Done;
        bool Current;
        bool Replacing;

        FContractPick(const UFogVoyage& V,int32 Row)
            : Guild(Row>=0&&Row<Guilds?Row:INDEX_NONE),Done(Guild<0?0:V.Ledger.Completed[Guild]),
              Current(V.Contract==Guild),Replacing(!Current&&V.Contract>=0) {}

        const FContract& Job()const{return ContractInfo(Guild,Done);}
        FString Action()const
        {
            if(Current)return TEXT("Enter  返回整备");
            if(Guild<0)return TEXT("Enter  改为自由行动");
            return FString(Replacing?TEXT("Enter  改接 · "):TEXT("Enter  接取 · "))+Job().Name;
        }
    };
}
