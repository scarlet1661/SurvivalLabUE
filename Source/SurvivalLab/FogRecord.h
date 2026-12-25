#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RidgeTypes.h"
#include "FogStorage.h"
#include "FogPreset.h"
#include "FogDuty.h"
#include "FogCamp.h"
#include "FogDistrict.h"
#include "ClinicSim.h"
#include "FogRecord.generated.h"

class AFogRun;
class ARidgeCharacter;
class ARidgeRivalController;
enum class EFogPage : uint8 { Field, Depot, Warehouse, District, Inventory, Pause, Resolve, Confirm, Instructions, Contracts, Workshop, Transfer, Settings, SellConfirm, ExitGame, LinePlan, Loadout, Market, Bench, Health, Watch, Fabricate, Service, FieldOrders, Presets, Itinerary };
enum class EFogActivity : uint8 { None, Search, Mend, Charge, Transcribe, SwitchPrimary, PackRounds, Toss, PickShelf };
enum class EFogShift : uint8 { Live, Night, Day };
enum class EFogOutcome : uint8 { Active, Evacuated, Lost, Expired, Abandoned };
namespace Fog
{
    inline constexpr int32 Slots=8, Guilds=3, Devices=4, Areas=5;
    inline constexpr int32 KnifeHit=-3;
    inline constexpr int32 Relay=35, Dispatch=36, Receipt=37, Echo=38, Forecast=39, West=40, East=41, North=42, Train=43, Air=44, Shuttle=50, Broadcast=51, FirstDrop=60;
    // Each bit has exactly one matching piece. Spare copies use Extras.
    inline constexpr uint8 LinkUnit=1, FieldPack=2, FieldSet=LinkUnit|FieldPack,AllGear=255;
    // North: 222 m to the original clusters plus 175 m through the two
    // new districts and back via the opposite yard to the east exit.
    // Allow 1.5 m/s with cover, one minute per district,
    // 90 s for treatment and reloading, 60 s for the last approach.
    constexpr int32 BudgetSeconds(int32 WalkMetres,int32 Districts)
    {
        return 150+Districts*60+30*((WalkMetres+22)/45);
    }
    constexpr int32 RaidLimit(int32 MapId)
    {
        // West landing, clock, counter, customs frontage, quay, freight, rail and the south court.
        if(MapId==Hall)return BudgetSeconds(399,9);
        if(MapId==Lab)return BudgetSeconds(320,7);
        if(MapId==Campus)return BudgetSeconds(351,9);
        if(MapId==Tiger)return BudgetSeconds(365,8);
        return MapId==1?BudgetSeconds(258,5):BudgetSeconds(222+175,5+2);
    }
    struct FGoods { const TCHAR* Title; const TCHAR* Short; int32 Value,Cells; float Kg; };
    const FGoods& Goods(int32 Id);
    FString Time(float Seconds);
    FString Call(int32 Id);
    FString Site(int32 Id);
    FString Grade(int32 Level);
    int32 VisitorChance(int32 Level);
    int32 DrawVisitor(FRandomStream& Draw,int32 Rivals,int32 Level);
    struct FSkill
    {
        int32 Count;
        float Reaction,Interval,TurnRate,StopTime,Recovery;
    };
    const FSkill& Skill(int32 Level,bool Visitor=false);
}

namespace FogWatch
{
    // Stable ids in personal saves. Physical materials never enter this bit field.
    inline constexpr int32 North=1, East=2, Both=North|East, Radio=4, Reply=8;
    inline constexpr int32 Cell=2;
    inline constexpr int32 Site(int32 MapId){return MapId==1?East:North;}
    inline constexpr bool IsRecipe(int32 Kind){return FogStore::IsGear(Kind)&&FogStore::SlotOf(Kind)!=FogStore::Primary&&FogStore::GradeOf(Kind)>1;}
    inline constexpr int32 MedicalOrders=150;
    inline constexpr bool MedicalGoal(int32 Id)
    {
        using namespace FogStore;
        if(Id<MedicalOrders||Id>=MedicalOrders+EndCare-FirstCare)return false;
        const int K=FirstCare+(Id-MedicalOrders);
        return K==CareGauze||K==CareSeal||K==CareBrace||K==Patch||K==CareFlush;
    }
    inline constexpr bool GoalId(int32 Kind)
    {
        return IsRecipe(Kind)||MedicalGoal(Kind)||(Kind>=FogStore::Device&&Kind<FogStore::Gear)||(Kind>=100&&Kind<111);
    }
    inline constexpr bool Valid(int32 State,int32 Goal,int32 Trips)
    {
        return !(State&~(Both|Radio|Reply))&&(!(State&Radio)||(State&North))&&
            (!(State&Reply)||(State&Both)==Both)&&Trips>=int32(!!(State&North))+int32(!!(State&East))&&
            (Goal==-1||GoalId(Goal));
    }
}

