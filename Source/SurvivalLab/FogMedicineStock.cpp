#include "FogMarkers.h"
#include "FogWorkshop.h"
#include "Algo/Count.h"

void ARidgeHUD::MedicineStock(ARidgeController* PC,float X,float Y)
{
    using namespace FogStyle;
    using namespace FogStore;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const auto& Outfit=V->Selected;
    const int Row=PC->Choice;
    const int K=CounterProduct(Row);
    if(!IsCare(K))return;
    const float H=Y+161,A=X+755;
    const auto& Dose=Product(K);
    const auto D=Shape(K);
    const int Price=ShopCost(K),Available=L.Count(K)-Algo::Count(Outfit.Pouches,K);
    const bool CanBuy=Price>0&&Price<=L.Credits;
    const FLinearColor PaperBlue(.48f,.67f,.69f);
    const FLinearColor Colors[]={Moss,Brass,PaperBlue};
    const TCHAR* Categories[]={TEXT("伤口处置"),TEXT("恢复与镇痛"),TEXT("饮食与镇定")};
    for(int Col=0;Col<3;++Col)
    {
        const float PX=X+Col*249;
        Type(Categories[Col],PX+3,H+13,170,18,Colors[Col],Heavy);
        Panel(PX,H+32,240,2,Opacity(Colors[Col],.57f));
        for(int J=0;J<4;++J)
        {
            const float CardY=H+42+J*132;
            const int Pick=CounterStart+4*Col+J,Id=CounterProduct(Pick);
            const int Unit=ShopCost(Id),N=L.Count(Id),Set=Algo::Count(Outfit.Pouches,Id);
            Panel(PX,CardY,240,124,Shade);
            SelectRow(PX,CardY,240,124,Pick,Row);
            Model(FogStore::Model(Id),PX+7,CardY+13,92);
            Type(FogStore::Label(Id),PX+106,CardY+29,127,19,Pick==Row?Warm:Ivory,Heavy);
            Type(Unit?Credit(Unit):TEXT("行动限定"),PX+106,CardY+61,125,17,Unit?Paper:Brass,Unit?Dial:Body);
            Type(FString::Printf(TEXT("库存  %d"),N),PX+106,CardY+98,82,15,N?Moss:Ash,Body);
            if(Set)Type(FString::Printf(TEXT("装 %d"),Set),PX+178,CardY+98,50,15,Brass,Heavy,1);
        }
    }
    Panel(A,H,541,562,Shade);
    Panel(A,H,541,2,Colors[(Row-CounterStart)/4]);
    Type(FogStore::Label(K),A+22,H+34,295,26,Ivory,Heavy);
    Type(Credit(L.Credits),A+301,H+34,216,24,Brass,Dial,1);
    Panel(A+20,H+65,500,1,Rule);
    Model(FogStore::Model(K),A+178,H+68,186);
    Type(FString::Printf(TEXT("%d × %d 格"),D.X,D.Y),A+24,H+108,130,18,Paper);
    Type(FString::Printf(TEXT("%.2f kg"),Mass(K)),A+24,H+137,145,17,Ash,Dial);
    Type(TEXT("背包   /   快取"),A+338,H+108,174,16,Ash,Body,1);
    Type(FString::Printf(TEXT("%.1f  /  %.1f s"),Dose.Time,Dose.Time*.83f),A+338,H+137,174,19,Paper,Dial,1);
    Type(Dose.Effect,A+20,H+268,503,17,Paper,Heavy,.5f);
    Panel(A+20,H+292,500,1,Rule);
    const auto Job=FogWorks::Plan(L,FogWorks::MedicalJob(K));
    if(Job.Usable())
    {
        Type(FString::Printf(TEXT("舰上加工    × %d"),Job.Amount),A+23,H+318,222,17,Paper,Heavy);
        for(int J=0;J<Job.Inputs.Num();++J)
        {
            const auto& I=Job.Inputs[J];
            float PX=A+20+J*170;
            Panel(PX,H+342,161,59,SteelPlate);
            Model(FogStore::Model(I.Kind),PX+4,H+347,49);
            Type(FogStore::Label(I.Kind),PX+59,H+360,99,15,Ivory);
            Type(FString::Printf(TEXT("%d  /  %d"),L.Count(I.Kind),I.Count),PX+59,H+385,94,15,L.Count(I.Kind)>=I.Count?Moss:Warm,Dial);
        }
        Box(A+366,H+342,154,59,TEXT("X   ")+Credit(Job.Cost),EKeys::X,Job.Missing(L).IsEmpty());
    }
    else
    {
        Type(TEXT("补给来源"),A+23,H+318,222,17,Paper,Heavy);
        const TCHAR* Source=K==CareTonic?TEXT("公共空投    /    无固定售卖"):
            K==CareRelief?TEXT("医疗补给箱    /    舰上领购"):
            K==CareAntibiotic||K==CareFlush?TEXT("勤务补给箱    /    舰上领购"):TEXT("生活补给箱    /    舰上领购");
        Type(Source,A+23,H+369,495,19,Paper);
    }
    Type(FString::Printf(TEXT("快取  %d / %d 格      已选  %d      可选  %d"),Outfit.Used(),
        RigCells(Outfit.Rank[Rig]),L.Count(K)-Available,Available),A+21,H+434,500,17,Ash);
    Box(A+21,H+471,221,60,TEXT("V   放入快取"),EKeys::V,Available>0&&!Outfit.Borrowed());
    if(Price)ActionButton(A+252,H+471,268,60,TEXT("Enter   购买  ")+Credit(Price),EKeys::Enter);
    else Type(TEXT("需在行动中带出"),A+252,H+500,268,18,Warm,Body,.5f);
    Type(!V->Report.IsEmpty()?V->Report:Price&&!CanBuy?TEXT("余额不足"):TEXT("Tab    仓库      /      方向键选择      /      鼠标移到模型上旋转"),
        X,Y+748,1296,16,V->Report.IsEmpty()?Ash:Warm);
}
