#include "FogStorage.h"
#include "ClinicRules.h"

namespace FogStore
{
    // Keep the first nine catalogue IDs stable. Water and the compact kit now
    // live in the same stock ledger, without changing their old field IDs.
    namespace
    {
        FProduct Products[]={
            {TEXT("折叠夹板"),TEXT("固定"),TEXT("固定一处骨损。严重骨折需分两次处理。"),Clinic::Splint,96},
            {TEXT("独立敷带"),TEXT("包扎"),TEXT("包扎一处轻出血。对重出血无效。"),Clinic::Bandage,97},
            {TEXT("加压绷带"),TEXT("加压"),TEXT("控制一处重出血。伤口仍有肿胀风险。"),Clinic::ClampWrap,98},
            {TEXT("缓释止痛片"),TEXT("服用"),TEXT("抑制疼痛 120 秒。不能止血或消除骨折。"),Clinic::Relief,99},
            {TEXT("压缩口粮"),TEXT("进食"),TEXT("饱腹 +45。身体恢复时持续消耗食物和水。"),Clinic::Food,100},
            {TEXT("水手烟盒"),TEXT("使用"),TEXT("恐惧 −35。镇定回满，60 秒内恐惧消退加快。"),Clinic::Tobacco,101},
            {TEXT("船装烈饮"),TEXT("饮用"),TEXT("恐惧 −50。120 秒内压低痛感，意识和控枪能力下降。"),Clinic::Drink,102},
            {TEXT("抗菌药板"),TEXT("服用"),TEXT("消除一处已有的肿胀，无法阻止失血。"),Clinic::Cleanse,103},
            {TEXT("应急强化剂"),TEXT("使用"),TEXT("加快自然恢复 300 秒。无法解除危重，不能叠加。"),Clinic::Booster,104},
            {TEXT("净水壶"),TEXT("饮水"),TEXT("水分 +45。缺水时自然恢复会停滞。"),Clinic::Water,106},
            {TEXT("随身急救包"),TEXT("急救"),TEXT("按伤势处理一处出血，优先重伤。不能补血、修复骨折或失能。"),INDEX_NONE,107},
            {TEXT("外用清洁液"),TEXT("清理"),TEXT("保护一处重伤并清除肿胀。已止血也能用，不能止血。"),Clinic::Splash,105}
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