// Locker only decodes the second grid used by saves through format 13.
// Live personal storage is FFogLedger::Shelves. Specialised displays stay separate.
USTRUCT()
struct FFogCabinSave
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TArray<FFogTile> Locker;
    UPROPERTY(SaveGame) TArray<FFogTile> Wardrobe;
    UPROPERTY(SaveGame) TArray<FFogTile> Racks;
    UPROPERTY(SaveGame) TArray<FFogTile> Showcase;
    UPROPERTY(SaveGame) int32 ShortA=0;
    UPROPERTY(SaveGame) int32 ShortB=0;
    UPROPERTY(SaveGame) int32 ShortA2=0;
    UPROPERTY(SaveGame) int32 ShortB1=0;
    UPROPERTY(SaveGame) int32 LastInspection=0;
    UPROPERTY(SaveGame) int32 Shifts=0;
    UPROPERTY(SaveGame) int32 Stress=0;
    UPROPERTY(SaveGame) int32 Fed=0;
    UPROPERTY(SaveGame) int32 LastFine=0;
    UPROPERTY(SaveGame) int32 Issued=-1;
    UPROPERTY(SaveGame) int32 Cards=0;
    bool Valid(int32 Trips)const;
    FString Digest()const;
};

// These pieces still count as property, but never occupy a second warehouse
// cell. Gear.Cell addresses a mount. Pocket cells use the real carried grid.
USTRUCT()
struct FFogLoadout
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TArray<FFogTile> Gear;
    UPROPERTY(SaveGame) TArray<FFogTile> Pockets;
    UPROPERTY(SaveGame) TArray<FFogTile> Packed;
    UPROPERTY(SaveGame) int32 Hand=-2;
    UPROPERTY(SaveGame) int32 Back=-2;
    UPROPERTY(SaveGame) int64 HandLayers=0;
    UPROPERTY(SaveGame) int64 BackLayers=0;
    UPROPERTY(SaveGame) bool bSecondActive=false;
    int32 Count(int32 K)const;
    int32 Num()const{return Gear.Num()+Pockets.Num()+Packed.Num()+int32(Hand>=0)+int32(Back>=0);}
    FString Digest()const;
    bool Restore(FFogEquipment& Out,const struct FFogLedger& Ledger)const;
    FFogTile* At(int32 Mount);
};

USTRUCT()
struct FFogLedger
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FFogCabinSave Cabin;
    UPROPERTY(SaveGame) FFogDuty Duty;
    UPROPERTY(SaveGame) FFogCamp Camp;
    UPROPERTY(SaveGame) FFogTransfer Transfer;
    // Held by the same double-buffered ledger as the departure debit.
    // Only a live, unconsumed ticket may create an inbound runner.
    UPROPERTY(SaveGame) int32 LastPassage=0;
    UPROPERTY(SaveGame) TArray<uint8> Crossing;
    UPROPERTY(SaveGame) FFogLoadout Wearing;
    bool HasStored(int32 K,const FFogSpec& State)const;
    void Unwear();
    bool Dress(const FFogEquipment& Clothes);
    FFogEquipment Outfit()const;
    UPROPERTY(SaveGame) int32 Revision=0;
    UPROPERTY(SaveGame) int32 Credits=1800;
    UPROPERTY(SaveGame) int32 Expeditions=0;
    UPROPERTY(SaveGame) int32 Returns=0;
    UPROPERTY(SaveGame) int32 Archive=0;
    UPROPERTY(SaveGame) int32 Best=0;
    UPROPERTY(SaveGame) int32 Tier=0;
    UPROPERTY(SaveGame) int32 Locker=0;
    UPROPERTY(SaveGame) TArray<int32> Stock;
    UPROPERTY(SaveGame) TArray<int32> Completed;
    UPROPERTY(SaveGame) TArray<int32> Modules;
    UPROPERTY(SaveGame) TArray<int32> Equipment;
    UPROPERTY(SaveGame) TArray<FFogTile> Shelves;
    UPROPERTY(SaveGame) int32 Delivery=-1;
    UPROPERTY(SaveGame) int32 LineRuns=0;
    UPROPERTY(SaveGame) int32 HighStreak=0;
    UPROPERTY(SaveGame) int32 Streak=0;
    UPROPERTY(SaveGame) int32 Journal=0;
    UPROPERTY(SaveGame) int32 Workshop=0;
    UPROPERTY(SaveGame) TArray<int32> Parts;
    UPROPERTY(SaveGame) int32 Recipe=-1;
    UPROPERTY(SaveGame) TArray<int32> Supplies;
    // Extra state for pieces still waiting for shelf space, never additional counts.
    UPROPERTY(SaveGame) TArray<FFogTile> WaitingDetails;
    UPROPERTY(SaveGame) TArray<FFogTile> Listings;
    static constexpr int32 ListingLimit=3;
    int32 SettleListings();
    bool HasNote(int32 Bits)const{return (Journal&Bits)==Bits;}
    int32 Needed(int32 K)const;
    bool LastPart(int32 K)const;
    FFogLedger(){Stock.Init(0,Fog::Slots);Completed.Init(0,Fog::Guilds);Modules.Init(0,Fog::Devices);Equipment.Init(0,FogStore::Parts-FogStore::Gear);Parts.Init(0,FogStore::Plates-FogStore::Parts);Supplies.Init(0,FogStore::Owned-FogStore::Plates);}
    int32 Standing()const;
    int32 SaveFormat()const{return Transfer.Issued()?18:Camp.Pitched()?17:LastPassage?16:Duty.Met()?15:14;}
    FString V5Key()const;
    bool HasPiece(int32 K,const FFogSpec& State)const;
    bool Withdraw(int32 K,const FFogSpec& State=FFogSpec{});
    bool Deposit(int32 K,const FFogSpec& State=FFogSpec{});
    FFogSpec PreferredPiece(int32 K)const;
    int32& Units(int32 K);
    FString V4Key()const;
    FString LegacyKey()const;
    int32 ExtraRows()const{return Tier*2+int32((Workshop&1)!=0);}
    int32 ReadyRows()const{return 8+ExtraRows();}
    int32 LegacyCapacity()const{return FogStore::LegacyDepotWidth*ReadyRows();}
    int32 Capacity()const{return FogStore::DepotWidth*(FogStore::DepotRows+ExtraRows());}
    int32 Count(int32 K)const;
    int32 Total()const;
    TArray<int32> Contents()const;
    int32 Waiting()const{return Total()-Shelves.Num()-Wearing.Num();}
    int32 OverflowKind()const;
    FFogSpec OverflowPiece(int32 K)const;
    bool Placed(bool Legacy=false)const;
    void Arrange(bool Sort=false,bool Legacy=false);
    void GrantStock();
    int32 BonusSpace()const{return LineRuns>=1?2:0;}
    int32 BagSpace(int32 Rank)const{return Rank?FogStore::PackSize(Rank)+Tier*3+BonusSpace():0;}
    int32 BagKg(int32 Rank)const{return Rank?FogStore::LoadKg(Rank)+Tier*2:0;}
    int32 IssuePatches(int32 Kit,int32 Module)const;
    int32 SparePatch()const{return LineRuns>=3?1:0;}
    FString OldKey()const;
    bool Valid()const;
    FString Key(int32 Version=0)const;
    int32 Value()const;
    int32 Quantity()const;
};

