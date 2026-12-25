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
        FString Action;
        int32 Left;
        bool bOut;
        FString Amount()const
        {
            return FString::Printf(TEXT("%s%d %s"),Count>0?TEXT("+"):Count<0?TEXT("−"):TEXT(""),FMath::Abs(Count),*Unit);
        }
        FString Line()const
        {
            FString Text=Action.IsEmpty()?Name:Action+TEXT(" · ")+Name;
            Text+=(bOut?TEXT("    合计 "):TEXT("    "))+Amount();
            if(Left>0)Text+=FString::Printf(TEXT("    原位剩 %d 发"),Left);
            else if(Value>0)Text+=FString::Printf(TEXT("    估值 %d CR"),Value);
            return Text;
        }
    };
    TArray<FReceipt> Items;
    FString Order,Stop,Welcome;
    double OrderUntil=-1.,StopUntil=-1.;
    bool bOrderLoss=false;
    void Objective(const FString& Detail,double Now,bool Loss=false)
    {
        Order=Detail;
        OrderUntil=Now+4.2;
        bOrderLoss=Loss;
    }
    bool ShowingOrder(double Now)const{return Now<OrderUntil&&!Order.IsEmpty();}
    void Interrupted(double Now,const FString& Text){Stop=Text;StopUntil=Now+2.;}
    void PackingStopped(double Now,const FFogPacking& Job)
    {
        Interrupted(Now,FString::Printf(TEXT("%s已停 · 已%s %d 发 · 弹匣 %d / %d 发"),
            Job.bUnload?TEXT("卸弹"):TEXT("压弹"),Job.bUnload?TEXT("卸出"):TEXT("压入"),Job.Done,
            FogStore::Rounds(Job.Mag.Kind),FogStore::ClipSize(Job.Mag.Kind)));
    }
    bool Stopped(double Now)const{return Now<StopUntil&&!Stop.IsEmpty();}
    void Collect(double Now,int32 Kind,const FString& Name,int32 Count=1,int32 Value=0,const TCHAR* Unit=TEXT("件"),
        const FString& Action={},int32 Left=0)
    {
        if(!Count)return;
        const bool Out=Count<0;
        Items.RemoveAll([Now](const auto& It){return Now>=It.Until;});
        const int32 Earlier=Items.IndexOfByPredicate([&](const auto& It){return It.Kind==Kind&&It.Name==Name&&It.Unit==Unit;});
        if(Earlier>=0)
        {
            Count+=Items[Earlier].Count;
            Value+=Items[Earlier].Value;
            Items.RemoveAt(Earlier);
        }
        // Keep one short-lived total per actual stock type. Only two rows are painted.
        Items.Add(FReceipt{Kind,Name,Unit,Count,Value,Now+2.7,Action,Left,Out||Count<0});
    }
    const FReceipt* Latest(double Now,const FReceipt* Skip=nullptr)const
    {
        const FReceipt* Found=nullptr;
        for(int I=Items.Num()-1;I>=0;--I)
        {
            const auto& It=Items[I];
            if(It.Until<=Now)break;
            if(&It==Skip)continue;
            if(It.bOut)return &It;
            if(!Found)Found=&It;
        }
        return Found;
    }
    FString Loot(double Now)const
    {
        const auto* Last=Latest(Now);
        return Last?Last->Line():FString();
    }
    FString Banner(double Now,const FString& Notice,bool Bag,bool Danger)const
    {
        if(Stopped(Now))return Stop;
        const auto* Delta=Latest(Now);
        if(Bag&&bOrderLoss&&ShowingOrder(Now))return Order;
        if(Bag&&Delta&&Delta->bOut)return Delta->Line();
        if(!Notice.IsEmpty()&&(Notice!=Welcome||(!Danger&&Items.IsEmpty()&&Order.IsEmpty())))return Notice;
        if(!Bag)return {};
        return ShowingOrder(Now)?Order:Loot(Now);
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
