#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    // Keep the physical cell and the expected payload. Two empty shells in
    // the same carrier must stay distinguishable after a packet disappears.
    int PocketIndex(const FFogEquipment& Carrier,const FFogTile& Unit)
    {
        const int I=Carrier.PocketCells.IndexOfByKey(Unit.Cell);
        return Carrier.Pouches.IsValidIndex(I)&&Carrier.Pouches[I]==Unit.Kind&&Carrier.LayersAt(I)==Unit.State.Layers?I:INDEX_NONE;
    }

    bool Contains(const FFogRunner& W,const FFogTile& Unit,bool Bag)
    {
        return Bag?W.Layout.Contains(Unit)&&W.Spares.Contains(Unit.Kind):PocketIndex(W.Worn,Unit)>=0;
    }

    void Replace(FFogRunner& W,FFogTile& Unit,int Next,bool Bag,int64 RoundOrder=0)
    {
        if(Bag)
        {
            const int Tile=W.Layout.IndexOfByKey(Unit);
            const int Stock=W.Spares.IndexOfByKey(Unit.Kind);
            check(Tile>=0&&Stock>=0);
            if(Next<0){W.Layout.RemoveAt(Tile);W.Spares.RemoveAt(Stock);}
            else
            {
                W.Layout[Tile].Kind=W.Spares[Stock]=Next;
                W.Layout[Tile].State.Layers=RoundOrder;
            }
        }
        else
        {
            const int I=PocketIndex(W.Worn,Unit);
            check(I>=0);
            if(Next<0)W.Worn.RemovePocket(I);
            else {W.Worn.Pouches[I]=Next;W.Worn.SetLayers(I,RoundOrder);}
        }
        Unit.Kind=Next;Unit.State.Layers=RoundOrder;
    }

    // Resolve each round against the exact shell and the current layout.
    // Prefer an existing stack. Never put loose rounds into a second magazine.
    bool UnseatRound(FFogRunner& W,float& FreeKg)
    {
        using namespace FogStore;
        auto& Job=W.Pressing;
        const int MagKind=Job.Mag.Kind;
        if(!IsMag(MagKind)||!Rounds(MagKind)||!Contains(W,Job.Mag,Job.bBagTarget))return false;
        int Next=MagKind;
        int64 RoundOrder=Job.Mag.State.Layers;
        const int Type=Unseat(Next,RoundOrder);
        if(Type==INDEX_NONE)return false;
        const int One=LooseRoundsFor(Type,1,Calibre(MagKind));
        const float Weight=Mass(One);
        for(bool Merge:{true,false})
        for(bool Bag:{Job.bBagTarget,!Job.bBagTarget})
        {
            const float Shift=(int(Bag)-int(Job.bBagTarget))*Weight;
            if(Bag&&(!W.bHasPack||(Shift>0.f&&Shift>FreeKg+.0001f)))continue;
            if(Merge)
            {
                const auto Ready=W.Worn.PocketGrid();
                const auto& Tiles=Bag?W.Layout:Ready.Tiles;
                const auto* Stack=Tiles.FindByPredicate([&](const FFogTile& T)
                {
                    return SameRounds(T.Kind,One)&&Rounds(T.Kind)<LooseMax&&T.State.Plain()&&Contains(W,T,Bag);
                });
                if(!Stack)continue;
                auto To=*Stack;
                Replace(W,To,PacketLike(To.Kind,Rounds(To.Kind)+1),Bag);
            }
            else if(Bag)
            {
                FFogGrid Room(BagWidth,W.Body->Pack()->Capacity);
                if(!Room.Restore(W.Layout)||!Room.Insert(One))continue;
                W.Layout=MoveTemp(Room.Tiles);
                W.Spares.Add(One);
            }
            else if(!W.Worn.PutPocket(One))continue;
            Replace(W,Job.Mag,Next,Job.bBagTarget,RoundOrder);
            FreeKg-=Shift;
            ++Job.Done;
            return true;
        }
        return false;
    }

    bool Deposit(FFogRunner& W)
    {
        auto& Job=W.Pressing;
        const bool InHand=Job.bAuto&&W.MagPass.bDrawn&&!W.MagPass.bSeated;
        if(!Job.Packets.Num()||!Contains(W,Job.Packets[0],Job.bBagSource)||
            (Job.bAuto?!InHand:!Contains(W,Job.Mag,Job.bBagTarget)))return false;
        int Target=Job.Mag.Kind,Source=Job.Packets[0].Kind;
        int64 RoundOrder=Job.Mag.State.Layers;
        if(!FogStore::Feed(Target,RoundOrder,Source))return false;
        if(Job.bBagTarget&&!Job.bBagSource&&W.Body->Pack()->Kg()+
            FogStore::Mass(Target)-FogStore::Mass(Job.Mag.Kind)>W.Body->Pack()->MaxKg+.0001f)return false;
        // Both references were validated before either side changed. Re-find
        // the packet by cell so removing its entry never points at its twin.
        if(InHand)
        {
            Job.Mag.Kind=Target;Job.Mag.State.Layers=RoundOrder;
            if(Source<0&&W.MagPass.Take>=0&&PocketIndex(W.Worn,Job.Packets[0])<W.MagPass.Take)
                --W.MagPass.Take;
        }
        else Replace(W,Job.Mag,Target,Job.bBagTarget,RoundOrder);
        Replace(W,Job.Packets[0],Source,Job.bBagSource);
        if(Source<0)Job.Packets.RemoveAt(0);
        ++Job.Done;
        return true;
    }
}

