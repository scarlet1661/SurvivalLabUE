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
    inline bool GloveSurface(USkeletalMeshComponent* Body,bool Left,TArray<FVector3f>& Skin,TArray<int8>& Parts,bool ClassifyBody=false)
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
                if(ClassifyBody)
                {
                    if(Name.StartsWith(TEXT("Thigh_"))||Name.StartsWith(TEXT("Patella_"))||Name.StartsWith(TEXT("Shin_")))Digit=-2;
                    if(Name==TEXT("Pelvis")||Name==TEXT("Spine")||Name==TEXT("Chest"))Digit=-3;
                }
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

    // Use the deformed glove, not just the wrist. Reject real surface
    // crossings in either direction during the whole shoulder transfer.
    inline bool GloveSeparation(USkeletalMeshComponent* Body,FString& Why,double* ForwardEdge=nullptr)
    {
        TArray<FVector3f> Points;
        TArray<int8> Parts;
        if(!GloveSurface(Body,true,Points,Parts,true)){Why=TEXT("missing hand geometry");return false;}
        FBox Bounds[2]={FBox(ForceInit),FBox(ForceInit)};
        int32 LegCount=0,TrunkCount=0;
        for(int32 I=0;I<Parts.Num();++I)
        {
            if(Parts[I]==-2)++LegCount;
            if(Parts[I]==-3)++TrunkCount;
            if(Parts[I]<0)continue;
            Bounds[Parts[I]/6]+=FVector(Points[I]);
            if(ForwardEdge)*ForwardEdge=FMath::Max(*ForwardEdge,Body->GetComponentTransform().TransformPosition(FVector(Points[I])).X);
        }
        if(!LegCount||!TrunkCount||!Bounds[0].IsValid||!Bounds[1].IsValid){Why=TEXT("missing clothing or glove labels");return false;}
        const auto& Lod=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto& Index=Lod.MultiSizeIndexContainer;
        TArray<uint32> Tri;
        Index.GetIndexBuffer(Tri);
        if(Tri.IsEmpty()||Tri.Num()%3){Why=TEXT("invalid body topology");return false;}
        struct FFace { FVector V[3]; FBox Box; int8 Part; };
        TArray<FFace> Near;
        for(int32 I=0;I<Tri.Num();I+=3)
        {
            const auto Part=Parts[Tri[I]];
            if(Part> -2||Parts[Tri[I+1]]> -2||Parts[Tri[I+2]]> -2)continue;
            FFace Face{{FVector(Points[Tri[I]]),FVector(Points[Tri[I+1]]),FVector(Points[Tri[I+2]])},FBox(ForceInit),Part};
            for(auto& V:Face.V)Face.Box+=V;
            if(Face.Box.Intersect(Bounds[0])||Face.Box.Intersect(Bounds[1]))Near.Add(Face);
        }
        if(Near.IsEmpty())return true;
        for(int32 I=0;I<Tri.Num();I+=3)
        {
            const int8 Digit=Parts[Tri[I]];
            if(Digit<0||Parts[Tri[I+1]]<0||Parts[Tri[I+2]]<0)continue;
            const FVector V[]={FVector(Points[Tri[I]]),FVector(Points[Tri[I+1]]),FVector(Points[Tri[I+2]])};
            const FBox Box=FBox(ForceInit)+V[0]+V[1]+V[2];
            for(const auto& Face:Near)if(Face.Box.Intersect(Box))
            {
                FVector Point,Normal;
                for(int J=0;J<3;++J)
                {
                    if(FMath::SegmentTriangleIntersection(V[J],V[(J+1)%3],Face.V[0],Face.V[1],Face.V[2],Point,Normal)||
                       FMath::SegmentTriangleIntersection(Face.V[J],Face.V[(J+1)%3],V[0],V[1],V[2],Point,Normal))
                    {
                        Why=FString::Printf(TEXT("glove %d intersects %s at %s"),int(Digit),Face.Part==-2?TEXT("leg"):TEXT("torso"),*Point.ToCompactString());
                        return false;
                    }
                }
            }
        }
        return true;
    }
}
#endif
