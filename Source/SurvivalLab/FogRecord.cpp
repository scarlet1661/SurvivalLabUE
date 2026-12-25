#include "FogRecord.h"
#include "FogSun.h"
#include "FogCabinStores.h"
#include "FogCareer.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/SecureHash.h"
#include "HAL/CriticalSection.h"

namespace Fog
{
    int32 VisitorChance(int32 Level)
    {
        static constexpr int32 Rates[]={3,8,15};
        return Rates[FMath::Clamp(Level,0,2)];
    }
    const FSkill& Skill(int32 Level,bool Visitor)
    {
        static const FSkill Bands[]={
            {4,.48f,.775f,220.f,1.66f,33.f},
            {6,.345f,.555f,280.f,1.46f,46.f},
            {8,.238f,.411f,342.f,1.33f,57.f},
            {1,.157f,.284f,394.f,1.26f,68.f}};
        return Bands[Visitor?3:FMath::Clamp(Level,0,2)];
    }
    int32 DrawVisitor(FRandomStream& Draw,int32 Rivals,int32 Level)
    {
        if(Rivals<1||Draw.RandRange(0,99)>=VisitorChance(Level))return -1;
        return Draw.RandRange(1,Rivals);
    }
    const FGoods& Goods(int32 Id)
    {
        static const FGoods Table[]={
            {TEXT("纤维线轴"),TEXT("FX"),220,1,.4f}, {TEXT("车站邮戳"),TEXT("PS"),360,1,.2f},
            {TEXT("旧式电芯"),TEXT("DC"),470,2,1.1f},{TEXT("棱镜镜片"),TEXT("LS"),620,1,.3f},
            {TEXT("气象模块"),TEXT("WX"),860,2,1.6f},{TEXT("陶瓷线圈"),TEXT("RC"),1080,3,2.4f},
            {TEXT("晨霜保温片"),TEXT("IC"),1440,2,1.2f},{TEXT("北岭黑匣"),TEXT("NR"),1960,4,2.9f}};
        static_assert(UE_ARRAY_COUNT(Table)==Slots);
        check(Id>=0&&Id<Slots);
        return Table[Id];
    }
    FString Time(float Seconds)
    {
        const int32 N=FMath::CeilToInt(FMath::Max(0.f,Seconds));
        return FString::Printf(TEXT("%02d:%02d"),N/60,N%60);
    }
    FString Call(int32 Id)
    {
        static const TCHAR* CrewCalls[]={TEXT("你"),TEXT("夜航"),TEXT("白鹭"),TEXT("遥灯"),TEXT("陆桥"),TEXT("冬青"),TEXT("鸢尾"),TEXT("青岚"),TEXT("折光"),
            TEXT("南风"),TEXT("松柏"),TEXT("灰鲸"),TEXT("寒川"),TEXT("雨燕"),TEXT("陨星"),TEXT("灯塔"),TEXT("电台"),TEXT("黑潮")};
        static_assert(UE_ARRAY_COUNT(CrewCalls)>=1+8+3*3);
        return CrewCalls[FMath::Clamp(Id,0,int32(UE_ARRAY_COUNT(CrewCalls))-1)];
    }
    FString Site(int32 Id)
    {
        switch(Id)
        {
            case Relay:return TEXT("中继台");
            case Dispatch:return TEXT("南线货单 A");
            case Receipt:return TEXT("编组回执 B");
            case Echo:return TEXT("回声舱");
            case Forecast:return TEXT("补给落点");
            case 52:return TEXT("北调度录音机");
            case 53:return TEXT("东泵房回执板");
            case Broadcast:return TEXT("上次广播");
            case West:return TEXT("西门 01");
            case East:return TEXT("东门 02");
            case North:return TEXT("北线应急口 03");
            case Train:return TEXT("南线列车 04");
            case Air:return TEXT("空运坪 05");
            default:return Id>=FirstDrop?TEXT("遗留物资"):FString::Printf(TEXT("补给箱 %02d"),Id+1);
        }
    }
    FString Grade(int32 Level)
    {
        return Level==0?TEXT("常规"):Level==1?TEXT("警戒"):TEXT("风暴");
    }
}
float UFogVoyage::CoastHour()const
{
    return FMath::Fmod(FFogSun::Now()+ShiftHours,24.f);
}
void UFogVoyage::CycleShift()
{
    if(Round.bStarted&&!Round.bEnded)return;
    Shift=Shift==EFogShift::Live?EFogShift::Night:Shift==EFogShift::Night?EFogShift::Day:EFogShift::Live;
    ShiftHours=Shift==EFogShift::Live?0.f:(Shift==EFogShift::Night?22.f:9.f)+24.f-FFogSun::Now();
}
int32 FFogLedger::Value()const
{
    int32 N=0; for(int I=0;I<Fog::Slots;++I)N+=Stock[I]*Fog::Goods(I).Value;return N;
}
int32 FFogLedger::Quantity()const
{
    int32 Count=0;for(int32 Num:Stock)Count+=Num;return Count;
}
bool FFogLedger::Valid()const
{
    if(LastPassage<0||LastPassage>Expeditions||Crossing.Num()>512*1024||
        (!Crossing.IsEmpty()&&(!LastPassage||LastPassage!=Expeditions||Returns>=Expeditions)))return false;
    if(!Camp.Valid()||(Camp.Pitched()&&Duty.Met()&&Duty.Member!=Camp.Member))return false;
    if(!Duty.Valid(Returns)||!Transfer.Valid(*this)||Listings.Num()>ListingLimit)return false;
    for(const auto& T:Listings)
        if(T.Kind<0||T.Kind>=FogStore::Owned||T.Cell!=INDEX_NONE||T.bTurned||!T.State.Valid(T.Kind)||
            T.State.Seated>=0||T.State.Sight||T.State.HasFittings()||T.State.Loaded()||FogStore::Resale(T.Kind,T.State)<=0)return false;
    if(!Cabin.Valid(Expeditions)||!FogWatch::Valid(Journal,Recipe,Returns))return false;
    if(Revision<0||Revision>=MAX_int32-1||Credits<0||Credits>1000000000||Expeditions<0||Expeditions>10000000||
       Returns<0||Returns>Expeditions||LineRuns<0||LineRuns>Returns||Archive<0||Archive>Returns||Best<0||Best>2000000||
       Tier<0||Tier>3||Locker<0||Locker>1||Stock.Num()!=Fog::Slots)return false;
    if(Completed.Num()!=Fog::Guilds||Modules.Num()!=Fog::Devices||Delivery< -1||Delivery>Returns||
        Streak<0||HighStreak<Streak||HighStreak>Returns)return false;
    for(int32 N:Completed)if(N<0||N>Returns)return false;
    if(Standing()>Returns)return false;
    for(int32 N:Modules)if(N<0||N>100000)return false;
    if(Workshop<0||Workshop>3||Parts.Num()!=FogStore::Plates-FogStore::Parts)return false;
    if(Supplies.Num()!=FogStore::Owned-FogStore::Plates||WaitingDetails.Num()>100000)return false;
    for(int N:Supplies)if(N<0||N>100000)return false;
    for(const auto& T:Shelves)if(T.Kind>=FogStore::Owned||!T.State.Valid(T.Kind))return false;
    for(const auto& T:WaitingDetails)
        if(T.Kind>=FogStore::Owned||T.Cell!=INDEX_NONE||T.bTurned||!T.State.Valid(T.Kind)||T.State.Plain())return false;
    for(int32 N:Parts)if(N<0||N>100000)return false;
    if(Equipment.Num()!=FogStore::Parts-FogStore::Gear||Shelves.Num()>Capacity())return false;
    for(int32 N:Equipment)if(N<0||N>100000)return false;
    for(const int32 Qty:Stock)if(Qty<0||Qty>100000)return false;
    FFogEquipment SavedFit;
    if(!Wearing.Restore(SavedFit,*this))return false;
    return !Contents().ContainsByPredicate([](int32 N){return N<0;});
}
FString FFogLedger::LegacyKey()const
{
    FString S=FString::Printf(TEXT("Fog2|%s|%d|%d|%d"),*OldKey(),Delivery,HighStreak,Streak);
    for(int32 V:Completed)S+=FString::Printf(TEXT("|%d"),V);
    for(int32 V:Modules)S+=FString::Printf(TEXT("|%d"),V);
    if(LineRuns>0)S+=FString::Printf(TEXT("|Line3|%d"),LineRuns);
    return FMD5::HashAnsiString(*S);
}
FString FFogLedger::OldKey()const
{
    FString S=FString::Printf(TEXT("Fog1|%d|%d|%d|%d|%d|%d|%d|%d"),Revision,Credits,Expeditions,Returns,Archive,Best,Tier,Locker);
    for(int32 V:Stock)S+=FString::Printf(TEXT("|%d"),V);
    return FMD5::HashAnsiString(*S);
}
int32 FFogCache::Worth()const
{
    int32 Total=0;for(int32 It:Contents)Total+=Fog::Goods(It).Value;return Total;
}
int32 FFogRunner::Value()const
{
    int32 N=0;for(int32 It:Cargo)N+=Fog::Goods(It).Value;return N;
}
int32 FFogRunner::Count(int32 Idx)const
{
    int32 N=0;for(int It:Cargo)N+=It==Idx?1:0;return N;
}
int32 FFogRunner::KgTenths()const
{
    float M=(bEcho?.7f:0.f)+(bMail?1.4f:0.f);
    for(int It:Cargo)M+=Fog::Goods(It).Kg;
    for(int K:Spares)M+=FogStore::Mass(K);
    M+=FogStore::CarryMass(Layout);
    return FMath::RoundToInt(M*10);
}
void FFogRound::News(const FString& Text)
{
    Events.Insert(Fog::Time(Elapsed)+TEXT("   ")+Text,0);
    if(Events.Num()>6)Events.SetNum(6);
}
FFogCache* FFogRound::Cache(int32 Id){return Caches.FindByPredicate([Id](const auto& C){return C.Serial==Id;});}
const FFogCache* FFogRound::Cache(int32 Id)const{return Caches.FindByPredicate([Id](const auto& C){return C.Serial==Id;});}
int32 FFogRound::Active()const
{
    int32 N=0;for(const auto& Runner:Runners)N+=Runner.IsActive();return N;
}

