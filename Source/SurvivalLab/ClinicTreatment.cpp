#include "ClinicSim.h"

namespace
{
    bool AcceptsWound(int Item,const FClinicWound& W)
    {
        switch(Item)
        {
        case Clinic::Bandage:return W.bBleeding&&!W.bHeavy;
        case Clinic::ClampWrap:return W.bBleeding&&W.bHeavy;
        case Clinic::Splash:return W.bHeavy&&(!W.bProtected||W.bSwollen);
        case Clinic::Cleanse:return W.bSwollen;
        default:return false;
        }
    }
}

bool FClinicRecord::Match(int Item,int& Region,int& Id,bool Explicit)const
{
    if(!Ready()||!Parts.IsValidIndex(Region)||Item<0||Item>=Clinic::ItemCount)return false;
    const bool ByWound=Item==Clinic::Bandage||Item==Clinic::ClampWrap||Item==Clinic::Splash||Item==Clinic::Cleanse;
    if(!ByWound&&Item!=Clinic::Splint){Id=-1;return true;}
    auto Compatible=[&](int I)
    {
        const auto& Part=Parts[I];
        if(Item==Clinic::Splint){Id=-1;return !Part.bLost&&Part.Fracture>0;}
        if(I==Region&&Id>0)
        {
            const auto* W=Part.Wound(Id);
            if(W&&AcceptsWound(Item,*W))return true;
            if(Explicit)return false;
        }
        for(const auto& W:Part.Wounds)if(AcceptsWound(Item,W)){Id=W.Id;return true;}
        return false;
    };
    if(Compatible(Region))return true;
    if(!Explicit)for(int I=0;I<Parts.Num();++I)
        if(I!=Region&&Compatible(I)){Region=I;return true;}
    return false;
}

FString FClinicRecord::Reject(int Item,int Region,int Id,bool Packed)const
{
    if(!Alive()||!Ready()||(!bDummy&&!bRaid))return TEXT("无法处置");
    if(bRaid)
    {
        if(!Abilities().bActive&&!bHelp)return TEXT("当前无法行动");
        if(Item==Clinic::Relief&&(Painkiller>0.||Alcohol>0.))return TEXT("镇痛仍在生效");
        if(Item==Clinic::Drink&&Alcohol>0.)return TEXT("饮剂仍在生效");
        if(Item==Clinic::Tobacco&&Cigarette>0.)return TEXT("镇定仍在生效");
        if(Item==Clinic::Water&&Water>99.5)return TEXT("水分充足");
        if(Item==Clinic::Food&&Food>99.5)return TEXT("饱腹充足");
    }
    if(Job.Active())return TEXT("已有处置在进行");
    if(Extract>0.||bCarried)return TEXT("正在转运或撤离");
    if(Item<0||Item>=Clinic::ItemCount||!Parts.IsValidIndex(Region))return TEXT("未选择目标");
    const auto A=Abilities();
    if(!A.bLeft&&!A.bRight&&!bHelp)return TEXT("需要队友协助");
    if(Station>0.&&Item!=Clinic::Food&&Item!=Clinic::Water&&Item!=Clinic::Relief&&Item!=Clinic::Tobacco)
        return TEXT("输注期间无法使用");
    if(Item==Clinic::Food&&Food>=100.)return TEXT("饱腹已满");
    if(Item==Clinic::Water&&Water>=100.)return TEXT("水分已满");
    if(Item==Clinic::Booster&&Booster>0.)return TEXT("强化仍在生效");
    if(!Match(Item,Region,Id,!Packed))
    {
        if(Item==Clinic::Splint)return TEXT("无可固定的骨折");
        if(Item==Clinic::Bandage)return TEXT("未选中活动轻出血");
        if(Item==Clinic::ClampWrap)return TEXT("未选中活动重出血");
        if(Item==Clinic::Splash)return TEXT("需要未保护或肿胀的重伤");
        return TEXT("未选中肿胀伤口");
    }
    return {};
}

