#pragma once
#include "FogRecord.h"

// Local field feedback. Use the round clock, never put these short receipts in the save.
struct FFogFieldFeed
{
    struct FReceipt
    {
        int32 Kind;
        FString Name;
        FString Unit;
        int32 Count;
        int32 Value;
        double Until;
    };
    TArray<FReceipt> Items;
    FString Order;
    double OrderUntil=-1.;
    void Objective(const FString& Detail,double Now)
    {
        Order=Detail;
        OrderUntil=Now+4.2;
    }
    bool ShowingOrder(double Now)const{return Now<OrderUntil&&!Order.IsEmpty();}
    void Collect(double Now,int32 Kind,const FString& Name,int32 Count=1,int32 Value=0,const TCHAR* Unit=TEXT("件"))
    {
        if(Count<=0)return;
        Items.RemoveAll([Now](const auto& It){return Now>=It.Until;});
        const int32 Earlier=Items.IndexOfByPredicate([&](const auto& It){return It.Kind==Kind&&It.Name==Name&&It.Unit==Unit;});
        if(Earlier>=0)
        {
            Count+=Items[Earlier].Count;
            Value+=Items[Earlier].Value;
            Items.RemoveAt(Earlier);
        }
        if(Items.Num()==3)Items.RemoveAt(0);
        Items.Add(FReceipt{Kind,Name,Unit,Count,Value,Now+2.7});
    }
    FString Loot(double Now)const
    {
        if(Items.IsEmpty()||Now>=Items.Last().Until)return {};
        const auto& It=Items.Last();
        FString Text=FString::Printf(TEXT("%s  × %d %s"),*It.Name,It.Count,*It.Unit);
        if(It.Value>0)Text+=FString::Printf(TEXT("    估值 %d CR"),It.Value);
        return Text;
    }
    static FString Danger(const FFogRunner& W)
    {
        const auto& State=W.Condition.Sim.S;
        if(!W.IsActive()||!State.Ready()||!State.Alive())return {};
        if(W.Condition.Obscured())return TEXT("伤情待查");
        if(State.Bleeding())return State.Drain()>=150.||W.Link<=25.f?TEXT("严重失血"):TEXT("持续出血");
        return W.Link<=25.f?FString(TEXT("生命垂危")):FString();
    }
    // Reserve a 172 x 124 logical pixel window for the sight, even at a bend.
    static bool NearSight(float X,float Y,float W,float H,float HalfW,float HalfH)
    {
        return FMath::Abs(X-W*.5f)<86.f+HalfW&&FMath::Abs(Y-H*.5f)<62.f+HalfH;
    }
};
