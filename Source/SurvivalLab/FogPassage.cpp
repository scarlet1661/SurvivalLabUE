#include "FogRun.h"
#include "FogBasin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

// The receipt contains the player and the terms already paid, never references
// to the old world, its containers, targeting state, AI, or a second ledger.
namespace
{
    template<typename T>
    void Field(FArchive& Ar,T& Value)
    {
        T::StaticStruct()->SerializeItem(Ar,&Value,nullptr);
    }

    struct FCoastShift
    {
        int32 Mode=0;
        float Offset=0;
    };

    bool Passage(FArchive& Bytes,FFogRound& S,int32 Trip,FCoastShift& Clock)
    {
        FObjectAndNameAsStringProxyArchive Ar(Bytes,false);
        Ar.ArNoDelta=true;
        // Only the visit changes on travel. New receipts carry one raid
        // clock and absolute appointments, never new relative countdowns.
        int32 Schema=6,Serial=Trip,From=Fog::Hall,To=Fog::Lab;
        Ar<<Schema<<Serial<<From<<To;
        if(Schema<3||Schema>6||Serial!=Trip||From!=Fog::Hall||To!=Fog::Lab)return false;
        if(Schema>=4)Ar<<S.bRouteMuted;
        if(Ar.IsLoading())S.bManualTrack=S.bRouteMuted;
        Ar<<Clock.Mode<<Clock.Offset;
        if(Clock.Mode<0||Clock.Mode>int(EFogShift::Day)||!FMath::IsFinite(Clock.Offset)||
            Clock.Offset<0||Clock.Offset>48)return false;
        Ar<<S.bPractice<<S.Level<<S.Kit<<S.Paid<<S.Outfit<<S.Freight<<S.Seed;
        Ar<<S.Hits<<S.Sent<<S.Blocks<<S.AIHits<<S.Actions<<S.Trip;
        Ar<<S.Fitted.Rank[FogStore::Safe];
        if(Ar.IsLoading())S.Runners.SetNum(1);
        auto& W=S.Runners[0];
        auto& E=W.Worn;
        for(int I=0;I<FogStore::WearSlots;++I)
        {
            Ar<<E.Rank[I];Field(Ar,E.Details[I]);
        }
        Ar<<E.bSecondActive<<E.Pouches<<E.PocketCells<<E.PocketLayers;
        for(auto* Group:{&W.Layout,&W.Vault,&W.Unissued})
        {
            int32 Count=Group->Num();Ar<<Count;
            if(Count<0||Count>512)return false;
            if(Ar.IsLoading())Group->SetNum(Count);
            for(auto& Item:*Group)Field(Ar,Item);
        }
        Ar<<W.Gear<<W.Cargo<<W.Spares<<W.Protected<<W.bSemi<<W.bOtherSemi<<W.bMagazine<<W.bLoanMagazine
          <<W.OtherMagazine<<W.LoadedLayers<<W.OtherLayers<<W.bOtherLoan<<W.ActiveCapacity
          <<W.LoadedType<<W.bLeft<<W.bEquipped<<W.bHasPack<<W.bStockIssued<<W.Charge
          <<W.Link<<W.Module<<W.Collected<<W.MarkedTags<<W.Tags<<W.Actions<<W.Saves<<W.Repacked;
        if(Schema>=5)Ar<<W.bRelayRead<<W.bSpecial<<W.bRecycled<<W.AreaMask<<W.NextSupply;
        int Mail=0,Echo=0;
        for(const auto& Tile:W.Layout)
        {
            Mail+=Tile.Kind==FogStore::Mail;
            Echo+=Tile.Kind==FogStore::Echo;
        }
        if(Mail>1||Echo>1||((Mail||Echo)&&!W.bHasPack))return false;
        if(Ar.IsSaving()&&(Mail!=int(W.bMail)||Echo!=int(W.bEcho)))return false;
        if(Ar.IsLoading()){W.bMail=Mail!=0;W.bEcho=Echo!=0;}
        Field(Ar,W.Fitness);
        auto& C=W.Condition;
        auto& M=C.Sim;
        Field(Ar,M.S);
        int32 Stream=M.Stream.GetCurrentSeed();
        Ar<<Stream<<M.NextWound<<M.NextMark<<M.Debt<<M.Manual<<M.RealNow<<M.RevealAt<<M.LastHitReal;
        Ar<<C.Hold<<C.Beat<<C.Phase<<C.Pending<<C.Workload<<C.EffortTime;
        if(Ar.IsLoading())M.Stream.Initialize(Stream);
        if(Schema>=6)
        {
            Ar<<S.Elapsed<<S.Limit<<S.Contract<<S.Chapter<<S.TrainAt<<S.AirAt<<W.Order;
        }
        else
        {
            // The old receipt has no event schedule. The clinical clock
            // ticks from deployment in the original hall, including stops.
            S.Elapsed=float(M.S.Clock);
            S.Limit=Fog::RaidLimit(Fog::Hall);
        }
        const auto ValidTime=[](float T){return T==-1.f||(FMath::IsFinite(T)&&T>=0.f);};
        if(S.Limit!=Fog::RaidLimit(Fog::Hall)||!FMath::IsFinite(S.Elapsed)||S.Elapsed<0.f||S.Elapsed>=S.Limit||
            !ValidTime(S.TrainAt)||!ValidTime(S.AirAt)||W.Order<0||W.Order>2||
            S.Contract<INDEX_NONE||S.Contract>=Fog::Guilds||S.Chapter<0)return false;
        if(Ar.IsError()||Bytes.IsError()||S.Level<0||S.Level>2||S.Kit<0||S.Kit>2||
            W.Gear.Num()!=int(ERidgeItem::Count)||!M.S.Ready()||!M.S.Alive()||M.S.Job.Active()||
            W.Link<=0||!FMath::IsFinite(W.Link)||W.Charge<0||W.Charge>W.ActiveCapacity||
            E.Pouches.Num()>64||W.Cargo.Num()>512||W.Spares.Num()>512)return false;
        for(int K:W.Cargo)if(K<0||K>=Fog::Slots)return false;
        for(int K:W.Spares)if(K<0||K>=FogStore::Owned)return false;
        return true;
    }

