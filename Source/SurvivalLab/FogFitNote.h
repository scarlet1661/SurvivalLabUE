#pragma once

#include "FogStorage.h"

struct FFogLedger;
struct FFogRunner;

namespace FogFitNote
{
    inline FString Reject(const FString& Slot,const FString& Cause)
    {
        return Slot+TEXT(" · ")+Cause+TEXT("，配装未变");
    }

    inline FString Target(int32 Slot,int32 Socket,const FFogEquipment& Fit)
    {
        using namespace FogStore;
        if(Slot==Vest)return Socket==1?TEXT("后背插板"):Socket==0?TEXT("前胸插板"):TEXT("防弹衣");
        if(Slot!=Primary&&Slot!=OtherPrimary)return TEXT("装备槽");
        const TCHAR* Part=Socket==FFogGunTarget::Glass?TEXT("瞄具槽"):
            Socket>=0&&Socket<Mounts?SocketLabel(Socket):TEXT("配件槽");
        return FString::Printf(TEXT("主武器 %02d %s"),Slot==Fit.PrimaryAt(0)?1:2,Part);
    }

    inline FString Weight(float Excess)
    {
        return FString::Printf(TEXT("超重 %.1f kg，先减重"),FMath::Max(1,FMath::CeilToInt(10.f*Excess-.001f))*.1f);
    }

    inline FString Space(const FFogGrid& Grid,const FFogTile& Item)
    {
        const int32 Missing=FogStore::Area(Item.Kind)+Grid.Used()-Grid.Capacity;
        if(Missing>0)return FString::Printf(TEXT("缺 %d 格"),Missing);
        if(Item.Cell!=INDEX_NONE)
            return FFogGrid(Grid.Width,Grid.Capacity).Fits(Item)?TEXT("位置已占用，请换位置"):TEXT("放置越界，请换位置");
        const auto Size=FogStore::Shape(Item.Kind,Item.bTurned);
        return FString::Printf(TEXT("缺 %d×%d 连续空格"),Size.X,Size.Y);
    }

    inline FString NoRoom(const FFogGrid& Grid,int32 Kind)
    {
        const bool Short=FogStore::Area(Kind)>Grid.Capacity-Grid.Used();
        return TEXT("背包")+Space(Grid,{Kind,INDEX_NONE})+
            (Short?TEXT("，先腾出空间。物品在原处"):TEXT("，整理后再取。物品在原处"));
    }

    FString LockerSpace(const FFogLedger& Candidate);
    FString PackProblem(const FFogEquipment& Fit,const FFogLedger& Ledger);
    FString FieldSpace(const FFogRunner& W,int32 Capacity);
}
