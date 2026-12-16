#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::FogInventory(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& W=Run->Player();
    auto* Ch=W.Body.Get();
    const auto* Bag=Ch->Pack();
    const float X=(Width-1188)*.5f,Y=(Height-670)*.5f;
    const bool Trade=PC->Page==EFogPage::Transfer;
    const auto* Bin=Trade?Run->R().Cache(Run->Near(W)):nullptr;
    const int32 Chosen=FMath::Clamp(PC->Choice,0,Fog::Slots-1);
    const auto& Good=Fog::Goods(Chosen);
    const int32 Taken=W.Count(Chosen);
    PaperWindow(X,Y,1188,670,Trade?TEXT("挑选物资"):TEXT("行动背包"),
        FString::Printf(TEXT("携行     %d / %d 格           %.1f / %.0f kg"),Bag->Occupied(),Bag->Capacity,Bag->Kg(),Bag->MaxKg));
    Box(X+1000,Y+19,155,43,Trade?TEXT("G    关闭"):TEXT("Tab    关闭"),Trade?EKeys::G:EKeys::Tab);
    const float A=X+31,B=X+755;
    Label(Trade?TEXT("物资箱    /    已搜索"):TEXT("物资    /    随身携带"),A,Y+102,18,Paper);
    Label(TEXT("方向键或鼠标选择"),A+480,Y+103,16,Ash);
    int32 OnSite=0;
    for(int I=0;I<Fog::Slots;++I)
    {
        const int Quantity=W.Count(I);
        const auto& Item=Fog::Goods(I);
        const float Row=Y+137+I%4*96;
        const float LeftSide=A+I/4*336;
        int32 Free=0;
        if(Bin)for(int Kind:Bin->Contents)Free+=I==Kind;
        if(I==Chosen)OnSite=Free;
        const bool Owned=(Trade?Free:Quantity)>0;
        const auto Tone=Owned?Ivory:Ash;
        Panel(LeftSide,Row,321,89,Shade);
        SelectRow(LeftSide,Row,321,89,I,Chosen);
        StockArt(I,LeftSide+8,Row+5,79);
        if(!Owned)Panel(LeftSide+8,Row+5,79,79,Veil);
        const float P=LeftSide+98;
        Label(Item.Title,P,Row+12,20,Tone);
        Label(FString::Printf(TEXT("×%d"),Trade?Free:Quantity),LeftSide+265,Row+13,19,Owned?Warm:Ash);
        Label(Trade?FString::Printf(TEXT("已携带 %d      单件 %d 格"),Quantity,Item.Cells):
            FString::Printf(TEXT("%.1f kg       %d 格       %s"),Item.Kg,Item.Cells,W.Protected==I?TEXT("已保护 1"):TEXT("")),
            P,Row+40,15,W.Protected==I?Warm:Ash);
        Label(Credit(Item.Value),P,Row+62,15,I>=6?Warm:Paper);
        if(!Trade&&Quantity)Label(TEXT("合计 ")+Credit(Quantity*Item.Value),P+98,Row+62,15,Moss);
    }
    const float Unit=658.f/FMath::Max(1,Bag->Capacity);
    const int32 Fixed=Bag->Occupied()-Bag->CargoCells;
    for(int I=0;I<Bag->Capacity;++I)
        Panel(A+I*Unit,Y+543,Unit-3,9,I<Fixed?Steel:I<Bag->Occupied()?Moss:Rule);
    const bool CanProtect=Run->R().bPractice||PC->Voyage()->Ledger.Locker;
    Box(A,Y+575,332,45,Trade?TEXT("Enter    从箱内取一件"):W.Protected==Chosen?TEXT("Enter    取消保护"):
        CanProtect?TEXT("Enter    保护一件"):TEXT("保险仓    需在基地解锁"),EKeys::Enter,Taken&&CanProtect&&!Trade);
    Box(A+342,Y+575,316,45,Trade?TEXT("Del    放回一件"):TEXT("Del    放下一件"),EKeys::Delete);
    Label(Trade?TEXT("按单价显示。放回的物资可以被其他人拿走。"):
        TEXT("蓝灰为基础装备，绿色为携行物资。失败时只保留保险仓的一件物资。"),A,Y+634,15,Ash);
    Ink(B-32,Y+100,B-32,Y+613,Rule);
    if(Trade)
    {
        Label(Bin?Bin->bSupply?FString(TEXT("到站补给")):Fog::Site(Bin->Serial):FString(TEXT("已离开箱旁")),B,Y+100,20,Paper);
        StockArt(Chosen,B,Y+138,95);Label(Good.Title,B+112,Y+169,28,Ivory);
        Label(FString::Printf(TEXT("单件  %.1f kg    /    %d 格    /    %s"),Good.Kg,Good.Cells,*Credit(Good.Value)),B,Y+247,18,Paper);
        Label(FString::Printf(TEXT("箱内  %d 件     携带  %d 件"),OnSite,Taken),B,Y+287,18,Ivory);
        Ink(B,Y+343,B+390,Y+343,Rule);
        const bool Fits=Run->CanTake(W,Chosen);
        Label(!OnSite?TEXT("箱内没有此物资"):Fits?TEXT("可收取"):TEXT("空间或负重不足"),B,Y+375,21,OnSite&&Fits?Moss:Warm);
        Label(FString::Printf(TEXT("剩余 %d 格     余量 %.1f kg"),Bag->Capacity-Bag->Occupied(),Bag->MaxKg-Bag->Kg()),B,Y+422,18,Ash);
        Label(Bin?TEXT("箱内余值     ")+Credit(Bin->Worth()):FString(),B,Y+474,18,Paper);
        if(Bin&&Run->MailAt(Bin->Serial))Box(B,Y+503,396,43,TEXT("8    接走中转箱   /   2 格  1.4 kg"),EKeys::Eight,true);
        ActionButton(B,Y+564,396,55,TEXT("F    收取能装下的物资"),EKeys::F);return;
    }
    Label(Ch->IsSilver()?TEXT("SILVER H    /    携行估值"):TEXT("06 行动员    /    携行估值"),B,Y+100,17,Ash);
    Label(Credit(W.Value()),B,Y+134,33,Ivory);
    const float Numbers[]={W.Link,W.Shield,Ch->Vitals->Status.Stamina,Ch->Vitals->Status.Hydration};
    const TCHAR* Stats[]={TEXT("连接"),TEXT("护盾"),TEXT("体力"),TEXT("水分")};
    for(int I=0;I<4;++I)
    {
        const float T=Y+205+I*36;
        Label(Stats[I],B,T,16,Paper);
        Panel(B+73,T+8,242,5,Rule);
        Panel(B+73,T+8,FMath::Clamp(Numbers[I],0.f,100.f)*2.42f,5,I==1?Steel:Numbers[I]<27?Brass:Moss);
        Label(FString::FromInt(FMath::RoundToInt(Numbers[I])),B+343,T,17,Ivory);
    }
    Box(B,Y+363,193,41,FString::Printf(TEXT("H    修复贴  ×%d"),Bag->Pieces(ERidgeItem::Patch)),EKeys::H);
    Box(B+204,Y+363,191,41,FString::Printf(TEXT("T    水袋  ×%d"),Bag->Pieces(ERidgeItem::Canteen)),EKeys::T);
    const bool Enough=W.Count(0)>int32(W.Protected==0)&&W.Count(2)>int32(W.Protected==2);
    Box(B,Y+419,395,44,TEXT("X    线轴 + 电芯    制作修复贴"),EKeys::X,Enough);
    if(W.bMail)Box(B,Y+470,395,34,TEXT("8    放下中转箱    /    放弃携带"),EKeys::Eight);
    Label(W.bEcho?TEXT("回声匣    携带中"):TEXT("回声匣    未携带"),B,Y+506,17,W.bEcho?Warm:Ash);
    Label(W.Order==2?TEXT("联运    已取得回执"):W.Order==1?TEXT("联运    等待回执 B"):TEXT("联运    未登记"),B,Y+543,17,W.Order?Moss:Ash);
    Label(W.Module<0?FString(TEXT("组件    未装配")):FString(TEXT("组件    "))+Fog::Recipe(W.Module).Name,B,Y+581,17,Paper);
    Label(FString::Printf(TEXT("已取货 %d 区    物资 %d 种"),W.CountAreas(),W.Variety()),B,Y+621,17,Ash);
}
