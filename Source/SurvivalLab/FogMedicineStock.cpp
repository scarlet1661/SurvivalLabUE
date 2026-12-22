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
    const auto& Dose=Product(K);
    const int Available=L.Count(K)-Outfit.Assigned(K);
    const auto Job=FogWorks::Plan(L,FogWorks::MedicalJob(K));
    Type(FString::Printf(TEXT("背包 %.1f s   /   快取 %.1f s"),Dose.Time,Dose.Time*.83f),X,Y+325,259,15,Paper);
    Type(FString::Printf(TEXT("快取 %d / %d    可选 %d"),Outfit.Used(),RigCells(Outfit.Rank[Rig]),Available),
        X+260,Y+325,222,15,Ash,Body,1);
    if(Job.Usable())
    {
        for(int I=0;I<Job.Inputs.Num();++I)
        {
            const auto& Part=Job.Inputs[I];
            const float A=X+I*158;
            Panel(A,Y+348,150,62,SteelPlate);
            Model(FogStore::Model(Part.Kind),A+4,Y+353,50);
            Type(FogStore::Label(Part.Kind),A+57,Y+367,89,15,Ivory);
            const int Qty=L.Count(Part.Kind);
            Type(FString::Printf(TEXT("%d / %d"),Qty,Part.Count),A+57,Y+391,89,15,Qty>=Part.Count?Moss:Warm,Dial);
        }
        Box(X+316,Y+348,166,62,FString::Printf(TEXT("X  制作 ×%d  "),Job.Amount)+Credit(Job.Cost),EKeys::X,Job.Missing(L).IsEmpty());
    }
    else
    {
        const TCHAR* Source=K==CareTonic?TEXT("公共空投    /    无固定售卖"):
            K==CareRelief?TEXT("医疗补给箱    /    舰上领购"):
            K==CareAntibiotic||K==CareFlush?TEXT("勤务补给箱    /    舰上领购"):TEXT("生活补给箱    /    舰上领购");
        Type(Source,X,Y+380,474,17,Paper);
    }
    Box(X,Y+441,200,40,TEXT("V   放入快取"),EKeys::V,Available>0&&!Outfit.Borrowed());
}
