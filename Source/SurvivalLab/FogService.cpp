#include "FogService.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"

namespace FogService
{
    using namespace FogStore;
    // Public shipping lists, shared by spawning and map suggestions. A manifest
    // is not a peek at a cache. Live contents and rival visits never enter here.
    uint8 BaseKit(int32 Id,int32 Contract)
    {
        if(Id<0||Id>=Fog::Relay)return 0;
        if(Id==0||Id==Contract||Id==1||Id==8||Id==9||Id==13||Id==18||Id==22||Id==26||Id==33)
            return Fog::FieldSet;
        return Id%4==2?Fog::FieldPack:Id%4==3?Fog::LinkUnit:0;
    }
    EManifest Manifest(int32 Id,int32 Contract)
    {
        if(Id<0||Id>=Fog::Relay||Id==0||Id==Contract)return EManifest::None;
        if(Id==2||Id==16||Id==28)return EManifest::Carrier;
        if(Id==4||Id==11||Id==24)return EManifest::Postal;
        if(Id==19||Id==27)return EManifest::Express;
        return EManifest::None;
    }
    int32 GlassStock(int32 Id,int32 Contract,int32 Level)
    {
        if(Id>=Fog::FirstDrop)return Level>0?LensKind(2):INDEX_NONE;
        if(Id==Contract)return INDEX_NONE;
        if(Id==11||Id==24)return LensKind(1);
        return Id==27?LensKind(2):INDEX_NONE;
    }
    FString Listing(const FFogRound& S,int32 Id)
    {
        const int Glass=GlassStock(Id,S.Line.CacheId,S.Level);
        if(Glass==LensKind(1))return TEXT("头盔、陶红弹盒、空匣、港灯点镜");
        if(Glass==LensKind(2))return S.Level?TEXT("巡行插板、霜蓝弹、望潮低倍镜"):TEXT("港勤插板、霜蓝弹、望潮低倍镜");
        switch(Manifest(Id,S.Line.CacheId))
        {
            case EManifest::Carrier:return TEXT("背心、港勤插板");
            case EManifest::Postal:return TEXT("头盔、陶红弹盒与空匣");
            case EManifest::Express:return S.Level?TEXT("巡行插板、霜蓝弹"):TEXT("港勤插板、霜蓝弹");
            default:break;
        }
        const uint8 GearBits=BaseKit(Id,S.Line.CacheId);
        if(GearBits==Fog::FieldSet)return TEXT("背包、主武器与备弹匣");
        if(GearBits&Fog::LinkUnit)return TEXT("主武器与备弹匣");
        if(GearBits&Fog::FieldPack)return TEXT("背包");
        return {};
    }
    int32 Lead(const FFogRound& S,const FFogRunner& W,const FVector& Here,int Page,int Choice,bool Sights)
    {
        TArray<int32,TInlineAllocator<32>> Leads;
        for(const auto& Point:S.Caches)
        {
            const int Id=Point.Serial;
            if(W.Visited.Contains(Id)||(Id>=Fog::Relay&&!Point.bSupply))continue;
            const auto Route=Manifest(Id,S.Line.CacheId);
            const auto Set=BaseKit(Id,S.Line.CacheId);
            bool Valid=false;
            if(Page==0)
            {
                if(W.Worn.Rank[Vest]<=0)Valid=Route==EManifest::Carrier;
                else if(Point.bSupply)Valid=Choice==S.Level;
                else Valid=(Choice==0&&Route==EManifest::Carrier)||(Route==EManifest::Express&&Choice==int(S.Level>0));
            }
            if(Page==1)Valid=Choice==0&&Route==EManifest::Postal;
            if(Page==2)Valid=Sights&&Choice>0?GlassStock(Id,S.Line.CacheId,S.Level)==LensKind(Choice):(Set&Fog::LinkUnit)!=0;
            if(Page==3)Valid=Choice==0?(Set&Fog::LinkUnit)!=0:Choice==1?
                Route==EManifest::Express||Point.bSupply:Route==EManifest::Postal;
            if(Valid)Leads.Add(Id);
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

    const TCHAR* Section(int32 Page)
    {
        static const TCHAR* Labels[]={TEXT("防弹衣"),TEXT("头盔"),TEXT("步枪改装"),TEXT("弹药")};
        return Labels[FMath::Clamp(Page,0,3)];
    }
    int32 ItemForPage(int32 Page){return Page==0?Vest:Page==1?Helmet:Page==2?Primary:INDEX_NONE;}
    bool Match(int32 K,int32 Page,int32 Choice)
    {
        return Page==0?K==PlateKind(Choice+1):Page==3?(IsMag(K)||IsBox(K))&&Family(K)==Choice:
            IsGear(K)&&SlotOf(K)==ItemForPage(Page)&&GradeOf(K)==Choice+1;
    }
    int32 CurrentModel(int32 K,const FFogSpec& State)
    {
        return (State.Mod||State.Sight)&&IsGear(K)&&SlotOf(K)==Primary?
            OutfitModel(Primary,GradeOf(K),State.Mod,State.Sight):Model(K);
    }
    FString Style(int32 Mod)
    {
        return Mod==1?TEXT("穿戴减重 0.68 kg"):Mod==2?TEXT("撤离时每次击败 +90 CR，上限 270"):TEXT("标准重量   ·   无附加收益");
    }
    FString FBill::Label()const
    {
        FString Out;
        if(Units)Out=FString::Printf(TEXT("%s ×%d"),*FogStore::Label(Material),Units);
        if(Extra)Out+=FString::Printf(TEXT("    %s ×%d"),*FogStore::Label(Other),Extra);
        if(Fee)Out+=FString::Printf(TEXT("    %d CR"),Fee);
        return Out.IsEmpty()?TEXT("免费"):Out;
    }
    bool FBill::Pay(FFogLedger& Next,FString& Reason)const
    {
        for(int K:{Material,Other})
        {
            const int Need=K==Material?Units:Extra;
            if(K<0||Need<=0)continue;
            if(Next.Count(K)<Need)
            {
                Reason=FString::Printf(TEXT("还缺 %s ×%d"),*FogStore::Label(K),Need-Next.Count(K));return false;
            }
            Next.Units(K)-=Need;
        }
        if(Next.Credits<Fee)
        {Reason=FString::Printf(TEXT("还缺 %d CR"),Fee-Next.Credits);return false;}
        Next.Credits-=Fee;return true;
    }
    FBill Price(ETask Task,int32 K,const FFogSpec& Spec,int32 Option)
    {
        if(Task==ETask::SetFront||Task==ETask::SetBack||Task==ETask::SetSight||Task>=ETask::SetTail)return {};
        if(Task==ETask::MakeLens)
        {
            if(Option==1)return {Optics,1,Clasps,1,75};
            if(Option==2)return {Optics,2,Regulator,1,170};
            return {};
        }
        if(Task==ETask::Make)
        {
            if(Option==0)return {0,1,1,1,25};
            if(Option==1)return {Cloth,1,Clasps,1,80};
            return {Cloth,2,Regulator,1,180};
        }
        if(Task==ETask::Finish)
        {
            if(Option==1)return {Cloth,1,Clasps,1,120};
            if(Option==2)return {Regulator,1,Optics,1,190};
            return {};
        }
        const bool Shell=Task==ETask::FixShell;
        const auto& Plate=Task==ETask::FixFront?Spec.Front:Spec.Back;
        const int Worn=Shell?Spec.Wear:Plate.Wear;
        if(!Worn)return {};
        const int Rank=Shell&&IsGear(K)?GradeOf(K):Plate.Rank;
        return {Shell?0:1,1+(Worn>48),Rank==3?Clasps:Cloth,Worn>=28?1:0,20+2*Worn};
    }
    // Both sockets transfer a physical object. Loose glass occupies one cell.
    static FFogTile Exchange(FFogSpec& Spec,bool Back,const FFogTile* Incoming,bool Lens)
    {
        if(Lens)
        {
            const int Old=LensKind(Spec.Sight);
            Spec.Sight=Incoming?Incoming->Kind-Lenses+1:0;
            return FFogTile(Old,INDEX_NONE,false);
        }
        auto& Selected=Back?Spec.Back:Spec.Front;
        const FFogInsert Previous=Selected;
        Selected={};
        if(Incoming){Selected.Rank=Incoming->Kind-Plates+1;Selected.Wear=Incoming->State.Wear;}
        FFogTile Out(PlateKind(Previous.Rank),INDEX_NONE,false);
        Out.State.Wear=Previous.Wear;
        return Out;
    }
    bool Submit(UFogVoyage& V,ETask Task,int32 Slot,int32 Option,int32 Tile,int32 Revision)
    {
        V.Load();
        const auto& L=V.Ledger;
        auto Reject=[&](const TCHAR* Text){V.Report=Text;return false;};
        if(!V.CanEditWatch()||V.Suspended()||Revision!=L.Revision)
            return Reject(TEXT("库存已变化，请重新选择。"));
        if(Option<0||Option>2)return false;
        if(Slot!=Vest&&Slot!=Helmet&&FamilySlot(Slot)!=Primary)return false;
        const int Rank=V.Selected.Rank[Slot],K=Kind(Slot,Rank);
        const auto Prior=V.Selected.Details[Slot];
        auto Next=L;
        auto After=Prior;
        const bool Lens=Task==ETask::SetSight;
        const int Mount=int(Task)-int(ETask::SetTail);
        const bool Part=Mount>=0&&Mount<Mounts;
        const bool Personal=Part||Lens;
        const bool Make=Task==ETask::Make||Task==ETask::MakeLens;
        if(Make)
        {
            if(Task==ETask::MakeLens&&(!Option||FamilySlot(Slot)!=Primary))return false;
            if(!Next.Deposit(Task==ETask::MakeLens?LensKind(Option):PlateKind(Option+1)))return Reject(TEXT("库存已满。"));
        }
        else
        {
            if(Rank<=0||V.Selected.Borrowed())return Reject(TEXT("请先穿戴自有装备。"));
            const int Worn=FindPiece(Next.Shelves,K,Prior);
            auto* Target=Next.Wearing.At(Slot);
            if(!Target&&Next.Shelves.IsValidIndex(Worn))Target=&Next.Shelves[Worn];
            if(!Target||Target->Kind!=K||Target->State!=Prior)return Reject(TEXT("装备状态已变化，重新选择后再试。"));
            const bool Rear=Task==ETask::SetBack||Task==ETask::FixBack;
            if(Task==ETask::SetFront||Task==ETask::SetBack||Personal)
            {
                if(FamilySlot(Slot)!=(Personal?Primary:Vest))return false;
                if(Personal&&bool(Option)!=(Tile>=0))return Reject(TEXT("请先取得这件配件。"));
                const int Incoming=Part?Fitting(Mount,Option):Lens?LensKind(Option):PlateKind(Option+1);
                if(Tile!=INDEX_NONE&&(!L.Shelves.IsValidIndex(Tile)||L.Shelves[Tile].Kind!=Incoming))
                    return Reject(TEXT("所选物品不在原位。"));
                const FFogTile* NewPiece=Tile<0?nullptr:&L.Shelves[Tile];
                const auto Old=Part?FFogTile(Fitting(Mount,Prior.Part(Mount)),INDEX_NONE):Exchange(After,Rear,NewPiece,Lens);
                if(Part&&!After.SetPart(Mount,Option))return false;
                if(Part&&After==Prior)return Reject(TEXT("该栏已经是当前选择。"));
                if(After==Prior&&Lens)return Reject(TEXT("当前已使用该款瞄具。"));
                if(After==Prior)return Reject(NewPiece?TEXT("两件插板的状态相同。"):TEXT("所选插槽为空。"));
                Target->State=After;
                if(NewPiece)
                {
                    --Next.Units(NewPiece->Kind);
                    if(Old.Kind!=INDEX_NONE)
                    {
                        auto& Cell=Next.Shelves[Tile];Cell.Kind=Old.Kind;Cell.State=Old.State;
                        ++Next.Units(Cell.Kind);
                    }
                    else Next.Shelves.RemoveAt(Tile);
                }
                else
                {
                    if(!Next.Deposit(Old.Kind,Old.State))return Reject(TEXT("库存已满。"));
                }
            }
            else
            {
                if(Task==ETask::Finish)
                {
                    if(FamilySlot(Slot)!=Primary||Tile!=INDEX_NONE)return false;
                    if(Option==Prior.Mod)return Reject(TEXT("已采用这一方案。"));
                    // The ship can commission one of the legacy designs. The previous insert goes back to stock.
                    if(Prior.Mod&&!Next.Deposit(Fitting(FrontEnd,Prior.Mod)))return Reject(TEXT("仓库放不下原配件。"));
                    After.Mod=Option;
                }
                else if(Task==ETask::FixShell&&(Slot==Vest||Slot==Helmet))After.Wear=0;
                else if(Task==ETask::FixFront&&Slot==Vest)After.Front.Wear=0;
                else if(Task==ETask::FixBack&&Slot==Vest)After.Back.Wear=0;
                else return false;
                if(After==Prior)return Reject(Task==ETask::Finish?TEXT("已采用这一方案。"):TEXT("无需维护。"));
                Target->State=After;
            }
        }
        if(!Price(Task,K,Prior,Option).Pay(Next,V.Report))return false;
        Next.Arrange();
        if(Next.Waiting()>L.Waiting())Next.Arrange(true);
        if(Next.Waiting()>L.Waiting()||!Next.Placed())return Reject(TEXT("没有连续空格，原物件和材料已保留。"));
        if(!V.Commit(Next))return false;
        if(!Make)V.Selected.Details[Slot]=After;
        V.Report=Part?(Option?TEXT("已替换配件。"):TEXT("已卸回仓库。")):Task==ETask::MakeLens?TEXT("瞄具已入库。"):Lens?
            (Option?TEXT("瞄具已装好。"):TEXT("瞄具已入库，恢复机瞄。")):Task==ETask::Make?TEXT("插板已入库。"):Task==ETask::Finish?TEXT("已保存改装方案。"):
            Task==ETask::SetFront||Task==ETask::SetBack?Tile<0?TEXT("插板已收回仓库。"):TEXT("插板已装好。"):TEXT("已恢复所选部件的耐久。");
        return true;
    }

    bool InField(AFogRun& Run,bool Back,int32 Tile,FString& Result,bool Lens)
    {
        if(!Run.bReady||Run.R().bEnded||Run.R().bAway||Run.R().Runners.IsEmpty())return false;
        auto& W=Run.Player();
        auto Reject=[&](const TCHAR* Reason){Result=Reason;return false;};
        if(!W.IsActive()||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy())
            return Reject(TEXT("请先结束当前动作。"));
        if(!W.bHasPack||!W.Body->Pack())return Reject(TEXT("需要背包接收物品。"));
        if(Lens)return Reject(TEXT("请回舰由枪匠更换瞄具。"));
        const int Slot=Vest;
        if(W.Worn.Rank[Slot]<=0)return Reject(TEXT("请先穿上防弹衣。"));
        if(Tile!=INDEX_NONE&&(!W.Layout.IsValidIndex(Tile)||!IsPlate(W.Layout[Tile].Kind)))return Reject(TEXT("物品已不在原位。"));
        const auto* Bag=W.Body->Pack();
        auto Next=W;
        const FFogTile* Incoming=Tile<0?nullptr:&W.Layout[Tile];
        auto& Spec=Next.Worn.Details[Slot];
        const auto Previous=Exchange(Spec,Back,Incoming,false);
        if(Spec==W.Worn.Details[Slot])return Reject(Incoming?TEXT("插板状态相同。"):TEXT("插槽为空。"));
        if(Incoming)
        {
            if(!Next.Spares.RemoveSingle(Incoming->Kind))return Reject(TEXT("未找到物品。"));
            if(Previous.Kind==INDEX_NONE)Next.Layout.RemoveAt(Tile);
        }
        if(Previous.Kind!=INDEX_NONE)
        {
            const auto Condition=Previous.State;
            const int Old=Previous.Kind;
            Next.Spares.Add(Old);
            if(Incoming)
            {
                Next.Layout[Tile].Kind=Old;
                Next.Layout[Tile].State=Condition;
            }
            else
            {
                FFogGrid Space(BagWidth,Bag->Capacity);
                if(!Space.Restore(W.Layout)||!Space.Insert(Old))return Reject(TEXT("背包没有连续的 2×2 格。"));
                Space.Tiles.Last().State=Condition;
                Next.Layout=MoveTemp(Space.Tiles);
            }
        }
        FFogGrid Grid(BagWidth,Bag->Capacity);
        if(!Run.FitBag(Next,Grid)||Next.Layout!=Grid.Tiles)return Reject(TEXT("格位有变，已保留原配装。"));
        if(Bag->Kg()-Bag->CargoKg+.1f*Next.KgTenths()>Bag->MaxKg+.0001f)return Reject(TEXT("卸下会超重，原配装已保留。"));
        W=MoveTemp(Next);
        Run.ApplyCargo(W);
        const int Mounted=PlateKind((Back?W.Worn.Details[Vest].Back:W.Worn.Details[Vest].Front).Rank);
        W.Body->ItemCue(Previous.Kind!=INDEX_NONE?Previous.Kind:Mounted,true);
        Result=Tile<0?TEXT("插板已收进背包。"):Back?TEXT("后板已装好。"):TEXT("前板已装好。");
        return true;
    }

    bool PickSupply(AFogRun& Run,int32 Type,FString& Result)
    {
        if(!Run.bReady||Run.R().bEnded||Run.R().bAway||Run.R().Runners.IsEmpty()||Type<0||Type>=Families)return false;
        auto& W=Run.Player();
        if(!W.IsActive()||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy()||!W.bEquipped)
        {Result=TEXT("需要已装备的主武器和空闲状态。");return false;}
        auto& Rack=W.Worn.Pouches;
        int Chosen=INDEX_NONE;
        for(int I=0;I<Rack.Num();++I)
            if(IsMag(Rack[I])&&Rounds(Rack[I])&&Family(Rack[I])==Type&&
                (Chosen<0||Rounds(Rack[I])>Rounds(Rack[Chosen])))Chosen=I;
        if(Chosen<0){Result=TEXT("快取区没有首发为该弹种的弹匣。");return false;}
        if(W.bLoanMagazine){Result=TEXT("救济配装不支持更换方案。");return false;}
        W.NextSupply=Rack[Chosen];
        Result=FString(Series(Type).Name)+TEXT("   ·   回到行动后按 R 切换");
        return true;
    }
}