// Resolve both ends against the current physical tiles. Dragging onto a
// specific pile leaves overflow at the source. Quick take fills matching
// piles first and uses a free cell for the remainder if possible.
bool AFogRun::StackPacket(int32 Id,EFogItemPlace Src,FFogTile From,EFogItemPlace Dest,FFogTile To)
{
    using namespace FogStore;
    using Place=EFogItemPlace;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||
        !IsBox(From.Kind)||!From.State.Plain()||(Src==Dest&&(From==To||To.Kind<0)))return false;
    auto& W=Player();
    if(!W.IsActive()||!W.Body.IsValid()||!W.Body->Pack()||W.Body->Transit.IsBusy())return false;
    const bool Remote=Src==Place::Cache||Dest==Place::Cache;
    FFogCache* Bin=Remote?R().Cache(Id):nullptr;
    TArray<FFogTile> Seen;
    if(Remote)
    {
        if(!Bin||!Bin->Readable(W)||Near(W)!=Id||(Dest==Place::Cache&&!Bin->bSearched))return false;
        Seen=Bin->SearchList(Bin->SeenShelf(MailAt(Id)));
    }
    else if(W.Activity!=EFogActivity::None)return false;
    auto Exists=[&](Place Where,const FFogTile& Piece)
    {
        if(!Piece.State.Plain()||!IsBox(Piece.Kind))return false;
        if(Where==Place::Pack)return W.bHasPack&&Contains(W,Piece,true);
        if(Where==Place::Pocket)return Contains(W,Piece,false);
        return Where==Place::Cache&&Seen.Contains(Piece)&&!Bin->Conceals(Piece)&&
            (Piece.Cell<=FFogCache::FirstPocket||(Piece.Cell>=0&&Bin->HasExtra(Piece.Kind,Piece.State)));
    };
    if(!Exists(Src,From))return false;
    const bool Auto=To.Kind==INDEX_NONE;
    if(Auto?(Dest!=Place::Pocket&&(Dest!=Place::Pack||!W.bHasPack)):!Exists(Dest,To))return false;
    int Limit=Rounds(From.Kind);
    if(Dest==Place::Pack&&Src!=Place::Pack)
    {
        const auto* Bag=W.Body->Pack();
        Limit=FMath::Min(Limit,FMath::FloorToInt((Bag->MaxKg-Bag->Kg()+.0001f)/Mass(Ammo)));
        if(Limit<=0){Notify(0,TEXT("背包负重不足。"));return false;}
    }
    auto Write=[&](Place Where,FFogTile Item,int K)
    {
        if(Where!=Place::Cache){Replace(W,Item,K,Where==Place::Pack);return;}
        if(Item.Cell<=FFogCache::FirstPocket)
        {
            const int Pocket=FFogCache::FirstPocket-Item.Cell;
            if(K<0)Bin->TakePocket(Pocket);
            else Bin->Rating.Pouches[Pocket]=K;
            return;
        }
        const int I=Bin->Placement.IndexOfByKey(Item);
        check(I>=0);
        Bin->RemoveExtra(Item.Kind,&Item.State);
        if(K<0)Bin->Placement.RemoveAt(I);
        else {Bin->AddExtra(K,{});Bin->Placement[I].Kind=K;}
    };
    int Remains=From.Kind;
    auto FillPile=[&](const FFogTile& Item)
    {
        int K=Item.Kind;
        const int Count=StackRounds(K,Remains,Limit);
        if(Count){Write(Dest,Item,K);Limit-=Count;}
    };
    if(!Auto)FillPile(To);
    else
    {
        const auto Ready=W.Worn.PocketGrid();
        for(const auto& T:Dest==Place::Pack?W.Layout:Ready.Tiles)
        {
            if(!Limit)break;
            if(Exists(Dest,T))FillPile(T);
        }
        if(Limit>0)
        {
            const int K=PacketLike(From.Kind,Limit);
            bool Added=false;
            if(Dest==Place::Pocket)Added=W.Worn.PutPocket(K);
            else
            {
                FFogGrid Grid(BagWidth,W.Body->Pack()->Capacity);
                if(Grid.Restore(W.Layout)&&Grid.Insert(K)&&W.ChangeBagPiece(K,1))
                {W.Layout=MoveTemp(Grid.Tiles);Added=true;}
            }
            if(Added)Remains=PacketLike(From.Kind,Rounds(Remains)-Limit);
        }
    }
    const int Moved=Rounds(From.Kind)-Rounds(Remains);
    if(Moved<=0){Notify(0,TEXT("没有可用空间，弹药仍在原位。"));return false;}
    Write(Src,From,Remains);
    ApplyCargo(W);
    if(Bin)if(auto* P=Node(Id))P->ShowStock(*Bin,Id>=Fog::FirstDrop&&!Bin->bSupply);
    W.Body->ItemCue(From.Kind,true);
    if(!Sighting()&&Src==Place::Cache)
        FieldFeed.Collect(R().Elapsed,PacketLike(From.Kind,1),
            FString(Series(Family(From.Kind)).Name)+TEXT("弹"),Moved,0,TEXT("发"));
    if(Sighting()||Src!=Place::Cache||Remains>=0)Notify(0,Remains<0?FString::Printf(TEXT("已移动 %d 发"),Moved):
        FString::Printf(TEXT("已移动 %d 发，原位剩余 %d 发"),Moved,Rounds(Remains)));
    return true;
}

