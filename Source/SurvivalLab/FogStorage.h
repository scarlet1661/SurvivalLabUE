#pragma once
#include "CoreMinimal.h"
#include "FogStorage.generated.h"

struct FClinicTuning;

// An item retains its own condition when worn, transferred, sold or sorted.
// Default constructed data is an ordinary, unused, unmodified piece.
USTRUCT()
struct FFogInsert
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Rank=0;
    UPROPERTY(SaveGame) int32 Wear=0;
    int32 Max()const{return Rank*40;}
    int32 Left()const{return Max()-Wear;}
    bool Valid()const{return Rank>=0&&Rank<=3&&Wear>=0&&Wear<=Max();}
    bool operator==(const FFogInsert& B)const{return Rank==B.Rank&&Wear==B.Wear;}
};

USTRUCT()
struct FFogSpec
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Wear=0;
    UPROPERTY(SaveGame) int32 Mod=0;
    UPROPERTY(SaveGame) int32 Sight=0;
    UPROPERTY(SaveGame) int32 Butt=0;
    UPROPERTY(SaveGame) int32 Grip=0;
    UPROPERTY(SaveGame) int32 Guard=0;
    int32 Part(int32 Group)const
    {
        switch(Group){case 0:return Butt;case 1:return Grip;case 2:return Guard;case 3:return Mod;default:return 0;}
    }
    bool SetPart(int32 Group,int32 Code)
    {
        if(Code<0||Code>2)return false;
        switch(Group){case 0:Butt=Code;break;case 1:Grip=Code;break;case 2:Guard=Code;break;case 3:Mod=Code;break;default:return false;}
        return true;
    }
    int32 LayerCode()const{return ExtraCode()+64*Mod;}
    int32 ExtraCode()const{return Butt+Grip*4+Guard*16;}
    bool HasFittings()const{return Butt||Grip||Guard||Mod;}
    UPROPERTY(SaveGame) FFogInsert Front;
    UPROPERTY(SaveGame) FFogInsert Back;
    UPROPERTY(SaveGame) int64 Layers=0;
    // On a stored rifle the complete magazine is one contained piece. -2 is
    // the legacy automatic deployment choice, -1 is an intentionally open well.
    static constexpr int32 UnsetWell=-2;
    UPROPERTY(SaveGame) int32 Seated=UnsetWell;
    UPROPERTY(SaveGame) int64 SeatedLayers=0;
    void ClearWell(){Seated=UnsetWell;SeatedLayers=0;}
    static FFogSpec Magazine(int64 Stack){FFogSpec Spec;Spec.Layers=Stack;return Spec;}
    bool Loaded()const{return Front.Rank||Back.Rank;}
    bool Plain()const{return Seated==UnsetWell&&!SeatedLayers&&!Layers&&!Wear&&!HasFittings()&&!Sight&&!Loaded()&&!Front.Wear&&!Back.Wear;}
    bool Valid(int32 K)const;
    bool operator==(const FFogSpec& B)const{return Seated==B.Seated&&SeatedLayers==B.SeatedLayers&&Layers==B.Layers&&Wear==B.Wear&&Mod==B.Mod&&Butt==B.Butt&&Grip==B.Grip&&Guard==B.Guard&&Sight==B.Sight&&Front==B.Front&&Back==B.Back;}
    float MassDelta()const;
    FString Digest()const;
};

// A cell always means the upper-left corner. Kind is stable across save versions.
USTRUCT()
struct FFogTile
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Kind=-1;
    UPROPERTY(SaveGame) int32 Cell=-1;
    UPROPERTY(SaveGame) bool bTurned=false;
    UPROPERTY(SaveGame) FFogSpec State;
    FFogTile()=default;
    FFogTile(int32 K,int32 C,bool T=false):Kind(K),Cell(C),bTurned(T){}
    FFogTile(int32 K,int32 C,bool T,const FFogSpec& Details):Kind(K),Cell(C),bTurned(T),State(Details){}
    bool operator==(const FFogTile& B)const{return Kind==B.Kind&&Cell==B.Cell&&bTurned==B.bTurned&&State==B.State;}
};