UCLASS()
class UFogSave : public USaveGame
{
    GENERATED_BODY()
public:
    // Version 1 did not serialize fields equal to their default. Keep that
    // default for old saves, and write an explicit format on every new save.
    UPROPERTY(SaveGame) int32 Format=1;
    UPROPERTY(SaveGame) FFogLedger Ledger;
    UPROPERTY(SaveGame) FString Stamp;
    bool bExtendedAmmoTable=false; // runtime only, keep the original pair before replacing a legacy slot
};

struct FFogCache
{
    int32 Serial=-1;
    // Fixed display index for this round, distinct from a movable supply case.
    int32 RoomSlot=INDEX_NONE;
    FVector Position=FVector::ZeroVector;
    TArray<int32> Contents;
    // Returned items are transferable, but cannot award a second discovery.
    TArray<int32> Returned;
    int32 ClaimedBy=-1;
    uint8 Equipment=0;
    FFogEquipment Rating;
    TArray<int32> Extras;
    TArray<FFogTile> ExtraDetails;
    // Authoritative contents remain Contents, Equipment, Extras and the relay record.
    // Positions survive closing the box, other runners and a return to this round.
    TArray<FFogTile> Placement;
    int32 ShelfLimit=0;
    // Shared direct-pickup flag for B1, waiting benches, public shelves and yard deliveries.
    bool bLabDisplay=false;
    // A single remaining tile does not turn a container into an exposed object.
    bool Exposed()const{return (bLabDisplay||Serial>=Fog::FirstDrop)&&FallenId<0&&!bSupply&&bSearched;}
    TArray<FFogTile> StockPieces(bool WithMail)const;
    FFogGrid Shelf(bool WithMail);
    struct FFind{FFogTile Tile;float End=0.f;};
    TArray<FFind> PendingFinds;
    FFogTile LastFind;
    double FindUntil=0.;
    float SearchSeconds(bool WithMail,bool Fast)const;
    float BeginSearch(bool WithMail,bool Fast);
    int32 Discover(float Progress);
    FFogGrid SeenShelf(bool WithMail);
    bool Conceals(const FFogTile& Unit)const;
    bool ChartedFor(const struct FFogRunner& W)const;
    bool Readable(const struct FFogRunner& W)const;
    bool CanTakeKind(const struct FFogRunner& W,int32 K)const;
    void TakePocket(int32 At);
    // Search hits identify the source, never a second inventory. Grid cells
    // are nonnegative, worn gear uses INDEX_NONE and each pocket has its own ID.
    static constexpr int32 FirstPocket=-2;
    int32 FallenRig=INDEX_NONE;
    FFogEquipment FallenCarrier()const;
    TArray<FFogTile> SearchList(const FFogGrid& Loose)const;
    bool CanReceive(const FFogTile& Unit,bool WithMail,FFogGrid& Trial);
    bool HasExtra(int32 Kind,const FFogSpec& Spec)const;
    FFogSpec PeekExtra(int32 K)const;
    void AddExtra(int32 K,const FFogSpec& Spec);
    void RemoveExtra(int32 K,const FFogSpec* Exact=nullptr);
    int32 StockCount(int32 K)const;
    TArray<int32> Picks()const;
    int32 Rank(int32 I)const{return (Equipment&(1<<I))?FMath::Max(1,Rating.Rank[I]):0;}
    bool bSearched=false,bSupply=false,bRelocated=false;
    FQuat CaseRotation=FQuat::Identity;
    int32 FallenId=INDEX_NONE;
    FTransform RestTransform=FTransform::Identity;
    TArray<FTransform> RestBones;
    float Opening=0;
    int32 Worth()const;
};

