#pragma once
#include "FogStorage.h"

namespace FogAmmo
{
    // Count independent stacks and only the exposed round of each magazine.
    struct FCount
    {
        int32 Magazines=0,Loose=0;
        FString Text()const
        {
            return FString::Printf(TEXT("下一发匹配 %d 匣   散装 %d 发"),Magazines,Loose);
        }
    };
    struct FStock
    {
        FogStore::ECalibre Filter=FogStore::ECalibre::Light;
        FCount ByType[FogStore::Families]{};
        int32 Empty=0;
        void Add(int32 K)
        {
            using namespace FogStore;
            if(Calibre(K)!=Filter)return;
            if(IsBox(K))ByType[Family(K)].Loose+=Rounds(K);
            else if(IsMag(K))
            {
                if(Rounds(K))++ByType[Family(K)].Magazines;
                else ++Empty;
            }
        }
    };

    inline FString Magazine(int32 Shell)
    {
        using namespace FogStore;
        if(!IsMag(Shell))return TEXT("未装弹匣");
        const FString Detail=FogStore::Label(Shell);
        if(!Rounds(Shell))return Detail;
        return Detail+TEXT(" · 下一发 ")+Series(Family(Shell)).Name;
    }
}
