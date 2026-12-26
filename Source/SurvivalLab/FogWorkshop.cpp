#include "FogWorkshop.h"
#include "FogCareer.h"

namespace FogWorks
{
    using namespace FogStore;
    static_assert(FogWatch::GoalId(Last-1)&&!FogWatch::GoalId(Last));

    int Specialty(int CacheId)
    {
        // Shared with MakeCache. These are historical packing lists, not
        // current inventories. Never expose whether a rival has already visited.
        switch(CacheId)
        {
            case 0: case 24: case 25:return 1;
            case 1: case 6: case 10: case 13:return 0;
            case 2: case 5: case 14: case 27:return 3;
            case 8: case 11: case 18: case 21:return 2;
            case 17: case 20: case 30:return 4;
            case 28: case 29: case 31:return 5;
            default:return INDEX_NONE;
        }
    }
    FString SiteCodes(int K,int Map)
    {
        if(K<0||K>=6||(Map!=0&&Map!=1))return {};
        FString Codes;
        for(int I=0;I<Fog::Relay;++I)
        {
            if(Rotating(I)||Specialty(I)!=K)continue;
            if(!Codes.IsEmpty())Codes+=TEXT("  ");
            Codes+=FString::Printf(TEXT("%c%02d"),Map?TCHAR('B'):TCHAR('C'),I+1);
        }
        return Codes;
    }
    FString Supply(int K,int Map)
    {
        if(IsPart(K))return TEXT("船上加工或拆解装备");
        if(IsGear(K))return GradeOf(K)==1?TEXT("市场购买或行动搜取"):TEXT("穿戴升级或行动搜取");
        if(K<0||K>=Device)return TEXT("暂无已知来源");
        if(Map==Fog::Lab&&K==6)return TEXT("开局放置    实验室 10 档案机房");
        if(Map==Fog::Lab&&K==7)return TEXT("开局放置    实验室 18 核心机柜");
        if(Map==Fog::Campus&&K==5)return TEXT("开局放置    校区 18 远岬站玉米货柜");
        if(K==7)return TEXT("可能出产    到站补给、高危区");
        if(K==6)return TEXT("可能出产    中心货区、到站补给");
        const auto Sites=SiteCodes(K,Map);
        if(Sites.IsEmpty())return TEXT("本区暂无标记");
        return (Map?FString(TEXT("沉泵湾  可能出产  ")):FString(TEXT("北岭  可能出产  ")))+Sites;
    }
    FString Uses(int K)
    {
        static const TCHAR* Usage[]={
            TEXT("布卷、密封扣、现场急救包"),TEXT("换取扣件、装备升级与订单"),
            TEXT("个人机、稳压模块、现场急救包"),TEXT("镜组、长波探头与装备升级"),
            TEXT("镜组、救援内衬与装备升级"),TEXT("稳压模块、快接线圈与升级"),
            TEXT("保温隔层、精制装备"),TEXT("甲板织机、精制装备")};
        static const TCHAR* PartUse[]={TEXT("背包、胸挂、面罩与防潮架"),TEXT("装具锁扣、加固保险箱与甲板织机"),
            TEXT("通话耳机、密封箱与甲板织机"),TEXT("通话耳机、面罩与防潮架")};
        return IsPart(K)?PartUse[K-Parts]:K>=0&&K<Device?Usage[K]:TEXT("");
    }
    int ComponentJob(int K){return IsPart(K)?First+K-Parts:INDEX_NONE;}
    int Recycle(int K)
    {
        if(!IsGear(K)||SlotOf(K)==Primary)return INDEX_NONE;
        return Salvage+K;
    }
    FJob Plan(const FFogLedger& L,int Key)
    {
        FJob J;
        auto Make=[&](int K,int Fee,std::initializer_list<FInput> List,const TCHAR* Why=nullptr)
        {
            J.Output=K;J.Name=Label(K);J.Cost=Fee;
            for(const auto& I:List)J.Inputs.Add(I);
            J.Effect=Why?FString(Why):IsGear(K)?Effect(SlotOf(K),GradeOf(K)):Uses(K);
        };
        if(IsMedical(Key))
        {
            const int K=FirstCare+Key-Medical;
            switch(K)
            {
                case CareGauze:Make(K,30,{{0,1}});J.Amount=3;break;
                case CareSeal:Make(K,95,{{Cloth,1}});J.Amount=2;break;
                case CareBrace:Make(K,60,{{Cloth,1},{Clasps,1}});J.Amount=2;break;
                case Patch:Make(K,85,{{0,1},{1,1}});J.Amount=2;break;
                case CareFlush:Make(K,85,{{1,1}});J.Amount=2;break;
                default:return J;
            }
            J.Effect=Product(K).Effect;
        }
        else if(Key>=Salvage)
        {
            const int K=Key-Salvage;
            if(Recycle(K)!=Key)return J;
            const int R=GradeOf(K),S=SlotOf(K);
            // Basic webbing gives loose fibre. Reclaimed electronics and lenses
            // need a bench service so buying cheap donors does not skip all costs.
            const bool Fabric=S==Pack||S==Vest||(S==Rig&&R==1);
            const int Output=Fabric?(R==1?0:Cloth):S==Headset?Regulator:S==Mask?Optics:Clasps;
            // Even the best rotating order buys two spools for only 780 CR.
            const int Fee=R!=1?0:Fabric?20:S==Headset?480:S==Mask?420:0;
            Make(Output,Fee,{{K,1}},!Fee?TEXT("回收可用材料，免加工费"):
                Fabric?TEXT("拆下织带并重新绕线，原件消耗"):
                S==Headset?TEXT("取出旧电路重新校准，原件消耗"):
                TEXT("回收视窗并重新研磨，原件消耗"));
            J.Name=Label(K);J.Amount=(R==3||(S==Safe&&R==1))?2:1;
        }
        else if(FogWatch::IsRecipe(Key))
        {
            const auto& P=Pattern(SlotOf(Key),GradeOf(Key));
            Make(Key,P.Cost,{{Key-1,1},{P.A,P.Need},{P.B,1}});
        }
        else if(Key>=Device&&Key<Gear)
        {
            const auto& P=Fog::Recipe(Key-Device);
            Make(Key,0,{{P.A,P.Qty},{P.B,1}},P.Effect);
        }
        else switch(Key)
        {
            case First:Make(Cloth,35,{{0,(L.Workshop&Loom)?1:2}});break;
            case First+1:Make(Clasps,55,{{0,1},{1,1}},TEXT("用邮戳兑换旧扣件，重新包边"));break;
            case First+2:Make(Regulator,90,{{2,1},{5,1}});break;
            case First+3:Make(Optics,90,{{3,1},{4,1}});break;
            case First+4:Make(Kind(Pack,2),80,{{Cloth,1},{Clasps,1}});break;
            case First+5:Make(Kind(Rig,2),120,{{Cloth,1},{Clasps,1},{2,1}});break;
            case First+6:Make(Kind(Headset,2),135,{{Regulator,1},{Optics,1}});break;
            case First+7:Make(Kind(Mask,2),90,{{Cloth,1},{Optics,1}});break;
            case First+8:Make(Kind(Safe,2),470,{{Regulator,1},{Clasps,2},{6,1}});break;
            case First+9:
                J.Name=TEXT("舱壁防潮架");J.Effect=TEXT("储物柜容量增加 16 格");
                J.Improvement=Rack;J.Inputs={{Cloth,1},{Optics,1},{6,1}};J.Cost=280;break;
            case First+10:
                J.Name=TEXT("甲板织机");J.Effect=TEXT("每卷布只需 1 个线轴");
                J.Improvement=Loom;J.Inputs={{Regulator,1},{Clasps,1},{7,1}};J.Cost=360;break;
            default:return J;
        }
        J.Id=Key;return J;
    }
    FJob Combine(const FFogLedger& L,const FJob& Original)
    {
        if((Original.Id<First+RawCount||Original.Id>=Last)&&!IsMedical(Original.Id))return {};
        FJob Order=Original;
        Order.Inputs.Reset();
        auto Take=[&](int K,int Amount)
        {
            if(Amount<=0)return;
            for(auto& I:Order.Inputs)if(I.Kind==K){I.Count+=Amount;return;}
            Order.Inputs.Add({K,Amount});
        };
        bool Processing=false;
        for(const FInput& I:Original.Inputs)
        {
            const int Missing=IsPart(I.Kind)?FMath::Max(0,I.Count-L.Count(I.Kind)):0;
            Take(I.Kind,I.Count-Missing);
            if(!Missing)continue;
            const auto Process=Plan(L,ComponentJob(I.Kind));
            if(!Process.Usable()||Process.Output!=I.Kind||Process.Amount!=1)return {};
            for(auto Raw:Process.Inputs)Take(Raw.Kind,Raw.Count*Missing);
            Order.Cost+=Process.Cost*Missing;
            Processing=true;
        }
        return Processing?Order:FJob{};
    }
    TArray<FMaterial> Materials(const FFogLedger& L,const FJob& Job)
    {
        TArray<FMaterial> Rows;
        if(!Job.Usable()||Job.IsSalvage())return Rows;
        for(int I=0;I<Job.Inputs.Num();++I)
        {
            const auto& In=Job.Inputs[I];
            auto Source=[&](int K,int Amount,int Used)
            {
                int Slot=Rows.IndexOfByPredicate([K](const FMaterial& M){return M.Kind==K;});
                if(Slot<0){Slot=Rows.AddDefaulted();Rows[Slot].Kind=K;}
                auto& R=Rows[Slot];
                R.Nominal+=Amount;
                R.Used+=Used;
                R.Feeds.AddUnique(I);
            };
            if(!IsPart(In.Kind)){Source(In.Kind,In.Count,In.Count);continue;}
            const auto Part=Plan(L,ComponentJob(In.Kind));
            const int Short=FMath::Max(0,In.Count-L.Count(In.Kind));
            for(const auto& Raw:Part.Inputs)Source(Raw.Kind,Raw.Count*In.Count,Raw.Count*Short);
        }
        return Rows;
    }

