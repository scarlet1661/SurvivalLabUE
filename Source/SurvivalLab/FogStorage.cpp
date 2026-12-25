#include "FogStorage.h"
#include "FogCareer.h"
#include "RidgeSession.h"

namespace FogStore
{
    FIntPoint Shape(int32 Id,bool Turned)
    {
        static const FIntPoint Goods[]={
            {1,1},{1,1},{1,2},{1,1},{1,2},{1,3},{2,1},{2,2},
            {2,1},{1,3},{2,2},{2,1}};
        static const FIntPoint Equipment[]={{4,2},{2,3},{2,2},{3,2},{2,2},{1,2},{2,1},{2,2}};
        static_assert(UE_ARRAY_COUNT(Equipment)==Slots&&UE_ARRAY_COUNT(Goods)==Gear);
        if(Id<0||Id>=Kinds)return FIntPoint(0,0);
        FIntPoint D=IsCare(Id)?Product(Id).Size:IsSidearm(Id)||(IsFitting(Id)&&Id<Fittings+2)?FIntPoint(2,1):IsPlate(Id)?FIntPoint(2,2):(Id==Cloth||Id==Regulator)?FIntPoint(2,1):Id<Gear?Goods[Id]:IsGear(Id)?Equipment[SlotOf(Id)]:
            (IsMag(Id)||Id==Belt)?FIntPoint(1,2):Id==Mail?FIntPoint(2,1):FIntPoint(1,1);
        if(Turned)Swap(D.X,D.Y);
        return D;
    }
    int32 Area(int32 Id)
    {
        const auto D=Shape(Id);
        return D.X*D.Y;
    }
    float Mass(int32 Id)
    {
        static const float Kg[]={3.1f,1.3f,3.5f,1.2f,1.1f,.4f,.5f,.9f};
        if(Id>=0&&Id<Device)return Fog::Goods(Id).Kg;
        if(Gale(Id))return Id==GaleL?3.25f:4.38f;
        if(IsGear(Id))
        {
            static constexpr float Extra[]={.43f,.72f,1.55f,.59f,.39f,.11f,.18f,.36f};
            return Kg[SlotOf(Id)]+Extra[SlotOf(Id)]*(GradeOf(Id)-1);
        }
        if(IsPart(Id))
        {
            static constexpr float Weights[]={.68f,.25f,1.24f,.63f};
            return Weights[Id-Parts];
        }
        if(IsCast(Id))return Id==Wake?.49f:.32f;
        if(IsCare(Id))return Product(Id).Weight;
        if(IsSidearm(Id))return Id==Sidearms?.64f:.78f;
        if(IsFitting(Id))
        {
            static constexpr float Weight[]={.24f,.43f,.11f,.16f,.21f,.34f,.14f,.23f};
            return Weight[Id-Fittings];
        }
        if(IsLens(Id))return Id==Lenses?.21f:.43f;
        if(IsPlate(Id))return 1.1f+.45f*(Id-Plates);
        if(HeavyShell(Id)||HeavyLoose(Id))return (HeavyShell(Id)?.35f:0.f)+.021f*Rounds(Id);
        if(IsMag(Id))return (LongShell(Id)?.31f:.19f)+.014f*Rounds(Id);
        if(IsBox(Id))return .014f*Rounds(Id);
        if(Id==Belt)return URidgePack::Mass(ERidgeItem::Scanner);
        return Id==Mail?1.4f:Id==Echo?.7f:0.f;
    }
    int32 OutfitModel(int32 Slot,int32 Tier,int32 Mod,int32 Sight)
    {
        if(Slot==SideSlot)return Tier>=1&&Tier<=2?94+Tier-1:INDEX_NONE;
        static constexpr int32 Models[]={13,12,16,17,18,19,20,21};
        if(Slot<0||Slot>=Slots)return INDEX_NONE;
        if(Tier<0&&Slot==Primary)return 42;
        // The front fitting is a separate mesh. Never recolour the whole rifle on a swap.
        if(Slot==Primary&&(Tier==4||Tier==5))return 110+(Tier-4)*3+FMath::Clamp(Sight,0,2);
        if(Slot==Primary&&Tier>0&&Tier<=3&&Sight>0&&Sight<=2&&Mod>=0&&Mod<=2)return 65+(Sight-1)*9+Mod*3+Tier-1;
        if(Slot==Primary&&Tier>0&&Tier<=3&&Mod>0&&Mod<=2)return 52+(Mod-1)*3+Tier-1;
        return Tier==3?34+Slot:Tier==2?26+Slot:Models[Slot];
    }
    FString Variant(int32 Slot,int32 Tier)
    {
        if(Slot==SideSlot)return Tier>=1&&Tier<=2?Label(Kind(Slot,Tier)):FString(Name(Slot));
        if(FamilySlot(Slot)==Primary&&(Tier==4||Tier==5))return WeaponLine(Kind(Slot,Tier)).ModelName;
        static const TCHAR* Items[Slots][3]={
            {TEXT("灰桥步枪"),TEXT("山影步枪"),TEXT("潮石步枪")},
            {TEXT("轻便日行包"),TEXT("巡行背包"),TEXT("长途背包")},
            {TEXT("轻型背心"),TEXT("围护背心"),TEXT("重型护甲")},
            {TEXT("三联胸挂"),TEXT("侧扩胸挂"),TEXT("勤务胸挂")},
            {TEXT("覆布头盔"),TEXT("高切头盔"),TEXT("护颈重盔")},
            {TEXT("轻便耳罩"),TEXT("通话耳机"),TEXT("巡听耳机")},
            {TEXT("防尘面罩"),TEXT("密封面罩"),TEXT("双滤面罩")},
            {TEXT("随身小匣"),TEXT("加固保险箱"),TEXT("远行保险箱")}
        };
        if(Slot<0||Slot>=Slots)return {};
        if(Tier<0)return Slot==Pack?TEXT("借用旧包"):TEXT("借用旧步枪");
        return Tier?Items[Slot][FMath::Clamp(Tier-1,0,2)]:Name(Slot);
    }
    int32 Model(int32 Id)
    {
        if(Id>=0&&Id<Gear)return Id;
        if(IsGear(Id))return OutfitModel(SlotOf(Id),GradeOf(Id));
        if(IsPart(Id))return 43+Id-Parts;
        if(IsFitting(Id))return 83+Id-Fittings;
        if(IsMag(Id))return HeavyShell(Id)?116:LongShell(Id)?91:22;
        if(IsCast(Id))return 108+Id-Wake;
        if(IsCare(Id))return Product(Id).Model;
        if(IsSidearm(Id))return 94+Id-Sidearms;
        if(IsLens(Id))return 63+Id-Lenses;
        if(IsPlate(Id))return 49+Id-Plates;
        if(IsBox(Id)&&Family(Id))return 59+2*(Family(Id)-1);
        if(IsBox(Id))return 23;
        return Id==Belt?22:Id==Echo?7:Id==Mail?15:-1;
    }
    const TCHAR* Name(int32 Slot)
    {
        static const TCHAR* Names[]={TEXT("主武器"),TEXT("背包"),TEXT("防护背心"),TEXT("战术胸挂"),
            TEXT("头盔"),TEXT("耳机"),TEXT("面罩"),TEXT("保险箱")};
        return Slot==SideSlot?TEXT("手枪"):Slot==OtherPrimary?TEXT("另一把主武器"):Slot>=0&&Slot<Slots?Names[Slot]:TEXT("");
    }
    const TCHAR* Grade(int32 Rank)
    {
        return Rank<0?TEXT("借用"):Rank==0?TEXT("空置"):Rank==1?TEXT("标准"):Rank==2?TEXT("强化"):TEXT("精制");
    }
    FString Label(int32 Id)
    {
        if(Id>=0&&Id<Device)return Fog::Goods(Id).Title;
        if(Id>=Device&&Id<Gear)return Fog::Recipe(Id-Device).Name;
        if(IsPart(Id))
        {
            static const TCHAR* PartsName[]={TEXT("耐磨布卷"),TEXT("密封扣组"),TEXT("稳压模块"),TEXT("校准镜组")};
            return PartsName[Id-Parts];
        }
        if(IsGear(Id))return Variant(SlotOf(Id),GradeOf(Id));
        if(IsCast(Id))return Id==Wake?TEXT("沉潮手雷"):TEXT("白浪闪光弹");
        if(IsCare(Id))return Product(Id).Name;
        if(IsSidearm(Id))return Id==Sidearms?TEXT("潮铃手枪"):TEXT("桥哨手枪");
        if(IsFitting(Id))return PieceLabel((Id-Fittings)/2,1+(Id-Fittings)%2);
        if(IsLens(Id))return SightName(Id-Lenses+1);
        if(IsPlate(Id))
        {
            static const TCHAR* Models[]={TEXT("港勤插板"),TEXT("巡行插板"),TEXT("岩灰插板")};
            return Models[Id-Plates];
        }
        if(IsMag(Id))return FString::Printf(TEXT("%s %s %d/%d 发"),ShortGauge(Id),Rounds(Id)?(LongShell(Id)?TEXT("弹匣"):TEXT("短匣")):TEXT("空匣"),Rounds(Id),ClipSize(Id));
        if(IsBox(Id))return FString::Printf(TEXT("%s %s弹  %d 发"),ShortGauge(Id),Series(Family(Id)).Name,Rounds(Id));
        return Id==Belt?TEXT("随身弹袋"):
            Id==Echo?TEXT("回声匣"):Id==Mail?TEXT("中转箱"):TEXT("");
    }
    int32 PackSize(int32 Rank){return Rank<0?10:Rank?15+5*Rank:0;}
    int32 LoadKg(int32 Rank){return Rank<0?9:Rank?13+4*Rank:0;}
    FString Effect(int32 Slot,int32 Rank)
    {
        if(!Rank)return TEXT("未装备");
        switch(Slot)
        {
        case Primary:return Readout(Rank,{});
        case SideSlot:return TEXT("单发    /    12 发弹匣");
        case Pack:return FString::Printf(TEXT("容量 %d 格    限重 %d kg"),PackSize(Rank),LoadKg(Rank));
        case Vest:return FString::Printf(TEXT("本体 %d 级   耐久 %d    双插槽"),GuardClass(Kind(Vest,Rank)),Endurance(Kind(Vest,Rank)));
        case Rig:return FString::Printf(TEXT("快取空间  %d 格"),RigCells(Rank));
        case Helmet:return FString::Printf(TEXT("头部防护 %d 级    耐久 %d"),GuardClass(Kind(Helmet,Rank)),Endurance(Kind(Helmet,Rank)));
        case Headset:return FString::Printf(TEXT("听觉提示  %d m"),14+Rank*7);
        case Mask:return FString::Printf(TEXT("浓雾时体力消耗  -%d%%"),Rank*20);
        case Safe:return FString::Printf(TEXT("保护  %d × %d 格    失败保留"),SafeWidth(Rank),SafeCells(Rank)/SafeWidth(Rank));
        default:return TEXT("");
        }
    }
    int32 Price(int32 Slot)
    {
        static const int32 Prices[]={820,380,560,420,490,330,260,1450};
        return Slot>=0&&Slot<Slots?Prices[Slot]:0;
    }
    int32 RepackFee(int32 Key)
    {
        if(Key<0||Key>=RoundKinds||Key%Families==0)return 0;
        return Series(Key%Families).Price-Series(0).Price+(Key>=Families?35:0);
    }
    int32 ShopCost(int32 Id)
    {
        if(Gale(Id))return Id==GaleL?1370:1560;
        if(IsGear(Id)&&SlotOf(Id)==Primary)return GradeOf(Id)==1?820:GradeOf(Id)==2?1140:1290;
        if(IsGear(Id)&&SlotOf(Id)==Vest&&GradeOf(Id)>1)return GradeOf(Id)==2?1250:2150;
        if(IsFitting(Id))
        {
            static constexpr int PriceTag[]={290,415,170,250,315,390,460,610};
            return PriceTag[Id-Fittings];
        }
        if(IsCare(Id))return Id==CareTonic?0:Product(Id).Cost;
        if(Id==HeavyEmpty)return 160;
        if(Id==BattleMag(0))return ShopCost(HeavyEmpty)+(ShopCost(LooseRoundsFor(0,12,ECalibre::Heavy))*HeavySize+11)/12;
        if(HeavyLoose(Id)&&!Family(Id)&&Rounds(Id)==12)return 132;
        if(Id==RifleMag)return 105;
    if(Id==RifleFull)return ShopCost(RifleMag)+(Series(0).Price*RifleSize+11)/12;
    if(Id==Mag)return 70;
        if(Id==WideMag)return 215;
        if(IsLens(Id))return Id==Lenses?380:860;
        if(IsPlate(Id))return Id==Plates?245:Id==Plates+1?660:0;
        if(Id==Full)return 70+Series(0).Price;
        if(Id==Box)return Series(0).Price;
        return IsGear(Id)&&GradeOf(Id)==1?Price(SlotOf(Id)):0;
    }
    int32 Resale(int32 Id)
    {
        if(Id>=0&&Id<Device)return Fog::Goods(Id).Value;
        if(Id>=Device&&Id<Gear)return 240+65*(Id-Device);
        if(IsPart(Id))
        {
            static constexpr int Prices[]={200,320,610,490};
            return Prices[Id-Parts];
        }
        if(IsGear(Id)&&SlotOf(Id)==Primary)return ShopCost(Id)*3/10;
        if(IsGear(Id))return Price(SlotOf(Id))*GradeOf(Id)*3/10;
        if(IsCast(Id))return Id==Wake?62:45;
        if(IsCare(Id))return Product(Id).Cost*3/10;
        if(IsSidearm(Id))return Id==Sidearms?430:520;
        if(IsFitting(Id))return ShopCost(Id)*3/10;
        if(IsLens(Id))return Id==Lenses?140:310;
        if(IsPlate(Id))return Id==Plates?90:Id==Plates+1?240:430;
        const int Per=Family(Id)==1?10:Family(Id)==2?7:4;
        return IsMag(Id)?(LongShell(Id)?72:24)+Per*Rounds(Id):IsBox(Id)?Per*Rounds(Id):0;
    }
    const FPattern& Pattern(int32 Slot,int32 To)
    {
        static const FPattern Plans[2][Slots]={
            {{2,2,3,380},{0,2,1,200},{0,2,5,350},{0,2,2,240},{1,2,4,320},{2,1,4,240},{0,2,3,170},{3,2,5,560}},
            {{5,2,7,820},{4,2,6,460},{5,2,6,690},{4,1,5,480},{6,1,7,670},{4,2,7,440},{3,2,6,380},{6,2,7,980}}};
        return Plans[FMath::Clamp(To-2,0,1)][FMath::Clamp(Slot,0,Slots-1)];
    }
}

