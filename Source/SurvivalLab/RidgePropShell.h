#pragma once

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"

namespace RidgeTest
{
    // Project through all three pairs of faces. The shortest inset from
    // the outer shell measures buried cloth instead of mere touching.
    // The open web of a stock has no side faces across its cut-outs.
    struct FPropShell
    {
        struct FFacet
        {
            FVector A,U,V;
            FBox Box;
        };
        TArray<FFacet> Faces;
        FBox Bounds{ForceInit};
        FPropShell()=default;
        explicit FPropShell(UStaticMeshComponent* Prop,FName Filter=NAME_None,FVector Scale=FVector::OneVector)
        {
            const UStaticMesh* Shape=Prop->GetStaticMesh();
            const auto* Geometry=Shape?Shape->GetRenderData():nullptr;
            if(!Geometry||Geometry->LODResources.IsEmpty())return;
            const auto& Lod=Geometry->LODResources[0];
            const int Slot=Filter.IsNone()?INDEX_NONE:Prop->GetMaterialIndex(Filter);
            if((!Filter.IsNone()&&Slot==INDEX_NONE)||!Lod.VertexBuffers.PositionVertexBuffer.GetAllowCPUAccess())return;
            auto Vertex=[&](int Index)
            {
                return Scale*FVector(Lod.VertexBuffers.PositionVertexBuffer.VertexPosition(Lod.IndexBuffer.GetIndex(Index)));
            };
            for(const auto& Section:Lod.Sections)
            {
                if(Slot!=INDEX_NONE&&Section.MaterialIndex!=Slot)continue;
                for(uint32 I=0;I<Section.NumTriangles;++I)
                {
                    const int First=Section.FirstIndex+I*3;
                    const FVector A=Vertex(First),B=Vertex(First+1),C=Vertex(First+2);
                    const FBox Box=FBox(ForceInit)+A+B+C;
                    if(FVector::CrossProduct(B-A,C-A).SizeSquared()<=1.e-12)continue;
                    Faces.Add(FFacet{A,B-A,C-A,Box});
                    Bounds+=Box;
                }
            }
        }
        static double Nearest(TConstArrayView<FFacet> Surface,const FVector& Point,double Best)
        {
            for(const auto& F:Surface)
            {
                if(F.Box.ComputeSquaredDistanceToPoint(Point)>=Best*Best)continue;
                const auto Near=FMath::ClosestPointOnTriangleToPoint(Point,F.A,F.A+F.U,F.A+F.V);
                // A bounding box can overlap the search radius while its triangle misses.
                Best=FMath::Min(Best,FVector::Distance(Point,Near));
            }
            return Best;
        }
        double Inset(const FVector& V)const
        {
            if(!Bounds.IsInside(V))return 0.;
            double D=100.;
            for(int Axis:{1,0,2})
            {
                const int I=(Axis+1)%3,J=(Axis+2)%3;
                double Lo=100.,Hi=-100.;
                for(const auto& F:Faces)
                {
                    if(V[I]<F.Box.Min[I]||V[I]>F.Box.Max[I]||V[J]<F.Box.Min[J]||V[J]>F.Box.Max[J])continue;
                    const double Det=F.U[I]*F.V[J]-F.U[J]*F.V[I];
                    if(FMath::Abs(Det)<1.e-8)continue;
                    const FVector R=V-F.A;
                    const double S=(R[I]*F.V[J]-R[J]*F.V[I])/Det;
                    const double T=(F.U[I]*R[J]-F.U[J]*R[I])/Det;
                    if(S<0.||T<0.||S+T>1.)continue;
                    const double At=S*F.U[Axis]+T*F.V[Axis]-R[Axis];
                    Lo=FMath::Min(Lo,At);
                    Hi=FMath::Max(Hi,At);
                }
                D=FMath::Min(D,FMath::Min(-Lo,Hi));
                if(D<=0.)return 0.;
            }
            return D;
        }
    };
}
#endif