    TArray<int> Destinations(const FFogLedger& L,int Item,int Except)
    {
        TArray<int> To;
        if(Item<0)return To;
        auto Add=[&](int Id)
        {
            if(Id==Except)return;
            const auto Job=Plan(L,Id);
            for(const auto& I:Job.Inputs)
                if(I.Kind==Item){To.AddUnique(Id);break;}
        };
        if(IsGear(Item))
        {
            if(GradeOf(Item)<3&&FogWatch::IsRecipe(Item+1))Add(Item+1);
            return To;
        }
        for(int I=First;I<Last;++I)Add(I);
        for(int K=FirstCare;K<EndCare;++K)if(FogWatch::MedicalGoal(MedicalJob(K)))Add(MedicalJob(K));
        if(Item<Device)
        {
            for(int K=Device;K<Gear;++K)Add(K);
            for(int K=Gear;K<Mag;++K)if(FogWatch::IsRecipe(K))Add(K);
        }
        return To;
    }

    int FJob::ValueIn()const
    {
        int Sum=Cost;
        for(const auto& I:Inputs)Sum+=Resale(I.Kind)*I.Count;
        return Sum;
    }
    int FJob::ValueOut()const{return Amount*Resale(Output);}
    int FJob::Model()const
    {
        if(IsSalvage())return FogStore::Model(Inputs[0].Kind);
        return Improvement?Improvement==Rack?47:48:FogStore::Model(Output);
    }
    FString FJob::Missing(const FFogLedger& L)const
    {
        if(!Usable())return TEXT("选择一项工单");
        if(Improvement&L.Workshop)return TEXT("船舱已安装");
        for(const auto& I:Inputs)
        {
            const int Short=I.Count-L.Count(I.Kind);
            if(Short>0)return FString::Printf(TEXT("还缺 %s × %d"),*Label(I.Kind),Short);
        }
        if(L.Credits<Cost)return FString::Printf(TEXT("还缺 %d CR"),Cost-L.Credits);
        return {};
    }
    int Held(const FFogLedger& L,int K,const FFogRunner* Bag)
    {
        if(K<0||K>=Owned)return 0;
        int N=L.Count(K);
        if(!Bag)return N;
        if(K<Device)N+=Bag->Count(K);
        if(IsGear(K))
        {
            for(int Item:Bag->Spares)if(Item==K)++N;
            const int Slot=SlotOf(K);
            if(Bag->Worn.Rank[Slot]==GradeOf(K)&&!(Slot==Safe&&L.Count(K)))++N;
        }
        return N;
    }
    int Need(const FFogLedger& L,int K,const FFogRunner* Bag)
    {
        if(L.Recipe<0||K<0||K>=Owned)return 0;
        int Qty=0;
        const FJob Job=Plan(L,L.Recipe);
        for(auto I:Job.Inputs)
        {
            if(I.Kind==K)Qty+=I.Count;
            if(!IsPart(I.Kind)||K>=Device)continue;
            const int Short=I.Count-Held(L,I.Kind,Bag);
            if(Short<=0)continue;
            const FJob Source=Plan(L,ComponentJob(I.Kind));
            for(auto P:Source.Inputs)if(P.Kind==K)Qty+=P.Count*Short;
        }
        return Qty;
    }
    int NextLead(const FFogLedger& L,const FFogRound& S,const FFogRunner& W,const FVector& Here)
    {
        if(L.Recipe<0)return INDEX_NONE;
        bool Missing[Device]={};
        for(int K=0;K<Device;++K)Missing[K]=Need(L,K,&W)>Held(L,K,&W);
        // Only the public packing list, layout and the player's own visits are
        // inputs. A rival can empty the case while the player is on the way.
        TArray<int32,TInlineAllocator<32>> Leads;
        for(const auto& C:S.Caches)
        {
            int Listed=Specialty(C.Serial);
            // District manifests override some of the ordinary case labels.
            // Use the published initial placement, not rival activity or current contents.
            if(S.MapId==Fog::Lab)
            {
                if(C.Serial==Fog::RecordsCase)Listed=6;
                else if(C.Serial==Fog::CoreCase)Listed=7;
                else if(C.Position.X<S.StreetBase().X+320)Listed=FMath::Min(Listed,3);
            }
            if(S.MapId==Fog::Campus&&C.Serial==Fog::Maize)Listed=5;
            if(Listed>=0&&Missing[Listed]&&!W.Visited.Contains(C.Serial))Leads.Add(C.Serial);
        }
        if(Leads.IsEmpty())return INDEX_NONE;
        Leads.Sort([&](int A,int B)
        {
            const double DA=FVector::DistSquared2D(Here,S.Cache(A)->Position);
            const double DB=FVector::DistSquared2D(Here,S.Cache(B)->Position);
            return DA==DB?A<B:DA<DB;
        });
        return Leads[(Leads.IndexOfByKey(S.MarkNode)+1)%Leads.Num()];
    }
    FString ShortGoal(const FFogLedger& L,const FFogRunner* Bag,int Match,bool Practice)
    {
        if(L.Recipe<0)return {};
        const auto J=Plan(L,L.Recipe);
        if(!J.Usable())return {};
        auto For=[&](int K)
        {
            return FString::Printf(TEXT("%s   ·   %s  %d/%d"),*J.Name,*Label(K),Held(L,K,Bag),Need(L,K,Bag));
        };
        if(Match>=0)return Need(L,Match,Bag)>0?For(Match):FString();
        for(int I=0;I<Device;++I)if(Held(L,I,Bag)<Need(L,I,Bag))return For(I);
        for(auto I:J.Inputs)
        {
            if(Held(L,I.Kind,Bag)>=I.Count)continue;
            if(IsPart(I.Kind))return J.Name+TEXT("   ·   加工")+Label(I.Kind);
            return For(I.Kind);
        }
        if(L.Credits<J.Cost)return FString::Printf(TEXT("%s   ·   还差 %d CR"),*J.Name,J.Cost-L.Credits);
        if(J.Id>=Device&&J.Id<Gear&&L.Standing()<Fog::Recipe(J.Id-Device).Level)
            return J.Name+TEXT("   ·   完成委托提升声望");
        if(Bag&&Practice)return J.Name+TEXT("    /    演练物资不带出");
        return J.Name+(Bag?TEXT("    /    材料已齐，撤离后制作"):TEXT("    /    材料已齐"));
    }

