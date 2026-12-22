#pragma once

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "RidgeGloveCheck.h"
#include "StaticMeshResources.h"

// Test the imported cabin, not the block used to keep the capsule in the aisle.
// The sheet, pillow and throw have distinct contact heights. Sample their top
// surfaces every half centimetre once, independently of the animation targets.
namespace RidgeTest
{
    struct FBerthProbe
    {
        static constexpr int W=400,H=146;
        TArray<float> Cover;
        int Web=0,UpperPad=0;
        bool Init(const AActor* Cabin)
        {
            *this=FBerthProbe{};
            Cover.Init(0.f,W*H);
            int Pieces=0;
            for(auto* Part:Cabin->GetComponents())
            {
                const auto* Object=Cast<UStaticMeshComponent>(Part);
                if(!Object||!Object->IsVisible()||!Object->GetStaticMesh())continue;
                const UStaticMesh* Asset=Object->GetStaticMesh();
                if(Asset->GetFName()!=TEXT("SM_Cabin06")&&Asset->GetFName()!=TEXT("SM_LivedIn06"))continue;
                const auto* Data=Asset->GetRenderData();
                if(!Data||Data->LODResources.IsEmpty())return false;
                const auto& Mesh=Data->LODResources[0];
                const auto& Points=Mesh.VertexBuffers.PositionVertexBuffer;
                if(!Points.GetAllowCPUAccess()||!Mesh.IndexBuffer.GetAllowCPUAccess())return false;
                const auto Id=Mesh.IndexBuffer.GetArrayView();
                const auto Frame=Object->GetComponentTransform().GetRelativeTransform(Cabin->GetActorTransform());
                auto At=[&](int I){return Frame.TransformPosition(FVector(Points.VertexPosition(Id[I])));};
                ++Pieces;
                for(int I=0;I+2<Id.Num();I+=3)
                {
                    const FVector A=At(I),B=At(I+1),C=At(I+2);
                    const FVector Mid=(A+B+C)/3.;
                    if(Mid.X< -181||Mid.X>15||Mid.Y< -196||Mid.Y> -115)continue;
                    if(Mid.X> -161&&Mid.X< -2&&Mid.Y> -185&&Mid.Y< -126)
                    {
                        if(Mid.Z>142&&Mid.Z<147)++Web;
                        if(Mid.Z>=147&&Mid.Z<173)++UpperPad;
                    }
                    if(Mid.Z<51||Mid.Z>74)continue;
                    const FVector U=B-A,V=C-A;
                    const double Det=U.X*V.Y-U.Y*V.X;
                    if(FMath::Abs(Det)<1.e-6)continue;
                    const int MinX=FMath::Max(0,FMath::CeilToInt(2*(180+FMath::Min3(A.X,B.X,C.X))));
                    const int MaxX=FMath::Min(W-1,FMath::FloorToInt(2*(180+FMath::Max3(A.X,B.X,C.X))));
                    const int MinY=FMath::Max(0,FMath::CeilToInt(2*(192+FMath::Min3(A.Y,B.Y,C.Y))));
                    const int MaxY=FMath::Min(H-1,FMath::FloorToInt(2*(192+FMath::Max3(A.Y,B.Y,C.Y))));
                    for(int Y=MinY;Y<=MaxY;++Y)for(int X=MinX;X<=MaxX;++X)
                    {
                        const double Dx=.5*X-180-A.X,Dy=.5*Y-192-A.Y;
                        const double P=(Dx*V.Y-Dy*V.X)/Det,Q=(U.X*Dy-U.Y*Dx)/Det;
                        if(P< -1.e-5||Q< -1.e-5||P+Q>1.00001)continue;
                        auto& Z=Cover[X+W*Y];
                        Z=FMath::Max(Z,float(A.Z+U.Z*P+V.Z*Q));
                    }
                }
            }
            UE_LOG(LogTemp,Display,TEXT("BERTH_COVERS pieces=%d web=%d objects=%d sheet=%.2f pillow=%.2f blanket=%.2f"),
                Pieces,Web,UpperPad,Height({-137,-123,0}),Height({-156,-157,0}),Height({-92,-124,0}));
            return Pieces==2&&Web>0&&UpperPad==0&&Height({-156,-157,0})>60.&&Height({-92,-124,0})>54.;
        }
        float Height(const FVector& P)const
        {
            const int X=FMath::RoundToInt(2*(180+P.X)),Y=FMath::RoundToInt(2*(192+P.Y));
            return X>=0&&X<W&&Y>=0&&Y<H?Cover[X+Y*W]:0.f;
        }
        int Frames=0,Down=0,Up=0,Rest=0;
        double Glove=99,BodyGap=99,PadHigh=-99,TipHigh=-99,HeadHigh=-99,HipHigh=-99,HeelHigh=-99;
        bool Inspect(USkeletalMeshComponent* Body,const FVector& Base,float T,float Recline)
        {
            TArray<FVector3f> Skin;
            TArray<int8> Parts;
            if(!GloveSurface(Body,false,Skin,Parts))return false;
            double Palm=99.,Tips=99.,Pillow=99.,Hip=99.,FootL=99.,FootR=99.;
            const auto& Frame=Body->GetComponentTransform();
            for(int I=0;I<Skin.Num();++I)
            {
                const FVector P=Frame.TransformPosition(FVector(Skin[I]))-Base;
                if(P.Z>112.||P.Y> -118.)continue;
                const double Z=Height(P);
                if(Z<50)continue;
                const double D=P.Z-Z;
                if(Parts[I]>=0)Glove=FMath::Min(Glove,D);
                else BodyGap=FMath::Min(BodyGap,D);
                if(Parts[I]==0)Palm=FMath::Min(Palm,D);
                if(Parts[I]>0&&Parts[I]<6)Tips=FMath::Min(Tips,D);
                if(P.X< -146.&&P.Y< -134.&&P.Y> -178.)Pillow=FMath::Min(Pillow,D);
                if(P.X> -107.&&P.X< -92.&&P.Y< -143.)Hip=FMath::Min(Hip,D);
                if(P.X> -20.&&P.Y> -142.)FootR=FMath::Min(FootR,D);
                if(P.X> -20.&&P.Y<= -142.)FootL=FMath::Min(FootL,D);
            }
            ++Frames;
            if(Recline>=.4f&&Recline<=.6f)
            {
                if(T<2.f)++Down;else ++Up;
                PadHigh=FMath::Max(PadHigh,Palm);
                TipHigh=FMath::Max(TipHigh,Tips);
            }
            if(Recline>.995f)
            {
                ++Rest;
                HeadHigh=FMath::Max(HeadHigh,Pillow);
                HipHigh=FMath::Max(HipHigh,Hip);
                HeelHigh=FMath::Max3(HeelHigh,FootL,FootR);
            }
            return true;
        }
        bool Pass()const
        {
            UE_LOG(LogTemp,Display,TEXT("BERTH_CONTACT n=%d down=%d up=%d rest=%d glove=%.2f body=%.2f palm=%.2f tips=%.2f head=%.2f hip=%.2f heel=%.2f"),
                Frames,Down,Up,Rest,Glove,BodyGap,PadHigh,TipHigh,HeadHigh,HipHigh,HeelHigh);
            // Allow half of one height sample for seams and small compression
            // at the padded clothing. Never pass a missed contact phase.
            return Down&&Up&&Rest&&Glove>=-.25&&BodyGap>=-.8&&PadHigh<1.6&&TipHigh<1.2&&
                HeadHigh<1.6&&HipHigh<1.6&&HeelHigh<1.7;
        }
    };
}
#endif
