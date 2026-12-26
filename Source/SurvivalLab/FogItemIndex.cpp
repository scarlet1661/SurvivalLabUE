#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "FogText.h"
#include "FogWorkshop.h"
#include "FogService.h"

// The index describes item designs. Positions, wear and the order of actual
// rounds belong to the inspected instance and must never be changed here.
namespace FogIndex
{
    using namespace FogStore;
    enum ESection
    {
        Guns,Attachments,Magazines,Carriers,InsertsGroup,ArmoredRigs,Rigs,Helmets,Visors,Integrated,Hearing,Respirators,Packs,Cases,Thrown,
        Raw,PartsGroup,Modules,Mission,Treatment,Food,Ball,SectionCount
    };
    struct FChapter { const TCHAR* Name; int First,End; };
    static constexpr FChapter Chapters[]={
        {TEXT("装备"),Guns,Raw},{TEXT("局内杂物"),Raw,Mission},{TEXT("任务物品"),Mission,Treatment},
        {TEXT("医疗物品"),Treatment,Ball},{TEXT("子弹"),Ball,SectionCount}};
    static constexpr const TCHAR* Sections[]={
        TEXT("枪械"),TEXT("枪械配件"),TEXT("弹匣"),TEXT("防护衣身"),TEXT("防弹插板"),TEXT("带甲胸挂"),TEXT("快取胸挂"),
        TEXT("头盔本体"),TEXT("盔挂面罩"),TEXT("一体头盔"),TEXT("耳机"),TEXT("独立面罩"),TEXT("背包"),TEXT("保险箱"),TEXT("投掷物"),
        TEXT("原料与杂物"),TEXT("加工材料"),TEXT("携行组件"),TEXT("行动任务"),TEXT("医疗用品"),TEXT("食物与饮水"),TEXT("步枪弹药")};
    static_assert(UE_ARRAY_COUNT(Sections)==SectionCount);