bool FClinicSim::StartJob(int Item,int Region,int WoundId,FClinicBag* Bag,int Stack)
{
    if(!S.Reject(Item,Region,WoundId).IsEmpty()||!S.Match(Item,Region,WoundId,true))return false;
    const auto& Rule=Rules->Remedies[Item];
    if(Stack)
    {
        FClinicStack* Unit=Bag?Bag->Find(Stack):nullptr;
        if(!Unit||Unit->bReserved||Unit->Kind!=Item||Unit->Count<1)return false;
        Unit->bReserved=true;
    }
    else
    {
        if(S.Credit<Rule.Cost)return false;
        S.Credit-=Rule.Cost;
    }
    S.Job.Item=Item;S.Job.Region=Region;S.Job.WoundId=WoundId;
    S.Job.Stack=Stack;S.Job.Paid=Stack?0:Rule.Cost;
    S.Job.Total=S.Job.Remaining=Rule.Duration;
    S.bAim=false;S.bPaused=false;
    S.Report((Stack?FString(TEXT("预留   ")):FString::Printf(TEXT("诊疗 −%d CR   "),Rule.Cost))+Rule.Label);
    return true;
}

void FClinicSim::Interrupt(FClinicBag* Bag,const FString& Reason)
{
    if(!S.Job.Active())return;
    if(S.Job.Stack&&Bag)Bag->Release(S.Job.Stack,false);
    const auto& Job=S.Job;
    FString Note=Rules->Regions[Job.Region].Label+TEXT(" · ")+Rules->Remedies[Job.Item].Label+TEXT(" 中断 · ")+Reason;
    if(S.bDummy)
    {
        if(Job.Stack)Note+=TEXT(" · 未扣药");
        else if(Job.Paid)Note+=FString::Printf(TEXT(" · 已扣%d CR"),Job.Paid);
        Note=TEXT("人偶 · ")+Note;
    }
    S.Report(Note,true);
    S.Job=FClinicJob();
}

void FClinicSim::Complete(FClinicBag* Bag)
{
    const auto Job=S.Job;
    check(Job.Active()&&S.Parts.IsValidIndex(Job.Region));
    auto& Part=S.Parts[Job.Region];
    FClinicWound* W=Part.Wound(Job.WoundId);
    if(Job.Item==Clinic::Splint&&(Part.bLost||Part.Fracture<=0))
    {
        S.Credit+=Job.Paid;S.Job.Paid=0;
        Interrupt(Bag,TEXT("固定目标失效   已退回"));return;
    }
    if(Job.WoundId>0&&(!W||!AcceptsWound(Job.Item,*W)))
    {
        Interrupt(Bag,TEXT("目标已变化"));return;
    }
    if(Job.Stack&&(!Bag||!Bag->Release(Job.Stack,true)))
    {
        Interrupt(Bag,TEXT("预留物资已不可用"));return;
    }
    switch(Job.Item)
    {
        case Clinic::Splint:--Part.Fracture;break;
        case Clinic::Bandage:
        case Clinic::ClampWrap:W->bBleeding=false;S.Fear=Clinic::Limit(S.Fear+(W->bHeavy?4.:2.));break;
        case Clinic::Relief:S.Painkiller=120.;break;
        case Clinic::Food:S.Food=Clinic::Limit(S.Food+45.);break;
        case Clinic::Water:S.Water=Clinic::Limit(S.Water+45.);break;
        case Clinic::Tobacco:S.Fear=Clinic::Limit(S.Fear-35.);S.Composure=100.;S.Cigarette=60.;break;
        case Clinic::Drink:S.Alcohol=120.;S.Fear=Clinic::Limit(S.Fear-50.);S.Overdrive=0.;break;
        case Clinic::Splash:W->bProtected=true;W->bSwollen=false;break;
        case Clinic::Cleanse:W->bSwollen=false;W->bRolled=true;S.Fear=Clinic::Limit(S.Fear+3.);break;
        case Clinic::Booster:S.Booster=300.;break;
        default:checkNoEntry();return;
    }
    const FString Where=Job.WoundId>0?FString::Printf(TEXT("   %s #%d"),*Rules->Regions[Job.Region].Label,Job.WoundId):
        Job.Item==Clinic::Splint?TEXT("   ")+Rules->Regions[Job.Region].Label:FString();
    if(S.bDummy)
    {
        const auto Result=Job.Stack?FString(TEXT("完成 · 药品 −1")):FString::Printf(TEXT("完成 · 已扣%d CR"),Job.Paid);
        S.Report(TEXT("人偶 · ")+Rules->Regions[Job.Region].Label+TEXT(" · ")+Rules->Remedies[Job.Item].Label+TEXT(" ")+Result,true);
    }
    else S.Report(Rules->Remedies[Job.Item].Label+Where+TEXT("   已完成"),true);
    S.Job=FClinicJob();
}
