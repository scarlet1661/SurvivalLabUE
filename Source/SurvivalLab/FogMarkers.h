#pragma once
#include "FogInk.h"

namespace FogMarks
{
    // The coordinates here are projected UI locations. The skinned pose and
    // the item's physical location never change to accommodate labels.
    inline void Separate(FVector2D* Marks,TConstArrayView<int> Slots,FVector2D Low,FVector2D High)
    {
        for(int Pass=0;Pass<16;++Pass)
        {
            bool Good=true;
            for(int J=0;J<Slots.Num();++J)
            {
                auto& At=Marks[Slots[J]];
                for(int I=0;I<J;++I)
                {
                    auto& Other=Marks[Slots[I]];
                    const auto Delta=At-Other;
                    const double D=Delta.Size();
                    if(D>=29.)continue;
                    const auto Push=(D<.01?FVector2D(0,1):Delta/D)*((29.-D)*.5);
                    At+=Push;Other-=Push;Good=false;
                }
            }
            for(int I:Slots)
            {
                auto& P=Marks[I];
                P.X=FMath::Clamp(P.X,Low.X,High.X);
                P.Y=FMath::Clamp(P.Y,Low.Y,High.Y);
            }
            if(Good&&Pass)break;
        }
    }

    struct FLeaders
    {
        struct FRoute
        {
            TArray<FVector2D,TInlineAllocator<5>> Points;
            FLinearColor Color;
            bool Focus,Behind;
        };
        TArray<FRoute,TInlineAllocator<10>> Routes;
        bool bHasFocus=false;

        void Add(std::initializer_list<FVector2D> Points,FLinearColor Color,bool Focus,bool Behind=false)
        {
            auto& Route=Routes.AddDefaulted_GetRef();
            for(const auto& P:Points)
                if(Route.Points.IsEmpty()||(P-Route.Points.Last()).SizeSquared()>.5)Route.Points.Add(P);
            Route.Color=Color;
            Route.Focus=Focus;
            Route.Behind=Behind;
            bHasFocus|=Focus;
        }

        void Draw(FogInk::FFieldInk& Ink,bool DrawPins=true)const
        {
            using namespace FogStyle;
            // Break the lower-priority stroke at a crossing. Work in logical
            // pixels so the gap is readable at both 720p and 4K.
            for(int Layer=0;Layer<2;++Layer)for(int I=0;I<Routes.Num();++I)
            {
                const auto& Route=Routes[I];
                const auto& Points=Route.Points;
                const bool Bright=Route.Focus;
                if(Points.Num()<2||Layer!=int(Bright))continue;
                const float Fade=Bright?.98f:bHasFocus?.13f:Route.Behind?.26f:.52f;
                const FLinearColor Hue=Opacity(Route.Color,Fade);
                for(int S=1;S<Points.Num();++S)
                {
                    const auto A=Points[S-1],Delta=Points[S]-A;
                    const auto Len=Delta.Size();
                    if(Len<.1)continue;
                    const FVector2D Dir=Delta/Len;
                    TArray<FVector2D,TInlineAllocator<10>> Gaps;
                    if(!Bright)for(int J=0;J<Routes.Num();++J)
                    {
                        if(I==J)continue;
                        const auto& Other=Routes[J];
                        const auto& P=Other.Points;
                        if(P.IsEmpty())continue;
                        const double Along=(P[0]-A)|Dir;
                        if(Along>-6&&Along<Len+6&&FMath::Abs((P[0]-A)^Dir)<6.)Gaps.Add({Along-6,Along+6});
                        if(!Other.Focus&&J<I)continue;
                        for(int K=1;K<P.Num();++K)
                        {
                            const FVector2D Diff=P[K-1]-A,V=P[K]-P[K-1];
                            const double Cross=Dir^V;
                            if(FMath::Abs(Cross)<.001)continue;
                            const double T=(Diff^V)/Cross,U=(Diff^Dir)/Cross;
                            if(T<0||T>Len||U<0||U>1)continue;
                            const double Gap=Other.Focus?6.:4.;
                            Gaps.Add({T-Gap,T+Gap});
                        }
                    }
                    auto Paint=[&](double From,double To)
                    {
                        if(To<=From+.1)return;
                        const bool Dash=Route.Behind&&To-From>14;
                        for(double D=From;D<To;D+=Dash?10.:Len+1.)
                        {
                            const auto L=A+Dir*D,R=A+Dir*(Dash?FMath::Min(D+6.,To):To);
                            // A fine dark edge keeps idle links visible on light concrete
                            // and fabric without adding weight to inactive selections.
                            if(Bright)Ink.Line(L.X,L.Y,R.X,R.Y,Opacity(Carbon,.76f),3.7f);
                            else if(!bHasFocus&&!Route.Behind)Ink.Line(L.X,L.Y,R.X,R.Y,Opacity(Carbon,.51f),2.55f);
                            Ink.Line(L.X,L.Y,R.X,R.Y,Hue,Bright?2.15f:1.08f);
                        }
                    };
                    Gaps.Sort([](const FVector2D& L,const FVector2D& R){return L.X<R.X;});
                    double Prev=0;
                    for(const auto& Gap:Gaps){Paint(Prev,FMath::Min(Gap.X,Len));Prev=FMath::Max(Prev,Gap.Y);}
                    Paint(Prev,Len);
                }
                if(!DrawPins)continue;
                const auto& P=Points[0];
                const auto& End=Points.Last();
                const float Radius=Bright?5.7f:3.4f;
                const auto Edge=Opacity(Route.Color,Bright?1.f:bHasFocus?.38f:.80f);
                for(int K=0;K<16;++K)
                {
                    const float U=UE_TWO_PI*K/16,V=UE_TWO_PI*(K+1)/16;
                    const auto L=P+FVector2D(FMath::Cos(U),FMath::Sin(U))*Radius;
                    const auto R=P+FVector2D(FMath::Cos(V),FMath::Sin(V))*Radius;
                    Ink.Line(L.X,L.Y,R.X,R.Y,Opacity(Carbon,Bright?.91f:.64f),3.2f);
                    Ink.Line(L.X,L.Y,R.X,R.Y,Edge,Bright?1.9f:1.35f);
                }
                if(Bright)Ink.Line(P.X-1.5,P.Y,P.X+1.5,P.Y,Edge,3.f);
                Ink.Line(End.X-2,End.Y,End.X+2,End.Y,Edge,Bright?5.f:3.f);
            }
        }
    };
}
