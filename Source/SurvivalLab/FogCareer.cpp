#include "FogCareer.h"

int32 FFogLedger::Standing()const
{
    int32 Total=0;
    for(int32 N:Completed)Total+=N;
    return Total;
}
int32 FFogRunner::CountAreas()const
{
    int32 Total=0;
    for(int I=0;I<Fog::Areas;++I)Total+=(AreaMask>>I)&1;
    return Total;
}
int32 FFogRunner::Variety()const
{
    int32 Total=0;
    for(int I=0;I<Fog::Slots;++I)Total+=Count(I)>0;
    return Total;
}
namespace Fog
{
    int32 Area(const FVector& At)
    {
        if(At.X<-3300)return 0;
        if(At.X>3300)return 1;
        if(At.Y<-1420)return 2;
        if(At.Y>1420)return 3;
        return 4;
    }
    const TCHAR* District(int32 Id,int32 Map)
    {
        static const TCHAR* Ridge[]={TEXT("西货场"),TEXT("东货场"),TEXT("北调度"),TEXT("南月台"),TEXT("中庭")};
        static const TCHAR* Basin[]={TEXT("西船坞"),TEXT("东泵房"),TEXT("北水塔"),TEXT("南堤岸"),TEXT("闸心")};
        return (Map==1?Basin:Ridge)[FMath::Clamp(Id,0,Areas-1)];
    }
    const TCHAR* DistrictAt(const FVector& Here,int32 Map)
    {
        if(DistrictRaid(Map))return FStreet::Sector(Map,Here);
        // Keep the five original AreaMask bits and their contract history.
        if(Map==0&&Here.X>5450)
        {
            if(Here.X>=8278&&Here.X<=10922&&FMath::Abs(Here.Y-260)<126&&Here.Z>45)
                return TEXT("东桥");
            return Here.Y<0?TEXT("E1  市场"):TEXT("E2  货场");
        }
        return District(Area(Here),Map);
    }
    const TCHAR* Sponsor(int32 Id)
    {
        static const TCHAR* Labels[]={TEXT("邮路联合社"),TEXT("观测局"),TEXT("回收队")};
        return Id<0?TEXT("自由行动"):Labels[FMath::Clamp(Id,0,Guilds-1)];
    }
    const FContract& ContractInfo(int32 Line,int32 Chapter)
    {
        static const FContract Open={TEXT("自由行动"),TEXT("自选路线，带回物资。"),0};
        static const FContract Jobs[][4]={
            {
                {TEXT("两地邮戳"),TEXT("在两个区域取货，带一枚车站邮戳撤离。"),800,FogStore::Supply(2,6,true)},
                {TEXT("最后一班"),TEXT("登记货单 A 和回执 B，搭乘南线列车。"),1560},
                {TEXT("五区巡回"),TEXT("在五个区域取货，带回价值 3600 的物资。"),2300},
                {TEXT("特急专列"),TEXT("在三个区域取货，列车带回至少四种物资。"),2650}
            },{
                {TEXT("北线来电"),TEXT("在中继台确认信号，携货从北门离开。"),980},
                {TEXT("回声采样"),TEXT("留在舱边解码，取得回声匣并撤离。"),1640},
                {TEXT("空中接力"),TEXT("确认中继，携回声匣从空运坪离开。"),2620},
                {TEXT("高空测绘"),TEXT("警戒以上，携气象模块及回声匣空运撤离。"),3040}
            },{
                {TEXT("分类回收"),TEXT("携三种不同物资撤离，其中包括棱镜镜片。"),890},
                {TEXT("到站通知"),TEXT("从到站补给中收取物资，带北岭黑匣撤离。"),1980,FogStore::Supply(1,6,true)},
                {TEXT("自给自足"),TEXT("现场合成一次，携至少四种物资撤离。"),2240},
                {TEXT("穿越风暴"),TEXT("风暴难度，在三区取货并带回北岭黑匣。"),3350}
            }
        };
        if(Line<0||Line>=Guilds)return Open;
        return Jobs[Line][FMath::Clamp(Chapter,0,3)];
    }
    const FRecipe& Recipe(int32 Device)
    {
        static const FRecipe DevicesList[]={
            {TEXT("轻量外挂袋"),TEXT("多带 5 格、3 kg，适合多区搜集"),0,1,1,0},
            {TEXT("长波探头"),TEXT("扫描 14 秒，冷却减至 17 秒"),3,1,2,1},
            {TEXT("救援内衬"),TEXT("旧插板一块和一个急救包"),0,2,4,2},
            {TEXT("快接线圈"),TEXT("搜索与换弹耗时缩短 35%"),5,1,2,3}
        };
        static_assert(UE_ARRAY_COUNT(DevicesList)==Devices);
        check(Device>=0&&Device<Devices);
        return DevicesList[Device];
    }
    int32 Requested(const FFogLedger& L)
    {
        static const int32 Orders[]={1,0,3,2,4,0,2,5,3,6,1,7};
        return Orders[L.Returns%UE_ARRAY_COUNT(Orders)];
    }
    int32 Offer(const FFogLedger& L){return Goods(Requested(L)).Value*3+120;}
    bool Intro(const FFogLedger& L,int32 Map){return L.Returns==0&&Map==0;}
    bool Fulfilled(int32 Guild,int32 Chapter,const FFogRunner& Who,int32 Difficulty,int32 Exit)
    {
        const int32 Zones=Who.CountAreas();
        const bool Board=Exit==Train&&Who.Order==2;
        switch(Guild*4+FMath::Clamp(Chapter,0,3))
        {
            case 0:return Zones>=2&&Who.Count(1)>0;
            case 1:return Board;
            case 2:return Zones==5&&Who.Value()>=3600;
            case 3:return Board&&Zones>=3&&Who.Variety()>=4;
            case 4:return Who.bRelayRead&&Exit==North&&!Who.Cargo.IsEmpty();
            case 5:return Who.bEcho;
            case 6:return Who.bEcho&&Who.bRelayRead&&Exit==Air;
            case 7:return Who.bEcho&&Who.Count(4)&&Difficulty>=1&&Exit==Air;
            case 8:return Who.Variety()>=3&&Who.Count(3)>0;
            case 9:return Who.bSpecial&&Who.Count(7)>0;
            case 10:return Who.bRecycled&&Who.Variety()>=4;
            case 11:return Difficulty==2&&Zones>=3&&Who.Count(7)>0;
            default:return false;
        }
    }
    FString Status(const FFogRound& S,const FFogRunner& W)
    {
        auto Done=[](bool B){return B?TEXT("已完成"):TEXT("待办");};
        const int32 N=W.CountAreas();
        switch(S.Contract*4+FMath::Min(S.Chapter,3))
        {
            case 0:return FString::Printf(TEXT("取货区 %d/2    邮戳 %d/1"),FMath::Min(N,2),FMath::Min(W.Count(1),1));
            case 1:return W.Order==0?TEXT("先去货单 A"):W.Order==1?TEXT("去回执 B"):TEXT("搭乘 04 列车");
            case 2:return FString::Printf(TEXT("区域 %d/5    价值 %d/3600"),N,W.Value());
            case 3:return FString::Printf(TEXT("区域 %d/3    种类 %d/4    乘车"),N,W.Variety());
            case 4:return !W.bRelayRead?TEXT("前往中继台确认"):W.Cargo.IsEmpty()?TEXT("再收取一件物资"):TEXT("经北门撤离");
            case 5:return W.bEcho?TEXT("携回声匣撤离"):TEXT("前往回声舱");
            case 6:return !W.bRelayRead?TEXT("到中继台确认"):W.bEcho?TEXT("呼叫空运撤离"):TEXT("取回声匣");
            case 7:return S.Level<1?TEXT("需警戒或风暴难度"):!W.Count(4)?TEXT("缺气象模块"):!W.bEcho?TEXT("取回声匣"):TEXT("空运撤离");
            case 8:return FString::Printf(TEXT("种类 %d/3    镜片 %d/1"),W.Variety(),FMath::Min(1,W.Count(3)));
            case 9:return !W.bSpecial?TEXT("等待并搜取到站补给"):W.Count(7)?TEXT("携黑匣撤离"):TEXT("寻找黑匣");
            case 10:return FString::Printf(TEXT("合成 %s    种类 %d/4"),Done(W.bRecycled),W.Variety());
            case 11:return S.Level<2?TEXT("需要风暴难度"):FString::Printf(TEXT("区域 %d/3    黑匣 %d/1"),N,FMath::Min(W.Count(7),1));
            default:return TEXT("自由行动");
        }
    }
    FString Condition(const FFogRound& S)
    {
        if(S.Runners.IsEmpty())return {};
        const auto& W=S.Runners[0];
        if(W.bEcho)return TEXT("已带回声匣");
        if(S.MapId==Lab&&W.Count(7))return TEXT("已带北岭黑匣");
        if(W.bMail)return TEXT("已带中转箱");
        if(W.Order==2)return TEXT("已签回执 B · 满足携物要求");
        if(S.Watch.bCopied)return TEXT("已抄录笔记 · 满足携物要求");
        if(!W.Cargo.IsEmpty())return FString::Printf(TEXT("已带物资 · %s"),Goods(W.Cargo[0]).Title);
        if(!W.Spares.IsEmpty())return TEXT("已带备用装备");
        return W.bHasPack?TEXT("暂未带物资 · 只搜索不算取走"):TEXT("先穿上背包，再取物资");
    }
    int32 EarnedAmmo(const FFogRound& S)
    {
        if(S.bPractice||S.TaskReward<=0)return INDEX_NONE;
        return ContractInfo(S.Contract,S.Chapter).Ammo;
    }
    FString AmmoSource(int32 Family)
    {
        if(!Family)return TEXT("枪匠补给或行动搜取");
        const auto& Job=Family==1?ContractInfo(2,1):ContractInfo(0,0);
        return FString(Family==1?TEXT("快递货箱、到站补给"):TEXT("邮运箱"))+TEXT("    /    委托  ")+Job.Name;
    }
    void Award(FFogRound& S,const FFogRunner& Who)
    {
        const int32 AreasTaken=Who.CountAreas();
        S.TravelReward=AreasTaken>=5?1080:AreasTaken>=4?620:AreasTaken>=3?330:0;
        if(Who.bSpecial)S.TravelReward+=450;
        if(S.Contract>=0&&S.Contract<Guilds&&Fulfilled(S.Contract,S.Chapter,Who,S.Level,S.ExitUsed))
        {
            S.TaskReward=ContractInfo(S.Contract,S.Chapter).Reward+S.Level*240;
            ++S.Pending.Completed[S.Contract];
        }
        S.Pending.Streak++;
        S.Pending.HighStreak=FMath::Max(S.Pending.HighStreak,S.Pending.Streak);
        S.Bonus+=S.TaskReward+S.TravelReward;
    }
}
bool UFogVoyage::Craft(int32 Id)
{
    Load();
    if(Suspended()||Id<0||Id>=Fog::Devices)return false;
    const auto& Recipe=Fog::Recipe(Id);
    if(Ledger.Standing()<Recipe.Level){Report=TEXT("完成更多委托以解锁配方。");return false;}
    if(Ledger.Stock[Recipe.A]<Recipe.Qty||Ledger.Stock[Recipe.B]<1){Report=TEXT("仓库原料不足，撤离后再试。");return false;}
    auto Next=Ledger;
    if(Next.Recipe==Id+FogStore::Device)Next.Recipe=INDEX_NONE;
    Next.Stock[Recipe.A]-=Recipe.Qty;
    --Next.Stock[Recipe.B];++Next.Modules[Id];Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting())Next.Arrange(true);
    if(Next.Waiting()>Ledger.Waiting()){Report=TEXT("仓库空间不足，请先整理。");return false;}
    if(!Commit(Next))return false;
    Module=Id;
    Report=FString(TEXT("已制作并装上 ")) + Recipe.Name;
    return true;
}
bool UFogVoyage::Deliver()
{
    Load();
    if(Suspended())return false;
    if(Ledger.Delivery==Ledger.Returns){Report=TEXT("本期订单已交付。下次成功撤离后更新。");return false;}
    const int32 Kind=Fog::Requested(Ledger);
    if(Ledger.Stock[Kind]<2){Report=TEXT("交付需要两件指定物资。");return false;}
    auto Next=Ledger;
    const int32 Reward=Fog::Offer(Ledger);
    Next.Stock[Kind]-=2;Next.Credits+=Reward;Next.Delivery=Next.Returns;
    if(!Commit(Next))return false;
    Report=FString::Printf(TEXT("交付完成     +%d CR"),Reward);
    return true;
}