// Raid-only observations. Persist with the runner across a suspended trip.
// Sample time is simulation time, so pauses never append a fake history.
struct FFogBodyState
{
    enum ESite { Head,Thorax,Abdomen,ArmL,ArmR,ThighL,ThighR,ShinL,ShinR,Count };
    static constexpr int32 Points=160;
    static constexpr int32 Rate=80;
    struct FInjury
    {
        int32 Harm=0,LocalHarm=0,Small=0,Major=0,Breaks=0;
        bool bDisabled=false;
        float Bleed=0,Pain=0,Swelling=0,Exposure=0;
        bool Disabled()const{return bDisabled;}
        bool Present()const{return bDisabled||LocalHarm>0||Breaks>0||Bleed>0||Pain>=10||Swelling>0||Exposure>0;}
        FString StateText()const;
    };
    FInjury Injuries[Count];
    FClinicSim Sim;
    double LastReal=-1.;
    bool Obscured()const{return Sim.RevealAt>=0.&&Sim.S.Alive();}
    FString VisionHint()const;
    void Bind(const FClinicTuning& Rules,int32 Seed,double Limit,bool Restore,double Now);
    void ApplyDeparture(bool Meal,int32 CarryStress);
    void Project();
    int32 Treatment(int32 K,int32 Site,int32& Wound)const;
    float Food=90.f,Stress=0,Analgesia=0,Boost=0,Smoke=0,Nausea=0;
    float Hold=100.f,Beat=71.f,Phase=0.f,Pending=0.f;
    float Workload=0.f,EffortTime=0.f;
    int32 LastSource=INDEX_NONE;
    int32 Danger(int32 K)const;
    void TickCondition(float Dt,float& Link,FRidgeCondition& Vitals);
    float PainLevel()const;
    float StepCost()const;
    float Strip[Points]={};
    int32 Cursor=0,Recorded=0;
    void Update(float Dt,float Stamina,float Speed,float Lift,float Single,float Effort,float Link,float HitAge);
    void Hit(int32 Site,int Damage,bool Through);
    float Sample(int32 I)const{return Strip[(Cursor+I)%Points];}
    int32 Lost(int32 First,int32 Last)const;
    static const TCHAR* Name(int32 Site);
};

// Display confidence belongs to each slot, never to the actual item count.
struct FFogCountView
{
    int32 Streak=0;
    float Last=-10.f,UncertainUntil=-10.f;
    void Fired(float Now)
    {
        if(Now-Last>.5f)Streak=0;
        Last=Now;
        if(++Streak>=7||UncertainUntil>Now)UncertainUntil=Now+2.f;
    }
    void Stop(){Streak=0;}
    bool Unknown(float Now,int32 Loaded)const{return Loaded>0&&Now<UncertainUntil;}
};

enum class EFogMagOrigin : uint8 { Shelf, Pocket, Bag };
struct FFogMagPass
{
    // Before stow this is a reservation. After draw Source is in hand and
    // cannot be taken from the rig a second time.
    TArray<int32> Stock,Cells;
    TArray<int64> Layers;
    int64 OldLayers=0,NewLayers=0;
    int32 Was=-1,Source=-1,Take=-1,FromCell=-1,SpareCell=-1;
    FFogTile PackSource; // A manual bag swap only changes ownership on the seat frame.
    bool bLoan=false,bStored=false,bInPouch=false,bDrawn=false,bSeated=false;
    bool bFromEmpty=false;
    float RackTime()const{return bFromEmpty?.54f:0.f;}
    bool KeepsOld()const{return Was>=0&&!bLoan;}
};

struct FFogPacking
{
    float Start=.4f,Cadence=.335f,End=.41f;
    FFogTile Mag;
    TArray<FFogTile> Packets;
    int32 Done=0,Goal=0,Style=INDEX_NONE;
    bool bAuto=false,bMounted=false,bBagSource=false,bBagTarget=false,bUnload=false;
    static constexpr int32 ScoopSize=3;
    static constexpr float PocketTime=.66f,HandPause=.257f;
    void HandPose(FRidgePose& Pose,float Elapsed,int32 RigTier,bool Armed)const;
    float BeatLength(int32 N)const
    {
        if(bUnload)return Cadence;
        if(!bAuto)return .302f+.022f*FMath::Sin(1.79f*N)+.038f*(N%ScoopSize==0)+.05f*(N+1==Goal);
        const float Load=float(FogStore::Rounds(Mag.Kind)-Done+N+1)/FogStore::ClipSize(Mag.Kind);
        const bool Last=N+1==Goal;
        // The first piece needs aligning, the middle piece slides into place,
        // and the final seating stroke slows down as resistance increases.
        return .333f+(.069f*Load*Load)+(N%ScoopSize==0?.094f:N%ScoopSize==1?0.f:.049f)
            +.019f*FMath::Sin(1.79f*N)+(Last?.105f:0.f);
    }
    float BeginBeat(int32 N)const
    {
        float At=Start;
        for(int I=0;I<N;++I)At+=BeatLength(I);
        return At+N/ScoopSize*(bUnload?0.f:bAuto?PocketTime:HandPause);
    }
    float Duration()const{return Goal?BeginBeat(Goal-1)+BeatLength(Goal-1)+End:0.f;}
    FString Prompt()const;
};

