#include "FogRecord.h"
#include "FogWorkshop.h"

int32 FFogLedger::Needed(int32 K)const
{
    return FogWorks::Need(*this,K);
}
bool FFogLedger::LastPart(int32 K)const
{
    return Count(K)>0&&Count(K)<=Needed(K);
}
bool UFogVoyage::PinRecipe(int32 Kind)
{
    Load();
    if(!CanEditWatch()||(!FogWatch::GoalId(Kind)&&Kind!=INDEX_NONE))return false;
    if(Kind>=FogWorks::First&&(FogWorks::Plan(Ledger,Kind).Improvement&Ledger.Workshop))
    {Report=TEXT("这项改造已安装。");return false;}
    if(Ledger.Recipe==Kind)return true;
    auto Next=Ledger;Next.Recipe=Kind;
    if(!Commit(Next))return false;
    Report=Kind==INDEX_NONE?TEXT("已取消备料"):TEXT("已固定备料    ")+FogWorks::Plan(Ledger,Kind).Name;
    return true;
}
bool UFogVoyage::RepairRadio()
{
    using namespace FogWatch;
    Load();
    if(!CanEditWatch()){Report=TEXT("返回泊灯号后再维修。");return false;}
    if(Ledger.HasNote(Radio)){Report=TEXT("个人机已接通。");return false;}
    if(!Ledger.HasNote(North)){Report=TEXT("先从北调度带回频段。");return false;}
    if(Ledger.Stock[Cell]<1){Report=TEXT("储物柜还缺一枚旧式电芯");return false;}
    FFogLedger Next=Ledger;
    --Next.Stock[Cell];Next.Journal|=Radio;
    if(!Commit(Next))return false;
    Report=TEXT("个人机已接通    下趟出发时收听首批货运站名");return true;
}
bool UFogVoyage::AcknowledgeReply()
{
    using namespace FogWatch;
    Load();
    if(!CanEditWatch()||!Ledger.HasNote(Both))return false;
    if(Ledger.HasNote(Reply))return true;
    FFogLedger Next=Ledger;
    Next.Journal|=Reply;
    return Commit(Next);
}
