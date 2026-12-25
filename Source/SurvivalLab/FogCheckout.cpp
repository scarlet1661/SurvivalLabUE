#include "FogRecord.h"
#include "Algo/Count.h"
#include "RidgeController.h"
#include "FogStyle.h"
#include "FogService.h"
#include "FogWorkshop.h"

bool FFogMarketOrder::Purchase(UFogVoyage& V,int Kind)
{
    const double Now=FPlatformTime::Seconds();
    if(Recent==Kind&&Now-At<.36)return false;
    if(!V.Buy(Kind))return false;
    Recent=Kind;At=FPlatformTime::Seconds();
    return true;
}

int FFogMarketOrder::Value()const
{
    int Total=0;
    for(const auto& Item:Items)Total+=FogStore::Resale(Item.Kind,Item.State);
    return Total;
}

bool FFogMarketOrder::NeedsParts(const FFogLedger& L)const
{
    for(const auto& Item:Items)
    {
        const int Need=L.Needed(Item.Kind);
        if(Need&&L.Count(Item.Kind)-Algo::CountIf(Items,[&](const auto& T){return T.Kind==Item.Kind;})<Need)return true;
    }
    return false;
}

bool FFogMarketOrder::Toggle(UFogVoyage& V,int Row)
{
    const auto& L=V.Ledger;
    if(!Open()||Revision!=L.Revision)
    {V.Report=TEXT("库存已变，退出多选后重选");return false;}
    if(!L.Shelves.IsValidIndex(Row))
    {V.Report=TEXT("待入库物品请单件处理");return false;}
    const auto& Item=L.Shelves[Row];
    V.Report.Reset();
    if(Items.RemoveSingle(Item))return true;
    if(Items.Num()>=Limit){V.Report=TEXT("一次可选 8 件，请分批回收");return false;}
    auto Trial=L;
    if(!V.PrepareTrade(Trial,Item.Kind,Row,false))return false;
    if(Item.Kind>=FogStore::Device&&Item.Kind<FogStore::Gear&&V.Module==Item.Kind-FogStore::Device&&
        Algo::CountIf(Items,[&](const auto& T){return T.Kind==Item.Kind;})+1>=L.Count(Item.Kind))
    {V.Report=TEXT("最后一件正在使用，请在预设卸下");return false;}
    Items.Add(Item);
    return true;
}

bool FFogMarketOrder::Apply(UFogVoyage& V)
{
    if(!Open()||Items.IsEmpty()||Items.Num()>Limit||Revision!=V.Ledger.Revision||V.Suspended())
    {V.Report=TEXT("库存已变，请重新选择");return false;}
    auto Next=V.Ledger;
    for(const auto& Item:Items)
    {
        const int Row=Next.Shelves.IndexOfByKey(Item);
        if(Row==INDEX_NONE){V.Report=TEXT("原件已移动，请重新选择");return false;}
        if(!V.PrepareTrade(Next,Item.Kind,Row,false))return false;
    }
    const int Gain=Value();
    if(Gain<=0||Next.Credits-V.Ledger.Credits!=Gain){V.Report=TEXT("报价已变，请重新选择");return false;}
    if(!V.Commit(MoveTemp(Next)))return false;
    V.Report=FString::Printf(TEXT("已回收 %d 件   +%s   余额 %s"),Items.Num(),*FogStyle::Credit(Gain),*FogStyle::Credit(V.Ledger.Credits));
    Clear();
    return true;
}

namespace
{
    FString PieceSummary(int K)
    {
        using namespace FogStore;
        if(IsBox(K))return TEXT("× 1 叠");
        if(IsMag(K))return TEXT("× 1 匣");
        return TEXT("× 1");
    }
}