    bool UnpackCrossing(const TArray<uint8>& Data,int32 Trip,FFogRound& Next,FCoastShift& Clock)
    {
        if(Data.IsEmpty()||Data.Num()>512*1024)return false;
        FMemoryReader Reader(Data,true);
        if(!Passage(Reader,Next,Trip,Clock)||Reader.Tell()!=Data.Num()||Next.bPractice!=(Trip==0))return false;
        Next.bStarted=Next.bIncoming=Next.bFromHall=true;
        Next.MapId=Fog::Lab;
        // Do not copy the old point ids. The lab owns its own doors and containers.
        Next.bIntroduction=false;
        Next.Random.Initialize(Next.Seed);
        Next.Line.bGone=true;
        return true;
    }
}

bool UFogVoyage::SealPassage(const FFogRunner& Traveller)
{
    if(!Round.bStarted||Round.MapId!=Fog::Hall||Round.bAway||Round.bEnded||CrossingReady()||
       Round.Elapsed>=Round.Limit||Traveller.Exit>=0||!Traveller.IsActive()||Traveller.Id!=0||Traveller.Activity!=EFogActivity::None)return false;
    const int32 Trip=Round.bPractice?0:Ledger.Expeditions;
    if(!Round.bPractice&&(Trip<=0||Trip<Ledger.LastPassage||bWriteBlocked))return false;
    FFogRound Next;
    Next.bPractice=Round.bPractice;Next.Level=Round.Level;Next.Kit=Round.Kit;Next.Paid=Round.Paid;
    Next.bRouteMuted=Round.bRouteMuted;
    Next.Elapsed=Round.Elapsed;Next.Limit=Round.Limit;
    Next.Contract=Round.Contract;Next.Chapter=Round.Chapter;
    Next.TrainAt=Round.TrainAt;Next.AirAt=Round.AirAt;
    Next.Outfit=Round.Outfit;Next.Freight=Round.Freight;Next.Seed=Round.Seed^0x3be4a77f;
    Next.Hits=Round.Hits;Next.Sent=Round.Sent;Next.Blocks=Round.Blocks;
    Next.AIHits=Round.AIHits;Next.Actions=Round.Actions;Next.Trip=Round.Trip;
    Next.Fitted.Rank[FogStore::Safe]=Round.Fitted.Rank[FogStore::Safe];
    Next.Runners.Add(Traveller);
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes,true);
    FFogRound Check;
    FCoastShift Clock{int(Shift),ShiftHours},Read;
    if(!Passage(Writer,Next,Trip,Clock)||!UnpackCrossing(Bytes,Trip,Check,Read)||
        Clock.Mode!=Read.Mode||Clock.Offset!=Read.Offset||Check.bRouteMuted!=Round.bRouteMuted)
    {Report=TEXT("未能核对随身物资和伤情，仍在主楼。");return false;}
    if(Round.bPractice){PracticePassage=MoveTemp(Bytes);return true;}
    auto Held=Ledger;
    Held.LastPassage=Trip;
    Held.Crossing=MoveTemp(Bytes);
    return Commit(MoveTemp(Held));
}