bool AFogRun::SplitPacket(FFogTile From,bool Bag)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||
        !IsBox(From.Kind)||Rounds(From.Kind)<2||!From.State.Plain())return false;
    auto& W=Player();
    if(!W.IsActive()||!W.Body.IsValid()||!W.Body->Pack()||W.Activity!=EFogActivity::None||
        !Contains(W,From,Bag)||(Bag&&!W.bHasPack))return false;
    const int N=Rounds(From.Kind)/2;
    const int Half=PacketLike(From.Kind,N);
    if(Bag)
    {
        FFogGrid Next(BagWidth,W.Body->Pack()->Capacity);
        if(!Next.Restore(W.Layout)||!Next.Insert(Half)||!W.ChangeBagPiece(Half,1))return false;
        W.Layout=MoveTemp(Next.Tiles);
    }
    else if(!W.Worn.PutPocket(Half))return false;
    Replace(W,From,PacketLike(From.Kind,Rounds(From.Kind)-N),Bag);
    ApplyCargo(W);
    W.Body->ItemCue(Half,true);
    return true;
}

FString FFogPacking::Prompt()const
{
    if(bMounted&&Done>0&&Done==Goal)return FString::Printf(TEXT("装回弹匣    %d/%d 发"),FogStore::Rounds(Mag.Kind),FogStore::ClipSize(Mag.Kind));
    if(bUnload)return FString::Printf(TEXT("已卸  %d/%d 发   ·   F 停止"),Done,Goal);
    return FString::Printf(TEXT("%s  %d/%d 发   ·   F 停止"),
        bAuto&&Done==Goal?TEXT("装回弹匣"):TEXT("压弹"),FogStore::Rounds(Mag.Kind),FogStore::ClipSize(Mag.Kind));
}

void AFogRun::Reload(FFogRunner& W)
{
    if(W.Activity!=EFogActivity::None||!W.IsActive())return;
    if(!W.bEquipped||W.Charge>0||W.ReadyMag()>=0)
    {
        if(W.NextSupply>=0&&!W.Worn.Pouches.Contains(W.NextSupply))W.NextSupply=INDEX_NONE;
        Action(W.Id,EFogActivity::Charge);
        return;
    }
    BeginPacking(W,true);
}