void FFogMarketOrder::Draw(ARidgeHUD& H,const FFogLedger& L,float X,float Y)const
{
    using namespace FogStyle;
    H.Type(TEXT("点右侧物品选取，再点移除"),X,Y+29,342,18,Paper,Heavy);
    H.Type(FString::Printf(TEXT("已选  %d / %d"),Items.Num(),Limit),X+342,Y+29,140,17,Moss,Heavy,1);
    H.Panel(X,Y+50,482,1,Rule);
    for(int I=0;I<Items.Num();++I)
    {
        const auto& T=Items[I];
        const float A=Y+72+41*I;
        H.Type(LexToString(I+1),X,A,23,18,Moss,Dial);
        H.TileModel(FogService::CurrentModel(T.Kind,T.State),X+24,A-17,56,34,false);
        H.Type(FogStore::Label(T.Kind),X+88,A,207,17,Ivory,Heavy);
        H.Type(PieceSummary(T.Kind),X+297,A,67,16,Paper,Body,1);
        H.Type(Credit(FogStore::Resale(T.Kind,T.State)),X+364,A,118,17,Warm,Dial,1);
        H.Panel(X,A+20,482,1,Rule);
    }
    if(Items.IsEmpty())
    {
        H.Type(TEXT("从储物柜选择物品"),X,Y+207,482,23,Ivory,Heavy,.5f);
        H.Type(TEXT("散装弹按整叠回收"),X,Y+246,482,17,Ash,Body,.5f);
    }
    else if(NeedsParts(L))H.Type(TEXT("含固定配方所需的材料"),X,Y+400,482,16,Warm);
    H.Panel(X,Y+419,482,1,Rule);
    H.Type(TEXT("回收后余额"),X,Y+444,180,16,Ash);
    H.Type(Credit(L.Credits+Value()),X,Y+476,189,21,Moss,Dial);
    if(Items.Num())H.ActionButton(X+192,Y+441,290,49,TEXT("Enter   核对   +")+Credit(Value()),EKeys::Enter);
    else H.Box(X+192,Y+441,290,49,TEXT("C   退出多选"),EKeys::C);
}

void FFogMarketOrder::Confirm(ARidgeHUD& H,const FFogLedger& L,float X,float Y)const
{
    using namespace FogStyle;
    const bool Mixed=Open();
    const int Num=Mixed?Items.Num():L.Quantity(),Total=Mixed?Value():L.Value();
    int Rows=Mixed?Items.Num():0;
    if(!Mixed)for(const int N:L.Stock)Rows+=int(N>0);
    const float Shorten=38.f*FMath::Max(0,8-Rows);
    Y+=Shorten*.5f;
    H.PaperWindow(X,Y,810,602-Shorten,Mixed?TEXT("确认回收所选物品"):TEXT("确认回收全部原料"),TEXT("立即到账 · 无法撤销"));
    H.Type(TEXT("从储物柜移出"),X+37,Y+103,312,16,Ash);
    H.Type(TEXT("数量"),X+(Mixed?434:379),Y+103,98,16,Ash,Body,1);
    if(!Mixed)H.Type(TEXT("单价"),X+490,Y+103,120,16,Ash,Body,1);
    H.Type(Mixed?TEXT("回收价"):TEXT("小计"),X+626,Y+103,148,16,Ash,Body,1);
    H.Panel(X+36,Y+121,738,1,Rule);
    bool Affects=Mixed&&NeedsParts(L);
    int Line=0;
    for(int I=0;I<(Mixed?Items.Num():Fog::Slots);++I)
    {
        const int Count=Mixed?1:L.Stock[I];
        if(!Count)continue;
        const int K=Mixed?Items[I].Kind:I;
        const auto Spec=Mixed?Items[I].State:FFogSpec{};
        const int Unit=Mixed?FogStore::Resale(K,Spec):Fog::Goods(I).Value;
        const float A=Y+141+38*Line++;
        if(!Mixed&&L.Needed(K)>0)Affects=true;
        H.TileModel(FogService::CurrentModel(K,Spec),X+36,A-16,56,32,false);
        H.Type(FogStore::Label(K),X+108,A,256,18,Ivory,Heavy);
        H.Type(Mixed?PieceSummary(K):FString(TEXT("× "))+LexToString(Count),X+(Mixed?419:364),A,113,17,Paper,Body,1);
        if(!Mixed)H.Type(Credit(Unit),X+488,A,122,17,Paper,Dial,1);
        H.Type(Credit(Unit*Count),X+625,A,149,18,Warm,Dial,1);
        H.Panel(X+36,A+18,738,1,Rule);
    }
    Y-=Shorten;
    if(Affects&&L.Recipe>=0)H.Type(FString::Printf(TEXT("「%s」仍需这批材料"),*FogWorks::Plan(L,L.Recipe).Name),X+36,Y+447,738,17,Warm,Heavy);
    H.Type(FString::Printf(TEXT("回收 %d 件     +%s"),Num,*Credit(Total)),X+36,Y+488,354,22,Ivory,Heavy);
    H.Type(TEXT("回收后余额   ")+Credit(L.Credits+Total),X+388,Y+488,386,21,Moss,Heavy,1);
    H.Box(X+36,Y+519,270,53,TEXT("Esc   返回修改"),EKeys::Escape);
    H.ActionButton(X+322,Y+519,452,53,TEXT("Enter   确认回收"),EKeys::Enter);
}
