#include "FogRecord.h"

// Field care for rivals. A runner reads its own injuries and its own supplies
// here and nothing else. Every dose still goes through BeginCare / FinishCare,
// with the same duration, interruption and physical item as the player's.
FFogRunner::FCareChoice FFogRunner::ChooseCare(float Threshold,float Quiet,float Guard)const
{
    using namespace FogStore;
    FCareChoice Pick;
    if(Quiet<=Guard)return Pick;
    float Worst=0.f;
    const auto Offer=[&](int32 Site,float Weight,bool bUrgent,std::initializer_list<int32> Supplies)
    {
        if(Weight<=Worst)return;
        for(int32 K:Supplies)
        {
            if(!CanUseCare(K,Site))continue;
            Worst=Weight;Pick.Site=Site;Pick.Item=K;Pick.bUrgent=bUrgent;
            return;
        }
    };
    // A heavy bleed outruns any health threshold. The general kit is kept for
    // these whenever a dedicated dressing can do the job.
    bool bHeavy=false;
    for(int32 I=0;I<FFogBodyState::Count;++I)
    {
        const auto& A=Condition.Injuries[I];
        if(!A.Major)continue;
        bHeavy=true;
        Offer(I,A.Bleed,true,{CareSeal,Patch});
    }
    if(Pick.Item!=INDEX_NONE)return Pick;
    // Light bleeding waits for the difficulty's own recovery threshold.
    if(Link<=Threshold)
        for(int32 I=0;I<FFogBodyState::Count;++I)
            if(Condition.Injuries[I].Small)Offer(I,Condition.Injuries[I].Bleed,false,{CareGauze,Patch});
    if(Pick.Item!=INDEX_NONE||bHeavy||Quiet<=Guard+2.f)return Pick;
    // Arms first at equal severity. Both are needed to change a magazine.
    for(int32 I=FFogBodyState::ArmL;I<FFogBodyState::Count;++I)
        if(Condition.Injuries[I].Breaks)
            Offer(I,Condition.Injuries[I].Breaks+(I<=FFogBodyState::ArmR?.5f:0.f),false,{CareBrace});
    return Pick;
}

// Missing field supplies are chosen from the runner's own symptoms. The
// unopened lists of other caches never participate in route selection.
int32 FFogRunner::NeededAid()const
{
    using namespace FogStore;
    const bool Universal=AvailableCare(Patch)>0;
    bool Light=false,Fracture=false;
    for(int32 Site=0;Site<FFogBodyState::Count;++Site)
    {
        const auto& A=Condition.Injuries[Site];
        int32 Wound=INDEX_NONE;
        if(!Universal&&A.Major&&!AvailableCare(CareSeal)&&Condition.Treatment(CareSeal,Site,Wound)>=0)return CareSeal;
        if(!Universal&&A.Small&&!AvailableCare(CareGauze)&&Condition.Treatment(CareGauze,Site,Wound)>=0)Light=true;
        if(A.Breaks&&!AvailableCare(CareBrace)&&Condition.Treatment(CareBrace,Site,Wound)>=0)Fracture=true;
    }
    return Light?CareGauze:Fracture?CareBrace:INDEX_NONE;
}