// A selection leases one physical pouch cell. Nothing leaves the pouch until
// the visible glove opens. Only the projectile survives a field suspension.
struct FFogToss
{
    int32 Kind=INDEX_NONE,Slot=INDEX_NONE,Cell=INDEX_NONE;
    float Age=0,Pull=0,Swing=0,Flick=0;
    bool bStarted=false,bLow=false,bReleased=false,bLocked=false,bFlying=false;
    FRotator Heading=FRotator::ZeroRotator;
    TWeakObjectPtr<class UStaticMeshComponent> Model,Tab;
};
struct FFogFlight
{
    int32 Kind=INDEX_NONE,Author=INDEX_NONE,Bounces=0;
    FVector At=FVector::ZeroVector,Velocity=FVector::ZeroVector;
    FRotator Spin=FRotator::ZeroRotator;
    float Fuse=0,Age=0;
    bool bResting=false;
    TWeakObjectPtr<class UStaticMeshComponent> Model;
    TWeakObjectPtr<class UPointLightComponent> Light;
};

struct FFogRunner
{
    FFogToss Toss;
    FFogPacking Pressing;
    FFogMagPass MagPass;
    FFogCountView CountView,OtherCountView;
    bool bSemi=false,bOtherSemi=false;
    int32 SidePocket=INDEX_NONE,SideSupply=INDEX_NONE,SideCell=INDEX_NONE;
    int64 SideOrder=0;
    FFogTile SidePackSource;
    TWeakObjectPtr<ARidgeCharacter> Body;
    TWeakObjectPtr<ARidgeRivalController> Pilot;
    FVector LastSafe=FVector::ZeroVector;
    FRotator Rotation=FRotator::ZeroRotator;
    ERidgeStance Posture=ERidgeStance::Standing;
    ERidgeCamera Camera=ERidgeCamera::Follow;
    FRidgeCondition Fitness;
    FFogBodyState Condition;
    TArray<uint8> Gear;
    FFogEquipment Worn;
    TArray<int32> Spares;
    int32 BagPieces(int32 K)const;
    bool ChangeBagPiece(int32 K,int32 Amount);
    TArray<FFogTile> Layout,Vault;
    TArray<FFogTile> Unissued;
    bool bMagazine=false,bLoanMagazine=false;
    int32 OtherMagazine=INDEX_NONE;
    int64 LoadedLayers=0,OtherLayers=0;
    bool bOtherLoan=false;
    void SwapPrimaries();
    void LoadOther();
    bool AdoptWell(int32 Slot);
    float WornMass()const;
    int32 MountedSupply(int32 Slot)const
    {
        return Slot==FogStore::OtherPrimary?OtherMagazine:
            Slot==FogStore::Primary&&bMagazine?FogStore::Supply(LoadedType,Charge,false,ActiveCapacity,
                Worn.GunAt(FogStore::Primary)==FogStore::GaleH?FogStore::ECalibre::Heavy:FogStore::ECalibre::Light):INDEX_NONE;
    }
    uint32 AudioIndex=0;
    int32 ActiveCapacity=12,LoadedType=0,NextSupply=INDEX_NONE,MarkedTags=0;
    int32 HandShell()const{return FogStore::MagazineStyle(MountedSupply(FogStore::Primary));}
    int32 CarrierLeft()const{return Worn.Shell(FogStore::Vest);}
    int32 SafetyMargin()const;
    int32 LastZone=0;
    int32 LastFamily=-1;
    int32 LastDamage=0;
    int32 LastStopped=0;
    FVector FallPush=FVector::ZeroVector;
    bool bLastThrough=false;
    int32 ProtectedCount(int32 K)const;
    int32 SavedValue()const;
    int32 SafeCount()const;
    int32 Bullets()const;
    int32 ReadyMag(int32 Mount=FogStore::Primary)const;
    bool bLeft=false,bEquipped=false,bHasPack=false,bStockIssued=false;
    uint8 MissingGear() const
    {
        uint8 Missing=(bEquipped?0:Fog::LinkUnit)|(bHasPack?0:Fog::FieldPack);
        for(int32 I=2;I<FogStore::Slots;++I)if(!Worn.Rank[I])Missing|=1<<I;
        return Missing;
    }
    int32 Id=0,Charge=12,Tags=0,Collected=0,Saves=0;
    int32 CrewId=INDEX_NONE;
    bool Together(const FFogRunner& Other)const
    {
        return Id!=Other.Id&&CrewId>=0&&CrewId==Other.CrewId;
    }
    int32 LastSole=0;
    float FootstepAt=-100;
    float FootstepDistance=0;
    FVector HeardFrom=FVector::ZeroVector;
    int32 Exit=-1,ActivityNode=-1,Protected=-1,Order=0,Decision=0,Target=-1;
    int32 Switches=0,Actions=0;
    static constexpr float RushCost=18.f;
    float RushUntil=-10,RushReady=0,HeardAt=-1000;
    float Link=100,Waiting=0,LastHit=-10,NextSignal=0,NextPlan=0,GoalStart=0,LastMoved=0;
    float ActivityLeft=0,ActivityTime=0,ToolReady=0;
    FVector Watched=FVector::ZeroVector;
    TArray<int32> Cargo;
    TSet<int32> Visited;
    TSet<int32> OtherLevelVisited;
    EFogActivity Activity=EFogActivity::None;
    bool Chambering()const
    {
        return (Activity==EFogActivity::Charge||Activity==EFogActivity::PackRounds)&&
            MagPass.bFromEmpty&&ActivityLeft<MagPass.RackTime();
    }
    EFogOutcome Outcome=EFogOutcome::Active;
    bool bMail=false,bEcho=false,bRelayRead=false,bSpecial=false,bRecycled=false;
    int32 AreaMask=0,Module=-1;
    int32 Repacked=0,Flight=0;
    FVector Landing=FVector::ZeroVector;
    int32 CountAreas()const;
    int32 Variety()const;
    bool IsActive()const{return Outcome==EFogOutcome::Active;}
    int32 Value()const;
    int32 Count(int32 Idx)const;
    int32 KgTenths()const;
    int32 DressingSite=INDEX_NONE,DressingItem=INDEX_NONE,DressingIndex=INDEX_NONE,DressingCell=INDEX_NONE;
    bool bFromPocket=false;
    int32 AvailableCare(int32 K)const;
    bool CanUseCare(int32 K,int32 Site)const;
    int32 SuggestCare(int32 Site)const;
    int32 QuickCareSite(int32 Item=INDEX_NONE)const;
    struct FCareChoice{int32 Site=INDEX_NONE,Item=INDEX_NONE;bool bUrgent=false;};
    FCareChoice ChooseCare(float Threshold,float Quiet,float Guard)const;
    int32 NeededAid()const;
    void ClearAction()
    {
        if(Activity==EFogActivity::Mend&&Condition.Sim.S.Job.Active())
            Condition.Sim.Interrupt(nullptr,TEXT("取消"));
        if(Activity==EFogActivity::PackRounds)Pressing={};
        if(Activity==EFogActivity::PackRounds||Activity==EFogActivity::Charge)MagPass={};
        Activity=EFogActivity::None;ActivityLeft=ActivityTime=0;ActivityNode=-1;
        DressingSite=DressingItem=DressingIndex=DressingCell=INDEX_NONE;bFromPocket=false;
    }
};
struct FFogPulse
{
    FVector At=FVector::ZeroVector,Travel=FVector::ZeroVector;
    int32 Source=-1;
    float Age=0;
    int32 Family=0,Rating=1,Style=0;
    bool bNearPlayer=false;
};
enum class EFogZone : uint8 { Front, Back, Side, Head, Limb };
struct FFogImpact
{
    int32 Damage=0,Stopped=0;
    bool bThrough=false;
};
namespace FogStore
{
    EFogZone Region(const ARidgeCharacter* Body,FVector At,FVector Motion,int32* Site=nullptr);
    FFogImpact Impact(FFogEquipment& Outfit,EFogZone Zone,int32 Family,int32 Rank);
    FFogImpact Absorb(FFogEquipment& Outfit,EFogZone Zone,int Damage,int Penetration);
    const TCHAR* ZoneName(EFogZone Zone);
}
struct FFogTrace
{
    FVector From,To;
    float Fade;
    int32 Source;
    bool bTagged;
};
// There is exactly one orange waybill case in each district. Its fitted
// insert moves from the cache to a single runner, to a loose drop or off-map.
struct FFogLine
{
    int32 Leg=0,CacheId=-1,OperatorId=-1;
    bool bScheduled=true,bVerified=false,bGone=false,bDelivered=false;
    int32 Credit=0,SpeedPay=0;
    float Charge=0,Deadline=-1,LastPing=-100,NextPing=0,NextBid=0,ReviewAt=0;
    FVector Echo=FVector::ZeroVector;
    bool bCheckIn=false;
};
struct FFogWatch
{
    // Travels with this sortie through F6 only. No inventory ownership.
    bool bCalled=false,bCopied=false,bPreviewed=false;
    float CalledAt=-100,PreviewAt=-100,CopiedAt=-100,SearchDue=MAX_flt;
    int32 LastPump=-1;
    FVector StartedAt=FVector::ZeroVector;
};
// The report is a read-only snapshot of a successful post-raid commit.
// Its counts, cursor and return destination never enter the save format.
struct FFogReceipt
{
    struct FRow
    {
        int32 Kind=INDEX_NONE,Received=0,Lost=0,Shelf=0,Worn=0,Waiting=0,Safe=0;
    };
    struct FCash { FString Label; int32 Amount; };
    TArray<FCash> Cash;
    int32 Opening=0,Net=0;
    void Bill(const struct FFogRound& S,const FFogRunner& W,const FFogLedger& L);
    TArray<FRow> Rows;
    TArray<int32> Before;
    int32 Received=0,Lost=0,Shelf=0,Worn=0,Waiting=0,Borrowed=0;
    static constexpr int32 PageSize=7;
    int32 Page=0;
    int32 Pages()const{return FMath::Max(1,FMath::DivideAndRoundUp(Rows.Num(),PageSize));}
    bool bMap=false;
    EFogPage Destination=EFogPage::Field;
    void Begin(const FFogLedger& L);
    void Seal(const FFogLedger& L,const FFogRunner& W);
};
// Passive data belongs to the expedition, never to an actor or a package.
// Local furniture indices may repeat between districts. Mobile actors use
// their existing round-wide runner id or cache serial even after a crossing.
struct FFogDoorPose
{
    double Angle=0.;
    bool Fold=false,Moving=false;
};