FString UFogVoyage::SlotName(int32 Idx)const
{
    FString Base=TEXT("Fogline_Station01_");
#if !UE_BUILD_SHIPPING
    FString Key;
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFog"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeRecover"))||
       FParse::Param(FCommandLine::Get(),TEXT("RidgeContest"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeGates")))
    {
        Base=TEXT("Test_Fog_");
        if(FParse::Value(FCommandLine::Get(),TEXT("RidgeSlot="),Key))
            for(TCHAR C:Key.Left(48))if(FChar::IsAlnum(C)||C=='_'||C=='-')Base.AppendChar(C);
        Base+=TEXT("_");
    }
#endif
    return Base+(Idx==0?TEXT("A"):TEXT("B"));
}
static UFogSave* ReadLedger(const FString& Path)
{
    auto* Data=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(Path,0));
    if(!Data||Data->Format<1||Data->Format>18)return nullptr;
    auto& L=Data->Ledger;
    // Formats 12..18 may still carry the pre-calibre stock table. Validate
    // at its exact length, including a zero array omitted by the serializer.
    if(Data->Format>=12)
    {
        constexpr int32 OldCount=FogStore::LegacyOwned-FogStore::Plates;
        constexpr int32 PriorCount=FogStore::GaleL-FogStore::Plates;
        constexpr int32 CurrentCount=FogStore::Owned-FogStore::Plates;
        const bool Omitted=L.Supplies.Num()==CurrentCount&&!L.Supplies.ContainsByPredicate([](int N){return N!=0;});
        const int32 Present=L.Supplies.Num();
        if(Present==OldCount||Present==PriorCount||(Omitted&&Data->Stamp!=L.Key(Data->Format)))
        {
            bool Matched=false;
            for(int32 Width:{OldCount,PriorCount})
            {
                if(Present!=Width&&!Omitted)continue;
                L.Supplies.SetNumZeroed(Width);
                if(Data->Stamp==L.Key(Data->Format)){Matched=true;break;}
            }
            if(!Matched)return nullptr;
            L.Supplies.SetNumZeroed(CurrentCount);
            Data->Stamp=L.Key(Data->Format);
            Data->bExtendedAmmoTable=true;
        }
    }
    if(Data->Format==18)return L.Transfer.Issued()&&L.Placed()&&Data->Stamp==L.Key(18)?Data:nullptr;
    if(L.Transfer.Issued()||!L.Transfer.Valid(L))return nullptr;
    if(Data->Format==17)return L.Camp.Pitched()&&L.Placed()&&Data->Stamp==L.Key(17)?Data:nullptr;
    if(L.Camp.Pitched()||!L.Camp.Valid())return nullptr;
    if(Data->Format==16)return L.LastPassage>0&&Data->Stamp==L.Key(16)&&L.Placed()?Data:nullptr;
    if(L.LastPassage||!L.Crossing.IsEmpty())return nullptr;
    if(Data->Format==15)return L.Duty.Met()&&L.Duty.Valid(L.Returns)&&Data->Stamp==L.Key(15)&&L.Placed()?Data:nullptr;
    if(!L.Duty.Empty())return nullptr;
    if(Data->Format<10&&!L.Listings.IsEmpty())return nullptr;
    if(Data->Format==14)return Data->Stamp==L.Key()&&L.Placed()?Data:nullptr;
    if(Data->Format==13)return Data->Stamp==L.Key(13)&&L.Placed(true)?Data:nullptr;
    if(!L.Wearing.Packed.IsEmpty())return nullptr;
    if(Data->Format==12)
    {
        if(Data->Stamp!=L.Key(12)||!L.Placed(true))return nullptr;
        return Data;
    }
    if(Data->Format==10||Data->Format==11)
    {
        using namespace FogStore;
        const int32 OldEnd=Data->Format==10?RifleMag:LargePacket;
        const int32 Previous=OldEnd-Plates;
        // Unreal may omit the entire default all-zero array. Always check the
        // old digest against the old table before adding the new empty slots.
        if(L.Supplies.Num()==Owned-Plates&&!L.Supplies.ContainsByPredicate([](int N){return N!=0;}))
            L.Supplies.SetNum(Previous);
        if(L.Supplies.Num()!=Previous||Data->Stamp!=L.Key(Data->Format))return nullptr;
        for(const auto* Group:{&L.Shelves,&L.WaitingDetails,&L.Listings,&L.Cabin.Locker,&L.Cabin.Wardrobe,
            &L.Cabin.Racks,&L.Cabin.Showcase,&L.Wearing.Gear,&L.Wearing.Pockets})
            for(const auto& T:*Group)if(T.Kind<0||T.Kind>=OldEnd||T.State.Seated!=FFogSpec::UnsetWell)return nullptr;
        if(L.Wearing.Hand>=OldEnd||L.Wearing.Back>=OldEnd)return nullptr;
        L.Supplies.SetNumZeroed(Owned-Plates);

        return L.Placed(true)?Data:nullptr;
    }
    if(Data->Format<9)L.Wearing=FFogLoadout{};
    if(Data->Format>=8)
    {
        // v9 and the last v8 catalogue ended at the clinic shelf. A wholly
        // default array may be omitted. Validate its historical length, digest
        // and ID domain before any migration. In particular, the old temporary
        // Belt and Echo codes must never become stored castables.
        using namespace FogStore;
        constexpr int Current=Owned-Plates;
        const bool Omitted=L.Supplies.Num()==Current&&!L.Supplies.ContainsByPredicate([](int V){return V!=0;});
        int Limit=INDEX_NONE;
        for(int End:{EndCare,Water,FirstCare})
        {
            if(Data->Format==9&&End!=EndCare)break;
            if(!Omitted&&L.Supplies.Num()!=End-Plates)continue;
            if(Omitted)L.Supplies.SetNumZeroed(End-Plates);
            if(L.Key(Data->Format)==Data->Stamp){Limit=End;break;}
        }
        if(Limit<0)return nullptr;
        for(const auto* Group:{&L.Shelves,&L.WaitingDetails,&L.Cabin.Locker,&L.Cabin.Wardrobe,
                &L.Cabin.Racks,&L.Cabin.Showcase,&L.Wearing.Gear,&L.Wearing.Pockets})
            for(const auto& Piece:*Group)if(Piece.Kind<0||Piece.Kind>=Limit)return nullptr;
        L.Supplies.SetNumZeroed(Current);

        if(Limit==EndCare)return L.Placed(true)?Data:nullptr;
        if(!L.Valid())return nullptr;
        // The first nine consumables formerly occupied exactly one square.
        // Validate the old grid before relocating any enlarged packages.
        FFogGrid Prior(LegacyDepotWidth,L.LegacyCapacity());
        auto Left=L.Contents();
        for(const auto& Item:L.Shelves)
        {
            if(Item.Kind<0||Item.Kind>=Limit||--Left[Item.Kind]<0)return nullptr;
            const auto OldFootprint=Item.Kind>=FirstCare?FFogTile(0,Item.Cell):Item;
            if(!Prior.Place(OldFootprint))return nullptr;
        }
        for(int K=0;K<Limit;++K)if(Left[K]&&Prior.Insert(K>=FirstCare?0:K))return nullptr;
        for(const auto& Item:L.WaitingDetails)
            if(Item.Kind<0||Item.Kind>=Limit||--Left[Item.Kind]<0)return nullptr;
        if(!L.Placed(true))L.Arrange(false,true);

        return L.Placed(true)?Data:nullptr;
    }
    L.Cabin=FFogCabinSave{};
    auto ClearOldTarget=[&L]()
    {
        // Retiring the two former whole-item recipes must not alter the legacy
        // signature. Discard only the pin, never equipment, credits or components.
        if(L.Recipe==FogStore::Kind(0,2)||L.Recipe==FogStore::Kind(0,3))L.Recipe=-1;
    };
    if(Data->Format>=6)
    {
        const int Limit=Data->Format==6?FogStore::Lenses:FogStore::Fittings;
        // UE can omit an all-default array. Only an empty new default is
        // interchangeable with the exact empty array for that old version.
        if(L.Supplies.Num()==FogStore::Owned-FogStore::Plates&&
            !L.Supplies.ContainsByPredicate([](int N){return N!=0;}))
            L.Supplies.SetNum(Limit-FogStore::Plates);
        if(L.Supplies.Num()!=Limit-FogStore::Plates)return nullptr;
        for(auto* Items:{&L.Shelves,&L.WaitingDetails})for(auto& T:*Items)
        {
            if(T.Kind<0||T.Kind>=Limit)return nullptr;
            if(Data->Format==6)T.State.Sight=0;
            T.State.Butt=T.State.Grip=T.State.Guard=0;
        }
        if(Data->Stamp!=L.Key(Data->Format))return nullptr;
        L.Supplies.AddZeroed(FogStore::Owned-Limit);
        ClearOldTarget();

        return L.Placed(true)?Data:nullptr;
    }
    L.Supplies.Init(0,FogStore::Owned-FogStore::Plates);
    L.WaitingDetails.Reset();
    for(auto& T:L.Shelves)T.State={};
    if(Data->Format==5)
    {
        if(Data->Stamp!=L.V5Key())return nullptr;
        ClearOldTarget();

        return L.Placed(true)?Data:nullptr;
    }
    // Never import fields outside the original digest, even if present in the container.
    L.Journal=0;L.Recipe=INDEX_NONE;L.Workshop=0;L.Parts.Init(0,FogStore::Plates-FogStore::Parts);
    if(!L.Valid())return nullptr;
    if(Data->Format==4)
    {
        if(!L.Placed(true)||Data->Stamp!=L.V4Key())return nullptr;
        return Data;
    }
    // Earlier hashes never covered gear or coordinates.
    if(Data->Format==1)
    {
        if(L.LineRuns||Data->Stamp!=L.OldKey())return nullptr;
        L.Completed.Init(0,Fog::Guilds);L.Modules.Init(0,Fog::Devices);
        L.Streak=L.HighStreak=0;L.Delivery=-1;
    }
    else if(Data->Format!=(L.LineRuns>0?3:2)||Data->Stamp!=L.LegacyKey())return nullptr;
    L.Equipment.Init(0,FogStore::Parts-FogStore::Gear);L.Shelves.Reset();L.Arrange(false,true);
    return L.Placed(true)?Data:nullptr;
}