bool AFogRun::UnloadMag(FFogRunner& W,int32 Pocket,int32 Bag)
{
    using namespace FogStore;
    auto* Body=W.Body.Get();
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||!W.IsActive()||!Body||!Body->Pack()||
        W.Activity!=EFogActivity::None||Body->Transit.IsBusy()||W.RushUntil>R().Elapsed)return false;
    if(!W.Condition.Sim.S.Abilities().bReload){Notify(W.Id,TEXT("手臂受限，无法卸弹。"));return false;}
    if(!Body->GetCharacterMovement()->IsMovingOnGround()||Body->GetVelocity().Size2D()>280.f)
    {Notify(W.Id,TEXT("站稳后再卸弹。"));return false;}
    const auto Rack=W.Worn.PocketGrid();
    if(Rack.Tiles.Num()!=W.Worn.Pouches.Num()||(Pocket>=0)==(Bag>=0))return false;
    const bool InBag=Bag>=0;
    const auto& Set=InBag?W.Layout:Rack.Tiles;
    const int32 Index=InBag?Bag:Pocket;
    if(!Set.IsValidIndex(Index)||!IsMag(Set[Index].Kind)||!Set[Index].State.Valid(Set[Index].Kind))return false;
    FFogPacking Job;
    Job.Mag=Set[Index];Job.Goal=Rounds(Job.Mag.Kind);
    Job.bUnload=true;Job.bBagTarget=InBag;
    Job.Start=.32f;Job.Cadence=.222f;Job.End=.26f;
    if(!Job.Goal){Notify(W.Id,TEXT("弹匣已空。"));return false;}
    // Run the same placement code on a copy before touching either container.
    // A wide magazine may need two stacks even when the first stack has space.
    auto Trial=W;
    Trial.Worn.PocketCells.Reset();
    for(const auto& T:Rack.Tiles)Trial.Worn.PocketCells.Add(T.Cell);
    Trial.Pressing=Job;
    float Room=Body->Pack()->MaxKg-Body->Pack()->Kg();
    for(int I=0;I<Job.Goal;++I)if(!UnseatRound(Trial,Room))
    {Notify(W.Id,TEXT("散装弹放不下，请腾出格位或减轻负重。"));return false;}
    W.Worn.PocketCells.Reset();
    for(const auto& T:Rack.Tiles)W.Worn.PocketCells.Add(T.Cell);
    W.Pressing=MoveTemp(Job);
    W.Activity=EFogActivity::PackRounds;
    W.NextSupply=INDEX_NONE;
    W.ActivityLeft=W.ActivityTime=W.Pressing.Duration();
    if(!W.Id&&Local)Local->MessageEnd=0;
    Body->Cue(TEXT("links"),.24f,.89f);
    return true;
}

bool AFogRun::FillMag(FFogRunner& W,int32 Pocket,int32 Bag,int32 Preferred)
{
    using namespace FogStore;
    const auto Ready=W.Worn.PocketGrid();
    const bool OnBelt=Ready.Tiles.IsValidIndex(Pocket);
    const auto& Self=OnBelt?Ready.Tiles:W.Layout;
    const int Pick=OnBelt?Pocket:Bag;
    if(Self.IsValidIndex(Pick))
    {
        const int K=Self[Pick].Kind;
        const bool Packet=IsBox(K);
        if(Packet||IsMag(K))
        {
            for(bool InBag:{!OnBelt,OnBelt})
            {
                const auto& Others=InBag?W.Layout:Ready.Tiles;
                if(!Others.ContainsByPredicate([&](const FFogTile& T)
                   {return Packet?CanTopUp(T.Kind,K):CanTopUp(K,T.Kind)&&(Preferred<0||AmmoKey(T.Kind)==Preferred);}))continue;
                return Packet?BeginPacking(W,false,INDEX_NONE,Pick,InBag,!OnBelt):
                    BeginPacking(W,false,Pick,INDEX_NONE,!OnBelt,InBag,Preferred);
            }
            Notify(W.Id,TEXT("需要未满的弹匣和散装弹。"));
            return false;
        }
    }
    return BeginPacking(W,false,INDEX_NONE,INDEX_NONE,false,false,Preferred);
}

