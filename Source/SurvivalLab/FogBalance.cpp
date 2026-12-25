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
            {TEXT("海鸟护木"),TEXT("舵轮前握护木")},{TEXT("雾行消焰器"),TEXT("留声消焰器")}};
        static_assert(UE_ARRAY_COUNT(List)==Mounts);
        return Fitting(Group,Option)>=0?List[Group][Option-1]:TEXT("原装");
    }
    // The game and the comparison view use the same changes.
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
            {TEXT("射速 +8     举起 −6"),TEXT("控制 +9   举起 +6   射速 −4")},
            {TEXT("轻装    /    举起 +7"),TEXT("回收标记    /    控制 +4")}};
        return Fitting(Group,Option)>=0?Strings[Group][Option-1]:TEXT("保留原件");
    }
    FBalance Balance(int32 Rank,const FFogSpec& Spec)
    {
        // Rifle handling profiles deliberately overlap rather than forming an upgrade ladder.
        static constexpr FBalance Types[]={{78,78,81,60},{0,0,0,0},{114,89,113,100},{100,112,100,108},{85,94,90,125},
            {121,92,119,95},{79,87,82,138}};
        FBalance Scores=Types[FMath::Clamp(Rank+1,0,6)];
        if(Rank>0)for(int I=0;I<Mounts;++I)
        {
            const int N=Spec.Part(I);
            if(Fitting(I,N)<0)continue;
            const auto& Delta=Bonus[I][N-1];
            Scores.Pace+=Delta.Pace;Scores.Control+=Delta.Control;Scores.Focus+=Delta.Focus;
            Scores.Merit+=Delta.Merit;
        }
        if(!Rank)return Scores;
        // Fictional game values. Velocity is in m/s. MOA is the full
        // angular diameter of a supported group, not a cone half angle.
        struct FHandling { int Lift,Up,Side,Hold;float Group;int Speed; };
        static constexpr FHandling Guns[]={
            {39,101,74,32,6.4f,525},{78,76,47,63,2.55f,805},
            {64,61,32,78,1.90f,845},{46,93,43,72,1.25f,910},
            {85,66,42,66,2.3f,805},{43,99,44,78,1.53f,890}};
        const auto& Base=Guns[FMath::Clamp(Rank,0,5)];
        const auto& Reference=Types[FMath::Clamp(Rank+1,0,6)];
        const int Handling=Scores.Focus-Reference.Focus;
        const int Damping=Scores.Control-Reference.Control;
        const bool Firm=Spec.Butt==2,Brace=Spec.Guard==2;
        const int Lens=Spec.Sight==2?6:Spec.Sight==1?2:0;
        Scores.Ergonomics=FMath::Clamp(Base.Lift+Handling-Lens,12,100);
        Scores.Vertical=FMath::Clamp(Base.Up-Damping-int(Firm)*4,24,132);
        Scores.Horizontal=FMath::Clamp(Base.Side-FMath::RoundToInt(Damping*.53f)-int(Spec.Grip==1)*4,12,110);
        Scores.Stability=FMath::Clamp(Base.Hold+Damping/2+int(Brace)*7+int(Firm)*6-int(Spec.Guard==1)*4,15,98);
        Scores.MOA=Base.Group*(Brace?.94f:1.f);
        Scores.Velocity=Base.Speed;
        return Scores;
    }
    FString Readout(int32 Rank,const FFogSpec& Spec)
    {
        const auto Stats=Balance(Rank,Spec);
        return FString::Printf(TEXT("射速 %d    控制 %d    举起 %d    威力 %d"),Stats.Pace,Stats.Control,Stats.Focus,Stats.Power);
    }
    FString GearLabel(int32 Slot,int32 Rank)
    {
        if(Slot==SideSlot&&Rank>0)return TEXT("单发");
        if(FamilySlot(Slot)!=Primary||Rank<=0)return Grade(Rank);
        if(Rank==4||Rank==5)return Rank==4?TEXT("5.56 轻型"):TEXT("7.62 重型");
        return Rank==1?TEXT("轻捷型"):Rank==2?TEXT("全能型"):TEXT("重型");
    }
}