    int Design(int K)
    {
        if(K<0||K>=Kinds)return INDEX_NONE;
        if(IsBox(K))return PacketLike(K,1);
        if(IsMag(K))return ShellLike(K,0,0);
        return K;
    }
    int Section(int K)
    {
        if(K<0||K>=Kinds)return INDEX_NONE;
        if(K<Device||K==Belt)return Raw;
        if(K<Gear)return Modules;
        if(IsGear(K))
        {
            // A neck guard is not an integrated mask. Record the attachment
            // type per design, independently of the item's price or tier.
            static constexpr ESection Head[]={Helmets,Helmets,Helmets};
            static constexpr ESection Face[]={Respirators,Respirators,Respirators};
            static_assert(UE_ARRAY_COUNT(Head)==Levels(Helmet)&&UE_ARRAY_COUNT(Face)==Levels(Mask));
            const int Slot=SlotOf(K);
            if(Slot==Helmet)return Head[GradeOf(K)-1];
            if(Slot==Mask)return Face[GradeOf(K)-1];
            if(Slot==Rig&&GuardClass(K)>0)return ArmoredRigs;
            static constexpr int Group[]={Guns,Packs,Carriers,Rigs,Helmets,Hearing,Respirators,Cases};
            static_assert(UE_ARRAY_COUNT(Group)==Slots);
            return Group[Slot];
        }
        if(IsPlate(K))return InsertsGroup;
        if(IsLens(K)||IsFitting(K))return Attachments;
        if(IsSidearm(K))return Guns;
        if(IsMag(K))return Magazines;
        if(IsBox(K))return Ball;
        if(IsPart(K))return PartsGroup;
        if(IsCast(K))return Thrown;
        if(IsCare(K))return K==Water||K==CareRation?Food:Treatment;
        return K==Echo||K==Mail?Mission:INDEX_NONE;
    }
    int Chapter(int Group)
    {
        for(int I=0;I<int(UE_ARRAY_COUNT(Chapters));++I)
            if(Group>=Chapters[I].First&&Group<Chapters[I].End)return I;
        return INDEX_NONE;
    }
    struct FBook
    {
        TArray<int> Groups[SectionCount];
        FBook()
        {
            for(int K=0;K<Kinds;++K)
                if(Design(K)==K&&Section(K)>=0)Groups[Section(K)].Add(K);
        }
    };
    const TArray<int>& List(int Group)
    {
        static const FBook Book;
        return Book.Groups[Group];
    }
    int Adjacent(int Group,int Step)
    {
        do Group=(Group+SectionCount+Step)%SectionCount;
        while(List(Group).IsEmpty());
        return Group;
    }
    // Only list designs that actually exist. Pair slots, never two grades
    // competing for the same slot. Confirm both sockets using the item rule.
    bool Pairs(int A,int B)
    {
        if(IsPlate(A))Swap(A,B);
        if(IsPlate(B))
        {
            if(!IsGear(A))return false;
            FFogSpec Test;
            Test.Front.Rank=Test.Back.Rank=B-Plates+1;
            return Test.Valid(A);
        }
        const int X=Section(A),Y=Section(B);
        if(X==Carriers||Y==Carriers)return X==Rigs||Y==Rigs;
        auto Separate=[](int G){return G==Helmets||G==Hearing||G==Respirators;};
        return X!=Y&&Separate(X)&&Separate(Y);
    }
    // Link the designs which actually fit a socket, regardless of current stock.
    bool Mates(int A,int B)
    {
        int X=Section(A),Y=Section(B);
        if(X<0||Y<0||X==Y)return false;
        if(X>Y){Swap(X,Y);Swap(A,B);}
        if(X==Guns&&(Y==Magazines||Y==Attachments))
        {
            FFogGunTarget Gun;
            Gun.Piece.Kind=A;
            if(Y==Magazines)return Gun.Matches(FFogGunTarget::Well,B);
            return Gun.Matches(IsLens(B)?FFogGunTarget::Glass:(B-Fittings)/2,B);
        }
        if(X==Magazines&&Y==Ball)return CanTopUp(A,B);
        return false;
    }
    const TArray<int>& Partners(int K)
    {
        static const auto Data=[]
        {
            TMap<int,TArray<int>> Result;
            for(int G=0;G<SectionCount;++G)for(int A:List(G))
            {
                auto& Out=Result.Add(A);
                for(int Other:{Magazines,Guns,Ball,Attachments})
                    for(int B:List(Other))if(Mates(A,B))Out.Add(B);
            }
            return Result;
        }();
        static const TArray<int> Empty;
        const auto* Entry=Data.Find(K);
        return Entry?*Entry:Empty;
    }
    FString Title(int K)
    {
        if(IsMag(K))return FString::Printf(TEXT("%s · %d 发匣"),ShortGauge(K),ClipSize(K));
        if(IsBox(K))return FString(ShortGauge(K))+TEXT(" · ")+Series(Family(K)).Name+TEXT("弹");
        return Label(K);
    }
    // The grid compares choices. The selected item's panel adds exact figures,
    // handling and acquisition without copying a complete grid row.
    FString Benefit(int K)
    {
        if(Section(K)==INDEX_NONE)return TEXT("物品未识别");
        if(K==Echo)return TEXT("回声任务    携带记录撤离");
        if(K==Mail)return TEXT("复线任务    沿指定路线交接");
        if(K==Belt)return TEXT("随行动员进入行动，显示当前弹量");
        if(K<Device||IsPart(K))return FogWorks::Uses(K);
        if(K<Gear)return Fog::Recipe(K-Device).Effect;
        if(IsSidearm(K))return TEXT("单发    只装 5.56 短匣（12 发）");
        if(IsGear(K))
        {
            const int Slot=SlotOf(K),Rank=GradeOf(K);
            if(Slot==Safe)return FString::Printf(TEXT("保护格 %d × %d    撤离失败也保留"),SafeWidth(Rank),SafeCells(Rank)/SafeWidth(Rank));
            if(Slot==Vest)return FString::Printf(TEXT("本体 %d 级    耐久 %d"),GuardClass(K),Endurance(K));
            return Effect(Slot,Rank);
        }
        if(IsPlate(K))return FString::Printf(TEXT("%d 级    耐久 %d"),GuardClass(K),Endurance(K));
        if(IsMag(K))
        {
            if(FitsWell(GaleH,K))return TEXT("岬风重型专用    放入胸挂长格");
            if(FitsWell(Sidearms,K))return TEXT("手枪与轻口径步枪通用");
            return TEXT("灰桥、山影、潮石、岬风轻型    放入胸挂长格");
        }
        if(IsBox(K))
        {
            const auto& Round=Series(Family(K));
            return FString::Printf(TEXT("伤害 %d    穿透 %d    每叠 %d 发"),Round.Damage,Round.Penetration,LooseMax);
        }
        return Status(K,{});
    }
    FString Compare(int K)
    {
        if(Section(K)==INDEX_NONE)return TEXT("物品未识别");
        if(K==Belt)return TEXT("弹药记录");
        if(K<Device)
        {
            static constexpr const TCHAR* Use[]={TEXT("纺织耗材"),TEXT("订单凭证"),TEXT("电子供能"),TEXT("光学零件"),
                TEXT("精密元件"),TEXT("电路元件"),TEXT("稀有隔热材料"),TEXT("稀有改造材料")};
            static_assert(UE_ARRAY_COUNT(Use)==Device);
            return Use[K];
        }
        if(IsSidearm(K))return K==ShoreSidearm(0)?TEXT("北岭备枪"):TEXT("沉泵湾备枪");
        if(RifleGun(K))
        {
            static constexpr const TCHAR* Focus[]={TEXT("快速举枪"),TEXT("易控连射"),TEXT("高威力"),TEXT("轻型快瞄"),TEXT("重型强击")};
            const int N=GradeOf(K)-1;
            return FString(ShortGauge(K))+TEXT("  ")+(N>=0&&N<int(UE_ARRAY_COUNT(Focus))?Focus[N]:TEXT("步枪"));
        }
        if(IsBox(K))return Family(K)==1?TEXT("优先穿甲"):Family(K)==2?TEXT("对付轻装"):TEXT("均衡伤害");
        if(IsLens(K))return K==Lenses?TEXT("近距快瞄"):TEXT("放大目标");
        if(IsFitting(K))
        {
            static constexpr const TCHAR* Fit[]={TEXT("加快举枪"),TEXT("控枪优先"),TEXT("举枪与控枪"),TEXT("提高射速"),
                TEXT("加快连射"),TEXT("稳定握持"),TEXT("轻装举枪"),TEXT("控枪与标记")};
            static_assert(UE_ARRAY_COUNT(Fit)==WideMag-Fittings);
            return Fit[K-Fittings];
        }
        switch(K)
        {
        case CareBrace:return TEXT("骨折固定");
        case CareGauze:return TEXT("轻出血");
        case CareSeal:return TEXT("重出血");
        case CareRelief:return TEXT("持续镇痛");
        case CareTobacco:return TEXT("镇定");
        case CareSpirit:return TEXT("减恐与止痛");
        case CareAntibiotic:return TEXT("消肿");
        case CareTonic:return TEXT("加速恢复");
        case Patch:return TEXT("应急止血");
        case CareFlush:return TEXT("清洗重伤");
        default:return Benefit(K);
        }
    }
    FString Trade(int K)
    {
        if(K<0||K>=Owned||Resale(K)<=0)return TEXT("不可出售");
        if(IsGear(K)&&SlotOf(K)==Vest)return TEXT("出售前先取下插板");
        return FString(TEXT("基础回收价    "))+FogStyle::Credit(Resale(K));
    }
    FString How(int K)
    {
        if(Section(K)==INDEX_NONE)return TEXT("请重新选择物品");
        if(K==Belt)return TEXT("仅在行动中统计弹量");
        if(IsBox(K))return HeavyLoose(K)?TEXT("拖到岬风重型弹匣装填，最后压入的先发射。"):
            TEXT("可装短匣和轻口径长匣，最后压入的先发射。");
        if(IsMag(K))return TEXT("可混装同口径弹药，右键弹匣可逐发卸弹。");
        if(IsCast(K))return TEXT("放入胸挂或口袋，取出后投掷。");
        if(IsCare(K))return FString::Printf(TEXT("%s    /    基础用时 %.1f 秒"),Product(K).Action,Product(K).Time);
        if(IsPlate(K))return TEXT("拖到防护背心安装，防具页可选择前板或后板。");
        if(IsLens(K)||IsFitting(K))
            return FString::Printf(TEXT("拖到步枪安装。整备时双击步枪，选择%s。"),
                IsLens(K)?TEXT("瞄具"):SocketLabel((K-Fittings)/2));
        if(IsSidearm(K))return TEXT("卸下弹匣后，可收进枪柜抽屉。");
        if(RifleGun(K))return K==GaleH?TEXT("只装 7.62×51 重型匣（20 发）。双击步枪改装。"):
            TEXT("适配 5.56×45 弹匣（12、20、30 发）。双击步枪改装。");
        if(IsGear(K))
        {
            static const TCHAR* Tips[]={
                TEXT(""),
                TEXT("放下背包时，包内物品会一起落地。"),
                TEXT("前后各装一块插板，单独计算耐久。可同时穿戴胸挂。"),
                TEXT("仅提供快取格。长弹匣需要长格，插板装到背心上。"),
                TEXT("头部防护随耐久下降。面罩与耳机分开穿戴。"),
                TEXT("可与头盔和面罩同时穿戴。"),
                TEXT("可与耳机、头盔同戴，无法抵挡枪弹。"),
                TEXT("仅能放行动物资，装备和任务箱不能放入。")};
            static_assert(UE_ARRAY_COUNT(Tips)==Slots);
            return Tips[SlotOf(K)];
        }
        if(K<Device)return TEXT("放进保险箱，撤离失败也能保留。");
        if(K<Gear)return TEXT("在行动预设中装配，正式出击消耗一件。");
        if(IsPart(K))return TEXT("整备时选择配方，可追踪还缺多少材料。");
        if(K==Mail)return TEXT("在任务页查看下一处中转点。");
        if(K==Echo)return TEXT("行动中查看任务页的回声状态。");
        return TEXT("仅在行动内显示。");
    }
    FString Inputs(int A,int Qty,int B)
    {
        return FString::Printf(TEXT("%s × %d     %s × 1"),*Label(A),Qty,*Label(B));
    }
    TPair<FString,FString> Sources(const FFogLedger& L,int K)
    {
        if(Section(K)==INDEX_NONE)return {TEXT("暂无已知来源"),FString()};
        if(K<Device)
        {
            if(K>=6)return {FogWorks::Supply(K,Fog::Lab),FogWorks::Supply(K,0)};
            return {FogWorks::Supply(K,0),FogWorks::Supply(K,1)};
        }
        if(K<Gear)
        {
            const auto& R=Fog::Recipe(K-Device);
            return {TEXT("舰上组件配方"),Inputs(R.A,R.Qty,R.B)};
        }
        if(K==Mail)return {TEXT("复线运送"),TEXT("任务指定的中转点")};
        if(K==Echo)return {TEXT("行动区"),TEXT("回声记录点")};
        if(K==Belt)return {TEXT("随身携带"),FString()};
        if(IsSidearm(K))return {K==ShoreSidearm(0)?TEXT("北岭转运站    /    货箱搜取"):TEXT("沉泵湾    /    货箱搜取"),
            TEXT("同箱有满装和半装短匣，放入快取区再换弹。")};
        if(IsMag(K)&&!LongShell(K))return {TEXT("行动区货箱搜取"),TEXT("每张图三处满装短匣，其中一处与手枪同箱。")};
        if(Gale(K))return {TEXT("市场    /    商人库存"),TEXT("第二排选购，弹匣和散装弹分开出售。")};
        if(HeavyShell(K)||HeavyLoose(K))return {TEXT("枪匠    /    弹药    /    7.62×51"),
            TEXT("标准弹和空匣可购买，霜蓝、陶红可委托制弹。")};
        if(IsWide(K))return {TEXT("原有库存    /    无固定售卖"),TEXT("可从已安装的步枪上卸下。")};
        if(K==CareTonic)return {TEXT("公共空投    /    无固定售卖"),FString()};
        if(IsCast(K))return {TEXT("行动区搜取"),FString()};
        if(IsBox(K))
        {
            return {Fog::AmmoSource(Family(K)),Family(K)==1?TEXT("可能出产    快递货箱、到站补给，右键弹匣卸出。"):
                Family(K)==2?TEXT("可能出产    邮运箱，也可从弹匣卸出。"):TEXT("也可右键弹匣卸出子弹。")};
        }
        const int Cost=ShopCost(K);
        const FString Shop=Cost>0?FString::Printf(TEXT("舰上购买 %s"),*FogStyle::Credit(Cost)):FString();
        const FString Origin=Cost>0?Shop:FString(TEXT("行动区搜取"));
        if(IsFitting(K))return {Shop+TEXT("    /    货箱搜取"),TEXT("行动中可在改装页按 M 标记可能的货箱。")};
        if(IsPlate(K)||IsLens(K))
        {
            const auto Bill=IsPlate(K)?FogService::Price(FogService::ETask::Make,K,{},K-Plates):
                FogService::Price(FogService::ETask::MakeLens,K,{},K-Lenses+1);
            const auto Find=Cost>0?Shop+TEXT("    /    货箱搜取"):FString(TEXT("高危区到站补给"));
            return {Find+TEXT("    /    制造"),Bill.Label()};
        }
        if(IsMag(K))return {TEXT("行动区搜取    /    空匣 ")+FogStyle::Credit(Cost),
            TEXT("满匣 ")+FogStyle::Credit(ShopCost(RifleFull))+TEXT("    /    舰上枪匠")};
        if(IsPart(K)||IsCare(K))
        {
            const auto Job=FogWorks::Plan(L,IsPart(K)?FogWorks::ComponentJob(K):FogWorks::MedicalJob(K));
            if(Job.Output==K&&Job.Usable())
            {
                TArray<FString> Lines;
                for(const auto& I:Job.Inputs)Lines.Add(FString::Printf(TEXT("%s × %d"),*Label(I.Kind),I.Count));
                Lines.Add(FString(TEXT("工费 "))+FogStyle::Credit(Job.Cost));
                const FString Source=IsPart(K)?FString::Printf(TEXT("船上加工 ×%d    /    拆解装备"),Job.Amount):
                    Origin+FString::Printf(TEXT("    /    制作 ×%d"),Job.Amount);
                return {Source,FString::Join(Lines,TEXT("    "))};
            }
        }
        if(IsGear(K)&&SlotOf(K)!=Primary&&GradeOf(K)>1)
        {
            const int Slot=SlotOf(K),Rank=GradeOf(K);
            const auto P=Pattern(Slot,Rank);
            const FString Upgrade=FString::Printf(TEXT("由%s升级"),*Variant(Slot,Rank-1));
            return {Slot==Safe?Upgrade:Origin+TEXT("    /    ")+Upgrade,
                Inputs(P.A,P.Need,P.B)+TEXT("    ")+FogStyle::Credit(P.Cost)};
        }
        return {Origin,FString()};
    }
}