bool AFogRun::BeginPacking(FFogRunner& W,bool Auto,int32 Target,int32 Source,bool BagTarget,bool BagSource,int32 Preferred)
{
    using namespace FogStore;
    auto* Ch=W.Body.Get();
    if(!HasAuthority()||!bReady||R().bEnded||!W.IsActive()||W.Activity!=EFogActivity::None||
        !Ch||!Ch->Pack()||Ch->Transit.IsBusy()||W.RushUntil>R().Elapsed)return false;
    if(!W.Condition.Sim.S.Abilities().bReload)
    {Notify(W.Id,TEXT("手臂受限，无法压弹。"));return false;}
    if(Auto&&(!W.bEquipped||W.Charge||W.ReadyMag()>=0||BagSource||BagTarget))return false;
    const bool TooFast=Ch->GetVelocity().Size2D()>280.f;
    if(Auto&&(!Ch->GetCharacterMovement()->IsMovingOnGround()||(TooFast&&!W.Id)))
    {Notify(W.Id,TEXT("停下冲刺后再压弹。"));return false;}

    const auto Grid=W.Worn.PocketGrid();
    if(Grid.Tiles.Num()!=W.Worn.Pouches.Num())return false;
    const auto& Mags=BagTarget?W.Layout:Grid.Tiles;
    const auto& Loose=BagSource?W.Layout:Grid.Tiles;
    if((Target>=0&&!Mags.IsValidIndex(Target))||(Source>=0&&!Loose.IsValidIndex(Source)))return false;
    FFogPacking Job;
    Job.bAuto=Auto;Job.bBagTarget=BagTarget;Job.bBagSource=BagSource;
    auto Plan=[&](FFogTile Shell)
    {
        int K=Shell.Kind;
        int64 RoundOrder=Shell.State.Layers;
        if(!IsMag(K)||(Auto&&!FitsWell(W.Worn.GunAt(Primary),K))||Rounds(K)>=ClipSize(K)||!Shell.State.Valid(K))return false;
        for(int I=0;I<Loose.Num();++I)
        {
            if(Source>=0&&I!=Source)continue;
            int AmmoId=Loose[I].Kind;
            if(!CanTopUp(K,AmmoId)||!Loose[I].State.Plain()||(Preferred>=0&&AmmoKey(AmmoId)!=Preferred))continue;
            Job.Packets.Add(Loose[I]);
            Job.Goal+=Feed(K,RoundOrder,AmmoId,RifleSize);
            if(Rounds(K)>=ClipSize(K))break;
        }
        if(!Job.Goal)return false;
        Job.Mag=Shell;
        Job.Style=MagazineStyle(K);
        return true;
    };
    for(int I=0;I<Mags.Num();++I)
        if((Target<0||I==Target)&&Plan(Mags[I]))break;
    // A physical empty magazine in the weapon can be reused. The free loan
    // must never consume a player's ammunition or mint an owned magazine.
    if(!Job.Goal&&Auto&&W.bMagazine&&!W.bLoanMagazine)
        Job.bMounted=Plan({W.MountedSupply(Primary),INDEX_NONE,false,FFogSpec::Magazine(W.LoadedLayers)});
    if(!Job.Goal)
    {
        Notify(W.Id,Auto?TEXT("口袋或胸挂需要空弹匣和散装弹。"):TEXT("需要未满的弹匣与散装弹。"));
        return false;
    }
    if(Auto&&TooFast)
    {
        // Request braking only after finding both the matching packet and an
        // owned shell. Recheck velocity and inventory on the next field tick.
        if(auto* Pilot=W.Pilot.Get())Pilot->SettleForPacking();
        return false;
    }
    W.Worn.PocketCells.Reset();
    for(const auto& T:Grid.Tiles)W.Worn.PocketCells.Add(T.Cell);
    if(Auto)
    {
        const int Id=Job.bMounted?INDEX_NONE:PocketIndex(W.Worn,Job.Mag);
        if(!PrepareSwap(W,Id))return false;
        Job.Start=W.bMagazine?2.09f:1.31f;
        Job.End=1.44f;
    }
    W.Pressing=MoveTemp(Job);
    W.Activity=EFogActivity::PackRounds;
    W.NextSupply=INDEX_NONE;
    W.ActivityLeft=W.ActivityTime=W.Pressing.Duration()+(Auto?W.MagPass.RackTime():0.f);
    if(Auto)Ch->Pose.ExchangeNew=W.Pressing.Style;
    Ch->Pose.PackStyle=W.Pressing.Style;
    Ch->Pose.PressBeat=0;
    Ch->bReturningMagazine=false;
    Ch->Pose.ReloadPhase=-1.f;
    Ch->Cue(TEXT("links"),.27f);
    if(!W.Id&&Local)Local->MessageEnd=0;
    return true;
}