FFogGrid::FFogGrid(int32 Columns,int32 Limit):Width(FMath::Max(1,Columns)),Capacity(FMath::Max(0,Limit))
{
    Cells.Init(INDEX_NONE,Capacity);
}
int32 FFogGrid::Used()const
{
    int32 N=0;for(int32 C:Cells)N+=C!=INDEX_NONE;return N;
}
bool FFogGrid::Fits(const FFogTile& T,int32 Skip)const
{
    if(!Cells.IsValidIndex(T.Cell))return false;
    const FIntPoint Size=FogStore::Shape(T.Kind,T.bTurned);
    if(!Size.X||T.Cell%Width+Size.X>Width||T.Cell+(Size.Y-1)*Width+Size.X>Capacity)return false;
    for(int32 Y=0;Y<Size.Y;++Y)
        for(int32 X=0;X<Size.X;++X)
        {
            int32 Taken=Cells[T.Cell+Y*Width+X];
            if(Taken!=INDEX_NONE&&Taken!=Skip)return false;
        }
    return true;
}
void FFogGrid::Paint(const FFogTile& T,int32 Index)
{
    const FIntPoint Size=FogStore::Shape(T.Kind,T.bTurned);
    for(int32 Y=0;Y<Size.Y;++Y)
        for(int32 X=0;X<Size.X;++X)Cells[T.Cell+Y*Width+X]=Index;
}
bool FFogGrid::Place(const FFogTile& T)
{
    if(!Fits(T))return false;
    int32 Index=Tiles.Add(T);Paint(T,Index);return true;
}
bool FFogGrid::Move(int32 Index,int32 Cell,bool Turn)
{
    if(!Tiles.IsValidIndex(Index))return false;
    const FFogTile Next(Tiles[Index].Kind,Cell,Turn,Tiles[Index].State);
    if(!Fits(Next,Index))return false;
    Paint(Tiles[Index],INDEX_NONE);Tiles[Index]=Next;Paint(Next,Index);
    return true;
}
bool FFogGrid::Insert(int32 Kind,bool PreferTurn)
{
    const auto Size=FogStore::Shape(Kind);
    if(!Size.X)return false;
    for(int32 C=0;C<Capacity;++C)
        if(Cells[C]==INDEX_NONE&&(Place({Kind,C,PreferTurn})||(Size.X!=Size.Y&&Place({Kind,C,!PreferTurn}))))return true;
    return false;
}
bool FFogGrid::Restore(const TArray<FFogTile>& Saved)
{
    if(!Tiles.IsEmpty()||Saved.Num()>Capacity)return false;
    for(const auto& T:Saved)if(!Place(T)){Cells.Init(INDEX_NONE,Capacity);Tiles.Reset();return false;}
    return true;
}
int32 FFogGrid::Arrange(const TArray<int32>& Wanted,const TArray<FFogTile>& Saved)
{
    Cells.Init(INDEX_NONE,Capacity);Tiles.Reset();
    auto Left=Wanted;
    for(const auto& Item:Saved)
        if(Left.IsValidIndex(Item.Kind)&&Left[Item.Kind]>0&&Place(Item))--Left[Item.Kind];
    TArray<int32,TInlineAllocator<FogStore::Kinds>> Order;
    for(int K=0;K<Left.Num();++K)if(Left[K]>0)Order.Add(K);
    Order.Sort([](int A,int B)
    {
        int M=FogStore::Area(A),N=FogStore::Area(B);
        return M!=N?M>N:A<B;
    });
    int32 Unplaced=0;
    for(int K:Order)
    {
        while(Left[K]>0&&Insert(K))--Left[K];
        Unplaced+=Left[K];
    }
    return Unplaced;
}

float FFogEquipment::Load()const
{
    float Kg=0,Adjustment=0;
    for(int Slot=0;Slot<FogStore::WearSlots;++Slot)
    {
        if(!Rank[Slot])continue;
        Kg+=FogStore::Mass(FogStore::Kind(Slot,FMath::Max(Rank[Slot],1)));
        Adjustment+=Details[Slot].MassDelta();
    }
    for(int K:Pouches)Kg+=FogStore::Mass(K);
    for(int K:{MainShell,ReserveShell})if(K>=0)Kg+=FogStore::Mass(K);
    return Kg+Adjustment+PackedKg();
}
