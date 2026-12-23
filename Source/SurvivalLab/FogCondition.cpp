#include "FogRecord.h"
#include "Misc/SecureHash.h"

namespace FogStore
{
    // Fictional game scales. Feed id zero is also the legacy supply family.
    const FSeries& Series(int32 Type)
    {
        static constexpr FSeries Data[]={
            {TEXT("标准"),24,2,90},{TEXT("霜蓝"),19,4,290},{TEXT("陶红"),31,1,185}};
        static_assert(UE_ARRAY_COUNT(Data)==Families);
        return Data[FMath::Clamp(Type,0,Families-1)];
    }
    int32 Endurance(int32 K)
    {
        if(IsPlate(K))return (K-Plates+1)*40;
        if(IsGear(K))
        {
            if(SlotOf(K)==Vest)return GradeOf(K)*25;
            if(SlotOf(K)==Helmet)return 16+GradeOf(K)*16;
        }
        return 0;
    }
    int32 GuardClass(int32 K)
    {
        if(IsPlate(K))return 2+K-Plates;
        if(IsGear(K))
        {
            if(SlotOf(K)==Vest)return GradeOf(K)==3?2:1;
            if(SlotOf(K)==Helmet)return 1+GradeOf(K);
        }
        return 0;
    }
    int32 Effective(int32 K,int32 Wear)
    {
        const int Cap=Endurance(K);
        if(!Cap||Wear>=Cap)return 0;
        return FMath::Max(1,GuardClass(K)-(Wear*4>=Cap*3?2:Wear*2>=Cap?1:0));
    }
    const TCHAR* ModName(int32 Id)
    {
        static const TCHAR* Names[]={TEXT("原装"),TEXT("雾行"),TEXT("留声")};
        return Names[FMath::Clamp(Id,0,2)];
    }
    const TCHAR* SightName(int32 Sight)
    {
        static const TCHAR* Names[]={TEXT("原装机瞄"),TEXT("港灯点镜"),TEXT("望潮低倍镜")};
        return Names[FMath::Clamp(Sight,0,2)];
    }
    const TCHAR* SightDetail(int32 Sight)
    {
        static const TCHAR* Info[]={TEXT("开放缺口    /    随枪保留"),TEXT("1×    /    开窗红点"),TEXT("2×    /    环形视野")};
        return Info[FMath::Clamp(Sight,0,2)];
    }
    int32 Resale(int32 K,const FFogSpec& Spec)
    {
        if(!Spec.Layers||!IsMag(K))return Resale(K);
        if(!Spec.Valid(K))return 0;
        int Value=LongShell(K)?72:24;
        for(int Type=0;Type<Families;++Type)Value+=CountOf(K,Spec.Layers,Type)*Resale(Supply(Type,1,true));
        return Value;
    }
    FString Status(int32 K,const FFogSpec& Spec)
    {
        if(Endurance(K))
        {
            const int N=Endurance(K);
            return FString::Printf(TEXT("%d 级   ·   耐久 %d / %d"),Effective(K,Spec.Wear),N-Spec.Wear,N);
        }
        if(K==Wake)return TEXT("延时爆炸   ·   靠近会自伤");
        if(K==Whitecap)return TEXT("强光致盲   ·   转身或找掩体");
        if(IsCare(K))return Product(K).Effect;
        if(IsFitting(K))return PieceEffect((K-Fittings)/2,(K-Fittings)%2+1);
        if(IsSidearm(K))return Spec.Seated>=0?FString::Printf(TEXT("单发   /   弹匣 %d / 12"),Rounds(Spec.Seated)):
            FString(TEXT("单发   /   需要 12 发弹匣"));
        if(IsLens(K))return SightDetail(K-Lenses+1);
        if(IsGear(K)&&SlotOf(K)==Primary)return FString::Printf(TEXT("%s   /   %s    ·    改件 %d"),*GearLabel(Primary,GradeOf(K)),SightName(Spec.Sight),int(!!Spec.Mod)+int(!!Spec.Grip)+int(!!Spec.Guard)+int(!!Spec.Butt));
        if(IsBox(K)&&Rounds(K))
        {
            const auto& S=Series(Family(K));
            return FString::Printf(TEXT("%s    伤害 %d    穿透 %d"),S.Name,S.Damage,S.Penetration);
        }
        return {};
    }

    FString Inserts(const FFogSpec& Spec)
    {
        auto Read=[](const FFogInsert& Plate)->FString
        {
            if(!Plate.Rank)return TEXT("空");
            if(!Plate.Left())return TEXT("损坏");
            return FString::Printf(TEXT("%d级 %d/%d"),Effective(PlateKind(Plate.Rank),Plate.Wear),Plate.Left(),Plate.Max());
        };
        return FString::Printf(TEXT("前 %s    后 %s"),*Read(Spec.Front),*Read(Spec.Back));
    }