void FFogPacking::HandPose(FRidgePose& Pose,float Elapsed,int32 RigTier,bool Armed)const
{
    // Once the last round is seated, keep the support wrist in the
    // current grasp. No new handful is due, even at an exact multiple.
    const bool Finished=Done>=Goal;
    const int32 Batch=FMath::Min(Done,FMath::Max(0,Goal-1))/FFogPacking::ScoopSize;
    Pose.Unclasp=Finished?FMath::SmoothStep(.0f,.18f,Elapsed-(Duration()-End)):0.f;
    const float Begin=Finished?Elapsed:BeginBeat(Done);
    const float Beat=Elapsed-Begin;
    const float Before=Done?(bAuto?PocketTime:HandPause):(bAuto?.71f:Start);
    const float Return=FMath::Clamp(1.f+Beat/Before,0.f,1.f);
    Pose.PressBeat=Finished?-1.f:FMath::Clamp(Beat/BeatLength(Done),0.f,1.f);
    Pose.InPalm=Return<.54f?0:FMath::Min(Goal-Done,FFogPacking::ScoopSize-(Done%FFogPacking::ScoopSize));
    static_assert(UE_ARRAY_COUNT(Pose.PalmFamily)==ScoopSize);
    // In the field Deposit already consumed previous units. A desk job keeps
    // its single source tile intact until commit. Never skip Done a second time.
    int32 Held=0;
    for(const auto& Packet:Packets)
    {
        const int32 EndHeld=FMath::Min(Pose.InPalm,Held+FogStore::Rounds(Packet.Kind));
        while(Held<EndHeld)Pose.PalmFamily[Held++]=uint8(FogStore::Family(Packet.Kind));
        if(Held==Pose.InPalm)break;
    }
    Pose.InPalm=Held;
    const float BagReach=FMath::SmoothStep(.0f,.455f,Return)-FMath::SmoothStep(.54f,1.f,Return);
    Pose.ReturnPocket=BagReach;
    if(Packets.Num())
    {
        const auto Slot=Packets[0].Cell;
        const int Deep=FogStore::DeepPockets(RigTier);
        const int Width=FogStore::PocketWidth(RigTier);
        Pose.AmmoReach=bBagSource?FVector(9.,17.*Pose.HandSide,-12.):RigTier?
            FVector(23.,(Slot%Width-(Deep-1)*.5)*5.75+Pose.HandSide*6.8,-(Slot>=Width?7.:1.)):
            FVector(16.,14.3*Pose.HandSide,-21.);
    }
    Pose.PressLoad=float(FogStore::Rounds(Mag.Kind))/FogStore::ClipSize(Mag.Kind);
    // Shift the grip during the trip to the pouch, not on an individual deposit.
    const float Shift=Batch-FMath::SmoothStep(.2f,.85f,1.f-Return);
    Pose.BatchShift=FMath::Sin(Shift*1.84f+.42f);
    if(bAuto)return; // The empty-weapon sequence has its own draw and return timing.
    const float Left=Duration()-Elapsed;
    Pose.PackStyle=Style;
    Pose.bSeatAfterPack=false;
    Pose.Sling=Armed?FMath::SmoothStep(.0f,.30f,Elapsed)*FMath::SmoothStep(.0f,.30f,Left):0.f;
    Pose.PressHold=FMath::SmoothStep(.045f,Start-.025f,Elapsed)*FMath::SmoothStep(.055f,End,Left);
    Pose.PressHand=FMath::SmoothStep(.125f,Start,Elapsed)*FMath::SmoothStep(.11f,End,Left);
}