struct FFogDistrictVisit
{
    FFogDoorPose Wings[2];
    // Only geometry persists across a district return, never a held input.
    double ShopTravel[4]={1.,1.,0.,0.};
    double ParcelShutter=235.;
    TMap<int32,int32> Cases;
    TArray<FFogCache> Away;
    bool bReceiverOn=false,bReceiverBroken=false;
};

struct FFogRound
{
    FFogReceipt Receipt;
    FFogWatch Watch;
    bool bStarted=false,bAway=false,bPractice=true,bEnded=false,bSaved=false;
    FFogLine Line;
    FFogEquipment Fitted;
    bool bMessMeal=false,bExtraBox=false;
    int32 CarryStress=0;
    int32 Seed=0,Level=0,Kit=0,Focus=0,Bonus=0,Paid=0,ExitUsed=-1,MapId=0;
    // The physical map remains fixed even if the runner is working in the other district.
    int32 PassageHome=INDEX_NONE;
    int32 EntryMap()const{return PassageHome==INDEX_NONE?MapId:PassageHome;}
    FVector StreetBase(int32 Area)const
    {
        const FVector LabShift(15600.,0.,-416.);
        return (Area==Fog::Lab?LabShift:FVector::ZeroVector)-(EntryMap()==Fog::Lab?LabShift:FVector::ZeroVector);
    }
    FVector StreetBase()const{return StreetBase(MapId);}
    bool BetweenWards(FVector Feet)const
    {
        if(PassageHome==INDEX_NONE)return false;
        const auto P=Feet-StreetBase(Fog::Hall);
        return P.X>5165.&&P.X<10585.&&FMath::Abs(P.Y)<250.&&P.Z<-230.;
    }
    int32 Contract=-1,Chapter=0,Outfit=-1,TaskReward=0,TravelReward=0;
    int32 MarketIncome=0;
    int32 Freight=0,SupplyWave=0,SupplySite=0,NextSite=0,CalledIn=0;
    bool City()const{return Fog::DistrictRaid(MapId);}
    bool bIntroduction=true;
    int32 RelayBy=-1,EchoBy=-1,Decoder=-1,Hits=0,Sent=0,Blocks=0,AIHits=0,AILoot=0,Actions=0,Escaped=0;
    bool bIncoming=false,bFromHall=false;
    bool bLabAdmit=false;
    float LabTravel=0;
    int32 NextSerial=Fog::FirstDrop,NextFocus=-1,Visitor=-1;
    FString NameOf(int32 Id)const{return Visitor>0&&Id==Visitor?TEXT("夜渡 · DUSK"):Fog::Call(Id);}
    float Elapsed=0,Limit=Fog::RaidLimit(0),Decode=0,TrainAt=-1,AirAt=-1,SupplyAt=80,LastTag=-10,LastPing=-10,Trip=0;
    float AgeOnContact=0;
    bool bManualTrack=false,bFork=false,bRouteMuted=false;
    int32 BeyondLabGate=INDEX_NONE;
    int32 MarkNode=-1;
    float RecentLoot=-100,RecentLoss=-100,RecentBreak=-100;
    int32 LastCache=-1,LastGain=0,LastOpponent=-1;
    FVector LossAt=FVector::ZeroVector;
    int32 MailCarrier()const;
    // A remote objective can change on a station update, never on the
    // exact frame of another runner's death. The terminal itself is live.
    float EchoReportAt=-1.f;
    bool EchoReportedTaken()const{return EchoBy>=0||Elapsed<EchoReportAt;}
    FVector Previous=FVector::ZeroVector;
    bool bSupply=false,bAnnounced=false;
    TArray<FFogCache> Caches;
    TMap<int32,FFogDistrictVisit> Districts;
    TArray<FFogRunner> Runners;
    TArray<FFogPulse> Pulses;
    TArray<FFogFlight> Flights;
    TArray<FFogTrace> Trails;
    TArray<FVector> Trail;
    TArray<FString> Events;
    bool bReceiptValid=true;
    FFogLedger Pending;
    FRandomStream Random;
    void News(const FString& Text);
    // A time-stamped station receipt, never a reference to a live runner.
    FString RadioLog;
    float RadioAt=-100.f;
    bool bRadioMail=false;
    void StationNews(const FString& Text,bool Mail=false);
    bool HeardStation()const;
    void CarrierLeft(int32 Id);
    FFogCache* Cache(int32 Id);
    const FFogCache* Cache(int32 Id)const;
    int32 Active()const;
};