    int32 FindPiece(const TArray<FFogTile>& Items,int32 Kind,const FFogSpec& Spec)
    {
        return Items.IndexOfByPredicate([&](const auto& T){return T.Kind==Kind&&T.State==Spec;});
    }
    FFogSpec BestPiece(const TArray<FFogTile>& Items,int32 K,int32 Skip)
    {
        int Best=MIN_int32;FFogSpec Spec;
        for(int I=0;I<Items.Num();++I)if(I!=Skip&&Items[I].Kind==K)
        {
            const auto& Piece=Items[I].State;
            const int Score=Piece.Front.Left()+Piece.Back.Left()-Piece.Wear+int(Piece.Mod!=0)+int(!!Piece.Butt)+int(!!Piece.Grip)+int(!!Piece.Guard)+Piece.Sight;
            if(Score>Best){Spec=Piece;Best=Score;}
        }
        return Spec;
    }
    // Preserve exact cells first. A sort can move those cells, but it cannot
    // discard a damaged piece or apply its settings to two identical copies.
    bool RestoreSpecs(const TArray<FFogTile>& Old,TArray<FFogTile>& Current,TArray<FFogTile>* Unplaced)
    {
        TArray<FFogTile> Missing;
        for(const auto& T:Old)if(!T.State.Plain()&&(T.Cell<0||!Current.Contains(T)))Missing.Add(T);
        for(const auto& T:Missing)
        {
            const int Slot=FindPiece(Current,T.Kind,{});
            if(Slot>=0)Current[Slot].State=T.State;
            else if(Unplaced)Unplaced->Emplace(T.Kind,INDEX_NONE,false,T.State);
            else return false;
        }
        return true;
    }
    float CarryMass(const TArray<FFogTile>& Items)
    {
        float Total=0;
        for(const auto& T:Items)Total+=T.State.MassDelta();
        return Total;
    }
}
bool FFogSpec::Valid(int32 K)const
{
    using namespace FogStore;
    if(!ValidLayers(K,Layers)||K<0||K>=Kinds||Wear<0||Wear>Endurance(K)||Mod<0||Mod>2||Sight<0||Sight>2||!Front.Valid()||!Back.Valid())return false;
    if(Butt<0||Butt>2||Grip<0||Grip>2||Guard<0||Guard>2)return false;
    if(IsSidearm(K))
    {
        // The side magazine is embedded in the exact item. An empty well is
        // plain so an unloaded sidearm still fits the original drawer stack.
        if(Seated!=UnsetWell&&(!IsMag(Seated)||LongShell(Seated)))return false;
    }
    else if(Seated!=UnsetWell&&(!IsGear(K)||SlotOf(K)!=Primary||(Seated!=INDEX_NONE&&!IsMag(Seated))))return false;
    if(!ValidLayers(Seated,SeatedLayers))return false;
    if((HasFittings()||Sight)&&(!IsGear(K)||SlotOf(K)!=Primary))return false;
    return !Loaded()||(IsGear(K)&&SlotOf(K)==Vest);
}
float FFogSpec::MassDelta()const
{
    float Delta=Mod==1?-.68f:Mod==2?.23f:0.f;
    for(int I=0;I<FogStore::FrontEnd;++I)if(Part(I))Delta+=FogStore::Mass(FogStore::Fitting(I,Part(I)));
    if(Seated>=0)Delta+=FogStore::Mass(Seated);
    if(Sight)Delta+=FogStore::Mass(FogStore::LensKind(Sight));
    if(Front.Rank)Delta+=FogStore::Mass(FogStore::PlateKind(Front.Rank));
    if(Back.Rank)Delta+=FogStore::Mass(FogStore::PlateKind(Back.Rank));
    return Delta;
}
FString FFogSpec::Digest()const
{
    auto Base=FString::Printf(TEXT("|%d,%d,%d,%d,%d,%d"),Wear,Mod,Front.Rank,Front.Wear,Back.Rank,Back.Wear);
    if(Seated!=UnsetWell)Base+=FString::Printf(TEXT(",a%d:%lld"),Seated,SeatedLayers);
    if(Layers)Base+=FString::Printf(TEXT(",m%lld"),Layers);
    if(Sight)Base+=FString::Printf(TEXT(",s%d"),Sight);
    if(ExtraCode())Base+=FString::Printf(TEXT(",x%d"),ExtraCode());
    return Base;
}

