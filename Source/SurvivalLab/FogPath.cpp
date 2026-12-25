#include "FogPath.h"
#include "FogBasin.h"
#include "RidgeSession.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"

void FFogPath::Gather(UWorld* World,bool bBasin)
{
    const bool City=Fog::DistrictRaid(Fog::FieldId(World->GetMapName()));
    bDistrict=City;
    Width=bBasin?219:OriginX+1+12192/Pitch;
    Cells.Init(0,Width*Height);Blocks.Reset();
    if(!bBasin&&!City)
    {
        // Skip the unwalkable rail siding behind the two loading gates.
        for(int32 X=OriginX+112;X<Width;++X)
            for(int32 Y=0;Y<Height;++Y)
                if(FMath::Abs((Y-Height/2)*Pitch)>((X-OriginX)*Pitch<7950?1316:2888))
                    Cells[Key(X,Y)]=2;
    }
    Channels.Reset();
    if(bBasin)
    {
        Channels.SetNumUninitialized(Cells.Num());
        for(int32 I=0;I<Cells.Num();++I)Channels[I]=Fog::Basin::Channel(Position(I));
    }
    for(TActorIterator<ARidgeBarrier> It(World);It;++It)
    {
        if(!It->GetActorEnableCollision())continue;
        auto B=It->Shape->Bounds;
        B.Origin-=Datum;
        if(B.Origin.Z+B.BoxExtent.Z<25||B.Origin.Z-B.BoxExtent.Z>176)continue;
        const bool CanClimb=It->ActorHasTag(TEXT("Obstacle"))&&B.Origin.Z+B.BoxExtent.Z<164;
        const FVector2D Centre(B.Origin),Half(B.BoxExtent);
        Blocks.Add({Centre,Half,CanClimb});
        const int32 CX=OriginX+FMath::RoundToInt(Centre.X/Pitch),CY=Height/2+FMath::RoundToInt(Centre.Y/Pitch);
        const int32 DX=FMath::CeilToInt((Half.X+60)/Pitch)+1,DY=FMath::CeilToInt((Half.Y+60)/Pitch)+1;
        for(int32 X=FMath::Max(0,CX-DX);X<=FMath::Min(Width-1,CX+DX);++X)
            for(int32 Y=FMath::Max(0,CY-DY);Y<=FMath::Min(Height-1,CY+DY);++Y)
            {
                const int32 Id=Key(X,Y);
                const FVector2D P=FVector2D(Position(Id))-Centre;
                if(FMath::Abs(P.X)<Half.X+51&&FMath::Abs(P.Y)<Half.Y+51)
                    Cells[Id]=FMath::Max<uint8>(Cells[Id],CanClimb?1:2);
            }
    }
}
int32 FFogPath::Nearby(const FVector& P,float Min,float Max,const FVector& From)const
{
    const int32 CX=OriginX+FMath::RoundToInt(P.X/Pitch),CY=Height/2+FMath::RoundToInt(P.Y/Pitch);
    const int32 Range=FMath::CeilToInt(Max/Pitch)+1;
    double Seen=DBL_MAX;int32 Best=-1;
    for(int32 X=CX-Range;X<=CX+Range;++X)for(int32 Y=CY-Range;Y<=CY+Range;++Y)
    {
        if(!Valid(X,Y)||Cells[Key(X,Y)])continue;
        const FVector Cell=Position(Key(X,Y));
        const double D=FVector::Dist2D(P,Cell);
        if(D>Max||D<Min)continue;
        const double Merit=FMath::Abs(D-Min)+(Min>0?.42*FVector::Dist2D(Cell,From):0.);
        if(Merit<Seen){Best=Key(X,Y);Seen=Merit;}
    }
    return Best;
}
bool FFogPath::Direct(int32 A,int32 B,bool bClimb,float Budget)const
{
    const auto P=Position(A),Q=Position(B);
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(P,Q)/14));
    // A clear line across a flooded channel can be slower than a detour
    // over a bridge. Keep the A* time cost when simplifying its waypoints.
    float Extra=0;
    for(int32 I=1;I<=Steps;++I)
    {
        FVector V=FMath::Lerp(P,Q,double(I)/Steps);
        const int32 X=OriginX+FMath::RoundToInt(V.X/Pitch),Y=Height/2+FMath::RoundToInt(V.Y/Pitch);
        if(!Valid(X,Y)||Cells[Key(X,Y)]>(bClimb?1:0))return false;
        Extra+=Travel(Key(X,Y))-1.f;
    }
    // A thin diagonal may miss every rounded grid sample but clip the
    // corner of a crate. Keep space for the 34 cm capsule and steering.
    if(bDistrict)
    {
        for(const auto& Obstacle:Blocks)
        {
            if(bClimb&&Obstacle.bVault)continue;
            const auto C=Obstacle.Centre,H=Obstacle.Half+FVector2D(46.,46.);
            if(FMath::Max(P.X,Q.X)<C.X-H.X||FMath::Min(P.X,Q.X)>C.X+H.X||
               FMath::Max(P.Y,Q.Y)<C.Y-H.Y||FMath::Min(P.Y,Q.Y)>C.Y+H.Y)continue;
            const FBox Padded(FVector(C-H,-1.),FVector(C+H,1.));
            if(FMath::LineBoxIntersection(Padded,P,Q,Q-P))return false;
        }
    }
    if(Extra<=0)return true;
    return Budget>0&&FVector::Dist2D(P,Q)*(1.f+Extra/Steps)/Pitch<=Budget+.05f;
}
TArray<FVector> FFogPath::To(const FVector& P,const FVector& Target,bool bStopNear,bool bCanClimb)const
{
    if(Cells.IsEmpty())return {};
    const int32 Start=Nearby(P-Datum,0,310,P-Datum),End=Nearby(Target-Datum,bStopNear?101:0,bStopNear?145:105,P-Datum);
    if(Start<0||End<0)return {};
    if(Direct(Start,End,bCanClimb))return {Position(End)+Datum};
    struct FEntry {int32 Id;float Weight;};
    auto ByWeight=[](const FEntry& A,const FEntry& B){return A.Weight<B.Weight;};
    TArray<float> Scores;
    TArray<int32> Prev;
    TArray<FEntry> Queue;
    TBitArray<> Done(false,Cells.Num());
    Scores.Init(FLT_MAX,Cells.Num());
    Prev.Init(-1,Cells.Num());
    Scores[Start]=0;
    Queue.HeapPush(FEntry{Start,0},ByWeight);
    const FVector Goal=Position(End);
    const int32 Limit=bCanClimb?1:0;
    while(Queue.Num())
    {
        FEntry Now;
        Queue.HeapPop(Now,ByWeight,EAllowShrinking::No);
        const int32 I=Now.Id;
        if(I==End)break;
        if(Done[I])continue;
        Done[I]=true;
        const int32 X=I%Width,Y=I/Width;
        for(int DX=-1;DX<=1;++DX)for(int DY=-1;DY<=1;++DY)
        {
            if((!DX&&!DY)||!Valid(X+DX,Y+DY))continue;
            const int32 J=Key(X+DX,Y+DY);
            if(Done[J]||Cells[J]>Limit||Cells[Key(X+DX,Y)]>Limit||Cells[Key(X,Y+DY)]>Limit)continue;
            const float Score=Scores[I]+(DX&&DY?1.4143f:1.f)*Travel(J)+(Cells[J]==1?.91f:0.f);
            if(Score>=Scores[J])continue;
            Prev[J]=I;Scores[J]=Score;
            const float Remaining=FVector::Dist2D(Position(J),Goal)/Pitch;
            Queue.HeapPush(FEntry{J,Score+Remaining},ByWeight);
        }
    }
    if(Prev[End]<0)return {};
    TArray<int32> Back;
    for(int32 I=End;I!=-1;I=Prev[I])Back.Add(I);
    TArray<FVector> Way;
    for(int32 I=Back.Num()-1;I>0;)
    {
        int32 J=I-1;
        while(J>0&&Direct(Back[I],Back[J-1],bCanClimb,Scores[Back[J-1]]-Scores[Back[I]]))--J;
        Way.Add(Position(Back[J])+Datum);I=J;
    }
    return Way;
}
