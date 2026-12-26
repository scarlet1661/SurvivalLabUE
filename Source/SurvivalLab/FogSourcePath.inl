// The index and crafting desk keep their real selection and scroll offsets.
// This is a read-only drill-down over the same recipe graph, except for Z pin.
#include "FogStockSites.h"
#include "Engine/Texture2D.h"

namespace FogIndex
{
    static int Producer(const FFogLedger& Book,int K)
    {
        if(K>=Device&&K<Gear)return K;
        if(IsPart(K))return FogWorks::ComponentJob(K);
        if(IsCare(K)&&FogWorks::Plan(Book,FogWorks::MedicalJob(K)).Usable())return FogWorks::MedicalJob(K);
        if(IsGear(K))
        {
            for(int I=FogWorks::First+FogWorks::RawCount;I<FogWorks::Last;++I)
                if(FogWorks::Plan(Book,I).Output==K)return I;
            if(FogWatch::IsRecipe(K))return K;
        }
        return INDEX_NONE;
    }

    static TArray<int> UsesOf(const FFogLedger& Book,int K,int Order)
    {
        auto Rows=FogWorks::Destinations(Book,K,Order);
        // A fabricated item can also be made by upgrading a previous grade.
        if(IsGear(K)&&FogWatch::IsRecipe(K)&&Order!=K)Rows.Insert(K,0);
        if(IsGear(K)&&Order==K&&Producer(Book,K)!=K)Rows.Insert(Producer(Book,K),0);
        return Rows;
    }
}

void ARidgeHUD::LookUp(const FFogLedger& Book,int Item,int Order)
{
    if(Order==INDEX_NONE&&Item>=0)Order=FogIndex::Producer(Book,Item);
    const auto Job=FogWorks::Plan(Book,Order);
    if(Order>=0)
    {
        if(!Job.Usable()||Job.IsSalvage())return;
        Item=Job.Output;
    }
    if(Item<0&&!Job.Improvement)return;
    if(Item>=0&&FogIndex::Section(Item)<0)return;
    const int Old=SourcePath.IndexOfByPredicate([&](const auto& Node){return Node.Item==Item&&Node.Order==Order;});
    if(Old>=0)SourcePath.SetNum(Old+1,EAllowShrinking::No);
    else SourcePath.Add(FSourceStep{Item,Order,Item==6||Item==7?Fog::Lab:0,0});
    Buttons.Reset();
    RoundSize=FVector2D::ZeroVector;
}

bool ARidgeHUD::SourceKey(ARidgeController* PC,FKey Key,int Pick)
{
    if(SourcePath.IsEmpty())return false;
    auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    auto& Node=SourcePath.Last();
    const auto Job=FogWorks::Plan(L,Node.Order);
    const bool FromPlan=PC->Page==EFogPage::Fabricate||PC->Page==EFogPage::Workshop||PC->Page==EFogPage::Bench;
    if(Key==EKeys::Escape||Key==EKeys::BackSpace||Key==EKeys::RightMouseButton||Key==EKeys::F2||Key==EKeys::Tab)
    {
        if(Key==EKeys::F2||Key==EKeys::Tab){SourcePath.Reset();IndexItem=INDEX_NONE;}
        else
        {
            SourcePath.Pop(EAllowShrinking::No);
            if(FromPlan&&SourcePath.IsEmpty())IndexItem=INDEX_NONE;
        }
        Buttons.Reset();return true;
    }
    if(Key==EKeys::Z)
    {
        if(!PC->Fog()&&V->CanEditWatch()&&Job.Usable()&&FogWatch::GoalId(Job.Id)&&!(Job.Improvement&L.Workshop))
            if(!V->PinRecipe(L.Recipe==Job.Id?INDEX_NONE:Job.Id))PC->Notice(V->Report);
        return true;
    }
    if(Key==EKeys::Left||Key==EKeys::Right)
    {
        if(Node.Item>=0&&Node.Item<6)
        {
            const int Maps=Node.Item==5?3:2;
            const int Local=((Node.Map==Fog::Campus?2:Node.Map)+Maps+(Key==EKeys::Left?-1:1))%Maps;
            Node.Map=Local==2?Fog::Campus:Local;
        }
        return true;
    }
    if(Key==EKeys::One||Key==EKeys::Two||Key==EKeys::Three)
    {
        const int Row=Key==EKeys::One?0:Key==EKeys::Two?1:2;
        if(Job.Inputs.IsValidIndex(Row))LookUp(L,Job.Inputs[Row].Kind);
        return true;
    }
    const auto Rows=FogIndex::UsesOf(L,Node.Item,Node.Order);
    if(Key==EKeys::F11&&Rows.Contains(Pick))LookUp(L,INDEX_NONE,Pick);
    else if(Key==EKeys::MouseScrollDown||Key==EKeys::MouseScrollUp||Key==EKeys::Down||Key==EKeys::Up)
    {
        const bool Back=Key==EKeys::MouseScrollUp||Key==EKeys::Up;
        Node.FirstUse=FMath::Clamp(Node.FirstUse+(Back?-1:1),0,FMath::Max(0,Rows.Num()-4));
    }
    return true;
}