    bool Preview(const UFogVoyage& V,const FJob& Job,FFogLedger& Next,FString& Reason)
    {
        const auto& L=V.Ledger;
        Next=L;Reason.Reset();
        if(!V.CanEditWatch()){Reason=TEXT("完成本次行动后再使用工坊");return false;}
        if((Job.Id<First||Job.Id>=Last)&&!Job.IsSalvage()&&!IsMedical(Job.Id)){Reason=TEXT("选择加工、制造、回收或改造");return false;}
        Reason=Job.Missing(L);
        if(!Reason.IsEmpty())return false;
        auto Change=[&](int K,int Delta)
        {
            if(IsCare(K))Next.Units(K)+=Delta;
            else if(K<Device)Next.Stock[K]+=Delta;
            else if(IsPart(K))Next.Parts[K-Parts]+=Delta;
            else if(IsGear(K))Next.Units(K)+=Delta;
        };
        for(auto I:Job.Inputs)
        {
            if(!IsGear(I.Kind)){Change(I.Kind,-I.Count);continue;}
            const int Slot=SlotOf(I.Kind);
            const bool Reserved=V.Selected.Rank[Slot]==GradeOf(I.Kind);
            for(int Piece=0;Piece<I.Count;++Piece)
            {
                // Salvage one unreserved piece, never the vest plus its inserts.
                bool Done=false;
                auto Try=[&](FFogSpec State)
                {
                    if(Done||State.Seated>=0||State.HasFittings()||State.Sight||State.Loaded())return;
                    auto Candidate=Next;
                    if(!Candidate.Withdraw(I.Kind,State))return;
                    if(Reserved&&!Candidate.HasPiece(I.Kind,V.Selected.Details[Slot]))return;
                    Next=MoveTemp(Candidate);Done=true;
                };
                for(int Index=0;!Done&&Index<Next.Shelves.Num();++Index)
                    if(Next.Shelves[Index].Kind==I.Kind)Try(Next.Shelves[Index].State);
                for(int Index=0;!Done&&Index<Next.WaitingDetails.Num();++Index)
                    if(Next.WaitingDetails[Index].Kind==I.Kind)Try(Next.WaitingDetails[Index].State);
                if(!Done)Try({});
                if(!Done)
                {
                    Reason=Reserved&&Next.Count(I.Kind)==1?TEXT("已选入配装，先卸下或换一件"):TEXT("请先卸下插板或恢复原装");
                    return false;
                }
            }
        }
        Next.Credits-=Job.Cost;
        if(Job.Improvement)Next.Workshop|=Job.Improvement;
        else Change(Job.Output,Job.Amount);
        if(L.Recipe==Job.Id)Next.Recipe=-1;
        if(!Next.Valid()){Reason=TEXT("数量超过工坊上限");return false;}
        Next.Arrange();if(Next.Waiting()>L.Waiting())Next.Arrange(true);
        if(Next.Waiting()>L.Waiting()||!Next.Placed())
        {Reason=TEXT("储物柜放不下成品，请先整理");return false;}
        return true;
    }
}
bool UFogVoyage::Fabricate(int32 Key,int32 ExpectedRevision,bool IncludeProcessing)
{
    Load();
    if(ExpectedRevision!=Ledger.Revision){Report=TEXT("库存已变，请重新核对工单。");return false;}
    const auto Basic=FogWorks::Plan(Ledger,Key);
    const auto Job=IncludeProcessing?FogWorks::Combine(Ledger,Basic):Basic;
    if(!Job.Usable()){Report=TEXT("工单已变，请重新核对。");return false;}
    FFogLedger Next;
    if(!FogWorks::Preview(*this,Job,Next,Report)||!Commit(Next))return false;
    Report=Job.Improvement?Job.Name+TEXT("    已安装"):FString::Printf(TEXT("%s    %s × %d    已入库"),
        Job.IsSalvage()?TEXT("已回收"):TEXT("已制成"),*FogStore::Label(Job.Output),Job.Amount);
    return true;
}
