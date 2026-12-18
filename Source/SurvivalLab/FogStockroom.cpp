#include "FogService.h"
#include "RidgeController.h"
#include "FogCareer.h"
#include "FogWorkshop.h"

void ARidgeHUD::Stockroom(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();const auto& L=V->Ledger;
    const float X=(Width-1296)*.5f,Y=(Height-768)*.5f;
    Panel(0,0,Width,Height,Opacity(FogBlack,.886f));
    NavBar(PC,X,0,1296);
    FFogGrid Grid(FogStore::DepotWidth,L.Capacity());
    if(!ensure(Grid.Restore(V->LockerItems())))return;
    const int Rows=Grid.Capacity/Grid.Width;
    const int Count=Grid.Used();
    const int I=L.Shelves.IsValidIndex(PC->Choice)?Grid.Tiles.IndexOfByKey(L.Shelves[PC->Choice]):INDEX_NONE;
    const auto* T=Grid.Tiles.IsValidIndex(I)?&Grid.Tiles[I]:nullptr;
    const int K=T?T->Kind:L.OverflowKind();
    const bool Gear=FogStore::IsGear(K);
    const bool Mod=K>=FogStore::Device&&K<FogStore::Gear;
    const int Wait=L.Waiting();
    const float Side=FMath::FloorToFloat(540.f/Rows);
    const float SX=X+(688.f-Grid.Width*Side)*.5f;
    const float A=X+718;
    Type(TEXT("个人仓库"),X,Y+114,176,32,Ivory,Heavy);
    Type(FString::Printf(TEXT("仓库 %d 级     %d × %d"),L.Tier+1,Grid.Width,Rows),X+176,Y+116,219,17,Paper);
    Type(FString::Printf(TEXT("%d / %d 格"),Count,Grid.Capacity),X+438,Y+116,247,21,Count==Grid.Capacity?Warm:Ivory,Heavy,1);
    Panel(X,Y+146,688,1,Rule);
    Meter(X+447,Y+145,239,3,float(Count)/Grid.Capacity,Count==Grid.Capacity?Brass:Moss);
    Box(A+429,Y+91,149,42,TEXT("Tab  返回"),EKeys::Tab);
    Type(Wait?FString::Printf(TEXT("待入库    %d 件"),Wait):FString::Printf(TEXT("库存    %d 件"),L.Total()),
        A,Y+114,241,22,Wait?Warm:Ivory,Heavy);
    if(Wait)
    {
        Box(A+246,Y+91,157,42,TEXT("查看待入库"),EKeys::F9,true);
        Buttons.Last().Index=L.Shelves.Num();
    }
    else Type(FString::Printf(TEXT("物资 %s"),*Credit(L.Value())),A+179,Y+114,227,17,Paper,Body,1);
    const float G=Y+164;
    Panel(A,G,578,200,Shade);
    if(K>=0)
    {
        const auto Dim=FogStore::Shape(K,T&&T->bTurned);
        const auto Spec=T?T->State:L.OverflowPiece(K);
        Model(FogService::CurrentModel(K,Spec),A+5,G+6,183);
        Type(FogStore::Label(K),A+204,G+39,345,28,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d × %d 格     库存 %d 件"),Dim.X,Dim.Y,L.Count(K)),A+204,G+80,342,17,Paper);
        const FString StockUse=FogWorks::Uses(K);
        const FString Need=FogWorks::ShortGoal(L,nullptr,K);
        const auto State=FogStore::Status(K,Spec);
        Type(!State.IsEmpty()?State:Gear?FogStore::Effect(FogStore::SlotOf(K),FogStore::GradeOf(K)):
            Mod?FString(Fog::Recipe(K-FogStore::Device).Effect):
            FString::Printf(TEXT("%.2f kg    %s"),FogStore::Mass(K)+Spec.MassDelta(),*StockUse),A+204,G+109,350,15,Ash);
        if(Spec.Loaded())Type(FogStore::Inserts(Spec),A+204,G+136,350,16,Warm,Heavy);
        else if(!Need.IsEmpty())Type(Need,A+204,G+136,350,15,Warm,Heavy);
        else if(Gear||FogStore::IsPlate(K))
            Type(FString::Printf(TEXT("总重 %.2f kg"),FogStore::Mass(K)+Spec.MassDelta()),A+204,G+136,350,15,Paper);
        if(Spec.Loaded()||Spec.HasFittings()||Spec.Sight)
            Type(Spec.Sight?TEXT("出售前请在枪匠处取下瞄具"):Spec.HasFittings()?TEXT("出售前请在枪匠处取下改件"):TEXT("出售前请在整备台取下插板"),A+204,G+171,350,16,Ash);
        else
        {
            Type(TEXT("回收价"),A+204,G+171,87,16,Ash);
            Type(Credit(FogStore::Resale(K,Spec)),A+303,G+171,246,23,Warm,Dial,1);
        }
    }
    else Type(TEXT("暂无库存"),A+22,G+98,534,22,Ash,Body,.5f);
    Box(A,G+212,274,44,TEXT("Enter   出售这件"),EKeys::Enter,K>=0);
    if(FogStore::IsPart(K))Box(A+285,G+212,293,44,TEXT("N   查看加工配方"),EKeys::N,true);
    else if(FogStore::IsLens(K))Box(A+285,G+212,293,44,TEXT("F  选择瞄具"),EKeys::F,true);
    else if(FogStore::IsPlate(K))Box(A+285,G+212,293,44,TEXT("F  选择插板位置"),EKeys::F,true);
    else if(K>=FogStore::Device)Box(A+285,G+212,293,44,Gear||Mod?TEXT("F  装备或卸下"):TEXT("F  放入快取区"),EKeys::F,true);
    else Box(A+285,G+212,293,44,TEXT("N   制造与回收"),EKeys::N);
    Panel(A,G+276,578,1,Rule);
    const int Request=Fog::Requested(L);
    Type(TEXT("收购"),A,G+312,67,17,Paper,Heavy);
    Type(FString::Printf(TEXT("%s    %d / 2"),Fog::Goods(Request).Title,L.Stock[Request]),A+60,G+312,186,17,Ivory);
    Type(Credit(Fog::Offer(L)),A+247,G+312,124,20,Warm,Dial,1);
    Box(A+386,G+291,192,42,L.Delivery==L.Returns?TEXT("本期已交付"):TEXT("V    交付两件"),EKeys::V,L.Delivery!=L.Returns&&L.Stock[Request]>=2);
    Box(A,G+355,278,43,TEXT("Y    出售全部原料"),EKeys::Y);
    Box(A+291,G+355,287,43,TEXT("X    自动整理"),EKeys::X);
    Type(TEXT("仓库扩建"),A,G+433,147,19,Ivory,Heavy);
    Type(L.Tier==3?FString(TEXT("已满级")):FString(TEXT("仓库 +20 格    背包 +3 格    负重 +2 kg")),A+133,G+433,445,16,Paper,Body,1);
    Box(A,G+463,278,47,L.Tier==3?FString(TEXT("已满级")):TEXT("U   扩建   ")+Credit(1600+1100*L.Tier),EKeys::U);
    Box(A+291,G+463,287,47,L.Locker?TEXT("基地保险仓已启用"):TEXT("I   保险仓   2,500 CR"),EKeys::I);
    Type(TEXT("拖动移位    按住物品时 R 旋转"),X,Y+734,438,16,Ash);
    Box(X+458,Y+710,230,40,TEXT("L   防具、改装与弹药"),EKeys::L);
    Type(!V->Report.IsEmpty()?V->Report:Wait?TEXT("待入库物资均保留。整理、扩建或出售后再出击。"):
        L.Recipe>=0?FogWorks::ShortGoal(L):TEXT("N   制造与回收    /    K   穿戴升级    /    R   组件"),A,Y+733,578,16,Wait||!V->Report.IsEmpty()?Warm:Ash,Body,1);
    DrawGrid(PC,Grid,SX,G,Side,I,Steel);
}