namespace FogStore
{
    inline constexpr int32 Device=8, Gear=12, Mag=36, Full=48, Ammo=49, Box=60;
    // The first 65 ids are stable in warehouses. Field-only tokens are never saved.
    inline constexpr int32 Parts=61,Cloth=61,Clasps=62,Regulator=63,Optics=64;
    inline constexpr int32 Plates=65,Special=68,FamilySize=24,Families=3,Lenses=Special+2*FamilySize;
    inline constexpr int32 Fittings=Lenses+2,WideMag=Fittings+8,WideSize=20,Sidearms=WideMag+1+Families*WideSize;
    inline constexpr int32 FirstCare=Sidearms+2,CareBrace=FirstCare,CareGauze=FirstCare+1,CareSeal=FirstCare+2,
        CareRelief=FirstCare+3,CareRation=FirstCare+4,CareTobacco=FirstCare+5,CareSpirit=FirstCare+6,
        CareAntibiotic=FirstCare+7,CareTonic=FirstCare+8,
        Water=FirstCare+9,Patch=Water+1,CareFlush=Patch+1,EndCare=CareFlush+1;
    inline constexpr int32 Wake=EndCare,Whitecap=Wake+1;
    // Preserve identifiers for old shells (12 and 20), loose packets and wearables.
    inline constexpr int32 RifleMag=Whitecap+1,RifleSize=30,RifleFull=RifleMag+RifleSize;
    // Keep every saved 1..12 round packet and magazine id. Only the new counts
    // use the appended range, so migrating a ledger never refills its ammo.
    inline constexpr int32 LooseMax=60,LegacyPacket=Box-Ammo+1,ExtraCounts=LooseMax-LegacyPacket;
    // Every existing saved item (including the old 20-round well) keeps its id.
    inline constexpr int32 LargePacket=RifleMag+1+Families*RifleSize,LegacyOwned=LargePacket+Families*ExtraCounts;
    inline constexpr int32 HeavySize=20,HeavyEmpty=LegacyOwned,HeavyPacket=HeavyEmpty+1+Families*HeavySize;
    // Existing item identifiers are part of save data. New rifles follow the last packet.
    inline constexpr int32 GaleL=HeavyPacket+Families*LooseMax,GaleH=GaleL+1,Owned=GaleH+1;
    enum class ECalibre : uint8 { None, Light, Heavy };
    enum class EFeed : uint8 { None, Compact, Standard, Heavy };
    struct FWeaponLine
    {
        const TCHAR* Platform;
        const TCHAR* ModelName;
        ECalibre Calibre;
        EFeed Feed;
    };
    constexpr bool IsCast(int32 K){return K==Wake||K==Whitecap;}
    constexpr bool IsCare(int32 K){return K>=FirstCare&&K<EndCare;}
    struct FProduct
    {
        const TCHAR* Name;
        const TCHAR* Action;
        const TCHAR* Effect;
        int32 Use;
        int32 Model;
        float Weight=0.f;
        int32 Cost=0;
        float Time=0.f;
        FIntPoint Size{0,0};
    };
    const FProduct& Product(int32 K);
    bool ConfigureRemedies(const FClinicTuning& Rules);
    inline constexpr int32 Belt=Owned,Echo=Belt+1,Mail=Belt+2,Kinds=Mail+1;
    constexpr bool IsPart(int32 Id){return Id>=Parts&&Id<Plates;}
    constexpr bool IsPlate(int32 Id){return Id>=Plates&&Id<Special;}
    constexpr int32 PlateKind(int32 Rank){return Rank>0&&Rank<=3?Plates+Rank-1:INDEX_NONE;}
    constexpr bool IsAlternate(int32 Id){return Id>=Special&&Id<Lenses;}
    constexpr bool IsLens(int32 Id){return Id>=Lenses&&Id<Fittings;}
    constexpr int32 LensKind(int32 Sight){return Sight>0&&Sight<=2?Lenses+Sight-1:INDEX_NONE;}
    // The glass remains a separate part. Codes 1/2 in each family are physical
    // pieces in stock until mounted. Zero is the base body.
    inline constexpr int32 Tail=0,Palm=1,Fore=2,FrontEnd=3,Mounts=4;
    constexpr bool IsFitting(int32 Id){return Id>=Fittings&&Id<WideMag;}
    constexpr bool IsSidearm(int32 Id){return Id>=Sidearms&&Id<FirstCare;}
    constexpr int32 ShoreSidearm(int32 MapId){return Sidearms+(MapId==1?1:0);}
    constexpr int32 Fitting(int32 Group,int32 Option)
    {
        return Group>=0&&Group<Mounts&&Option>=1&&Option<=2?Fittings+Group*2+Option-1:INDEX_NONE;
    }
    constexpr bool IsInsert(int32 K){return IsPlate(K)||IsLens(K)||IsFitting(K);}
    const TCHAR* SocketLabel(int32 Group);
    const TCHAR* PieceLabel(int32 Group,int32 Option);
    const TCHAR* PieceEffect(int32 Group,int32 Option);
    // UI and simulation share these fictional per-model ratings.
    struct FBalance
    {
        int32 Pace=100,Control=100,Focus=100,Power=100,Merit=0;
        int32 Ergonomics=0,Vertical=0,Horizontal=0,Stability=0;
        float MOA=0.f;
        int32 Velocity=0;
        float RaiseTime()const{return Ergonomics>0?1.51f-.0081f*Ergonomics:1.f;}
        float ShotInterval()const{return .094f*100.f/FMath::Max(1,Pace);}
        int32 RPM()const{return FMath::RoundToInt(60.f/ShotInterval());}
        bool operator==(const FBalance&)const=default;
    };
    FBalance Balance(int32 Rank,const FFogSpec& Spec);
    FString Readout(int32 Rank,const FFogSpec& Spec);
    FString GearLabel(int32 Slot,int32 Rank);
    const TCHAR* SightName(int32 Sight);
    const TCHAR* SightDetail(int32 Sight);
    inline constexpr int32 Primary=0, Pack=1, Vest=2, Rig=3, Helmet=4, Headset=5, Mask=6, Safe=7, Slots=8;
    inline constexpr int32 CounterStart=Slots+4;
    inline constexpr int32 CounterGoods[]={Patch,CareGauze,CareSeal,CareFlush,
        CareBrace,CareRelief,CareAntibiotic,CareTonic,CareRation,Water,CareSpirit,CareTobacco};
    static_assert(UE_ARRAY_COUNT(CounterGoods)==EndCare-FirstCare);
    constexpr int32 CounterProduct(int32 Row)
    {
        return Row>=CounterStart&&Row<CounterStart+int32(UE_ARRAY_COUNT(CounterGoods))?CounterGoods[Row-CounterStart]:INDEX_NONE;
    }
    constexpr int32 CounterRow(int32 K)
    {
        for(int I=0;I<int(UE_ARRAY_COUNT(CounterGoods));++I)if(CounterGoods[I]==K)return CounterStart+I;
        return INDEX_NONE;
    }
    inline constexpr int32 DepotWidth=16,DepotRows=80,LegacyDepotWidth=10,BagWidth=5;
    // A second mount shares the primary item family. Keep the eight serialized
    // categories and the cache bit mask unchanged.
    inline constexpr int32 OtherPrimary=Slots, SideSlot=Slots+1, WearSlots=Slots+2;
    constexpr int32 FamilySlot(int32 Mount){return Mount==OtherPrimary?Primary:Mount;}
    constexpr bool Gale(int32 Id){return Id==GaleL||Id==GaleH;}
    constexpr int32 Kind(int32 Slot,int32 Grade)
    {
        if(FamilySlot(Slot)==Primary&&(Grade==4||Grade==5))return Grade==4?GaleL:GaleH;
        return Slot==SideSlot?Sidearms+Grade-1:Gear+FamilySlot(Slot)*3+Grade-1;
    }
    constexpr int32 SlotOf(int32 Id){return Gale(Id)?Primary:IsSidearm(Id)?SideSlot:(Id-Gear)/3;}
    constexpr int32 GradeOf(int32 Id){return Gale(Id)?4+(Id-GaleL):IsSidearm(Id)?Id-Sidearms+1:(Id-Gear)%3+1;}
    constexpr bool IsGear(int32 Id){return (Id>=Gear&&Id<Mag)||Gale(Id);}
    // Sidearms travel as individual items, outside the eight cache mask bits.
    constexpr bool IsWearable(int32 Id){return IsGear(Id)||IsSidearm(Id);}
    constexpr int32 Levels(int32 Mount){return Mount==SideSlot?2:FamilySlot(Mount)==Primary?5:3;}
    constexpr bool IsWide(int32 Id){return Id>=WideMag&&Id<Sidearms;}
    constexpr bool IsRifleMag(int32 Id){return Id>=RifleMag&&Id<LargePacket;}
    constexpr bool IsLargePacket(int32 Id){return Id>=LargePacket&&Id<LegacyOwned;}
    constexpr bool HeavyShell(int32 Id){return Id>=HeavyEmpty&&Id<HeavyPacket;}
    constexpr bool HeavyLoose(int32 Id){return Id>=HeavyPacket&&Id<GaleL;}
    constexpr bool LongShell(int32 Id){return IsWide(Id)||IsRifleMag(Id)||HeavyShell(Id);}
    constexpr bool IsMag(int32 Id){return (Id>=Mag&&Id<=Full)||LongShell(Id)||(IsAlternate(Id)&&(Id-Special)%FamilySize<12);}
    constexpr bool IsBox(int32 Id){return HeavyLoose(Id)||IsLargePacket(Id)||(Id>=Ammo&&Id<=Box)||(IsAlternate(Id)&&(Id-Special)%FamilySize>=12);}
    constexpr bool RifleGun(int32 K){return IsGear(K)&&SlotOf(K)==Primary;}
    constexpr FWeaponLine WeaponLine(int32 Gun)
    {
        if(Gun==GaleL)return {TEXT("岬风"),TEXT("岬风轻型"),ECalibre::Light,EFeed::Standard};
        if(Gun==GaleH)return {TEXT("岬风"),TEXT("岬风重型"),ECalibre::Heavy,EFeed::Heavy};
        if(RifleGun(Gun))
        {
            const auto Name=Gun==Gear?TEXT("灰桥"):Gun==Gear+1?TEXT("山影"):TEXT("潮石");
            return {Name,Name,ECalibre::Light,EFeed::Standard};
        }
        if(IsSidearm(Gun))return {TEXT("短匣"),Gun==Sidearms?TEXT("潮铃"):TEXT("桥哨"),ECalibre::Light,EFeed::Compact};
        return {TEXT(""),TEXT(""),ECalibre::None,EFeed::None};
    }
    constexpr ECalibre Calibre(int32 K)
    {
        if(HeavyShell(K)||HeavyLoose(K))return ECalibre::Heavy;
        return IsMag(K)||IsBox(K)?ECalibre::Light:WeaponLine(K).Calibre;
    }
    constexpr const TCHAR* GaugeName(ECalibre C)
    {
        return C==ECalibre::Light?TEXT("5.56×45"):C==ECalibre::Heavy?TEXT("7.62×51"):TEXT("");
    }
    constexpr const TCHAR* GaugeName(int32 K){return GaugeName(Calibre(K));}
    constexpr const TCHAR* ShortGauge(int32 K)
    {
        return Calibre(K)==ECalibre::Light?TEXT("5.56"):Calibre(K)==ECalibre::Heavy?TEXT("7.62"):TEXT("");
    }
    constexpr EFeed FeedPattern(int32 Shell)
    {
        return !IsMag(Shell)?EFeed::None:HeavyShell(Shell)?EFeed::Heavy:LongShell(Shell)?EFeed::Standard:EFeed::Compact;
    }
    constexpr const TCHAR* PortIssue(FWeaponLine Gun,int32 Shell)
    {
        if(Gun.Feed==EFeed::None)return TEXT("请先装备武器");
        if(!IsMag(Shell))return TEXT("请选择弹匣");
        if(Gun.Calibre!=Calibre(Shell))return Gun.Calibre==ECalibre::Heavy?TEXT("需要 7.62×51 弹匣"):TEXT("需要 5.56×45 弹匣");
        if(Gun.Feed==FeedPattern(Shell))return nullptr;
        // Legacy compact adapters also fit standard rifles.
        if(Gun.Feed==EFeed::Standard&&FeedPattern(Shell)==EFeed::Compact)return nullptr;
        return Gun.Feed==EFeed::Compact?TEXT("手枪仅适配 12 发短匣"):TEXT("弹匣接口不同");
    }
    constexpr const TCHAR* WellIssue(int32 Gun,int32 Shell){return PortIssue(WeaponLine(Gun),Shell);}
    constexpr bool FitsWell(int32 Gun,int32 Shell){return WellIssue(Gun,Shell)==nullptr;}
    constexpr bool PocketItem(int32 K){return IsMag(K)||IsBox(K)||IsCare(K)||IsCast(K);}
    constexpr int32 ClipSize(int32 Id){return HeavyShell(Id)?HeavySize:IsRifleMag(Id)?RifleSize:IsWide(Id)?WideSize:12;}
    constexpr int32 Family(int32 Id)
    {
        if(HeavyLoose(Id))return (Id-HeavyPacket)/LooseMax;
        if(HeavyShell(Id))return Id==HeavyEmpty?0:(Id-HeavyEmpty-1)/HeavySize;
        return IsLargePacket(Id)?(Id-LargePacket)/ExtraCounts:IsRifleMag(Id)&&Id>RifleMag?(Id-RifleMag-1)/RifleSize:
            IsWide(Id)&&Id>WideMag?(Id-WideMag-1)/WideSize:IsAlternate(Id)?1+(Id-Special)/FamilySize:0;
    }
    // Stack keys are for counts only. Layer digits and artwork use Family, including on a heavy magazine.
    constexpr int32 RoundKinds=Families*2;
    constexpr int32 AmmoKey(int32 Id){return Family(Id)+(Calibre(Id)==ECalibre::Heavy?Families:0);}
    constexpr bool SameRounds(int32 A,int32 B){return IsBox(A)&&IsBox(B)&&AmmoKey(A)==AmmoKey(B);}
    constexpr int32 MagazineStyle(int32 Id){return HeavyShell(Id)?2*Families:IsMag(Id)?(LongShell(Id)?Families:0):INDEX_NONE;}
    constexpr int32 Rounds(int32 Id)
    {
        if(HeavyLoose(Id))return 1+(Id-HeavyPacket)%LooseMax;
        if(HeavyShell(Id))return Id==HeavyEmpty?0:1+(Id-HeavyEmpty-1)%HeavySize;
        if(IsLargePacket(Id))return LegacyPacket+1+(Id-LargePacket)%ExtraCounts;
        if(IsRifleMag(Id))return Id>RifleMag?1+(Id-RifleMag-1)%RifleSize:0;
        if(IsWide(Id))return Id>WideMag?1+(Id-WideMag-1)%WideSize:0;
        return IsAlternate(Id)?1+(Id-Special)%12:IsMag(Id)?Id-Mag:IsBox(Id)?Id-Ammo+1:0;
    }
    // Empty magazines have no family, but keep their shell. Empty packets disappear.
    constexpr int32 Supply(int32 Type,int32 N,bool Loose=false,int32 Capacity=12,ECalibre C=ECalibre::Light)
    {
        if(Type<0||Type>=Families||N<0)return INDEX_NONE;
        if(C==ECalibre::Heavy)
        {
            if(Loose)return N>0&&N<=LooseMax?HeavyPacket+Type*LooseMax+N-1:INDEX_NONE;
            return Capacity!=HeavySize||N>HeavySize?INDEX_NONE:N?HeavyEmpty+Type*HeavySize+N:HeavyEmpty;
        }
        if(C!=ECalibre::Light)return INDEX_NONE;
        if(Loose)
        {
            if(N==0||N>LooseMax)return INDEX_NONE;
            if(N>LegacyPacket)return LargePacket+Type*ExtraCounts+(N-LegacyPacket-1);
            return Type?Special+(Type-1)*FamilySize+LegacyPacket+N-1:Ammo+N-1;
        }
        if(N>Capacity)return INDEX_NONE;
        if(Capacity==RifleSize)return N?RifleMag+Type*RifleSize+N:RifleMag;
        if(Capacity==WideSize)return N?WideMag+Type*WideSize+N:WideMag;
        if(Capacity!=12)return INDEX_NONE;
        if(N==0)return Mag;
        return Type?Special+(Type-1)*FamilySize+N-1:Mag+N;
    }
    constexpr int32 Rifle(int32 Type,int32 Count=RifleSize){return Supply(Type,Count,false,RifleSize);}
    static_assert(Rifle(0)==RifleFull&&Rifle(1,0)==RifleMag&&Rifle(2)==LargePacket-1);
    constexpr int32 BattleMag(int32 Type,int32 Count=HeavySize){return Supply(Type,Count,false,HeavySize,ECalibre::Heavy);}
    constexpr int32 LooseRoundsFor(int32 Type,int32 Count,ECalibre C){return Supply(Type,Count,true,12,C);}
    constexpr int32 EquipmentOffer(int32 Row,int32 Tier)
    {
        if(Row==Slots||Row==Slots+1)return Row==Slots?RifleFull:Box;
        if(Row==Slots+2||Row==Slots+3)return Row==Slots+2?BattleMag(0):LooseRoundsFor(0,12,ECalibre::Heavy);
        return Row>=0&&Row<Slots?Kind(Row,Row==Primary&&Tier>0&&Tier<=Levels(Row)?Tier:1):INDEX_NONE;
    }
    constexpr int32 PacketLike(int32 K,int32 Count){return LooseRoundsFor(Family(K),Count,Calibre(K));}
    constexpr int32 ShellLike(int32 K,int32 Type,int32 Count){return Supply(Type,Count,false,ClipSize(K),Calibre(K));}
    constexpr int32 KeyPacket(int32 Key,int32 Count)
    {
        return Key<0||Key>=RoundKinds?INDEX_NONE:LooseRoundsFor(Key%Families,Count,Key<Families?ECalibre::Light:ECalibre::Heavy);
    }
    constexpr int32 StandardMag(ECalibre C,int32 Type,int32 Count)
    {
        return C==ECalibre::Heavy?BattleMag(Type,Count):C==ECalibre::Light?Rifle(Type,Count):INDEX_NONE;
    }
    static_assert(BattleMag(2,0)==HeavyEmpty&&BattleMag(2)==HeavyPacket-1&&LooseRoundsFor(2,60,ECalibre::Heavy)==GaleL-1);
    static_assert(FitsWell(GaleH,BattleMag(0))&&!FitsWell(GaleL,BattleMag(0))&&FitsWell(GaleL,RifleFull)&&!FitsWell(GaleH,RifleFull));
    static_assert(!FitsWell(Gear,HeavyEmpty)&&FitsWell(Gear,WideMag)&&!FitsWell(Sidearms,WideMag));
    static_assert(Supply(0,12,true)==Box&&Supply(0,13,true)==LargePacket&&Supply(2,60,true)==LegacyOwned-1);
    static_assert(Supply(0,61,true)==INDEX_NONE&&Supply(0,0,true)==INDEX_NONE);
    // Move only loose rounds of the same family. An empty source ceases to be a tile.
    constexpr int32 StackRounds(int32& Dest,int32& Source,int32 Limit=LooseMax)
    {
        if(&Dest==&Source||!SameRounds(Dest,Source)||Limit<=0)return 0;
        const int32 Space=LooseMax-Rounds(Dest);
        const int32 Available=Rounds(Source)<Limit?Rounds(Source):Limit;
        const int32 Count=Space<Available?Space:Available;
        Dest=PacketLike(Dest,Rounds(Dest)+Count);
        Source=PacketLike(Source,Rounds(Source)-Count);
        return Count;
    }
    // The kind still records shell size, count and the next round. Each
    // base-three digit records the change of family to the round underneath.
    // A uniform stack is zero, including every legacy shell. 3^29 fits int64.
    static_assert(Families==3&&RifleSize==30&&WideSize==20);
    constexpr bool ValidLayers(int32 Id,int64 Layers)
    {
        if(!Layers)return true;
        if(Layers<0||!IsMag(Id)||Rounds(Id)<2)return false;
        for(int N=Rounds(Id)-1;N>0&&Layers;--N)Layers/=Families;
        return !Layers;
    }
    constexpr bool CanTopUp(int32 Target,int32 Packet)
    {
        return IsMag(Target)&&IsBox(Packet)&&Calibre(Target)==Calibre(Packet)&&Rounds(Target)<ClipSize(Target);
    }
    constexpr int32 Feed(int32& Target,int64& Layers,int32& Packet,int32 Limit=1)
    {
        if(!CanTopUp(Target,Packet)||!ValidLayers(Target,Layers)||Limit<1)return 0;
        const int32 Type=Family(Packet);
        int32 Count=0;
        while(Count<Limit&&CanTopUp(Target,Packet))
        {
            if(Rounds(Target))Layers=Layers*Families+(Family(Target)+Families-Type)%Families;
            Target=ShellLike(Target,Type,Rounds(Target)+1);
            Packet=PacketLike(Packet,Rounds(Packet)-1);
            ++Count;
        }
        return Count;
    }
    constexpr int32 Unseat(int32& Shell,int64& Layers)
    {
        if(!IsMag(Shell)||!Rounds(Shell)||!ValidLayers(Shell,Layers))return INDEX_NONE;
        const int32 Out=Family(Shell);
        Shell=ShellLike(Shell,(Out+int32(Layers%Families))%Families,Rounds(Shell)-1);
        Layers/=Families;
        return Out;
    }
    constexpr int32 CountOf(int32 Shell,int64 Layers,int32 Type)
    {
        if(!ValidLayers(Shell,Layers)||!IsMag(Shell))return 0;
        int32 Count=0;
        while(Rounds(Shell))Count+=Unseat(Shell,Layers)==Type;
        return Count;
    }
    static_assert(Supply(2,WideSize,false,WideSize)==Sidearms-1&&Supply(0,0,false,WideSize)==WideMag);
    // v10 ended before RifleMag. Keep its byte-range boundary stable.
    // A magazine is carried by its int32 item id, never by its small display code.
    static_assert(RifleMag<249);
    static_assert(std::is_same_v<decltype(FFogTile::Kind),int32> &&
        LegacyOwned==RifleMag+1+Families*(RifleSize+ExtraCounts)&&Belt>LooseRoundsFor(2,60,ECalibre::Heavy)&&Mail>Echo);
    struct FSeries {const TCHAR* Name;int32 Damage,Penetration,Price;};
    const FSeries& Series(int32 Type);
    int32 RepackFee(int32 Key);
    // The inspection lens and both hands use the same mesh identifiers.
    inline constexpr const TCHAR* RoundProps[]={TEXT("HandSupply"),TEXT("RoundFrost"),TEXT("RoundClay")};
    static_assert(UE_ARRAY_COUNT(RoundProps)==Families);
    int32 Endurance(int32 K);
    int32 GuardClass(int32 K);
    int32 Effective(int32 K,int32 Wear);
    const TCHAR* ModName(int32 Id);
    FString Status(int32 K,const FFogSpec& Spec);
    int32 Resale(int32 K,const FFogSpec& Spec);
    inline int32 ConsignValue(int32 K,const FFogSpec& Spec)
    {
        const int32 Base=Resale(K,Spec);
        return Base+Base/4;
    }
    FString Inserts(const FFogSpec& Spec);
    FFogSpec BestPiece(const TArray<FFogTile>& Items,int32 Kind,int32 Skip=INDEX_NONE);
    int32 FindPiece(const TArray<FFogTile>& Items,int32 Kind,const FFogSpec& State);
    bool RestoreSpecs(const TArray<FFogTile>& Old,TArray<FFogTile>& Current,TArray<FFogTile>* Unplaced=nullptr);
    float CarryMass(const TArray<FFogTile>& Items);
    constexpr int32 RigCells(int32 Rank){return Rank>0?4+2*Rank:3;}
    constexpr int32 DeepPockets(int32 Rank){return Rank>0?FMath::Max(3,Rank+1):1;}
    constexpr int32 PocketWidth(int32 Rank){return RigCells(Rank)-DeepPockets(Rank);}
    constexpr int32 SafeWidth(int32 Rank){return Rank==3?3:2;}
    constexpr int32 SafeCells(int32 Rank){return 2*Rank;}
    FIntPoint Shape(int32 Id,bool Turned=false);
    int32 Area(int32 Id);
    FName HandlingSound(int32 Id);
    float Mass(int32 Id);
    int32 Model(int32 Id);
    int32 OutfitModel(int32 Slot,int32 Tier,int32 Mod=0,int32 Sight=0);
    FString Variant(int32 Slot,int32 Tier);
    const TCHAR* Name(int32 Slot);
    const TCHAR* Grade(int32 Rank);
    FString Label(int32 Id);
    FString Effect(int32 Slot,int32 Rank);
    int32 Price(int32 Slot);
    int32 ShopCost(int32 Id);
    int32 Resale(int32 Id);
    int32 PackSize(int32 Rank);
    int32 LoadKg(int32 Rank);
    struct FPattern {int32 A,Need,B,Cost;};
    const FPattern& Pattern(int32 Slot,int32 To);
}

