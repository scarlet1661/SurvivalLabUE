#include "FogStorage.h"

namespace FogStore
{
    const TCHAR* SocketLabel(int32 Group)
    {
        static constexpr const TCHAR* Names[]={TEXT("后托"),TEXT("握把"),TEXT("护木"),TEXT("前端")};
        return Group>=0&&Group<Mounts?Names[Group]:TEXT("");
    }
    const TCHAR* PieceLabel(int32 Group,int32 Option)
    {
        static constexpr const TCHAR* List[][2]={
            {TEXT("折帆后托"),TEXT("石湾后托")},{TEXT("舷索握把"),TEXT("栈桥握把")},
            {TEXT("海鸟护木"),TEXT("舵轮护木")},{TEXT("雾行消焰器"),TEXT("留声消焰器")}};
        static_assert(UE_ARRAY_COUNT(List)==Mounts);
        return Fitting(Group,Option)>=0?List[Group][Option-1]:TEXT("原装");
    }
    // Only fictional UI score deltas. The game and the comparison view use this table.
    static constexpr FBalance Bonus[Mounts][2]={
        {{0,-4,15,0,0},{0,15,-5,0,0}},
        {{0,7,5,0,0},{9,-6,0,0,0}},
        {{8,0,-6,0,0},{-4,9,6,0,0}},
        {{0,0,7,0,0},{0,4,0,0,1}}
    };
    const TCHAR* PieceEffect(int32 Group,int32 Option)
    {
        static constexpr const TCHAR* Strings[][2]={
            {TEXT("举起 +15     控制 −4"),TEXT("控制 +15     举起 −5")},
            {TEXT("控制 +7     举起 +5"),TEXT("射速 +9     控制 −6")},
            {TEXT("射速 +8     举起 −6"),TEXT("控制 +9     举起 +6")},
            {TEXT("轻装    /    举起 +7"),TEXT("回收标记    /    控制 +4")}};
        return Fitting(Group,Option)>=0?Strings[Group][Option-1]:TEXT("保留原件");
    }
    FBalance Balance(int32 Rank,const FFogSpec& Spec)
    {
        // The three serial families deliberately overlap rather than forming an upgrade ladder.
        static constexpr FBalance Types[]={{78,78,81,60},{0,0,0,0},{114,89,113,100},{100,112,100,108},{85,94,90,125}};
        FBalance Scores=Types[FMath::Clamp(Rank+1,0,4)];
        if(Rank>0)for(int I=0;I<Mounts;++I)
        {
            const int N=Spec.Part(I);
            if(Fitting(I,N)<0)continue;
            const auto& Delta=Bonus[I][N-1];
            Scores.Pace+=Delta.Pace;Scores.Control+=Delta.Control;Scores.Focus+=Delta.Focus;
            Scores.Merit+=Delta.Merit;
        }
        return Scores;
    }
    FString Readout(int32 Rank,const FFogSpec& Spec)
    {
        const auto Stats=Balance(Rank,Spec);
        return FString::Printf(TEXT("射速 %d    控制 %d    举起 %d    威力 %d"),Stats.Pace,Stats.Control,Stats.Focus,Stats.Power);
    }
    FString GearLabel(int32 Slot,int32 Rank)
    {
        if(FamilySlot(Slot)!=Primary||Rank<=0)return Grade(Rank);
        return Rank==1?TEXT("轻捷型"):Rank==2?TEXT("全能型"):TEXT("重型");
    }
}