// v13 and earlier signed two independent grids. Verify those exact grids
// before changing width. Never publish a half-converted ledger or overwrite
// its source file just because the player opened the cabin.
static UFogSave* ReadFogSlot(const FString& Path)
{
    using namespace FogStore;
    auto* Data=ReadLedger(Path);
    if(!Data||Data->Format>=14)return Data;
    auto& L=Data->Ledger;
    FFogGrid Shared(DepotWidth,L.Capacity());
    for(auto T:L.Shelves)
    {
        T.Cell=T.Cell/LegacyDepotWidth*DepotWidth+T.Cell%LegacyDepotWidth;
        if(!Shared.Place(T))return nullptr;
    }
    // Preserve every unoccupied locker coordinate before relocating clashes.
    // Even identical customised items in the two old stores are two copies.
    TArray<FFogTile> Relocate;
    for(const auto& T:L.Cabin.Locker)
    {
        if(L.Count(T.Kind)>=100000)return nullptr;
        ++L.Units(T.Kind);
        if(!Shared.Place(T))Relocate.Add(T);
    }
    for(const auto& T:Relocate)
    {
        if(Shared.Insert(T.Kind))Shared.Tiles.Last().State=T.State;
        else if(!T.State.Plain())L.WaitingDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    }
    L.Cabin.Locker.Reset();
    L.Shelves=MoveTemp(Shared.Tiles);
    if(L.Waiting())L.Arrange();
    if(!L.Placed())return nullptr;
    Data->Stamp=L.Key();
    return Data;
}
// Keep the original bytes of the legacy slots before touching either. The suffix
// is deterministic across retries. A different archive is never overwritten.
static bool KeepLegacySlot(const FString& Name)
{
    if(!UGameplayStatics::DoesSaveGameExist(Name,0))return true;
    TArray<uint8> Original,Check;
    if(!UGameplayStatics::LoadDataFromSlot(Original,Name,0))return false;
    FMD5 Hash;uint8 Digest[16];
    Hash.Update(Original.GetData(),Original.Num());Hash.Final(Digest);
    const FString Backup=Name+TEXT("_Before1740_")+BytesToHex(Digest,16);
    if(!UGameplayStatics::DoesSaveGameExist(Backup,0)&&
        !UGameplayStatics::SaveDataToSlot(Original,Backup,0))return false;
    return UGameplayStatics::LoadDataFromSlot(Check,Backup,0)&&Check==Original;
}
void UFogVoyage::Load()
{
    if(bLoaded)return;
    Ledger=FFogLedger{};Slot=-1;
    LandingCover.Reset();
    int32 Unreadable=0;
    for(int I=0;I<2;++I)
    {
        const auto Name=SlotName(I);
        if(!UGameplayStatics::DoesSaveGameExist(Name,0))continue;
        auto* Data=ReadFogSlot(Name);
        if(!Data){++Unreadable;continue;}
        if(Slot==-1||Data->Ledger.Revision>Ledger.Revision){Ledger=Data->Ledger;Slot=I;}
    }
    bWriteBlocked=Unreadable>0&&Slot==-1;
    Selected=Ledger.Outfit();
    if(!bWriteBlocked&&Slot<0)Ledger.GrantStock();
    if(Unreadable)
    {
        UE_LOG(LogTemp,Warning,TEXT("FOG_SAVE_LOAD rejected=%d valid_slot=%d rev=%d read_only=%d"),Unreadable,Slot,Ledger.Revision,bWriteBlocked);
        Report=bWriteBlocked?TEXT("读档异常，原档保留。可演练或重开游戏"):TEXT("一份存档异常，已恢复可用记录");
    }
    if(Slot>=0)bPractice=false;
    if(bWriteBlocked)bPractice=true;
    bLoaded=true;
    if(!Ledger.Crossing.IsEmpty()&&!RecoverPassage())
    {
        Report=TEXT("交接异常，物资仍在途中，请重开游戏");bWriteBlocked=true;
    }
}
// The old slot format already describes an interrupted raid. On admission
// keep only insured units there, with no additional return or credits. The
// active player keeps those same units in their pack, never in their locker.
static bool WithLandingCover(FFogLedger& Disk,const TArray<int32>& Cover)
{
    if(Cover.IsEmpty())return true;
    for(int Id:Cover)
    {
        if(!Disk.Stock.IsValidIndex(Id)||Disk.Stock[Id]>=100000)return false;
        ++Disk.Stock[Id];
    }
    Disk.Streak=0;
    Disk.Arrange();
    return Disk.Valid()&&Disk.Placed();
}
bool UFogVoyage::Commit(FFogLedger Next)
{
    Load();
    if(!Ledger.Crossing.IsEmpty()&&(!Next.Crossing.IsEmpty()||Next.LastPassage!=Ledger.LastPassage))
    {Report=TEXT("正在交接随身物资，请先继续行动。");return false;}
    if(Ledger.Transfer.Issued()&&(Ledger.Transfer.Member!=Next.Transfer.Member||
        Next.Duty.Way!=Ledger.Duty.Way||Next.Transfer.Delivered<Ledger.Transfer.Delivered))
    {Report=TEXT("搬家记录已变，原档保留，请重开游戏");return false;}
    if(Ledger.Camp.Pitched()&&(!Next.Camp.Home(Ledger.Camp.Member,Ledger.Camp.Lot)||
        (Next.Camp.Built&Ledger.Camp.Built)!=Ledger.Camp.Built))
    {Report=TEXT("营地与地契不符，原档保留，请重开游戏");return false;}
    if(bWriteBlocked||Next.Revision!=Ledger.Revision||!Next.Valid())
    {
        UE_LOG(LogTemp,Warning,TEXT("FOG_SAVE_BLOCK readonly=%d active_rev=%d candidate_rev=%d"),bWriteBlocked,Ledger.Revision,Next.Revision);
        Report=bWriteBlocked?TEXT("存档只读，原档保留，请重开游戏"):TEXT("存档有变化，未写入，请重开游戏");return false;
    }
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting())Next.Arrange(true);
    if(!Next.Placed()){Report=TEXT("格位冲突，未保存，请整理储物柜再试");return false;}
    auto CurrentDisk=Ledger;
    if(!WithLandingCover(CurrentDisk,LandingCover)){Report=TEXT("无法核对保险物品");return false;}
    const FString ExpectedStamp=CurrentDisk.Key();
    TArray<int32> Cover;
    if(Round.bFromHall&&!Round.bPractice&&!Round.bEnded&&Round.bStarted&&!Round.Runners.IsEmpty())
    {
        const auto& Traveller=Round.Runners[0];
        for(int Id=0;Id<Fog::Slots;++Id)
        {
            const int Count=Traveller.ProtectedCount(Id);
            if(Count>Traveller.Count(Id)){Report=TEXT("保险物品与背包不符，请核对后重试");return false;}
            for(int N=0;N<Count;++N)Cover.Add(Id);
        }
    }
    // Pair the revision check with the write, even if two clients open the same depot.
    FSystemWideCriticalSection WriteLock(TEXT("SurvivalLab_")+SlotName(0));
    if(!WriteLock.IsValid()){Report=TEXT("其他窗口正在保存，请稍后重试");return false;}
    bool bLegacy=false;
    if(Slot>=0)
    {
        auto* Existing=ReadFogSlot(SlotName(Slot));
        bLegacy=Existing&&(Existing->bExtendedAmmoTable||Existing->Format<Next.SaveFormat());
        if(!Existing||Existing->Stamp!=ExpectedStamp){Report=TEXT("存档已变化，未覆盖，请重开游戏");return false;}
    }
    else if(UGameplayStatics::DoesSaveGameExist(SlotName(0),0)||UGameplayStatics::DoesSaveGameExist(SlotName(1),0))
    {
        Report=TEXT("其他窗口已新建存档，请重开游戏");return false;
    }
    const int32 Other=Slot==0?1:0;
    const FString NewSlot=SlotName(Other);
    if(UGameplayStatics::DoesSaveGameExist(NewSlot,0))
    {
        auto* Old=ReadFogSlot(NewSlot);
        if(Old&&(Old->Ledger.Revision>Ledger.Revision||
            (Old->Ledger.Revision==Ledger.Revision&&Old->Stamp!=ExpectedStamp)))
        {
            Report=TEXT("存档冲突，请重开游戏");return false;
        }
    }
    if(bLegacy&&(!KeepLegacySlot(SlotName(0))||!KeepLegacySlot(SlotName(1))))
    {
        Report=TEXT("未能核对旧档备份，原件已保留。请检查磁盘后重试。");return false;
    }
    Next.Revision++;
    auto* Out=CastChecked<UFogSave>(UGameplayStatics::CreateSaveGameObject(UFogSave::StaticClass()));
    Out->Format=Next.SaveFormat();Out->Ledger=Next;
    if(!WithLandingCover(Out->Ledger,Cover)){Report=TEXT("保险物品无法入库，本次未保存");return false;}
    Out->Stamp=Out->Ledger.Key();
    if(!UGameplayStatics::SaveGameToSlot(Out,NewSlot,0)){Report=TEXT("存档写入失败，请检查磁盘空间后重试");return false;}
    auto* ReadBack=ReadFogSlot(NewSlot);
    if(!ReadBack||ReadBack->Format!=Next.SaveFormat()||ReadBack->Stamp!=Out->Stamp){Report=TEXT("新档校验失败，请检查磁盘后重试");return false;}
    LandingCover=MoveTemp(Cover);
    Ledger=Next;Slot=Other;RefreshClaims();
    if(Selected.Borrowed()&&!CanBorrow())Selected=FFogEquipment{};
    Report.Reset();return true;
}
bool UFogVoyage::Sell(int32 Idx)
{
    Load();
    if(Suspended()||Idx>=Fog::Slots||Idx< -1)return false;
    auto Next=Ledger;
    const int Sold=Idx==-1?Ledger.Quantity():1;
    int32 Amount=0;
    for(int I=0;I<Fog::Slots;++I)
    {
        if(Idx>=0&&Idx!=I)continue;
        const int32 Count=Idx==-1?Next.Stock[I]:FMath::Min(Next.Stock[I],1);
        Amount+=Fog::Goods(I).Value*Count; Next.Stock[I]-=Count;
    }
    if(!Amount){Report=TEXT("没有可出售的库存。");return false;}
    Next.Credits+=Amount;
    if(!Commit(Next))return false;
    Report=FString::Printf(TEXT("已回收原料 ×%d   +%d CR   余额 %d CR"),Sold,Amount,Ledger.Credits);return true;
}
bool UFogVoyage::Upgrade(bool bSafe)
{
    Load();if(Suspended())return false;
    if((bSafe&&Ledger.Locker)||(!bSafe&&Ledger.Tier>=3)){Report=TEXT("这项改装已经完成。");return false;}
    const int32 Cost=bSafe?2500:1600+Ledger.Tier*1100;
    if(Cost>Ledger.Credits){Report=TEXT("余额不足。可出售带回的物资。");return false;}
    auto Next=Ledger;
    Next.Credits-=Cost;
    if(bSafe)++Next.Locker;else ++Next.Tier;
    if(!Commit(Next))return false;
    Report=bSafe?TEXT("保险仓已经启用。"):TEXT("储物柜增加 32 格，背包增加 3 格和 2 kg 负重。");return true;
}
int32 UFogVoyage::Fee()const{return bPractice||Kit==0?0:Kit==1?240:490;}
FString UFogVoyage::DepartureBlock(bool ValidateFit)const
{
    if(Suspended())
        return Round.bIncoming&&!CrossingReady()?TEXT("转场物资已接收。"):FString();
    if(CrossingReady())return TEXT("请先继续实验室转场。");
    if(Round.bStarted&&!Round.bEnded)return TEXT("行动已出发。");
    if(Contract< -1||Contract>=Fog::Guilds||Module< -1||Module>=Fog::Devices||Kit<0||Kit>2||
       Level<0||Level>2||MapId<0||MapId>=Fog::FieldCount)return TEXT("请重新选择行动方案。");
    const bool City=Fog::DistrictRaid(MapId);
    if(!City&&Contract==1&&Ledger.Completed[1]>=3&&Level<1)return TEXT("高空测绘需警戒以上，或改选自由行动");
    if(!City&&Contract==2&&Ledger.Completed[2]>=3&&Level<2)return TEXT("请选择风暴难度，或改选自由行动");
    if(NeedsReport())return TEXT("请先到枪匠处报到");
    // The HUD reads only cheap plan conditions. Reconcile exact inventory cells on submit.
    if(ValidateFit&&!FitReady())return TEXT("配装已变化，请重新选择。");
    if(!bPractice)
    {
        if(Ledger.Waiting())return TEXT("有物资待入库，请整理或出售后出击。");
        if(Ledger.Credits<Fee())return FString::Printf(TEXT("还差 %d CR，可改选基础补给"),Fee()-Ledger.Credits);
        if(Module>=0&&Ledger.Modules[Module]<1)return FString::Printf(TEXT("%s 缺 1 件，请在预设卸下"),Fog::Recipe(Module).Name);
    }
    return {};
}
bool UFogVoyage::Start(FString* Refusal)
{
    Load();
    if(Refusal)Refusal->Reset();
    // Only routine eligibility feedback may be collapsed. Never mute save errors.
    auto Block=[&](const FString& Reason)
    {
        Report=Reason;
        if(Refusal)*Refusal=Reason;
        return false;
    };
    const FString Issue=DepartureBlock(true);
    if(!Issue.IsEmpty())return Block(Issue);
    if(Suspended())return true;
    const bool City=Fog::DistrictRaid(MapId);
    auto Departure=Selected;
    const bool Meal=!bPractice&&Ledger.Cabin.Fed;
    const int PreviousStress=bPractice?0:Ledger.Cabin.Stress;
    bool ExtraBox=false;
    const int32 Payment=Fee();
    const bool First=Fog::Intro(Ledger,MapId);
    const int32 Schedule=Ledger.Returns%3;
    if(!bPractice)
    {
        auto Next=Ledger;Next.Unwear();++Next.Expeditions;Next.Credits-=Payment;
        if(Module>=0)--Next.Modules[Module];
        // Before the first return, fitting only hides reserved tiles. Debit
        // their exact cells so a twin elsewhere stays where the player left it.
        auto Reserved=FitClaims;
        auto Take=[&](int K,const FFogSpec& State)
        {
            const int I=FogStore::FindPiece(Reserved,K,State);
            if(I<0)return Next.Withdraw(K,State);
            if(Next.Count(K)<=0||!Next.Shelves.RemoveSingle(Reserved[I]))return false;
            Reserved.RemoveAt(I);
            --Next.Units(K);
            return true;
        };
        for(int I=0;I<FogStore::WearSlots;++I)
            if(I!=FogStore::Safe&&Selected.Rank[I]>0&&
                !Take(FogStore::Kind(I,Selected.Rank[I]),Selected.Details[I]))
            return Block(TEXT("所选物品不在储物柜"));
        const auto Prepared=Selected.PocketGrid();
        for(const auto& T:Prepared.Tiles)if(!Take(T.Kind,T.State))return Block(TEXT("随身物资已变化，请重新整备。"));
        for(const auto& T:Selected.Packed)if(!Take(T.Kind,T.State))return Block(TEXT("背包物资已变化，请重新整备。"));
        if(Selected.MainShell>=0&&!Take(Selected.MainShell,FFogSpec::Magazine(Selected.MainLayers)))return Block(TEXT("主武器弹匣已变化，请重新整备。"));
        if(Selected.ReserveShell>=0&&!Take(Selected.ReserveShell,FFogSpec::Magazine(Selected.ReserveLayers)))return Block(TEXT("备用弹匣已变化，请重新整备。"));
        // The stamp is for one expedition. A cancelled plan cannot sell
        // the allowance, and restarting a stored run never grants it twice.
        Next.Cabin.Fed=0;
        if(Ledger.Cabin.Issued==Ledger.Expeditions&&Departure.Rank[FogStore::Primary]>0)
        {
            if(!Departure.PutPocket(FogStore::Box))ExtraBox=true;
        }
        if(!CabinStock::Inspect(Next,Ledger.Expeditions,FMath::RandRange(0,3)))
        {Report=TEXT("储物柜检查失败，未出击。");return false;}
        if(!Commit(Next))return false;
    }
    Round=FFogRound{};
    Round.bPractice=bPractice;Round.Level=Level;Round.Kit=Kit;Round.MapId=MapId;Round.Paid=Payment;
    Round.Contract=City?-1:Contract;Round.Chapter=Round.Contract>=0?Ledger.Completed[Contract]:0;
    Round.Outfit=Module;
    Departure.PrepareMagazines();
    Round.Fitted=MoveTemp(Departure);
    Round.bMessMeal=Meal;Round.CarryStress=PreviousStress;Round.bExtraBox=ExtraBox;
    if(!bPractice){Selected=FFogEquipment{};FitClaims.Reset();}
    Round.Line.Leg=Fog::LineLeg(Ledger,MapId);
    Round.Line.bGone=City;
    Round.Line.bScheduled=!City&&Round.Line.Leg==Ledger.LineRuns%3;
    if(bTrackLine&&Round.Line.bScheduled){Round.Focus=7;Round.bManualTrack=true;}
    bTrackLine=false;
    Round.Freight=Schedule;Round.bIntroduction=First;
    Round.Seed=FMath::Rand();Round.Random.Initialize(Round.Seed);
    Round.bStarted=true;Round.Limit=Fog::RaidLimit(Round.MapId);
    Report.Reset();return true;
}