// A work order pins a particular cell or physical worn mount, never a grade.
struct FFogGunTarget
{
    static constexpr int32 Glass=FogStore::Mounts,Well=Glass+1,Count=Well+1;
    int32 Revision=INDEX_NONE,Mount=INDEX_NONE;
    FFogTile Piece;
    int32 Shell=FFogSpec::UnsetWell;
    int64 Order=0;
    bool operator==(const FFogGunTarget&)const=default;
    bool bInPack=false;
    bool Carrier()const{return FogStore::IsGear(Piece.Kind)&&FogStore::SlotOf(Piece.Kind)==FogStore::Vest;}
    FFogSpec Removed(int32 Socket)const
    {
        if(!Carrier())return FFogSpec::Magazine(Socket==Well?Order:0);
        FFogSpec Spec;
        Spec.Wear=(Socket?Piece.State.Back:Piece.State.Front).Wear;
        return Spec;
    }
    bool Matches(int32 Socket,int32 K)const
    {
        using namespace FogStore;
        if(Carrier())return (Socket==0||Socket==1)&&IsPlate(K);
        if(Socket==Well)return FitsWell(Piece.Kind,K);
        if(!RifleGun(Piece.Kind))return false;
        if(Socket==Glass)return IsLens(K);
        return IsFitting(K)&&Socket==(K-Fittings)/2;
    }
    int32 Installed(int32 Socket)const
    {
        using namespace FogStore;
        if(Carrier())return Socket==0?PlateKind(Piece.State.Front.Rank):Socket==1?PlateKind(Piece.State.Back.Rank):INDEX_NONE;
        if(Socket==Well)return Shell<0?INDEX_NONE:Shell;
        if(Socket==Glass)return LensKind(Piece.State.Sight);
        return Fitting(Socket,Piece.State.Part(Socket));
    }
    bool Preview(int32 Socket,const FFogTile* Incoming,FFogGunTarget& Result)const;
};

