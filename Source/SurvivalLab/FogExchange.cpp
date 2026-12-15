#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"

int32 AFogRun::Near(const FFogRunner& Who,bool bIncludeExits)const
{
    if(!Who.Body.IsValid())return -1;
    const FVector Feet=Who.Body->FootPoint();
    int32 Result=-1;double Best=DBL_MAX;
    for(const auto& Pair:Points)
    {
        const int32 I=Pair.Key;
        const bool Exit=I>=Fog::West&&I<=Fog::Air;
        if(I==Fog::Shuttle||(Exit&&!bIncludeExits))continue;
        if(I>=Fog::FirstDrop)
        {
            const auto* Bin=R().Cache(I);
            if(!Bin||Bin->Contents.IsEmpty())continue;
        }
        FVector At=Pair.Value->GetActorLocation();
        const double Range=FVector::Dist2D(Feet,At);
        if(Range>(Exit?168.:181.)||FMath::Abs(At.Z-Feet.Z)>84||Range>=Best)continue;
        if(!Exit)
        {
            // Stop a prompt from reaching through a solid partition.
            FHitResult Occlusion;
            if(GetWorld()->LineTraceSingleByChannel(Occlusion,Feet+FVector(0,0,90),At+FVector(0,0,94),
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogReach),false,Who.Body.Get()))&&
                FVector::Dist2D(Occlusion.ImpactPoint,At)>82)continue;
        }
        Best=Range;Result=I;
    }
    return Result;
}
int32 AFogRun::NearestGate(const FFogRunner& Who)const
{
    int32 Best=Fog::West;float Score=FLT_MAX;
    for(int32 I=Fog::West;I<=Fog::Air;++I)
    {
        if(!Open(I,Who))continue;
        const float Cost=FVector::Dist2D(Who.Body->GetActorLocation(),Spot(I))/370.f+GateTime(I);
        if(Cost<Score){Score=Cost;Best=I;}
    }
    return Best;
}
float AFogRun::GateTime(int32 Gate)const
{
    return Gate==Fog::Air?3.f:Gate==Fog::North||Gate==Fog::Train?4.f:7.f;
}
bool AFogRun::Open(int32 Gate,const FFogRunner& Who)const
{
    const auto& S=R();
    switch(Gate)
    {
        case Fog::West:return CanLeaveHome(Who);
        case Fog::East:return true;
        case Fog::North:return S.RelayBy>=0;
        case Fog::Train:return Who.Order==2&&S.TrainAt>=0&&S.Elapsed>=S.TrainAt&&S.Elapsed<S.TrainAt+60;
        case Fog::Air:return Who.bEcho&&S.AirAt>=0&&S.Elapsed>=S.AirAt&&S.Elapsed<S.AirAt+38;
    }
    return false;
}
FString AFogRun::GateNote(int32 Gate,const FFogRunner& Who)const
{
    const auto& S=R();
    if(Open(Gate,Who))
    {
        if(Gate==Fog::Train)return TEXT("停靠中  ")+Fog::Time(S.TrainAt+60-S.Elapsed);
        if(Gate==Fog::Air)return TEXT("停留中  ")+Fog::Time(S.AirAt+38-S.Elapsed);
        if(Gate==Fog::West&&!S.bIntroduction)return TimeLeft()<=90.f?TEXT("应急放行"):TEXT("已满足条件");
        return Gate==Fog::North?TEXT("中继已连接"):TEXT("常开");
    }
    if(Gate==Fog::North)return TEXT("需开启中继台");
    if(Gate==Fog::West)
        return S.Freight==0?TEXT("需在两区取货"):S.Freight==1?TEXT("需南线回执 B"):TEXT("北线登记且货物 ≤ 8 kg");
    if(Gate==Fog::Train)
    {
        if(Who.Order<2)return Who.Order==0?TEXT("先登记南线货单 A"):TEXT("需登记回执 B");
        if(S.TrainAt>S.Elapsed)return TEXT("到站  ")+Fog::Time(S.TrainAt-S.Elapsed);
        return TEXT("列车已离站");
    }
    if(Gate==Fog::Air)
    {
        if(!Who.bEcho)return TEXT("需携带回声匣");
        if(S.AirAt<0)return TEXT("F  呼叫空运");
        return S.AirAt>S.Elapsed?TEXT("抵达  ")+Fog::Time(S.AirAt-S.Elapsed):TEXT("空运已离场");
    }
    return TEXT("未开放");
}
int32 AFogRun::Objective()const
{
    auto& S=R();
    const auto& Me=Player();
    switch(S.Focus)
    {
        case 1:return NearestGate(Me);
        case 2:return S.RelayBy<0?Fog::Relay:Fog::North;
        case 3:return Me.Order==0?Fog::Dispatch:Me.Order==1?Fog::Receipt:Fog::Train;
        case 4:return Me.bEcho?Fog::Air:Fog::Echo;
        case 6:return Assignment();
        case 5:
            if(S.bAnnounced&&S.SupplyWave<3)return Fog::Forecast;
            for(int Index=S.Caches.Num()-1;Index>=0;--Index)
                if(S.Caches[Index].bSupply&&S.Caches[Index].Contents.Num())return S.Caches[Index].Serial;
            break;
    }
    double D=DBL_MAX;int32 Best=-1;
    for(const auto& C:S.Caches)
    {
        if(C.Contents.IsEmpty()||C.ClaimedBy>0)continue;
        const double Dist=FVector::DistSquared2D(Me.Body->GetActorLocation(),C.Position);
        if(Dist<D){D=Dist;Best=C.Serial;}
    }
    return Best>=0?Best:NearestGate(Me);
}
FString AFogRun::Prompt()const
{
    const auto& Ch=Player();
    if(Ch.Activity==EFogActivity::Search)return TEXT("搜索中     F  取消");
    if(Ch.Activity==EFogActivity::Mend)return TEXT("正在恢复连接");
    if(Ch.Activity==EFogActivity::Charge)return TEXT("更换信号电芯");
    const int32 Id=Near(Ch);
    if(Id<0)return {};
    if(auto* Case=R().Cache(Id))
    {
        if(Case->Contents.IsEmpty())return TEXT("已取空");
        if(Case->ClaimedBy>0)return TEXT("其他行动员正在搜索");
        if(!Case->bSearched)return TEXT("F    搜索  /  ")+Fog::Site(Id);
        return FString::Printf(TEXT("F    收取 %d 件   ·   %d CR     /     G  挑选"),Case->Contents.Num(),Case->Worth());
    }
    if(Id==Fog::Relay)return R().RelayBy<0?TEXT("F    开启中继台"):!Ch.bRelayRead?TEXT("F    确认北线中继"):TEXT("北线已登记");
    if(Id==Fog::Dispatch)return Ch.Order==0?TEXT("F    登记南线货单 A"):TEXT("货单已登记");
    if(Id==Fog::Receipt)return Ch.Order==1?TEXT("F    提交回执 B"):Ch.Order==0?TEXT("先在 A 站登记"):TEXT("联运已登记");
    if(Id==Fog::Echo)
    {
        if(R().EchoBy>=0)return Ch.bEcho?TEXT("已取得回声匣"):TEXT("回声匣已取走");
        if(R().Decoder<0)return TEXT("F    解码回声舱");
        return R().Decode<12?TEXT("解码中     留在 14 m 内"):TEXT("F    取回回声匣");
    }
    if(Open(Id,Ch)&&Ch.Cargo.IsEmpty()&&!Ch.bEcho&&Ch.Order<2)return TEXT("先取一件物资或完成委托");
    return Fog::Site(Id)+TEXT("   /   ")+GateNote(Id,Ch);
}
void AFogRun::Abort(FFogRunner& Who)
{
    if(auto* C=R().Cache(Who.ActivityNode);C&&C->ClaimedBy==Who.Id)C->ClaimedBy=-1;
    Who.ClearAction();
}
void AFogRun::Use(int32 Id)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Who.IsActive()||!Ch||Ch->Transit.IsBusy())return;
    if(Who.Activity!=EFogActivity::None){Abort(Who);Notify(Id,TEXT("操作已取消。"));return;}
    const int32 Index=Near(Who);
    auto& S=R();
    if(Index<0){Notify(Id,TEXT("靠近物资箱或终端再按 F。"));return;}
    Ch->MulticastCollect();
    if(auto* C=S.Cache(Index))
    {
        if(C->Contents.IsEmpty()){Notify(Id,TEXT("物资已被取走。"));Who.Visited.Add(Index);return;}
        if(C->ClaimedBy>=0&&C->ClaimedBy!=Id){Notify(Id,TEXT("已有行动员正在搜索。"));return;}
        if(!C->bSearched)
        {
            C->ClaimedBy=Id;
            Who.Activity=EFogActivity::Search;Who.ActivityNode=Index;
            Who.ActivityLeft=Who.ActivityTime=Who.Module==Fog::Coupler?.442f:.68f;
            Ch->Cue(TEXT("box"),.27f);
        }
        else FinishSearch(Who);
        return;
    }
    if(Index==Fog::Relay)
    {
        Who.bRelayRead=true;
        if(S.RelayBy<0){S.RelayBy=Id;S.News(S.NameOf(Id)+TEXT(" 接通北线中继"));Ch->Cue(TEXT("seal"),.4f);}
        Notify(Id,TEXT("北线应急口已启用。"));
    }
    else if(Index==Fog::Dispatch)
    {
        Who.Order=FMath::Max(Who.Order,1);Notify(Id,TEXT("货单已收好，接下来前往 B 站登记。"));
        Ch->Cue(TEXT("paper"),.39f);
    }
    else if(Index==Fog::Receipt)
    {
        if(Who.Order==0){Notify(Id,TEXT("需要先在南线 A 站登记。"));return;}
        Who.Order=2;
        if(S.TrainAt<0){S.TrainAt=S.Elapsed+24;S.News(TEXT("南线列车 24 秒后抵达。"));}
        Notify(Id,TEXT("回执已登记。成功撤离可得额外报酬。"));
    }
    else if(Index==Fog::Echo)
    {
        if(S.EchoBy>=0){Notify(Id,TEXT("回声匣已取出。"));return;}
        if(S.Decoder<0){S.Decoder=Id;S.News(TEXT("回声舱开始解码。"));Notify(Id,TEXT("解码需 12 秒，请留在 14 m 内。"));}
        else if(S.Decode>=12)
        {
            if(!CanTake(Who,-1)){Notify(Id,TEXT("回声匣需要 1 格和 0.7 kg 空间。"));return;}
            Who.bEcho=true;S.EchoBy=Id;ApplyCargo(Who);
            S.News(S.NameOf(Id)+TEXT(" 取得回声匣"));Notify(Id,TEXT("可前往空运坪呼叫接驳，或从任意开放出口撤离。"));
        }
    }
    else if(Index==Fog::Air&&Who.bEcho&&S.AirAt<0)
    {
        S.AirAt=S.Elapsed+14;S.News(TEXT("空运已受理，14 秒后抵达。"));Notify(Id,TEXT("接驳机停留 38 秒，请留在圈内。"));
    }
    else if(Id==0)Notify(0,Prompt());
    Who.Visited.Add(Index);NextHint=0;
}
void AFogRun::FinishSearch(FFogRunner& Who,int32 Single)
{
    const int32 Id=Near(Who);
    auto* C=R().Cache(Id);
    if(!C||!C->bSearched||C->Contents.IsEmpty())return;
    const int32 Initial=Who.Value();
    int Taken=0;
    bool Discovered=false;
    for(int I=0;I<C->Contents.Num();)
    {
        const int32 Item=C->Contents[I];
        if(Single>=0&&Item!=Single){++I;continue;}
        if(!CanTake(Who,Item))
        {
            if(Who.Id>0&&SwapItem(Who,*C,I))
            {
                ++Taken;
                if(!C->Returned.RemoveSingle(Item))Discovered=true;
                C->Returned.Add(C->Contents[I]);
            }
            ++I;continue;
        }
        Who.Cargo.Add(Item);
        if(!C->Returned.RemoveSingle(Item))Discovered=true;
        C->Contents.RemoveAt(I);
        ApplyCargo(Who);++Taken;
        if(Single>=0)break;
    }
    Who.Visited.Add(Id);Who.Collected+=Taken;
    if(!Taken){Notify(Who.Id,TEXT("背包空间不足，按 Tab 整理。"));return;}
    if(auto* P=Node(Id))P->ShowStock(C->Contents.Num(),Id>=Fog::FirstDrop&&!C->bSupply);
    if(Discovered)Stamp(Who,*C);
    Who.Body->Cue(TEXT("bag"),.36f);
    if(Who.Id==0)
    {
        Notify(0,FString::Printf(TEXT("收取 %d 件     + %d CR    /    带至出口入库"),Taken,Who.Value()-Initial));
        if(R().Focus==0&&Who.Collected==Taken)R().Focus=R().bIntroduction?1:6;
        NextHint=0;
    }
    else R().AILoot+=Taken;
}
bool AFogRun::Protect(int32 Item)
{
    auto& Me=Player();
    if(!Voyage->Ledger.Locker&&!R().bPractice){Notify(0,TEXT("可在基地仓库解锁保险仓。"));return false;}
    if(!Me.Count(Item)){Notify(0,TEXT("未携带这件物资。"));return false;}
    Me.Protected=Item==Me.Protected?-1:Item;
    Notify(0,Me.Protected<0?TEXT("已取消保护。"):FString(TEXT("已保护 1 件 "))+Fog::Goods(Item).Title);
    return true;
}
void AFogRun::Remove(int32 Item)
{
    auto& Me=Player();
    if(!Me.Count(Item))return;
    if(Item==Me.Protected&&Me.Count(Item)==1){Notify(0,TEXT("先取消保险仓保护。"));return;}
    Me.Cargo.RemoveSingle(Item);ApplyCargo(Me);
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.Position=Me.Body->FootPoint()-FVector(0,0,2);
    C.Serial=R().NextSerial++;C.Contents.Add(Item);C.bSearched=true;C.Opening=1;
    PlaceDrop(C);Notify(0,TEXT("物资放回脚边，可按 F 取回。"));
}
void AFogRun::Drop(FFogRunner& Who)
{
    if(Who.bEcho){R().EchoBy=-1;Who.bEcho=false;}
    if(Who.Cargo.IsEmpty())return;
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.Position=Who.Body->FootPoint();
    C.Serial=R().NextSerial++;
    C.Contents=MoveTemp(Who.Cargo);
    C.bSearched=true;C.Opening=1;
    PlaceDrop(C);
}
void AFogRun::Action(int32 Id,EFogActivity Kind)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Ch||!Who.IsActive()||Who.Activity!=EFogActivity::None||Ch->Transit.IsBusy())return;
    if(Kind==EFogActivity::Mend)
    {
        if(Who.Link>99){Notify(Id,TEXT("当前连接稳定。"));return;}
        if(!Ch->Pack()->Pieces(ERidgeItem::Patch)){Notify(Id,TEXT("修复贴已用完。"));return;}
        Who.ActivityLeft=Who.ActivityTime=1.5f;Ch->Cue(TEXT("unzip"),.23f);
    }
    else if(Kind==EFogActivity::Charge)
    {
        if(Who.Charge>=12)return;
        Who.ActivityLeft=Who.ActivityTime=Who.Module==Fog::Coupler?.8f:1.23f;Ch->Cue(TEXT("links"),.32f);
    }
    else return;
    Who.Activity=Kind;
}
void AFogRun::Tool(int32 Id)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    if(!Who.IsActive()||!Who.Body.IsValid())return;
    if(Who.ToolReady>R().Elapsed){Notify(Id,TEXT("扫描器冷却中。"));return;}
    Who.ToolReady=R().Elapsed+(Who.Module==Fog::Scope?17.f:32.f);
    Who.Body->Cue(TEXT("tick"),.46f,.86f);
    if(Id==0)
    {
        R().LastPing=R().Elapsed;
        Notify(0,Who.Module==Fog::Scope?TEXT("长波扫描    /    36 m 内物资显示 14 秒"):TEXT("扫描    /    附近物资显示 8 秒"));
    }
    ++R().Actions;
}