FString FFogLedger::Key(int32 Version)const
{
    if(Version==0)Version=SaveFormat();
    FString Text=FString::Printf(TEXT("Fog%d|"),Version)+V5Key();
    if(Version>=15)Text+=Duty.Digest();
    if(Version>=17)Text+=Camp.Digest();
    if(Version>=18)Text+=Transfer.Digest();
    if(Version>=16)Text+=FString::Printf(TEXT("|b1:%d|"),LastPassage)+BytesToHex(Crossing.GetData(),Crossing.Num());
    for(int N:Supplies)Text+=FString::Printf(TEXT("|%d"),N);
    for(const auto& T:Shelves)Text+=T.State.Digest();
    Text+=TEXT("|waiting");
    for(const auto& T:WaitingDetails)Text+=FString::Printf(TEXT("|%d"),T.Kind)+T.State.Digest();
    if(Version>=8)Text+=Cabin.Digest();
    if(Version>=9)Text+=Wearing.Digest();
    for(const auto& T:Listings)Text+=FString::Printf(TEXT("|market:%d:"),T.Kind)+T.State.Digest();
    return FMD5::HashAnsiString(*Text);
}
int32& FFogLedger::Units(int32 K)
{
    check(K>=0&&K<FogStore::Owned);
    if(K>=FogStore::Plates)return Supplies[K-FogStore::Plates];
    if(K>=FogStore::Parts)return Parts[K-FogStore::Parts];
    if(K>=FogStore::Gear)return Equipment[K-FogStore::Gear];
    if(K>=FogStore::Device)return Modules[K-FogStore::Device];
    return Stock[K];
}
bool FFogLedger::HasPiece(int32 K,const FFogSpec& State)const
{
    return FogStore::FindPiece(Wearing.Gear,K,State)>=0||HasStored(K,State);
}
bool FFogLedger::HasStored(int32 K,const FFogSpec& State)const
{
    if(Count(K)<=Wearing.Count(K)||!State.Valid(K))return false;
    if(FogStore::FindPiece(Shelves,K,State)>=0||FogStore::FindPiece(WaitingDetails,K,State)>=0)return true;
    if(!State.Plain())return false;
    int Remaining=Count(K)-Wearing.Count(K);
    for(const auto& T:Shelves)if(T.Kind==K)--Remaining;
    for(const auto& T:WaitingDetails)if(T.Kind==K)--Remaining;
    return Remaining>0;
}
FFogSpec FFogLedger::PreferredPiece(int32 K)const
{
    for(const auto& T:Wearing.Gear)if(T.Kind==K)return T.State;
    const auto Shelf=FogStore::BestPiece(Shelves,K);
    if(HasPiece(K,Shelf))return Shelf;
    return FogStore::BestPiece(WaitingDetails,K);
}
bool FFogLedger::Withdraw(int32 K,const FFogSpec& State)
{
    if(!HasStored(K,State))return false;
    // An item coming off the body has no shelf yet. Consume it before
    // disturbing an unrelated identical item placed manually in the depot.
    const int J=FogStore::FindPiece(WaitingDetails,K,State);
    if(J>=0)WaitingDetails.RemoveAt(J);
    else
    {
        int Loose=Count(K)-Wearing.Count(K);
        for(const auto& T:Shelves)if(T.Kind==K)--Loose;
        for(const auto& T:WaitingDetails)if(T.Kind==K)--Loose;
        if(!State.Plain()||Loose<=0)
        {
            const int I=FogStore::FindPiece(Shelves,K,State);
            if(I<0)return false;
            Shelves.RemoveAt(I);
        }
    }
    --Units(K);
    return true;
}
bool FFogLedger::Deposit(int32 K,const FFogSpec& State)
{
    if(K<0||K>=FogStore::Owned||!State.Valid(K)||Count(K)>=100000)return false;
    ++Units(K);
    if(!State.Plain())WaitingDetails.Emplace(K,INDEX_NONE,false,State);
    return true;
}
FFogSpec FFogCache::PeekExtra(int32 K)const
{
    for(const auto& T:ExtraDetails)if(T.Kind==K)return T.State;
    return {};
}
void FFogCache::AddExtra(int32 K,const FFogSpec& Spec)
{
    Extras.Add(K);
    if(!Spec.Plain())ExtraDetails.Emplace(K,INDEX_NONE,false,Spec);
}
void FFogCache::RemoveExtra(int32 K,const FFogSpec* Exact)
{
    if((Exact&&!HasExtra(K,*Exact))||!Extras.RemoveSingle(K))return;
    const int At=ExtraDetails.IndexOfByPredicate([K,Exact](const auto& T)
    {return T.Kind==K&&(!Exact||T.State==*Exact);});
    if(At>=0)ExtraDetails.RemoveAt(At);
}
