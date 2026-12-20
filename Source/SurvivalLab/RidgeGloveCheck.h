#pragma once

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "RidgeArticulation.h"

namespace RidgeTest
{
    // Label the actual displaced vertices, including the finger poses and
    // glove morphs. Dominant bone, 0..5 on the selected hand, 6..11 opposite.
    inline bool GloveSurface(USkeletalMeshComponent* Body,bool Left,TArray<FVector3f>& Skin,TArray<int8>& Parts)
    {
        if(!Body||!RidgeArticulation::ReadSurface(Body,Skin))return false;
        const auto& Data=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto* Weights=Body->GetSkinWeightBuffer(0);
        if(!Weights||!Weights->GetNeedsCPUAccess())return false;
        const TCHAR* Prefixes[]={TEXT("Hand_"),TEXT("Thumb_"),TEXT("Index_"),TEXT("Middle_"),TEXT("Ring_"),TEXT("Little_")};
        Parts.Init(-1,Skin.Num());
        for(const auto& Section:Data.RenderSections)
        {
            TArray<int8> Digits;
            for(const auto Bone:Section.BoneMap)
            {
                const auto Name=Body->GetBoneName(Bone).ToString();
                int Digit=INDEX_NONE;
                if(Name.EndsWith(TEXT("_L"))||Name.EndsWith(TEXT("_R")))
                    for(int D=0;D<6;++D)if(Name.StartsWith(Prefixes[D]))
                    {
                        Digit=D+(Name.EndsWith(TEXT("_L"))==Left?0:6);
                        break;
                    }
                Digits.Add(int8(Digit));
            }
            for(uint32 N=0;N<Section.NumVertices;++N)
            {
                const uint32 J=Section.BaseVertexIndex+N;
                if(!Parts.IsValidIndex(J))return false;
                int Largest=0;
                for(uint32 K=0;K<Weights->GetMaxBoneInfluences();++K)
                {
                    const int Amount=Weights->GetBoneWeight(J,K);
                    if(Amount<=Largest)continue;
                    Largest=Amount;
                    const int Index=Weights->GetBoneIndex(J,K);
                    if(!Digits.IsValidIndex(Index))return false;
                    Parts[J]=Digits[Index];
                }
            }
        }
        return true;
    }
}
#endif