#include "FogSourcePath.inl"

bool ARidgeHUD::OpenIndex(ARidgeController* PC,int32 Kind)
{
    if(!PC||!PC->Voyage()||PC->bChangingWorld||Dragging()||PC->bFitDrag||bRoundGrab||PC->Voyage()->DeskPack.Goal)return false;
    const auto Page=PC->Page;
    if(Page==EFogPage::Fabricate||Page==EFogPage::Workshop||Page==EFogPage::Bench)
    {
        if(PC->WorkPending>=0)return false;
        int WorkId=INDEX_NONE;
        if(Page==EFogPage::Fabricate)
        {
            const auto Orders=PC->WorkOrders();
            if(Orders.IsValidIndex(PC->Choice))WorkId=Orders[PC->Choice];
        }
        else if(Page==EFogPage::Workshop&&PC->Choice>=0&&PC->Choice<Fog::Devices)
            WorkId=FogStore::Device+PC->Choice;
        else if(Page==EFogPage::Bench&&PC->Choice>0&&PC->Choice<FogStore::Slots&&PC->UpgradeTo>=2&&PC->UpgradeTo<=3)
            WorkId=FogStore::Kind(PC->Choice,PC->UpgradeTo);
        const auto& Book=PC->Voyage()->Ledger;
        const auto Job=FogWorks::Plan(Book,WorkId);
        if(!Job.Usable()||Job.IsSalvage())return false;
        SourcePath.Reset();IndexPair=IndexOrigin=INDEX_NONE;
        IndexItem=Job.Output>=0?Job.Output:Job.Inputs[0].Kind;
        LookUp(Book,Job.Output,Job.Id);
        if(PC->WorkMaterial>=0)
        {
            const int K=PC->WorkMaterial;
            if(Job.Inputs.ContainsByPredicate([K](const auto& Row){return Row.Kind==K;})||
                FogWorks::Materials(Book,Job).ContainsByPredicate([K](const auto& Row){return Row.Kind==K;}))LookUp(Book,K);
        }
        ItemMenu={};Buttons.Reset();RoundSize=FVector2D::ZeroVector;
        return true;
    }
    if(Page!=EFogPage::Depot&&!PC->AtFittingDesk()&&Page!=EFogPage::Inventory&&Page!=EFogPage::Transfer&&
        Page!=EFogPage::Health&&Page!=EFogPage::FieldOrders)return false;
    if(auto* Run=PC->Fog();Run&&(!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()||
        Run->Player().Activity==EFogActivity::PackRounds))return false;
    if(Kind<INDEX_NONE){PC->Notice(TEXT("物品未识别，请重新选择。"));return false;}
    int Chosen=Kind;
    if(Chosen<0&&ItemMenu.Open())Chosen=ItemMenu.Tile.Kind;
    if(Chosen<0&&PC->AtFittingDesk())
    {
        const auto& Fit=PC->Voyage()->Selected;
        if(Fit.Packed.IsValidIndex(PC->BagPick))Chosen=Fit.Packed[PC->BagPick].Kind;
        else if(Fit.Pouches.IsValidIndex(PC->ReservePick))Chosen=Fit.Pouches[PC->ReservePick];
    }
    if(Chosen<0&&Page==EFogPage::Warehouse)
    {
        const auto* V=PC->Voyage();
        if(V->Ledger.Shelves.IsValidIndex(PC->Choice)&&V->LockerItems().Contains(V->Ledger.Shelves[PC->Choice]))
            Chosen=V->Ledger.Shelves[PC->Choice].Kind;
    }
    if(Chosen<0&&Page==EFogPage::Loadout)
    {
        const auto& Fit=PC->Voyage()->Selected;
        const int Slot=PC->bEditOther?FogStore::OtherPrimary:PC->Choice;
        if(Slot>=0&&Slot<FogStore::WearSlots&&Fit.Rank[Slot]>0)Chosen=FogStore::Kind(Slot,Fit.Rank[Slot]);
    }
    if(Chosen<0&&(Page==EFogPage::Inventory||Page==EFogPage::Transfer))
    {
        if(PC->ReservePick>=0&&PC->Fog()&&PC->Fog()->Player().Worn.Pouches.IsValidIndex(PC->ReservePick))
            Chosen=PC->Fog()->Player().Worn.Pouches[PC->ReservePick];
        else if(PC->BagPick>=0||PC->WearPick>=0||PC->SearchPick>=0)Chosen=PC->Choice;
    }
    if(Chosen==INDEX_NONE)Chosen=FogStore::Kind(FogStore::Primary,1);
    if(FogIndex::Section(Chosen)<0){PC->Notice(TEXT("物品未识别，请重新选择。"));return false;}
    SourcePath.Reset();IndexPair=INDEX_NONE;
    IndexOrigin=IndexItem=FogIndex::Design(Chosen);
    ItemMenu={};Buttons.Reset();
    LastRifleClick=-10.;
    return true;
}