// Rank -1 is borrowed, 0 empty, 1..3 owned. Borrowed gear never enters a ledger.
struct FFogEquipment
{
    int32 Rank[FogStore::WearSlots]={};
    int32 GunAt(int32 Slot)const
    {
        using namespace FogStore;
        if(Slot!=Primary&&Slot!=OtherPrimary&&Slot!=SideSlot)return INDEX_NONE;
        if(Slot==Primary&&Rank[Slot]==-1)return Kind(Primary,1);
        return Rank[Slot]>0&&Rank[Slot]<=Levels(Slot)?Kind(Slot,Rank[Slot]):INDEX_NONE;
    }
    FFogSpec Details[FogStore::WearSlots];
    // Primary always refers to the item in hand for the field simulation.
    // The two physical cards keep their positions when the player switches.
    static constexpr int32 AutoLoad=FFogSpec::UnsetWell;
    // Used only during preparation. In the field, FFogRunner owns both
    // mounted magazines, and the launch instructions are cleared.
    int32 MainShell=AutoLoad,ReserveShell=AutoLoad;
    int64 MainLayers=0,ReserveLayers=0;
    TArray<int64> PocketLayers;
    int64 LayersAt(int32 I)const{return PocketLayers.IsValidIndex(I)?PocketLayers[I]:0;}
    void SetLayers(int32 I,int64 Layers)
    {
        check(Pouches.IsValidIndex(I));
        PocketLayers.SetNumZeroed(Pouches.Num());PocketLayers[I]=Layers;
    }
    int32 Assigned(int32 K)const;
    int32 PlannedMagazine(int32 Mount)const;
    int32 Attached(int32 Mount)const
    {
        if(Mount==FogStore::SideSlot)return Details[Mount].Seated;
        const int32 Separate=Mount==FogStore::Primary?MainShell:ReserveShell;
        return Separate==AutoLoad?Details[Mount].Seated:Separate;
    }
    int64 AttachedOrder(int32 Mount)const
    {
        if(Mount==FogStore::SideSlot||Details[Mount].Seated!=AutoLoad)return Details[Mount].SeatedLayers;
        return Mount==FogStore::Primary?MainLayers:ReserveLayers;
    }
    int32 LoadedRounds()const{return FogStore::Rounds(Attached(FogStore::Primary))+FogStore::Rounds(Attached(FogStore::OtherPrimary));}
    bool HasMountedMagazine()const{return Attached(FogStore::Primary)>=0||Attached(FogStore::OtherPrimary)>=0;}
    void PrepareMagazines();
    bool bSecondActive=false;
    int32 PrimaryAt(int32 Card)const{return Card==int(bSecondActive)?FogStore::Primary:FogStore::OtherPrimary;}
    void FlipPrimaries()
    {
        Swap(Rank[FogStore::Primary],Rank[FogStore::OtherPrimary]);
        Swap(Details[FogStore::Primary],Details[FogStore::OtherPrimary]);
        Swap(MainShell,ReserveShell);Swap(MainLayers,ReserveLayers);
        bSecondActive=!bSecondActive;
    }
    bool OwnsPair(const struct FFogLedger& Ledger)const;
    // Remaining soft carrier fabric, distinct from either removable plate.
    int32 Shell(int32 I)const{return Rank[I]>0?FogStore::Endurance(FogStore::Kind(I,Rank[I]))-Details[I].Wear:0;}
    int32 ViewStyle()const{return Details[FogStore::Primary].Sight;}
    int32 RifleStyle()const{return Details[FogStore::Primary].Mod;}
    // Only used between sorties. The live runner takes ownership on spawn.
    TArray<FFogTile> Packed;
    float PackedKg()const;
    bool CanPack(const struct FFogLedger& Ledger)const;
    bool PackTile(const struct FFogLedger& Ledger,FFogTile Item,FString& Report);
    bool WearTile(const FFogTile& Item,int Mount,FString& Report);
    TArray<int32> Pouches;
    // Parallel anchors preserve gaps and distinguish two identical objects.
    // The bottom row exists only under a deep pocket. Never rotate across seams.
    TArray<int32> PocketCells;
    bool CanWearRig(int32 Level)const;
    struct FFogGrid PocketGrid()const;
    int32 PocketAnchor(int32 K,int32 Hover)const;
    bool PocketFits(int32 K,int32 Cell,int32 From=INDEX_NONE)const;
    bool PutPocket(int32 K,int32 Cell=INDEX_NONE,int64 Layers=0);
    void RemovePocket(int32 Index);
    int32 ShiftPocket(int32 From,int32 Cell);
    bool Empty()const{for(int32 N:Rank)if(N)return false;return Pouches.IsEmpty()&&Packed.IsEmpty();}
    int32 Used()const{int32 N=0;for(int32 K:Pouches)N+=FogStore::Area(K);return N;}
    int32 Wardrobe()const{int32 Bits=0;for(int I=0;I<FogStore::Slots;++I)if(Rank[I])Bits|=1<<I;return Bits;}
    int32 Appearance()const
    {
        int32 Bits=0;
        for(int I=0;I<FogStore::Slots;++I)Bits|=(Rank[I]<0?4:Rank[I]>=4?Rank[I]+1:Rank[I])<<(3*I);
        return Bits|((Rank[0]>0?RifleStyle():0)<<24)|((Rank[0]>0?ViewStyle():0)<<26);
    }
    float Load()const;
    bool Borrowed()const{return Rank[0]<0||Rank[1]<0||Rank[FogStore::OtherPrimary]<0;}
};

struct FFogGrid
{
    int32 Width,Capacity;
    TArray<FFogTile> Tiles;
    TArray<int32> Cells;
    FFogGrid(int32 Columns,int32 Limit);
    bool Fits(const FFogTile& T,int32 Skip=INDEX_NONE)const;
    int32 At(int32 Cell)const{return Cells.IsValidIndex(Cell)?Cells[Cell]:INDEX_NONE;}
    int32 Used()const;
    bool Place(const FFogTile& T);
    bool Move(int32 Index,int32 Cell,bool Turn);
    bool Insert(int32 Kind,bool PreferTurn=false);
    bool Restore(const TArray<FFogTile>& Saved);
    // First keep surviving pieces in place. Only an explicit sort may move them.
    int32 Arrange(const TArray<int32>& Wanted,const TArray<FFogTile>& Saved);
private:
    void Paint(const FFogTile& T,int32 Index);
};