bool UFogVoyage::RecoverPassage()
{
    FFogRound Next;
    const bool Practice=!PracticePassage.IsEmpty();
    FCoastShift Clock;
    if(!UnpackCrossing(Practice?PracticePassage:Ledger.Crossing,Practice?0:Ledger.Expeditions,Next,Clock))return false;
    // An in-process legacy F crossing can walk back into the rooms it left.
    // Park the old district outside the arriving inventory. No actors go into the save.
    if(Round.bStarted&&!Round.bEnded&&Round.MapId==Fog::Hall&&(Round.Seed^0x3be4a77f)==Next.Seed)
    {
        auto& Old=Next.Districts.FindOrAdd(Fog::Hall).Away;
        for(auto& C:Round.Caches)if(C.Serial>=0&&C.Serial<Fog::Relay)
        {
            Old.Add(C);
            Old.Last().Position+=Next.StreetBase(Fog::Hall)-Round.StreetBase();
            Old.Last().ClaimedBy=INDEX_NONE;
        }
        if(Old.Num()!=Fog::Relay)Old.Reset();
        if(!Round.Runners.IsEmpty())Next.Runners[0].OtherLevelVisited=Round.Runners[0].Visited;
    }
    else if(Round.bIncoming&&Round.Seed==Next.Seed)
    {
        Next.Districts=MoveTemp(Round.Districts);
        if(!Round.Runners.IsEmpty())Next.Runners[0].OtherLevelVisited=Round.Runners[0].OtherLevelVisited;
    }
    Shift=EFogShift(Clock.Mode);ShiftHours=Clock.Offset;
    Round=MoveTemp(Next);
    Report=TEXT("物资仍在途中，继续前往实验室。");
    return true;
}

bool UFogVoyage::AcceptPassage()
{
    if(!Round.bIncoming||Round.MapId!=Fog::Lab||!CrossingReady())return false;
    // Reading a slot is not admission. Only the actual destination can take
    // possession, after binding the local runner and before enabling play.
    const auto* Arrival=ActiveRun.Get();
    if(!Arrival||Arrival->bMapFault||Arrival->bReady||!Arrival->Local||
        Arrival->Voyage.Get()!=this||Fog::FieldId(Arrival->GetWorld()->GetMapName())!=Fog::Lab||
        Round.Runners.IsEmpty()||!Round.Runners[0].IsActive()||!Round.Runners[0].Body.IsValid()||
        Round.Runners[0].Body.Get()!=Arrival->Local->Runner())return false;
    if(Round.bPractice)
    {
        if(PracticePassage.IsEmpty())return false;
        PracticePassage.Reset();
    }
    else
    {
        if(Ledger.Crossing.IsEmpty()||Ledger.LastPassage!=Ledger.Expeditions)return false;
        auto Received=Ledger;Received.Crossing.Reset();
        if(!Commit(MoveTemp(Received)))return false;
    }
    Round.bIncoming=false;Report.Reset();
    return true;
}

bool AFogRun::AtLabAccess()const
{
    return bReady&&!SharedRound&&!Sighting()&&R().MapId==Fog::Hall&&!R().bEnded&&!R().bAway&&Local&&!Local->bChangingWorld&&!Voyage->CrossingReady()&&
        Player().IsActive()&&Player().Body.IsValid()&&Fog::FStreet::InsideLabDoor(Player().Body->FootPoint()-R().StreetBase());
}

// The card and the actual transition evaluate the same, live condition.
const TCHAR* AFogRun::PassageBlocker()const
{
    if(bLabChoice&&bLabUnavailable)return TEXT("实验室未就绪 · 向西上楼撤离");
    const auto& W=Player();
    auto* Ch=W.Body.Get();
    if(!Ch)return TEXT("位置未就绪");
    if(Ch->Transit.IsBusy())return TEXT("等翻越结束");
    if(!Ch->GetCharacterMovement()->IsMovingOnGround())return TEXT("先落地");
    if(Hauling())return TEXT("先放下拖带物");
    if(W.Exit>=0)return TEXT("先取消撤离");
    switch(W.Activity)
    {
        case EFogActivity::None:return nullptr;
        case EFogActivity::Mend:return TEXT("等治疗结束");
        case EFogActivity::Search:return TEXT("等搜索结束");
        case EFogActivity::Charge:return TEXT("等换弹结束");
        case EFogActivity::PackRounds:return TEXT("等装卸弹结束");
        default:return TEXT("等当前动作结束");
    }
}

