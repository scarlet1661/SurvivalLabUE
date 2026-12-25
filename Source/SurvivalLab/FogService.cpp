#include "FogService.h"
#include "FogAmounts.h"
#include "FogFitNote.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"

namespace FogService
{
    using namespace FogStore;
    // Public shipping lists, shared by spawning and map suggestions. A manifest
    // is not a peek at a cache. Live contents and rival visits never enter here.
    uint8 BaseKit(int32 Id,const FFogRound& S)
    {
        if(Id<0||Id>=Fog::Relay)return 0;
        if(S.MapId!=Fog::Lab&&Id==6)return 0;
        if(Id==0||Id==S.Line.CacheId||Id==1||Id==8||Id==9||Id==13||Id==18||Id==22||Id==26||Id==33||
            (S.MapId!=Fog::Lab&&Id==7))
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
    int32 ExpressPlate(int32 Id,int32 Level)
    {
        return PlateKind(Id>=Fog::FirstDrop&&Level==2?3:Level?2:1);
    }
    int32 GlassStock(int32 Id,int32 Contract,int32 Level)
    {
        if(Id>=Fog::FirstDrop)return Level>0?LensKind(2):INDEX_NONE;
        if(Id==Contract)return INDEX_NONE;
        if(Id==11||Id==24)return LensKind(1);
        return Id==27?LensKind(2):INDEX_NONE;
    }
    int32 LooseFitting(const FFogRound& S,int32 Id)
    {
        // A finite shipment split across side caches. The marks are public
        // dispatch data. Taking an item or moving the mail never re-rolls it.
        static constexpr int Stops[]={7,14,17,20,21,25,29,32};
        static_assert(UE_ARRAY_COUNT(Stops)==2*Mounts);
        const int Offset=int((uint32(S.Seed)>>4)%UE_ARRAY_COUNT(Stops))+3*S.MapId;
        for(int N=0;N<int(UE_ARRAY_COUNT(Stops));++N)
            if(Id==Stops[N])return Fittings+(N+Offset)%int(UE_ARRAY_COUNT(Stops));
        return INDEX_NONE;
    }
    FString Listing(const FFogRound& S,int32 Id)
    {
        const int Piece=LooseFitting(S,Id);
        if(Piece>=0)
        {
            const uint8 Kit=BaseKit(Id,S);
            const auto Prefix=Kit==Fog::FieldSet?TEXT("背包、主武器、备弹匣、"):
                (Kit&Fog::LinkUnit)?TEXT("主武器、备弹匣、"):(Kit&Fog::FieldPack)?TEXT("背包、"):TEXT("");
            return FString(Prefix)+Label(Piece);
        }
        const int Glass=GlassStock(Id,S.Line.CacheId,S.Level);
        if(Glass==LensKind(1))return TEXT("头盔、双口径陶红弹与空匣、港灯点镜");
        if(Id>=Fog::FirstDrop||Manifest(Id,S.Line.CacheId)==EManifest::Express)
            return Label(ExpressPlate(Id,S.Level))+(Glass==LensKind(2)?TEXT("、霜蓝弹、望潮低倍镜"):TEXT("、霜蓝弹"));
        switch(Manifest(Id,S.Line.CacheId))
        {
            case EManifest::Carrier:return TEXT("背心、港勤插板");
            case EManifest::Postal:return TEXT("头盔、双口径陶红弹与空匣");
            default:break;
        }
        const uint8 GearBits=BaseKit(Id,S);
        if(GearBits==Fog::FieldSet)return TEXT("背包、主武器与备弹匣");
        if(GearBits&Fog::LinkUnit)return TEXT("主武器与备弹匣");
        if(GearBits&Fog::FieldPack)return TEXT("背包");
        return {};
    }
    int32 Lead(const FFogRound& S,const FFogRunner& W,const FVector& Here,int Page,int Choice,bool Sights,int Mount)
    {
        TArray<int32,TInlineAllocator<32>> Leads;
        for(const auto& Point:S.Caches)
        {
            const int Id=Point.Serial;
            if(W.Visited.Contains(Id)||(Id>=Fog::Relay&&!Point.bSupply))continue;
            const auto Route=Manifest(Id,S.Line.CacheId);
            const auto Set=BaseKit(Id,S);
            bool Valid=false;
            if(Page==0)
            {
                if(W.Worn.Rank[Vest]<=0)Valid=Route==EManifest::Carrier;
                else if(Point.bSupply)Valid=Choice==S.Level;
                else Valid=(Choice==0&&Route==EManifest::Carrier)||(Route==EManifest::Express&&Choice==int(S.Level>0));
            }
            if(Page==1)Valid=Choice==0&&Route==EManifest::Postal;
            if(Page==2)
            {
                if(Sights&&Choice>0)Valid=GlassStock(Id,S.Line.CacheId,S.Level)==LensKind(Choice);
                else if(!Sights&&Fitting(Mount,Choice)>=0)Valid=LooseFitting(S,Id)==Fitting(Mount,Choice);
                else Valid=(Set&Fog::LinkUnit)!=0;
            }
            if(Page==3&&Choice>=Families)Valid=Choice==Families+1?Route==EManifest::Express||Point.bSupply:
                Choice==Families+2&&Route==EManifest::Postal;
            else if(Page==3)Valid=Choice==0?(Set&Fog::LinkUnit)!=0:Choice==1?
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
        return Page==0?K==PlateKind(Choice+1):Page==3?(IsMag(K)||IsBox(K))&&AmmoKey(K)==Choice:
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
        TArray<FString,TInlineAllocator<3>> CostLines;
        if(Units)CostLines.Add(FString::Printf(TEXT("%s ×%d"),*FogAmount::Name(FogStore::Label(Material)),Units));
        if(Extra)CostLines.Add(FString::Printf(TEXT("%s ×%d"),*FogAmount::Name(FogStore::Label(Other)),Extra));
        if(Fee)CostLines.Add(FString::Printf(TEXT("%d CR"),Fee));
        return CostLines.IsEmpty()?FString(TEXT("免费")):FString::Join(CostLines,TEXT("    "));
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
    bool Submit(UFogVoyage& V,ETask Task,int32 Slot,int32 Option,int32 Tile,int32 Revision,FString* PreviewIssue)
    {
        if(!PreviewIssue)V.Load();
        FString& Feedback=PreviewIssue?*PreviewIssue:V.Report;
        const auto& L=V.Ledger;
        auto Reject=[&](const TCHAR* Text){Feedback=Text;return false;};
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
        const bool IsPlateSlot=Task==ETask::SetFront||Task==ETask::SetBack;
        const auto Position=[&]()->FString
        {
            if(Personal||IsPlateSlot)return FogFitNote::Target(Slot,Personal?(Lens?FFogGunTarget::Glass:Mount):int(Task==ETask::SetBack),V.Selected);
            return FogStore::Name(Slot);
        };
        if(Make)
        {
            if(Task==ETask::MakeLens&&(!Option||FamilySlot(Slot)!=Primary))return false;
            if(!Next.Deposit(Task==ETask::MakeLens?LensKind(Option):PlateKind(Option+1)))return Reject(TEXT("库存已满。"));
        }
        else
        {
            if(Rank<=0||V.Selected.Borrowed())
            {
                Feedback=FogFitNote::Reject(Position(),TEXT("先装备自有")+FString(FogStore::Name(Slot)));return false;
            }
            const int Worn=FindPiece(Next.Shelves,K,Prior);
            auto* Target=Next.Wearing.At(Slot);
            if(!Target&&Next.Shelves.IsValidIndex(Worn))Target=&Next.Shelves[Worn];
            if(!Target||Target->Kind!=K||Target->State!=Prior)return Reject(TEXT("装备状态已变化，重新选择后再试。"));
            const bool Rear=Task==ETask::SetBack||Task==ETask::FixBack;
            if(Task==ETask::SetFront||Task==ETask::SetBack||Personal)
            {
                const FString Site=Position();
                auto Block=[&](const FString& Cause){Feedback=FogFitNote::Reject(Site,Cause);return false;};
                if(FamilySlot(Slot)!=(Personal?Primary:Vest))return Block(TEXT("部件不匹配"));
                const int Incoming=Part?Fitting(Mount,Option):Lens?LensKind(Option):PlateKind(Option+1);
                if(Personal&&bool(Option)!=(Tile>=0))return Block(Option?TEXT("储物柜缺")+Label(Incoming):TEXT("请先取消选择"));
                if(Tile!=INDEX_NONE&&(!L.Shelves.IsValidIndex(Tile)||L.Shelves[Tile].Kind!=Incoming))
                    return Block(TEXT("物品已移动"));
                const FFogTile* NewPiece=Tile<0?nullptr:&L.Shelves[Tile];
                const auto Old=Part?FFogTile(Fitting(Mount,Prior.Part(Mount)),INDEX_NONE):Exchange(After,Rear,NewPiece,Lens);
                if(Part&&!After.SetPart(Mount,Option))return false;
                if(After==Prior)return Block(!NewPiece?TEXT("插槽为空"):Personal?TEXT("已装同款"):TEXT("等级与耐久相同"));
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
                    if(!Next.Deposit(Old.Kind,Old.State))return Block(TEXT("储物柜已满"));
                }
            }
            else
            {
                if(Task==ETask::Finish)
                {
                    if(FamilySlot(Slot)!=Primary||Tile!=INDEX_NONE)return false;
                    if(Option==Prior.Mod)return Reject(TEXT("已采用这一方案。"));
                    // The ship can commission one of the legacy designs. The previous insert goes back to stock.
                    if(Prior.Mod&&!Next.Deposit(Fitting(FrontEnd,Prior.Mod)))return Reject(TEXT("储物柜放不下原配件"));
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
        if(!Price(Task,K,Prior,Option).Pay(Next,Feedback))return false;
        Next.Arrange();
        if(Next.Waiting()>L.Waiting())Next.Arrange(true);
        if(Next.Waiting()>L.Waiting()||!Next.Placed())
        {
            const FString Why=FogFitNote::LockerSpace(Next);
            Feedback=Make?Why+TEXT("，材料未扣"):FogFitNote::Reject(Position(),Why);
            return false;
        }
        if(PreviewIssue){PreviewIssue->Reset();return true;}
        if(!V.Commit(Next))return false;
        if(!Make)V.Selected.Details[Slot]=After;
        V.Report=Part?(Option?TEXT("已替换配件。"):TEXT("已卸回储物柜。")):Task==ETask::MakeLens?TEXT("瞄具已入库。"):Lens?
            (Option?TEXT("瞄具已装好。"):TEXT("瞄具已入库，恢复机瞄。")):Task==ETask::Make?TEXT("插板已入库。"):Task==ETask::Finish?TEXT("已保存改装方案。"):
            Task==ETask::SetFront||Task==ETask::SetBack?Tile<0?TEXT("插板已收回储物柜"):TEXT("插板已装好。"):TEXT("已恢复所选部件的耐久。");
        return true;
    }

    // Both menu operations and direct drops operate on the exact physical
    // piece. A null incoming piece explicitly unmounts a socket.
    static bool FieldReady(AFogRun& Run,FString& Result,int32 RunnerId=0)
    {
        if(!Run.HasAuthority()||!Run.bReady||Run.R().bEnded||Run.R().bAway||!Run.R().Runners.IsValidIndex(RunnerId))
        {Result=TEXT("当前无法整备。");return false;}
        const auto& W=Run.R().Runners[RunnerId];
        if(!W.IsActive()||!W.Body.IsValid()||W.Body->Transit.IsBusy()||
            (W.Activity!=EFogActivity::None&&W.Activity!=EFogActivity::Search))
        {Result=TEXT("请先结束当前动作。");return false;}
        return true;
    }

    // A loose gun or carrier stays in its own cell. Never equip it even
    // temporarily: the worn item and its live magazine have a separate owner.
    bool RefitPack(AFogRun& Run,FFogGunTarget& Target,int32 Socket,const FFogTile* Incoming,FString& Result,bool Preview)
    {
        if(!FieldReady(Run,Result))return false;
        auto& W=Run.Player();
        auto Reject=[&](const TCHAR* Why){Result=Why;return false;};
        const auto* Bag=W.Body->Pack();
        const int Row=W.Layout.IndexOfByKey(Target.Piece);
        const int At=Incoming?W.Layout.IndexOfByKey(*Incoming):INDEX_NONE;
        if(!Target.bInPack||Target.Mount>=0||!Bag||!W.bHasPack||Row<0||(Incoming&&(At<0||Row==At))||
            !W.Spares.Contains(Target.Piece.Kind)||(!Target.Carrier()&&!RifleGun(Target.Piece.Kind))||
            Target.Shell!=Target.Piece.State.Seated||Target.Order!=Target.Piece.State.SeatedLayers)
            return Reject(TEXT("背包物品已变，请重新选择"));
        FFogGunTarget After;
        if(!Target.Preview(Socket,Incoming,After))return Reject(TEXT("配件不匹配或插槽为空"));
        if(After.Piece==Target.Piece)return Reject(TEXT("装配相同"));
        const int Old=Target.Installed(Socket);
        const auto State=Target.Removed(Socket);
        const int Sound=Incoming?Incoming->Kind:Old>=0?Old:Target.Piece.Kind;
        auto Next=W;
        Next.Layout[Row]=After.Piece;
        if(Incoming)
        {
            if(!Next.Spares.RemoveSingle(Incoming->Kind))return Reject(TEXT("原物品已移动"));
            if(Old<0)Next.Layout.RemoveAt(At);
            else Next.Layout[At]=FFogTile(Old,Incoming->Cell,Incoming->bTurned,State);
        }
        if(Old>=0)
        {
            Next.Spares.Add(Old);
            if(!Incoming)
            {
                FFogGrid Space(BagWidth,Bag->Capacity);
                if(!Space.Restore(Next.Layout)||!Space.Insert(Old))return Reject(TEXT("背包空间不足，保留原装配"));
                Space.Tiles.Last().State=State;
                Next.Layout=MoveTemp(Space.Tiles);
            }
        }
        FFogGrid Cells(BagWidth,Bag->Capacity);
        if(!Run.FitBag(Next,Cells)||Cells.Tiles!=Next.Layout||!Next.Layout.Contains(After.Piece))
            return Reject(TEXT("背包格位已变，保留原装配"));
        if(Bag->Kg()-Bag->CargoKg+.1f*Next.KgTenths()>Bag->MaxKg+.0001f)
            return Reject(TEXT("超过背包负重"));
        Result=Socket==FFogGunTarget::Count?TEXT("前后插板已对调"):!Incoming?TEXT("已卸回背包"):
            Old>=0?TEXT("已替换，旧件放回原格"):TEXT("已装入");
        if(Preview)return true;
        W=MoveTemp(Next);
        Target=After;
        Run.ApplyCargo(W);
        W.Body->ItemCue(Sound,true);
        return true;
    }
    bool ReversePlates(AFogRun& Run,FString& Result)
    {
        if(!FieldReady(Run,Result))return false;
        auto& W=Run.Player();
        auto& Coat=W.Worn.Details[Vest];
        if(!W.Worn.Rank[Vest]||!Coat.Loaded()){Result=TEXT("没有可移动的插板。");return false;}
        if(Coat.Front==Coat.Back){Result=TEXT("两面插板等级与耐久相同。");return false;}
        Swap(Coat.Front,Coat.Back);
        W.Body->ItemCue(PlateKind(Coat.Front.Rank?Coat.Front.Rank:Coat.Back.Rank),true);
        Result=Coat.Front.Rank&&Coat.Back.Rank?TEXT("已对调前后插板。"):Coat.Front.Rank?
            TEXT("已移至前胸。"):TEXT("已移至后背。");
        return true;
    }

    int32 FieldSocket(int32 K,const FFogSpec& Target)
    {
        if(IsPlate(K))return Target.Front.Rank&&!Target.Back.Rank?1:0;
        if(IsLens(K))return FFogGunTarget::Glass;
        if(IsFitting(K))return (K-Fittings)/2;
        return INDEX_NONE;
    }

    bool Refit(AFogRun& Run,int32 Slot,int32 Socket,const FFogTile* Incoming,FString& Result,int32 CacheId,bool Preview,int32 RunnerId)
    {
        if(!FieldReady(Run,Result,RunnerId))return false;
        auto& W=Run.R().Runners[RunnerId];
        auto Reject=[&](const FString& Reason)
        {
            Result=FogFitNote::Reject(FogFitNote::Target(Slot,Socket,W.Worn),Reason);
            return false;
        };
        const bool Armor=Slot==Vest,Lens=!Armor&&Socket==FFogGunTarget::Glass;
        if(Armor)
        {
            if(Socket<0||Socket>1||(Incoming&&!IsPlate(Incoming->Kind)))return Reject(TEXT("仅可装插板"));
        }
        else if((Slot!=Primary&&Slot!=OtherPrimary)||Socket<0||Socket>FFogGunTarget::Glass||
            (Incoming&&(Lens?!IsLens(Incoming->Kind):!IsFitting(Incoming->Kind)||(Incoming->Kind-Fittings)/2!=Socket)))
            return Reject(TEXT("配件不匹配"));
        if(W.Worn.Rank[Slot]<=0)return Reject(Armor?TEXT("先穿上防弹衣"):TEXT("先装备主武器"));
        if(Incoming&&!Incoming->State.Valid(Incoming->Kind))return Reject(TEXT("零件状态异常"));
        const bool Search=CacheId!=INDEX_NONE;
        const auto* Bag=W.Body->Pack();
        if(!Bag)return Reject(TEXT("无法读取背包"));
        FFogCache* Bin=Search?Run.R().Cache(CacheId):nullptr;
        int32 At=INDEX_NONE;
        if(Search)
        {
            if(!Incoming||Incoming->Cell<0||!Bin||!Bin->Readable(W)||Run.Near(W)!=CacheId||
                Bin->Conceals(*Incoming)||!Bin->HasExtra(Incoming->Kind,Incoming->State)||
                !Bin->Placement.Contains(*Incoming))
                return Reject(TEXT("物品已移动或未搜出"));
        }
        else if(Incoming)
        {
            At=W.Layout.IndexOfByKey(*Incoming);
            if(!W.bHasPack||At<0)return Reject(TEXT("物品已移动"));
        }

        // Stage the entire exchange before changing either owner. When swapping
        // from the pack, preserve the vacated cell even in a completely full bag.
        auto Next=W;
        auto& Spec=Next.Worn.Details[Slot];
        FFogTile Prior;
        if(Armor||Lens)Prior=Exchange(Spec,Socket==1,Incoming,Lens);
        else
        {
            Prior.Kind=Fitting(Socket,Spec.Part(Socket));
            if(!Spec.SetPart(Socket,Incoming?1+(Incoming->Kind-Fittings)%2:0))return Reject(TEXT("部件无效"));
        }
        if(Spec==W.Worn.Details[Slot])return Reject(!Incoming?TEXT("插槽为空"):Armor?
            TEXT("等级与耐久相同"):TEXT("已装同款"));
        if(!Spec.Valid(Kind(Slot,W.Worn.Rank[Slot])))return Reject(TEXT("配件不匹配"));
        if(At>=0)
        {
            if(!Next.Spares.RemoveSingle(Incoming->Kind))return Reject(TEXT("背包缺少此件"));
            if(Prior.Kind==INDEX_NONE)Next.Layout.RemoveAt(At);
            else Next.Layout[At]=FFogTile(Prior.Kind,Incoming->Cell,Incoming->bTurned,Prior.State);
        }
        if(Prior.Kind!=INDEX_NONE)
        {
            if(!W.bHasPack)return Reject(TEXT("需背包收回旧件"));
            Next.Spares.Add(Prior.Kind);
            if(At<0)
            {
                FFogGrid Space(BagWidth,Bag->Capacity);
                if(!Space.Restore(W.Layout))return Reject(TEXT("背包格位已变"));
                if(!Space.Insert(Prior.Kind))return Reject(TEXT("背包")+FogFitNote::Space(Space,Prior));
                Space.Tiles.Last().State=Prior.State;
                Next.Layout=MoveTemp(Space.Tiles);
            }
        }
        FFogGrid Grid(BagWidth,Bag->Capacity);
        if(!Run.FitBag(Next,Grid)||Next.Layout!=Grid.Tiles)return Reject(TEXT("背包格位已变"));
        const float Excess=Bag->Kg()-Bag->CargoKg+.1f*Next.KgTenths()-Bag->MaxKg;
        if(Excess>.0001f)return Reject(TEXT("背包")+FogFitNote::Weight(Excess));

        const auto Location=Armor?(Socket?TEXT("后背"):TEXT("前胸")):(Slot==W.Worn.PrimaryAt(0)?TEXT("主武器 01"):TEXT("主武器 02"));
        const int Sound=Incoming?Incoming->Kind:Prior.Kind;
        Result=FString::Printf(TEXT("%s    /    %s%s"),Location,Incoming?Prior.Kind>=0?TEXT("替换为 "):TEXT("装入 "):TEXT("取下 "),*Label(Sound));
        if(Preview)return true;
        if(Search)
        {
            const FFogTile Selected=*Incoming;
            Bin->RemoveExtra(Selected.Kind,&Selected.State);
            Bin->Placement.RemoveSingle(Selected);
            Bin->Shelf(Run.MailAt(CacheId));
            if(auto* Point=Run.Node(CacheId))Point->ShowStock(*Bin,CacheId>=Fog::FirstDrop&&!Bin->bSupply);
        }
        W=MoveTemp(Next);
        Run.ApplyCargo(W);
        if(!Armor)
        {
            W.Body->DressOutfit(W.Worn,false,W.OtherMagazine);
            W.Body->RefreshFieldProp();
        }
        W.Body->ItemCue(Sound,true);
        if(Prior.Kind>=0&&(At>=0||Search))Result+=TEXT("    旧件已收回");
        return true;
    }

    bool InField(AFogRun& Run,bool Back,int32 Tile,FString& Result,bool Lens)
    {
        if(!FieldReady(Run,Result))return false;
        const auto& List=Run.Player().Layout;
        if(Tile!=INDEX_NONE&&!List.IsValidIndex(Tile)){Result=TEXT("物品已不在原位。");return false;}
        return Refit(Run,Lens?Primary:Vest,Lens?FFogGunTarget::Glass:int(Back),Tile<0?nullptr:&List[Tile],Result);
    }

    bool PickSupply(AFogRun& Run,int32 Type,FString& Result)
    {
        if(!Run.bReady||Run.R().bEnded||Run.R().bAway||Run.R().Runners.IsEmpty()||Type<0||Type>=RoundKinds)return false;
        auto& W=Run.Player();
        if(!W.IsActive()||!W.Body.IsValid()||W.Activity!=EFogActivity::None||W.Body->Transit.IsBusy()||!W.bEquipped)
        {Result=TEXT("需要已装备的主武器和空闲状态。");return false;}
        auto& Rack=W.Worn.Pouches;
        int Chosen=INDEX_NONE;
        for(int I=0;I<Rack.Num();++I)
            if(FitsWell(W.Worn.GunAt(Primary),Rack[I])&&Rounds(Rack[I])&&AmmoKey(Rack[I])==Type&&
                (Chosen<0||Rounds(Rack[I])>Rounds(Rack[Chosen])))Chosen=I;
        if(Chosen<0){Result=TEXT("快取区无匹配备用匣，请核对下一发弹种。");return false;}
        if(W.bLoanMagazine){Result=TEXT("救济配装不支持更换方案。");return false;}
        W.NextSupply=Rack[Chosen];
        Result=FString(TEXT("已选备用匣 · 下一发 "))+Series(Type%Families).Name+TEXT("弹");
        return true;
    }
}