bool ARidgeHUD::IndexKey(ARidgeController* PC,FKey Key)
{
    using namespace FogIndex;
    if(IndexItem<0)
    {
        if(Key!=EKeys::F2)return false;
        if(ItemMenu.Open())return ItemMenuKey(PC,Key);
        return OpenIndex(PC);
    }
    if(Key==EKeys::LeftMouseButton){PC->OnClick();return true;}
    if(!SourcePath.IsEmpty())return SourceKey(PC,Key);
    if(bRoundGrab&&Key!=EKeys::Escape&&Key!=EKeys::F2&&Key!=EKeys::Tab&&Key!=EKeys::RightMouseButton)return true;
    if(Key==EKeys::Home&&IndexOrigin>=0)
    {
        IndexItem=IndexOrigin;IndexPair=INDEX_NONE;
        Buttons.Reset();RoundSize=FVector2D::ZeroVector;return true;
    }
    if(Key==EKeys::V||IndexPair>=0)
    {
        const auto& Related=Partners(IndexItem);
        if(Key==EKeys::V||(IndexPair>=0&&(Key==EKeys::Escape||Key==EKeys::RightMouseButton||Key==EKeys::BackSpace)))
        {
            IndexPair=IndexPair>=0||Related.IsEmpty()?INDEX_NONE:0;
            Buttons.Reset();return true;
        }
        if(Related.IsValidIndex(IndexPair))
        {
            const bool Up=Key==EKeys::Up||Key==EKeys::MouseScrollUp;
            if(Up||Key==EKeys::Down||Key==EKeys::MouseScrollDown)
            {
                IndexPair=(IndexPair+Related.Num()+(Up?-1:1))%Related.Num();return true;
            }
            if(Key==EKeys::Enter){IndexItem=Related[IndexPair];IndexPair=INDEX_NONE;Buttons.Reset();return true;}
        }
        IndexPair=INDEX_NONE;
    }
    if(Key==EKeys::G&&!bRoundGrab)
    {
        LookUp(PC->Voyage()->Ledger,IndexItem);
        RoundSize=FVector2D::ZeroVector;Buttons.Reset();
        return true;
    }
    if(Key==EKeys::Escape||Key==EKeys::F2||Key==EKeys::RightMouseButton||Key==EKeys::Tab||Key==EKeys::BackSpace)
    {IndexItem=INDEX_NONE;bRoundGrab=false;RoundSize=FVector2D::ZeroVector;Buttons.Reset();return true;}
    const int Group=Section(IndexItem);
    const FKey Tabs[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    for(int I=0;I<int(UE_ARRAY_COUNT(Tabs));++I)
        if(Key==Tabs[I]){IndexItem=List(Chapters[I].First)[0];return true;}
    if(Key==EKeys::Left||Key==EKeys::Right)
    {
        const int Target=Adjacent(Group,Key==EKeys::Left?-1:1);
        IndexItem=List(Target)[0];
    }
    const bool Back=Key==EKeys::Up||Key==EKeys::MouseScrollUp;
    if(Back||Key==EKeys::Down||Key==EKeys::MouseScrollDown)
    {
        const auto& Items=List(Group);
        IndexItem=Items[(Items.IndexOfByKey(IndexItem)+Items.Num()+(Back?-1:1))%Items.Num()];
    }
    return true;
}

void ARidgeHUD::DrawIndex(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogIndex;
    if(!SourcePath.IsEmpty()){DrawSources(PC);return;}
    const int K=IndexItem,Group=Section(K),Tab=Chapter(Group);
    const auto& Current=Chapters[Tab];
    const auto& Items=List(Group);
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f,A=X+22,B=X+237,C=X+818,T=Y+105;
    const auto& Book=PC->Voyage()->Ledger;
    Buttons.Reset();
    Panel(0,0,Width,Height,Veil);
    Plate(X,Y,1298,706,Carbon,14);
    Wash(X,Y,1298,77,Shade,Carbon);
    ChartPrint(X,Y+1,1298,75,.27f,.65f);
    Panel(X,Y,5,77,Brass);
    Mark(A,Y+16,44,Brass);
    Type(TEXT("物品图鉴"),A+60,Y+39,149,30,Ivory,Heavy);
    for(int I=0;I<int(UE_ARRAY_COUNT(Chapters));++I)
    {
        const bool Focus=Tab==I;
        const float L=B+I*165;
        const bool Hover=Over(L,Y+1,161,75);
        const float Light=Highlight(L,Y,Hover);
        if(Focus||Light>.01f)
            Wash(L,Y+1,161,74,Focus?SelectedInk:Opacity(SteelPlate,Light),Opacity(Carbon,.025f),true);
        KeyTag(L+14,Y+39,23,LexToString(I+1),Focus||Hover);
        Type(Chapters[I].Name,L+45,Y+39,107,18,Focus?Warm:Hover?Ivory:Paper,Heavy,.5f);
        if(Focus)Panel(L,Y+74,161,3,Brass);
        Buttons.Add({{L,Y+1},{161,75},EKeys::F2,List(Chapters[I].First)[0]});
    }
    Box(X+1123,Y+18,152,42,PC->KeyName(EKeys::Escape)+TEXT("   返回"),EKeys::Escape);
    Panel(X,Y+77,1298,1,Rule);
    Panel(B-13,T-8,1,552,Rule);Panel(C-15,T-8,1,552,Rule);
    int Visible=0,Row=0;
    for(int I=Current.First;I<Current.End;++I)if(!List(I).IsEmpty())++Visible;
    const float Step=FMath::Min(45.f,540.f/FMath::Max(1,Visible));
    for(int I=Current.First;I<Current.End;++I)
    {
        if(List(I).IsEmpty())continue;
        const float H=T+Row++*Step,SizeY=Step-3;
        const bool On=Group==I,Hover=Over(A,H,188,SizeY);
        const float Light=Highlight(A,H,Hover);
        if(On||Light>.01f)Wash(A,H,188,SizeY,On?TabFill:Opacity(SteelPlate,Light),Carbon);
        if(On)Panel(A,H,3,SizeY,Moss);
        Type(Sections[I],A+14,H+SizeY*.5f,135,18,On?Ivory:Paper,On?Heavy:Body);
        Type(LexToString(List(I).Num()),A+140,H+SizeY*.5f,32,16,On?Moss:Ash,Dial,1);
        Buttons.Add({{A,H},{188,SizeY},EKeys::F2,List(I)[0]});
    }
    const bool Single=Items.Num()<=5;
    const float Span=Single?551:271;
    const auto& Related=Partners(K);
    if(IndexPair>=0)
    {
        Type(Title(K)+TEXT("   /   可搭配"),B+2,T+16,392,18,Warm,Heavy);
        Type(TEXT("点击查看"),B+393,T+16,156,15,Ash,Body,1);
        for(int I=0;I<Related.Num();++I)
        {
            const int Other=Related[I];
            const float L=B+(I%2)*280,H=T+38+(I/2)*72;
            const bool Hover=Over(L,H,271,67),Hot=Hover||(!PC->bPointerHints&&I==IndexPair);
            Wash(L,H,271,67,Hot?SelectedInk:SteelPlate,Shade);
            if(Hot)Panel(L,H,3,67,Brass);
            Model(FogStore::Model(Other),L+5,H+3,61);
            Type(Sections[Section(Other)],L+74,H+19,186,14,Ash);
            Type(Title(Other),L+74,H+45,186,17,Hot?Warm:Ivory,Heavy);
            Buttons.Add({{L,H},{271,67},EKeys::F2,Other});
        }
    }
    else
    {
        for(int I=0;I<Items.Num();++I)
        {
            const int Kind=Items[I];
            const float L=B+(Single?0:(I%2)*280),H=T+(Single?I:I/2)*110;
            const bool Focus=K==Kind,Hover=Over(L,H,Span,102);
            const float Light=Highlight(L,H,Hover);
            Wash(L,H,Span,102,Focus?SelectedInk:FMath::Lerp(SteelPlate,TabFill,Light),Shade);
            if(Focus||Light>.01f)Panel(L,H,3,102,Focus?Brass:Opacity(Moss,Light));
            Model(FogStore::Model(Kind),L+9,H+5,92);
            Type(Title(Kind),L+110,H+34,Span-123,19,Focus?Warm:Ivory,Heavy);
            Type(Compare(Kind),L+110,H+70,Span-126,15,Focus?Paper:Ash);
            Buttons.Add({{L,H},{Span,102},EKeys::F2,Kind});
        }
        if(Group>=Carriers&&Group<=Respirators&&Items.Num()<=3)
        {
            int Matches=0;
            for(int I=Carriers;I<=Respirators;++I)for(int Other:List(I))
            {
                if(!Pairs(K,Other))continue;
                const float L=B+(Matches%3)*185,H=T+384+(Matches/3)*74;
                if(!Matches)
                {
                    Panel(B,T+338,551,1,Rule);
                    Type(Group==InsertsGroup?TEXT("可安装到"):Group==Carriers?TEXT("可装插板与搭配胸挂"):TEXT("可同时穿戴"),
                        B+2,T+360,342,16,Moss,Heavy);
                    Type(TEXT("点击查看详情"),B+343,T+360,207,15,Ash,Body,1);
                }
                const bool Hover=Over(L,H,180,68);
                Panel(L,H,180,68,Hover?TabFill:SteelPlate);
                Model(FogStore::Model(Other),L+4,H+4,60);
                Type(Sections[I],L+69,H+20,106,14,Ash);
                Type(Title(Other),L+69,H+45,106,16,Hover?Warm:Paper,Heavy);
                Buttons.Add({{L,H},{180,68},EKeys::F2,Other});
                ++Matches;
            }
        }
    }
    const auto Size=FogStore::Shape(K);
    const bool Rifle=FogStore::IsGear(K)&&FogStore::SlotOf(K)==FogStore::Primary;
    if(Rifle||FogStore::IsBox(K)||Group==Attachments||Group==InsertsGroup)BenchCloth(C,T,458,267);
    else
    {
        Wash(C,T,458,267,SteelPlate,Shade,true);
        Vignette(C+229,T+134,226,130,Opacity(SeaGlass,.15f));
    }
    if(FogStore::IsBox(K))InspectRound(FogStore::Family(K),C+12,T+34,434,218);
    else if(Rifle)DeskModel(FogStore::Model(K),FFogSpec{},INDEX_NONE,C+19,T+35,420,225);
    else Model(FogStore::Model(K),C+102,T+6,255);
    Type(Sections[Group],C+15,T+24,132,15,Moss,Heavy);
    Type(FString::Printf(TEXT("%d × %d"),Size.X,Size.Y),C+355,T+24,84,17,Paper,Heavy,1);
    Type(Title(K),C+3,T+301,316,28,Ivory,Heavy);
    Type(FogStore::IsBox(K)?FString::Printf(TEXT("%.3f kg / 发"),FogStore::Mass(K)):FString::Printf(TEXT("%.2f kg"),FogStore::Mass(K)),C+321,T+304,131,18,Paper,Heavy,1);
    FogText::Note(*this,Single?How(K):Benefit(K),C+3,T+342,454,17,Warm,Heavy);
    FogText::Note(*this,Single||K==FogStore::Belt?Trade(K):How(K),C+3,T+383,454,16,Paper,Body);
    Panel(C,T+408,458,1,Rule);
    const auto Source=Sources(Book,K);
    Panel(C+3,T+428,3,18,SeaGlass);
    Type(TEXT("获得途径"),C+16,T+437,190,16,Moss,Heavy);
    Type(Source.Key,C+3,T+474,454,17,Ivory,Heavy);
    FogText::Note(*this,Source.Value,C+3,T+516,454,16,Paper,Body);
    Panel(A,Y+658,1253,1,Rule);
    if(!PC->bAway)
    {
        const bool Round=FogStore::IsBox(K);
        const bool OnModel=Round?Over(C+12,T+34,434,218):Rifle?Over(C+19,T+35,420,225):Over(C+102,T+6,255,255);
        const bool Mouse=PC->bPointerHints;
        const bool Turning=Round&&bRoundGrab;
        if(!Turning&&!(Mouse&&OnModel))
        {
            const auto Prompt=!Mouse?TEXT("左右切换分类，上下选择物品"):Over(A,T,188,540)?
                TEXT("单击切换分类"):Over(B,T,561,540)?TEXT("滚轮浏览，单击查看"):TEXT("右键返回");
            if(K==IndexOrigin&&IndexPair<0)Type(Prompt,A,Y+681,438,16,Paper);
        }
        const auto Motion=Turning?TEXT("松开结束"):Round?TEXT("拖动旋转"):TEXT("左右移鼠标旋转");
        Type(Motion,C+136,T+24,191,15,Turning||OnModel?Warm:Ash,Body,.5f);
    }
    if(const auto* Run=PC->Fog())
        Type(FString::Printf(TEXT("行动进行中     /     %s"),*Fog::Time(Run->TimeLeft())),C+145,Y+681,307,16,Warm,Heavy,1);
    if(IndexOrigin>=0&&K!=IndexOrigin)
        Box(A,Y+661,398,40,TEXT("Home   回到 ")+Title(IndexOrigin),EKeys::Home);
    else if(IndexPair>=0)Type(TEXT("上下选择，确认查看"),A,Y+681,430,16,Paper);
    if(Related.Num())
        Box(A+450,Y+661,240,40,IndexPair>=0?FString(TEXT("V   返回本类")):FString::Printf(TEXT("V   可搭配   %d"),Related.Num()),EKeys::V,IndexPair>=0);
    Box(A+708,Y+661,222,40,TEXT("G   来源与配方"),EKeys::G,true);
    if(!PC->Fog())Type(TEXT("图鉴显示基础属性"),C+145,Y+681,307,15,Ash,Body,1);
}

#if !UE_BUILD_SHIPPING
bool ARidgeHUD::AuditIndex(const ARidgeController* PC)const
{
    using namespace FogIndex;
    using namespace FogStore;
    const auto& Ledger=PC->Voyage()->Ledger;
    TSet<int> Seen;
    TSet<FString> Names;
    const bool Trace=FParse::Param(FCommandLine::Get(),TEXT("RidgeTypeAudit"));
    int Fields=0,TooTight=0;
    auto Fit=[&](int K,const FString& Text,float Width,float Size,EFogFace Face)
    {
        if(Text.IsEmpty())return;
        const double Natural=TypeWidth(Text,Size,Face);
        ++Fields;
        if(Natural>Width+.5)
        {
            UE_LOG(LogTemp,Display,TEXT("INDEX_TIGHT %d %.1f/%.0f %s"),K,Natural,Width,*Text);
            ++TooTight;
        }
    };
    auto FitNote=[&](int K,const FString& Text,float Width,float Size,EFogFace Face)
    {
        const auto Lines=FogText::Rows(*this,Text,Width,Size,Face);
        Fit(K,Lines.Key,Width,Size,Face);Fit(K,Lines.Value,Width,Size,Face);
        if(!Lines.Value.IsEmpty())
        {
            // A wrap may consume separating spaces, never a character.
            if((Lines.Key+Lines.Value).Replace(TEXT(" "),TEXT(""))!=Text.Replace(TEXT(" "),TEXT("")))++TooTight;
        }
    };
    for(int I=0;I<SectionCount;++I)
    {
        if(Chapter(I)<0||List(I).Num()>10)return false;
        if(List(I).IsEmpty())
        {
            if(I!=ArmoredRigs&&I!=Visors&&I!=Integrated)return false;
            continue;
        }
        if(Adjacent(Adjacent(I,1),-1)!=I)return false;
        for(const int K:List(I))
        {
            if(Section(K)!=I||Seen.Contains(K)||Title(K).IsEmpty()||Benefit(K).IsEmpty()||How(K).IsEmpty()||
                Sources(Ledger,K).Key.IsEmpty()||!Samples.IsValidIndex(FogStore::Model(K)))return false;
            const auto Source=Sources(Ledger,K);
            const bool Single=List(I).Num()<=5;
            const FString Card=Compare(K),First=Single?How(K):Benefit(K),Second=Single||K==Belt?Trade(K):How(K);
            if(Card.IsEmpty()||First.IsEmpty()||Second.IsEmpty()||Card==First||First==Second||
                Source.Key==Source.Value||((K>=Owned||Resale(K)<=0)&&Second!=TEXT("不可出售")))return false;
            Fit(K,Title(K),Single?428:148,19,FogStyle::Heavy);
            Fit(K,Card,Single?425:145,15,FogStyle::Body);
            Fit(K,Title(K),316,28,FogStyle::Heavy);
            Fit(K,IsBox(K)?FString::Printf(TEXT("%.3f kg / 发"),Mass(K)):FString::Printf(TEXT("%.2f kg"),Mass(K)),131,18,FogStyle::Heavy);
            FitNote(K,First,454,17,FogStyle::Heavy);
            FitNote(K,Second,454,16,FogStyle::Body);
            Fit(K,Source.Key,454,17,FogStyle::Heavy);
            FitNote(K,Source.Value,454,16,FogStyle::Body);
            if(IsCare(K))
            {
                Fit(K,FogText::CareLabel(K),62,14,FogStyle::Heavy);
                Fit(K,FogStore::Label(K),135,16,FogStyle::Heavy);
                FitNote(K,Product(K).Effect,394,16,FogStyle::Heavy);
            }
            const auto Key=Title(K).Replace(TEXT(" "),TEXT(""));
            if(Key.IsEmpty()||Names.Contains(Key))return false;
            Names.Add(Key);
            if(Trace)
                UE_LOG(LogTemp,Display,TEXT("INDEX_CARD %d|%s|%s|%s|%s|%s|%s|%s"),K,Chapters[Chapter(I)].Name,
                    Sections[I],*Title(K),*Benefit(K),*How(K),*Source.Key,*Source.Value);
            Seen.Add(K);
        }
    }
    for(int K=0;K<Kinds;++K)
    {
        if(!Seen.Contains(Design(K))||Section(Design(K))!=Section(K)||Design(Design(K))!=Design(K))return false;
        if(Trace)UE_LOG(LogTemp,Display,TEXT("INDEX_ROUTE %d %d"),K,Design(K));
    }
    if(!Benefit(0).Contains(TEXT("布卷"))||!Benefit(7).Contains(TEXT("甲板织机"))||
        !Benefit(Kind(Safe,2)).Contains(TEXT("失败"))||!How(Kind(Safe,2)).Contains(TEXT("仅能放行动物资"))||
        Trade(Echo)!=TEXT("不可出售")||Trade(Mail)!=TEXT("不可出售")||
        !Benefit(Mag).Contains(TEXT("手枪"))||Benefit(WideMag).Contains(TEXT("手枪"))||
        !Benefit(HeavyEmpty).Contains(TEXT("岬风重型"))||Compare(Sidearms)==Compare(Sidearms+1))return false;
    for(int K:Seen)
    {
        const auto& Related=Partners(K);
        if(Related.Num()>14||Related.Contains(K))return false;
        for(int Other:Related)if(!Seen.Contains(Other)||!Partners(Other).Contains(K))return false;
        for(int Other:Seen)
        {
            const int G=Section(K),J=Section(Other);
            if(G==Guns&&J==Magazines&&FitsWell(K,Other)!=Related.Contains(Other))return false;
            if(G==Magazines&&J==Ball&&CanTopUp(K,Other)!=Related.Contains(Other))return false;
            if(G==Attachments&&J==Guns&&RifleGun(Other)!=Related.Contains(Other))return false;
        }
    }
    constexpr int UnknownIds[]={INDEX_NONE,Kinds,Kinds+73};
    for(const int Unknown:UnknownIds)
        if(!Partners(Unknown).IsEmpty()||Section(Unknown)!=INDEX_NONE||Design(Unknown)!=INDEX_NONE||Compare(Unknown)!=TEXT("物品未识别")||
            Trade(Unknown)!=TEXT("不可出售")||Sources(Ledger,Unknown).Key!=TEXT("暂无已知来源"))return false;
    // Check all advertised pairs against the actual loadout decoder. A plate
    // is an insert, never a separately wearable face or quick-access item.
    int Links=0,Supported=0;
    for(int I=Carriers;I<=Respirators;++I)for(int K:List(I))
    {
        ++Supported;
        int Choices=0;
        for(int J=Carriers;J<=Respirators;++J)for(int Other:List(J))
        {
            if(Pairs(K,Other)!=Pairs(Other,K))return false;
            if(!Pairs(K,Other))continue;
            if(K==Other||I==J)return false;
            Fit(K,Title(Other),106,16,FogStyle::Heavy);
            Fit(K,Sections[J],106,14,FogStyle::Body);
            FFogLoadout Trial;
            if(IsPlate(K)||IsPlate(Other))
            {
                const int Armor=IsPlate(K)?Other:K;
                if(SlotOf(Armor)!=Vest)return false;
                FFogSpec Both;
                Both.Front.Rank=Both.Back.Rank=(IsPlate(K)?K:Other)-Plates+1;
                Trial.Gear.Emplace(Armor,Vest,false,Both);
            }
            else
            {
                Trial.Gear.Emplace(K,SlotOf(K),false);
                Trial.Gear.Emplace(Other,SlotOf(Other),false);
            }
            FFogEquipment Actual;
            if(!Trial.Restore(Actual,Ledger))return false;
            if(Trace)UE_LOG(LogTemp,Display,TEXT("INDEX_PAIR %d %d"),K,Other);
            ++Choices;++Links;
        }
        if(Choices!=((I==InsertsGroup||I==Rigs)?3:6))return false;
    }
    UE_LOG(LogTemp,Display,TEXT("INDEX_ARMOR items=%d links=%d"),Supported,Links);
    // A shell absorbs its loaded states. A loose family keeps one count.
    const int Expected=Kinds-Families*(ClipSize(Mag)+WideSize+RifleSize+HeavySize+2*(LooseMax-1));
    if(Trace)
    {
        FFogLedger Upgraded;
        Upgraded.Workshop|=FogWorks::Loom;
        UE_LOG(LogTemp,Display,TEXT("INDEX_LOOM %s"),*Sources(Upgraded,Cloth).Value);
    }
    // The map is a packing list, never an assurance that a box remains unclaimed.
    const auto Coil=Sources(Ledger,5),Rare=Sources(Ledger,7),Clasp=Sources(Ledger,Clasps);
    const auto Blue=Sources(Ledger,Supply(1,1,true)),Red=Sources(Ledger,Supply(2,1,true));
    if(!Coil.Key.Contains(TEXT("可能出产"))||!Coil.Key.Contains(TEXT("C29  C30"))||
        !Coil.Value.Contains(TEXT("B29  B30"))||Coil.Key.Contains(TEXT("C32"))||
        !Rare.Key.Contains(TEXT("开局放置"))||!Rare.Key.Contains(TEXT("18 核心机柜"))||
        !Rare.Value.Contains(TEXT("可能出产"))||!Sources(Ledger,6).Key.Contains(TEXT("10 档案机房"))||
        !Clasp.Value.Contains(TEXT("车站邮戳"))||!Clasp.Value.Contains(TEXT("工费 55 CR"))||
        !Blue.Key.Contains(TEXT("到站通知"))||!Blue.Key.Contains(TEXT("撤离得 6 发"))||
        !Red.Key.Contains(TEXT("两地邮戳"))||!Red.Value.Contains(TEXT("可能出产"))||
        !FogWorks::Supply(5,Fog::Campus).Contains(TEXT("校区 18"))||
        !FogWorks::SiteCodes(5,5).IsEmpty()||!FogWorks::SiteCodes(INDEX_NONE,0).IsEmpty()||
        FogWorks::Supply(INDEX_NONE,0)!=TEXT("暂无已知来源"))return false;
    UE_LOG(LogTemp,Display,TEXT("INDEX_WIDTH designs=%d fields=%d tight=%d scale=%.3f"),Seen.Num(),Fields,TooTight,Scale);
    return TooTight==0&&Seen.Num()==Expected&&List(Magazines).Num()==4&&List(Ball).Num()==RoundKinds&&
        Design(BattleMag(2,6))==HeavyEmpty&&Design(KeyPacket(4,60))==KeyPacket(4,1)&&
        List(Guns).Num()==Levels(Primary)+Levels(SideSlot)&&List(Attachments).Num()==WideMag-Lenses&&
        Design(Supply(2,LooseMax,true))==Supply(2,1,true)&&Design(Rifle(1,7))==RifleMag&&
        Design(INDEX_NONE)==INDEX_NONE&&Design(Kinds)==INDEX_NONE;
}
#endif