bool AFogRun::PassageFocused()const
{
    // A targeted object at the threshold takes precedence over the zone.
    return AtLabAccess()&&!HasWalkHistory()&&(bLabChoice||Hauling()||Near(Player(),false)<0);
}

bool AFogRun::PassageKey(FKey Key)
{
    if(!AtLabAccess()){bLabChoice=false;return false;}
    if(!bLabChoice)
    {
        if(HasWalkHistory())return false;
        if(Key!=EKeys::F||Player().Activity!=EFogActivity::None||!PassageFocused())return false;
        bLabUnavailable=!FPackageName::DoesPackageExist(Fog::FieldLevel(Fog::Lab));
        bLabChoice=true;
        return true;
    }
    if(Key==EKeys::Two)
    {
        if(HasWalkHistory()){bLabChoice=false;return true;}
        if(PassageBlocker())return true;
        if(!FPackageName::DoesPackageExist(Fog::FieldLevel(Fog::Lab))){bLabUnavailable=true;return true;}
    }
    bLabChoice=false;
    if(Key==EKeys::Escape||Key==EKeys::F)return true;
    if(Key==EKeys::One)
    {
        Track(1,NearestGate(Player()),true);
        Local->Notice(TEXT("向西上楼，跟随标记到地面撤离。"));
        return true;
    }
    if(Key!=EKeys::Two)return false;
    auto* Ch=Player().Body.Get();
    FFogRunner Carry=Player();
    Carry.Gear=Ch->Pack()->Items;Carry.bLeft=Ch->Pack()->bLeftHand;
    Carry.bEquipped=Ch->Pack()->bScanner;Carry.Fitness=Ch->Vitals->Status;
    Carry.Condition.Sim.Inspect(false);
    Voyage->Report.Reset();
    if(!Voyage->SealPassage(Carry))
    {
        Local->Notice((Voyage->Report.IsEmpty()?FString(TEXT("交接失败，物资仍随身携带。")):Voyage->Report)+TEXT("向西上楼撤离。"));
        return true;
    }
    Voyage->Volume=Local->Volume;Voyage->Sensitivity=Local->Sensitivity;
    Local->bChangingWorld=true;Local->SetCapture(false);
    GEngine->OnTravelFailure().RemoveAll(Voyage.Get());
    GEngine->OnTravelFailure().AddUObject(Voyage.Get(),&UFogVoyage::TravelFailed);
    UGameplayStatics::OpenLevel(this,Fog::FieldLevel(Fog::Lab));
    return true;
}

void UFogVoyage::TravelFailed(UWorld* World,ETravelFailure::Type Why,const FString& Reason)
{
    if(!World||World->GetGameInstance()!=GetGameInstance()||!CrossingReady())return;
    UE_LOG(LogTemp,Warning,TEXT("B1_TRAVEL_FAILED code=%d %s"),int(Why),*Reason);
    // Old level still active: release the ticket before allowing play there.
    // Otherwise the next world can only recover the held ticket.
    if(auto* Run=ActiveRun.Get();Run&&Run->GetWorld()==World&&Run->Local&&Run->Local->bChangingWorld)
    {
        if(Round.MapId==Fog::Hall&&Run->bReady)
        {
            auto Old=Ledger;
            if(!Round.bPractice)Old.Crossing.Reset();
            if(Round.bPractice||Commit(MoveTemp(Old)))
            {
                PracticePassage.Reset();
                Run->Local->bChangingWorld=false;Run->Local->SetCapture(true);
                Run->Local->Notice(TEXT("转场失败，物资仍随身携带。向西上楼撤离。"));
                return;
            }
        }
        Run->bReady=false;Run->bMapFault=true;
        Run->Local->bChangingWorld=false;
    }
    if(!RecoverPassage())Report=TEXT("转场物资仍封存，未执行结算。");
    if(auto* PC=Cast<ARidgeController>(World->GetFirstPlayerController()))
    {PC->bChangingWorld=false;PC->Notice(Report);}
}
