#include "FogStorage.h"
#include "ClinicRules.h"

namespace FogStore
{
    // Keep the first nine catalogue IDs stable. Water and the compact kit now
    // live in the same stock ledger, without changing their old field IDs.
    namespace
    {
        FProduct Products[]={
            {TEXT("折叠夹板"),TEXT("固定"),TEXT("骨损减 1 级，断裂需两次"),Clinic::Splint,96},
            {TEXT("独立敷带"),TEXT("包扎"),TEXT("止住 1 处轻出血，重出血无效"),Clinic::Bandage,97},
            {TEXT("加压绷带"),TEXT("加压"),TEXT("止住 1 处重出血，仍可能肿胀"),Clinic::ClampWrap,98},
            {TEXT("缓释止痛片"),TEXT("服用"),TEXT("镇痛 120 秒，不止血、不接骨"),Clinic::Relief,99},
            {TEXT("压缩口粮"),TEXT("进食"),TEXT("饱腹 +45"),Clinic::Food,100},
            {TEXT("水手烟盒"),TEXT("使用"),TEXT("恐惧 −35，镇定回满，60 秒内恐惧消退加快"),Clinic::Tobacco,101},
            {TEXT("船装烈饮"),TEXT("饮用"),TEXT("恐惧 −50，镇痛 120 秒，意识与控枪下降"),Clinic::Drink,102},
            {TEXT("抗菌药板"),TEXT("服用"),TEXT("消退 1 处肿胀，不止血"),Clinic::Cleanse,103},
            {TEXT("应急强化剂"),TEXT("使用"),TEXT("恢复加快 300 秒，不解危重，不叠加"),Clinic::Booster,104},
            {TEXT("净水壶"),TEXT("饮水"),TEXT("水分 +45，缺水时自然恢复暂停"),Clinic::Water,106},
            {TEXT("随身急救包"),TEXT("急救"),TEXT("止血 1 处，重伤优先，不补血、不接骨"),INDEX_NONE,107},
            {TEXT("外用清洁液"),TEXT("清理"),TEXT("清理 1 处重伤，防肿消肿，不止血"),Clinic::Splash,105}
        };
        static_assert(UE_ARRAY_COUNT(Products)==EndCare-FirstCare);
    }

    bool ConfigureRemedies(const FClinicTuning& Rules)
    {
        check(IsInGameThread());
        for(auto& P:Products)
        {
            if(P.Use==INDEX_NONE)
            {
                P.Weight=.18f;P.Cost=395;P.Time=4.8f;P.Size={1,1};
                continue;
            }
            if(!Rules.Remedies.IsValidIndex(P.Use))return false;
            const auto& Dose=Rules.Remedies[P.Use];
            if(Dose.CellsX*Dose.CellsY>2)return false;
            P.Weight=Dose.Grams*.001f;
            P.Cost=Dose.Cost;
            P.Time=Dose.Duration;
            P.Size={Dose.CellsX,Dose.CellsY};
        }
        return true;
    }
    const FProduct& Product(int32 K)
    {
        check(IsCare(K));
        const auto& P=Products[K-FirstCare];
        check(P.Cost>=0&&P.Time>0.f&&P.Weight>0.f);
        return P;
    }
}