void ARidgeHUD::DrawSources(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto& Book=PC->Voyage()->Ledger;
    const auto& Node=SourcePath.Last();
    const int K=Node.Item,Route=Node.Map;
    const auto Job=FogWorks::Plan(Book,Node.Order);
    const bool Installed=(Book.Workshop&Job.Improvement)!=0;
    const auto Routes=FogIndex::UsesOf(Book,K,Node.Order);
    const bool IsRaw=K>=0&&K<FogStore::Device;
    const float X=(Width-1200)*.5f,Y=(Height-668)*.5f,A=X+26,T=Y+98,R=X+750;
    Buttons.Reset();
    Panel(0,0,Width,Height,Veil);
    Plate(X,Y,1200,668,Carbon,14);
    Wash(X,Y,1200,78,Shade,Carbon);
    ChartPrint(X,Y+1,1200,75,.27f,.65f);
    Panel(X,Y,5,78,Brass);
    Mark(A,Y+16,44,Brass);
    Type(TEXT("备料查询"),A+60,Y+39,169,28,Ivory,Heavy);
    const auto Name=[&](const FSourceStep& Part){
        return Part.Item>=0?FogIndex::Title(Part.Item):FogWorks::Plan(Book,Part.Order).Name;
    };
    if(SourcePath.Num()>1)
    {
        const auto Prev=Name(SourcePath[SourcePath.Num()-2]);
        Type(Prev+TEXT("    /    ")+Name(Node),A+249,Y+39,600,20,Paper,Heavy);
    }
    else Type(Name(Node),A+249,Y+39,600,20,Paper,Heavy);
    Box(R+221,Y+17,202,44,TEXT("Esc    返回"),EKeys::Escape);
    LedgerLeaf(A,T,700,472,Shade,IsRaw?Brass:Steel,.15f);
    if(IsRaw)
    {
        const bool Fixed=Route==Fog::Lab||Route==Fog::Campus;
        const int Serial=Route==Fog::Campus?Fog::Maize:K==6?Fog::RecordsCase:Fog::CoreCase;
        auto* Survey=Fixed?SiteImage(Route,true):Route?BasinPlan.Get():RidgePlan.Get();
        const float MapW=Fixed?664:535,MapH=Fixed?336:391,L=A+(700-MapW)*.5f,B=T+57+(391-MapH)*.5f;
        Type(Fog::FieldName(Route),A+20,T+29,213,22,Ivory,Heavy);
        Type(Fixed?TEXT("开局放置"):TEXT("可能出产"),A+244,T+29,166,18,Fixed?Moss:Warm,Heavy);
        if(K<6)
        {
            Box(A+448,T+10,108,38,TEXT("<  上一区"),EKeys::Left);
            Box(A+565,T+10,115,38,TEXT("下一区  >"),EKeys::Right);
        }
        Panel(L-2,B-2,MapW+4,MapH+4,SteelPlate);
        if(Survey)DrawTexture(Survey,Left+L*Scale,Top+B*Scale,MapW*Scale,MapH*Scale,0,0,
            Route?1.f:11420.f/18260.f,1,FLinearColor(.74f,.88f,.87f));
        Panel(L,B,MapW,MapH,Opacity(SeaInk,.14f));
        const auto& Spots=FogStock::Sites[Route];
        TArray<FVector2D,TInlineAllocator<8>> MarkerNames;
        for(int I=0;I<Fog::Relay;++I)
        {
            if(Fixed?I!=Serial:(FogWorks::Rotating(I)||FogWorks::Specialty(I)!=K))continue;
            const float PX=L+MapW*(Fixed?(Spots[I].X+5500)/16000.f:.5f+Spots[I].X/11420.f);
            const float PY=B+MapH*(.5f+Spots[I].Y/(Fixed?8100.f:8340.f));
            const float TX=PX+68>L+MapW?PX-63:PX+12;
            float TY=FMath::Clamp(PY,B+15,B+MapH-15);
            for(const auto& Tag:MarkerNames)
                if(FMath::Abs(Tag.X-TX)<55&&FMath::Abs(Tag.Y-TY)<29)TY=Tag.Y+(Tag.Y+46>B+MapH?-30:30);
            MarkerNames.Add(FVector2D(TX,TY));
            Panel(PX-9,PY-9,18,18,Carbon);
            Panel(PX-6,PY-6,12,12,Fixed?Moss:Brass);
            Panel(TX,TY-14,51,28,Carbon);
            const FString Sign=FString::Printf(TEXT("%s%02d"),Fixed?TEXT(""):Route?TEXT("B"):TEXT("C"),I+1);
            Type(Sign,TX,TY,51,18,Fixed?Moss:Warm,Dial,.5f);
        }
        if(Fixed)Type(Fog::FStreet::Landmark(Route,Serial),A+21,T+443,658,18,Moss,Heavy,.5f);
    }
    else if(Job.Usable())
    {
        Type(FogWatch::IsRecipe(Job.Id)?TEXT("升级材料"):TEXT("制作材料"),A+20,T+32,179,21,Ivory,Heavy);
        Type(TEXT("点材料查看来源"),A+212,T+32,222,16,Paper);
        Type(TEXT("库存 / 所需"),A+443,T+32,219,16,Ash,Body,1);
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
        for(int I=0;I<Job.Inputs.Num()&&I<3;++I)
        {
            const auto& Part=Job.Inputs[I];
            const int Owned=Book.Count(Part.Kind),Missing=FMath::Max(0,Part.Count-Owned);
            const float B=T+62+I*98;
            const bool Hot=Over(A+18,B,664,90);
            Panel(A+18,B,664,90,Hot?TabFill:SteelPlate);
            Type(LexToString(I+1),A+29,B+45,34,20,Hot?Warm:Ash,Dial,.5f);
            TileModel(FogStore::Model(Part.Kind),A+70,B+6,101,78,false);
            Type(FogStore::Label(Part.Kind),A+192,B+33,256,21,Ivory,Heavy);
            Type(FogStore::IsPart(Part.Kind)?TEXT("加工配方"):FogStore::IsGear(Part.Kind)?TEXT("装备来源"):TEXT("查看地图"),
                A+192,B+62,233,16,Paper);
            Type(FString::Printf(TEXT("%d / %d"),Owned,Part.Count),A+421,B+33,241,22,Missing?Warm:Moss,Dial,1);
            Type(Missing?FString::Printf(TEXT("还缺 %d 件"),Missing):FString(TEXT("已备齐")),A+421,B+63,241,16,Missing?Warm:Moss,Heavy,1);
            Buttons.Add({{A+18,B},{664,90},Keys[I]});
        }
        Panel(A+20,T+367,660,1,Rule);
        Type(Job.Effect,A+20,T+393,659,17,Paper);
        Type(Job.Cost?TEXT("本步工费   ")+Credit(Job.Cost):FString(TEXT("免工费")),A+20,T+439,300,19,Warm,Heavy);
        Type(Job.Improvement?TEXT("安装至船舱"):FString::Printf(TEXT("每次制成  %d 件"),Job.Amount),A+326,T+439,332,17,Moss,Heavy,1);
    }
    else
    {
        const auto Place=FogIndex::Sources(Book,K);
        Type(TEXT("获得途径"),A+24,T+32,360,21,Ivory,Heavy);
        TileModel(FogStore::Model(K),A+139,T+51,422,214,false);
        Type(Place.Key,A+24,T+293,652,20,Paper,Heavy,.5f);
        FogText::Note(*this,Place.Value,A+36,T+338,628,17,Ash,Body);
        Panel(A+24,T+388,652,1,Rule);
        Type(TEXT("暂无制造配方"),A+24,T+427,652,18,Paper,Heavy,.5f);
    }
    Panel(R,T,424,472,Shade);
    const int Available=K>=0&&K<FogStore::Owned?Book.Count(K):0;
    TileModel(Job.Usable()?Job.Model():FogStore::Model(K),R+14,T+6,111,98,false);
    Type(Name(Node),R+139,T+33,272,22,Ivory,Heavy);
    FString Present;
    if(Job.Improvement)Present=Installed?TEXT("已安装"):TEXT("未安装");
    else if(FogStore::IsBox(K)||FogStore::IsMag(K))
    {
        int Num=0;
        for(int I=FogStore::Mag;I<FogStore::Owned;++I)
            if(FogIndex::Design(I)==K)Num+=Book.Count(I)*(FogStore::IsBox(K)?FogStore::Rounds(I):1);
        Present=FString::Printf(TEXT("库存  %d %s"),Num,FogStore::IsBox(K)?TEXT("发"):TEXT("匣"));
    }
    else if(K>=FogStore::Owned)Present=TEXT("行动物品");
    else Present=FString::Printf(TEXT("库存  %d 件"),Available);
    Type(Present,R+139,T+74,258,18,Moss,Heavy);
    Panel(R+16,T+112,392,1,Rule);
    Type(TEXT("用途与升级"),R+17,T+145,235,19,Ivory,Heavy);
    if(Routes.Num()>4)
    {
        Box(R+247,T+125,67,39,TEXT("<"),EKeys::Up);
        Box(R+332,T+125,69,39,TEXT(">"),EKeys::Down);
    }
    if(Routes.IsEmpty())Type(Job.Improvement?TEXT("船舱设施"):TEXT("没有后续配方"),R+16,T+219,392,17,Ash,Body,.5f);
    for(int I=0;I<4&&Routes.IsValidIndex(Node.FirstUse+I);++I)
    {
        const int Id=Routes[Node.FirstUse+I];
        const auto Result=FogWorks::Plan(Book,Id);
        const float B=T+175+72*I;
        const bool Hot=Over(R+14,B,396,64);
        Panel(R+14,B,396,64,Hot?TabFill:SteelPlate);
        TileModel(Result.Model(),R+19,B+4,74,56,false);
        Type(Result.Name,R+104,B+21,257,18,Hot?Warm:Ivory,Heavy);
        const bool Improve=FogWatch::IsRecipe(Id);
        Type(Improve?TEXT("穿戴升级"):Result.Output==K?TEXT("另一种做法"):TEXT("查看配方"),R+104,B+46,221,15,Paper);
        Type(TEXT(">"),R+364,B+32,32,22,Hot?Warm:Ash,Dial,.5f);
        Buttons.Add({{R+14,B},{396,64},EKeys::F11,Id});
    }
    Panel(A,Y+589,1148,1,Rule);
    const auto* Run=PC->Fog();
    const bool Pin=Job.Id>=0&&Job.Id==Book.Recipe;
    if(IsRaw)Type(Route>=Fog::Tiger?TEXT("开局记录，物品可能已被取走"):TEXT("参考装货记录，可能已被取走"),
        A,Y+626,390,17,Warm,Heavy);
    else if(!Run&&PC->Voyage()->CanEditWatch()&&Job.Usable()&&!Installed&&FogWatch::GoalId(Job.Id))
        Box(A,Y+603,245,47,Pin?TEXT("Z   取消备料"):TEXT("Z   固定备料"),EKeys::Z,Pin);
    else Type(Run?TEXT("行动中只可查询"):TEXT("Esc   逐层返回"),A,Y+626,320,17,Paper);
    const FString Goal=FogWorks::ShortGoal(Book,Run?&Run->Player():nullptr,INDEX_NONE,Run&&Run->R().bPractice);
    Type(Goal.IsEmpty()?FString(TEXT("暂未固定配方")):TEXT("备料    ")+Goal,A+380,Y+626,765,18,Goal.IsEmpty()?Ash:Moss,Heavy,1);
}
