#pragma once
#include "FogRecord.h"

// The opening jobs are also used by RivalContract. Relief teams instead
// equip for the current delivery. Never advance the world's random stream.
namespace FogRivalKit
{
    enum class Duty { Supply, Courier, Survey, Collector };
    inline Duty Job(int Id)
    {
        if(Id==3||Id==6)return Duty::Courier;
        if(Id==2||Id==8)return Duty::Survey;
        if(Id==4||Id==7)return Duty::Collector;
        return Duty::Supply;
    }
    // Evaluate separately saleable items, including parts the player could
    // remove. Armor, sidearm, starting supplies and the visitor are untouched.
    inline int Value(const FFogEquipment& Gear)
    {
        using namespace FogStore;
        const auto& Spec=Gear.Details[Primary];
        int Sum=Resale(Gear.GunAt(Primary));
        if(Spec.Sight)Sum+=Resale(LensKind(Spec.Sight));
        for(int N=0;N<Mounts;++N)if(Spec.Part(N))Sum+=Resale(Fitting(N,Spec.Part(N)));
        for(int K:Gear.Pouches)Sum+=Resale(K);
        return Sum;
    }
    inline void Refit(FFogEquipment& Gear,int Id,int Wave,int Map,int Level,int Seed)
    {
        using namespace FogStore;
        const bool Interior=Map==Fog::Lab||Map==Fog::Hall;
        FRandomStream Draw{int32(uint32(Seed)^uint32(Id)*0x9e3779b9u^uint32(Map)*0x85ebca6bu^uint32(Wave)*113u)};
        const Duty Role=Wave?Duty((Id+Map+Wave)%4):Job(Id);
        const bool Recon=Role==Duty::Survey,Guard=Role==Duty::Collector,Runner=Role==Duty::Courier;
        const int Budget=Value(Gear);
        const int RifleRank=Guard?3:Recon?2:(!Runner&&Level&&Interior?2:1);
        FFogSpec Spec;
        const int Compact=Supply(0,WideSize,false,WideSize);
        // Guarantee two compatible magazines first. Movement through tight
        // passages favors a shorter spare, marksmen reserve room for a lens.
        int Cash=Budget-Resale(Kind(Primary,RifleRank))-2*Resale(Compact);
        if(Cash<0)return;
        auto Take=[&](int Cost)
        {
            if(Cost>Cash)return false;
            Cash-=Cost;return true;
        };
        if((Recon||(!Runner&&Level>0&&!Interior))&&Take(Resale(LensKind(1))))Spec.Sight=1;
        const int Group=Runner?0:Guard?1:Interior?2:3;
        const int Style=Draw.RandRange(1,2);
        if((!Recon||Level>0)&&Take(Resale(Fitting(Group,Style))))Spec.SetPart(Group,Style);
        int Aid=Runner?CareRation:Recon?CareGauze:Guard?CareSeal:Interior?CareFlush:CareBrace;
        if(Wave||Id>4)Aid=Runner?CareGauze:Recon?CareRation:Guard?CareBrace:CareSeal;
        if(!Take(Resale(Aid)))Aid=INDEX_NONE;
        TArray<int32> Mags={Compact,Compact};
        const int Improved=Rifle(2);
        if(Level>0&&(!Runner||Wave)&&Take(Resale(Improved)-Resale(Compact)))Mags[0]=Improved;
        else if(Take(Resale(RifleFull)-Resale(Compact)))Mags[0]=RifleFull;
        if((Aid==INDEX_NONE||Gear.Rank[Rig]>1)&&Take(Resale(Compact)))Mags.Add(Compact);
        for(int N=1;N<Mags.Num();++N)
            if(Take(Resale(RifleFull)-Resale(Compact)))Mags[N]=RifleFull;
        Gear.Rank[Primary]=RifleRank;
        Gear.Details[Primary]=Spec;
        Gear.Pouches=MoveTemp(Mags);
        // Quick supplies belong in the rig. A bag spare is counted as
        // recovered loot and would let the AI leave before the first search.
        if(Aid!=INDEX_NONE&&!Gear.PutPocket(Aid)&&Resale(CareGauze)<=Resale(Aid))Gear.PutPocket(CareGauze);
    }
}