void AFogRun::StopPacking(FFogRunner& W)
{
    if(W.Activity!=EFogActivity::PackRounds)return;
    auto& Job=W.Pressing;
    if(Job.Done<Job.Goal)
    {
        using namespace FogStore;
        const int K=Job.Mag.Kind;
        Notify(W.Id,FString::Printf(TEXT("已停    弹匣 %d / %d 发    已%s %d 发"),
            Rounds(K),ClipSize(K),Job.bUnload?TEXT("卸出"):TEXT("压入"),Job.Done));
    }
    if(!Job.bAuto||!Job.bMounted||Job.Done==0){Abort(W);return;}
    // With no spare, the only magazine is in the glove. Stop spending rounds
    // immediately, but finish returning this magazine and working the action.
    if(Job.Goal==Job.Done)return;
    Job.Goal=Job.Done;
    const float At=W.ActivityTime-W.ActivityLeft;
    W.ActivityLeft=Job.End+W.MagPass.RackTime();
    W.ActivityTime=At+W.ActivityLeft;
}

void AFogRun::ProgressPacking(FFogRunner& W,float Dt)
{
    if(W.Activity!=EFogActivity::PackRounds)return;
    auto& Job=W.Pressing;
    auto* Ch=W.Body.Get();
    if(!Ch||!W.IsActive()||!Ch->Pack()||Ch->Transit.IsBusy()||Ch->GetVelocity().Size2D()>280.f||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||(Job.bAuto&&!W.bEquipped))
    {Abort(W);return;}
    W.ActivityLeft=FMath::Max(0.f,W.ActivityLeft-Dt);
    const float Elapsed=W.ActivityTime-W.ActivityLeft;
    const float ExchangeLeft=FMath::Max(0.f,W.ActivityLeft-W.MagPass.RackTime());
    if(Job.bAuto)
    {
        const bool Loaded=W.MagPass.Was>=0;
        // Wait at the webbing until the rifle is on its sling. The empty
        // supporting hand then crosses to the reserved second pocket.
        const float Stow=Loaded?FMath::Min(.525f,Elapsed*.536f):.525f;
        const float Draw=FMath::SmoothStep(Loaded?1.32f:.41f,Job.Start-.39f,Elapsed);
        const float Retrieve=Stow+.163f*Draw;
        const float Finish=.688f+.312f*(1.f-FMath::SmoothStep(.005f,.61f,ExchangeLeft));
        const float Phase=ExchangeLeft<=Job.End?Finish:Retrieve;
        if(!StepSwap(W,Phase))
        {
            Abort(W);Notify(W.Id,TEXT("备用匣已移动，操作停止。"));return;
        }
    }
    while(Job.Done<Job.Goal&&Elapsed+.00001f>=Job.BeginBeat(Job.Done)+Job.BeatLength(Job.Done))
    {
        float FreeKg=Ch->Pack()->MaxKg-Ch->Pack()->Kg();
        const bool Removing=Job.bUnload;
        if(!(Removing?UnseatRound(W,FreeKg):Deposit(W)))
        {
            Abort(W);
            Notify(W.Id,Removing?TEXT("物品位置或负重已变，已卸出的散装弹保留。"):TEXT("物品位置或负重已变，已压入的子弹保留。"));
            return;
        }
        ApplyCargo(W);
        SignalCue(W,TEXT("loader"),.24f,(Removing?.83f:.959f)+.026f*((Job.Done*3)%5));
    }
    // Manual transfers stay in the live grid and never move the live weapon.
    auto& Pose=Ch->Pose;
    if(!Job.bUnload)Job.HandPose(Pose,Elapsed,W.Worn.Rank[FogStore::Rig],W.bEquipped);
    if(!Job.bAuto){if(W.ActivityLeft<=0.f)Abort(W);return;}

    const float Stow=W.MagPass.Was>=0?.99f:0.f;
    Pose.bSeatAfterPack=Job.Done==Job.Goal&&ExchangeLeft<.95f;
    Pose.Sling=FMath::SmoothStep(Stow,Stow+.43f,Elapsed)*FMath::SmoothStep(.55f,1.01f,ExchangeLeft);
    // Let go after the sling has taken the weight. Hold the magazine up
    // while the free hand takes the side grip again before lifting.
    Pose.PressHand=FMath::SmoothStep(Job.Start-.60f,Job.Start-.04f,Elapsed)*FMath::SmoothStep(1.015f,1.37f,ExchangeLeft);
    Pose.PressHold=FMath::SmoothStep(Job.Start-.46f,Job.Start,Elapsed)*FMath::SmoothStep(.49f,.85f,ExchangeLeft);
    if(W.ActivityLeft>0.f)return;
    Abort(W);
    ApplyCargo(W);
}