// Selection refers to physical locker pieces in one ledger revision. It is
// intentionally discarded when the market closes and never stored in a save.
struct FFogMarketOrder
{
    static constexpr int Limit=8;
    int Revision=INDEX_NONE;
    TArray<FFogTile> Items;
    bool Open()const{return Revision>=0;}
    void Clear(){Revision=INDEX_NONE;Items.Reset();}
    int Value()const;
    bool NeedsParts(const FFogLedger& L)const;
    bool Toggle(class UFogVoyage& V,int Row);
    bool Apply(class UFogVoyage& V);
    void Draw(class ARidgeHUD& H,const FFogLedger& L,float X,float Y)const;
    void Confirm(class ARidgeHUD& H,const FFogLedger& L,float X,float Y)const;

    // Only repeated activations of the same offer are suppressed.
    int Recent=INDEX_NONE;
    double At=-1.;
    bool Purchase(class UFogVoyage& V,int Kind);
};


// Only the verified depot ledger carries gameplay state across process restarts.
UCLASS()
class SURVIVALLAB_API UFogVoyage : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    FFogLedger Ledger;
    FFogRound Round;
    FFogEquipment Selected;
    FFogPresetPane PresetPane;
    bool PlanFit(const FFogEquipment& Next,FFogLedger& Candidate,FString& Failure,int32 Preferred=INDEX_NONE)const;
    bool CanBorrow()const;
    bool Borrow();
    int32 BestRank(int32 I)const;
    bool Choose(int32 I,int32 Rank,int32 Tile=INDEX_NONE);
    bool AddSupply(int32 K,int32 Tile=INDEX_NONE,int32 Cell=INDEX_NONE);
    // The first fitting is reversible until deployment. These are temporary
    // reservations in the existing ledger, never a second source of items.
    TArray<FFogTile> FitClaims;
    FFogMarketOrder Cart;
    bool PrepareTrade(FFogLedger& Next,int32 K,int32 Index,bool bList);
    TArray<FFogTile> LockerItems()const;
    void RefreshClaims(int32 Preferred=INDEX_NONE);
    bool InspectRifle(int32 Row,int32 Mount,FFogGunTarget& Out)const;
    bool RefitRifle(FFogGunTarget& Target,int32 Socket,const FFogTile* Incoming,
        EFogMagOrigin Origin=EFogMagOrigin::Shelf,FString* PreviewIssue=nullptr);
    bool ChangeAmmo(const FFogTile& Object,bool bFromPocket,bool bStrip,int32 Preferred=INDEX_NONE);
    bool TransferRounds(const FFogTile* Object,bool bFromPocket,bool bStrip,int32 Preferred,
        const FFogTile* ExactPacket=nullptr,bool FromQuick=false,int32 Limit=FogStore::RifleSize,bool Split=false);
    FFogPacking DeskPack;
    FFogTile DeskTarget;
    int32 DeskRevision=INDEX_NONE;
    bool BeginDeskPack(const FFogTile& Shell,bool ShelfTarget,const FFogTile& PacketTile,bool ShelfSource);
    bool BeginDeskStrip(const FFogTile& Shell,bool Shelf);
    bool SetDeskRounds(int32 Count);
    bool ConfirmDeskPack();
    FFogTile DeskTile(FFogTile Tile,bool Shelf)const;
    bool ShiftStock(const FFogTile& Before,const FFogTile& After);
    bool StowQuick(int32 Index,const FFogTile& Drop,bool FromBag=false);
    bool PackPiece(int32 Row,int32 Cell=INDEX_NONE,bool Turned=false,bool FromPocket=false);
    bool MovePacked(int32 Index,int32 Cell,bool Turned,bool ToPocket=false);
    bool WearPacked(int32 Index,int32 Mount);
    bool ChooseSet();
    bool Buy(int32 K);
    bool MakePacket(int32 Key,int32 Revision);
    bool Forge(int32 Slot,int32 To);
    bool Trade(int32 K,int32 Index=INDEX_NONE,bool bList=false);
    bool RecallListing(int32 Index,int32 Revision);
    bool Sort();
    bool FitReady()const;
    bool SetFit(FFogEquipment Next,int32 Preferred=INDEX_NONE);
    bool Refill(int32 Preferred=INDEX_NONE);
    TWeakObjectPtr<AFogRun> ActiveRun;
    bool bLoaded=false,bWriteBlocked=false,bPractice=false,bBackToCamp=true;
    bool bTrackLine=false;
    bool bCabinFlow=false,bPageRead=false;
    bool bWakeInBerth=false;
    bool NeedsReport()const{return bCabinFlow&&!bPractice&&!Suspended()&&Ledger.Cabin.Issued!=Ledger.Expeditions;}
    int32 Level=0,Kit=0,MapId=0,Slot=-1;
    // A watch belongs to the voyage, never to a specific level or a save item.
    EFogShift Shift=EFogShift::Live;
    float ShiftHours=0;
    float CoastHour()const;
    void CycleShift();
    int32 Contract=0,Module=-1;
    float Volume=1,Sensitivity=1;
    FString Report;
    FString SlotName(int32 Idx)const;
    void Load();
    bool Commit(FFogLedger Next);
    bool CanEditWatch()const{return !bWriteBlocked&&(!Round.bStarted||(Round.bEnded&&Round.bSaved));}
    bool Fabricate(int32 Key,int32 ExpectedRevision,bool IncludeProcessing=false);
    bool RepairRadio();
    bool AcknowledgeReply();
    bool VisitLeader(const class UFogOrigin* Member,int Revision,FogDuty::EAction Action,int Value=-1);
    bool PinRecipe(int32 Kind);
    bool Sell(int32 Idx);
    bool Upgrade(bool bSafe);
    bool Craft(int32 Id);
    bool Deliver();
    FString DepartureBlock(bool ValidateFit)const;
    bool Start(FString* Refusal=nullptr);
    int32 Fee()const;
    bool Suspended()const{return Round.bStarted&&(Round.bAway||Round.bIncoming)&&!Round.bEnded;}
    bool SealPassage(const FFogRunner& Traveller);
    bool RecoverPassage();
    bool AcceptPassage();
    bool CrossingReady()const{return !Ledger.Crossing.IsEmpty()||!PracticePassage.IsEmpty();}
    void TravelFailed(UWorld* World,ETravelFailure::Type Why,const FString& Reason);
    TArray<uint8> PracticePassage;
    // Only the running client knows these insured units are reserved. The
    // matching disk revision is already a valid, non-replayable loss outcome.
    TArray<int32> LandingCover;
    // Bench state survives the same non-seamless travel boundaries as a normal session.
#if !UE_BUILD_SHIPPING
    int32 Phase=0,CheckTotal=0,Rejected=0,Expected=0,SampleCount=0;
    FString YardWitness;
    float CheckClock=0;
    FVector Sample=FVector::ZeroVector;
#endif
};
