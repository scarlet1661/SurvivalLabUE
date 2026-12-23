#include "FogShare.h"
#include "FogBrief.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "FogBuddy.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    bool InReach(const AFogRun& Run,const ARidgeCharacter& Ch,int32 Site)
    {
        if(Site<0||Site>=Fog::Relay)return false;
        const auto* Case=Run.Node(Site);
        if(!Case||Case->IsHidden())return false;
        const auto At=Case->GetActorLocation();
        const auto Feet=Ch.FootPoint();
        if(FVector::DistSquared2D(At,Feet)>181.*181.||FMath::Abs(At.Z-Feet.Z)>84.)return false;
        FHitResult Wall;
        return !Ch.GetWorld()->LineTraceSingleByChannel(Wall,Feet+FVector(0,0,90),At+FVector(0,0,94),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ShareReach),false,&Ch))||
            Wall.GetActor()==Case||FVector::Dist2D(Wall.ImpactPoint,At)<16.;
    }
    bool CanInspect(const AFogRun& Run,const FFogRunner& W,int32 Site)
    {
        const auto* Ch=W.Body.Get();
        return W.IsActive()&&W.Activity==EFogActivity::None&&Ch&&Ch->IsPlayerControlled()&&Ch->Pack()&&
            Ch->Buddy->Info.bLive&&!Ch->Buddy->Busy()&&!Ch->Buddy->bTrigger&&!Ch->Buddy->bAim&&
            W.Condition.Sim.S.Abilities().bActive&&!Ch->Transit.IsBusy()&&
            Ch->GetCharacterMovement()->IsMovingOnGround()&&!Ch->Sprinting()&&InReach(Run,*Ch,Site);
    }
    bool FitsCarrier(const FFogRunner& W,const FFogFind& Extra)
    {
        const auto* Pack=W.Body->Pack();
        if(!W.bHasPack||Pack->Occupied()+FogStore::Area(Extra.Kind)>Pack->Capacity||
            Pack->Kg()+FogStore::Mass(Extra.Kind)>Pack->MaxKg+.0001f)return false;
        FFogGrid Grid(FogStore::BagWidth,Pack->Capacity);
        if(!Grid.Restore(W.Layout))return false;
        for(const auto& Item:W.Body->Buddy->Cargo.Bag)if(!Grid.Insert(Item.Kind))return false;
        return Grid.Insert(Extra.Kind);
    }
}

int32 FFogManifest::Sum()const
{
    int32 Total=0;
    for(const auto& Piece:Bag)Total+=Piece.Price;
    return Total;
}

void AFogRun::StockField()
{
    if(!SharedRound||!HasAuthority()||PartyStock.Trip.IsValid())return;
    PartyStock.Trip=FGuid::NewGuid();
    PartyStock.Cases.SetNum(Fog::Relay);
    // Consume the same map roll and weighted search order as a solo raid.
    // The temporary cache is moved out. Only this server table can grant it.
    for(int Site=0;Site<Fog::Relay;++Site)
    {
        if(!Node(Site))continue;
        MakeCache(Site,Spot(Site));
        auto Source=R().Caches.Pop(EAllowShrinking::No);
        auto& Bin=PartyStock.Cases[Site];
        Bin.Duration=Source.BeginSearch(false,false);
        for(const auto& Item:Source.PendingFinds)
        {
            auto& Piece=Bin.Stock.AddDefaulted_GetRef();
            Piece.Row.Tag=PartyStock.NextTag++;
            Piece.Row.Kind=Item.Tile.Kind;
            Piece.Row.State=Item.Tile.State;
            Piece.Row.Price=FogStore::Resale(Item.Tile.Kind,Item.Tile.State);
            Piece.Row.Origin=Site;
            Piece.Reveal=Item.End;
        }
    }
}

int32 FFogStock::Nearby(const AFogRun& Run,const ARidgeCharacter& Ch)
{
    const auto Feet=Ch.FootPoint();
    const auto Heading=FRotator(0,Ch.AimHeading().Yaw,0).Vector();
    int32 Closest=INDEX_NONE;
    double Best=DBL_MAX;
    for(int Site=0;Site<Fog::Relay;++Site)
    {
        if(!InReach(Run,Ch,Site))continue;
        const FVector Delta=Run.Spot(Site)-Feet;
        const double Cost=Delta.Size2D()-95.*Heading.Dot(Delta.GetSafeNormal2D());
        if(Cost<Best){Best=Cost;Closest=Site;}
    }
    return Closest;
}

int32 FFogStock::Gate(const AFogRun& Run,const ARidgeCharacter& Ch,bool West)
{
    const FVector Feet=Ch.FootPoint();
    for(int32 Id:{Fog::East,Fog::West})
    {
        if((Id==Fog::West&&!West)||!Run.Node(Id))continue;
        const auto D=Run.Spot(Id)-Feet;
        if(D.Size2D()<168.&&FMath::Abs(D.Z)<65.)return Id;
    }
    return INDEX_NONE;
}

void UFogBuddy::Trade_Implementation(EFogTrade Op,int32 Target,int32 Visit)
{
    auto* M=Field(this);
    if(!M||!M->HasAuthority()||!M->bReady||M->R().bEnded||!Info.bLive||!Mark.bArmed||
       !M->R().Runners.IsValidIndex(Mark.Id))return;
    auto& W=M->R().Runners[Mark.Id];
    if(W.Body.Get()!=GetOwner()||!W.IsActive()||!W.Body.IsValid())return;
    M->PartyStock.Trade(*M,W,Op,Target,Visit);
}

void FFogStock::Trade(AFogRun& Run,FFogRunner& W,EFogTrade Op,int32 Target,int32 Visit)
{
    auto& Ch=*W.Body.Get();
    auto& View=Ch.Buddy->Cargo;
    if(Visit!=View.Visit)return;
    if(Op==EFogTrade::Copy){FFogBrief::Start(Run,W);return;}
    if(Op==EFogTrade::CancelCopy)
    {
        if(W.Activity==EFogActivity::Transcribe){W.ClearAction();View.Copy=0;++View.Visit;Ch.ForceNetUpdate();}
        return;
    }
    if(Op==EFogTrade::Close)
    {
        if(View.Site>=0){View.Close();++View.Visit;Ch.ForceNetUpdate();}
        return;
    }
    if(Op==EFogTrade::Inspect)
    {
        if(View.Site>=0||!Cases.IsValidIndex(Target)||!CanInspect(Run,W,Target))
            return Ch.ClientNotice(TEXT("靠近物资箱，放下瞄准再搜索"));
        ++View.Visit;View.Site=Target;
        Refresh(Run,Target);Ch.ForceNetUpdate();
        return;
    }
    const int Site=View.Site;
    if(!Cases.IsValidIndex(Site)||!CanInspect(Run,W,Site))return;
    auto& Bin=Cases[Site];
    auto* Item=Bin.Stock.FindByPredicate([Target](const auto& A){return A.Row.Tag==Target;});
    if(!Item)return;
    if(Op==EFogTrade::Take)
    {
        if(Item->Holder>=0)
        {
            if(Item->Holder!=W.Id)Ch.ClientNotice(TEXT("这件物资已被取走"));
            return;
        }
        if(!View.Shelf.Contains(Item->Row))return;
        if(!FitsCarrier(W,Item->Row))return Ch.ClientNotice(TEXT("背包格数或负重不足"));
        // No yielding, client-supplied quantity, or re-selection by type.
        Item->Holder=W.Id;
        View.Bag.Add(Item->Row);
        ++W.Collected;
        W.AreaMask|=1<<Fog::Area(Run.Spot(Site));
    }
    else if(Op==EFogTrade::Return)
    {
        if(Item->Holder!=W.Id||Item->bSettled||View.Bag.RemoveSingle(Item->Row)!=1)return;
        Item->Holder=INDEX_NONE;Item->Row.Tag=NextTag++;
        W.Collected=FMath::Max(0,W.Collected-1);
    }
    else return;
    Run.ApplyCargo(W);
    Refresh(Run,Site);
    Ch.ForceNetUpdate();
}

void FFogStock::Weigh(FFogRunner& W)
{
    auto* Pack=W.Body->Pack();
    for(const auto& Piece:W.Body->Buddy->Cargo.Bag)
    {
        Pack->CargoCells+=FogStore::Area(Piece.Kind);
        Pack->CargoKg+=FogStore::Mass(Piece.Kind);
    }
}

void FFogStock::Refresh(AFogRun& Run,int32 Site)
{
    auto& Bin=Cases[Site];
    const float T=Bin.Duration>0?Bin.Elapsed/Bin.Duration:1.f;
    for(auto& W:Run.R().Runners)
    {
        if(!W.IsActive()||!W.Body.IsValid())continue;
        auto& View=W.Body->Buddy->Cargo;
        if(View.Site!=Site)continue;
        View.Shelf.Reset();
        View.Count=0;
        View.Progress=FMath::FloorToInt(100*T);
        for(const auto& Entry:Bin.Stock)if(Entry.Holder<0)
        {
            ++View.Count;
            if(Entry.Reveal<=T)View.Shelf.Add(Entry.Row);
        }
    }
}

void FFogStock::Tick(AFogRun& Run,float Dt)
{
    // Shared time advances at most once per case, regardless of viewer count.
    uint64 Touched=0;
    static_assert(Fog::Relay<=64);
    for(auto& W:Run.R().Runners)if(W.IsActive()&&W.Body.IsValid())
    {
        auto& View=W.Body->Buddy->Cargo;
        if(W.Activity==EFogActivity::Transcribe)FFogBrief::Tick(Run,W,Dt);
        const auto Site=View.Site;
        if(!Cases.IsValidIndex(Site))continue;
        if(!CanInspect(Run,W,Site))
        {
            View.Close();++View.Visit;W.Body->ForceNetUpdate();
            continue;
        }
        const uint64 Bit=uint64(1)<<Site;
        if(Touched&Bit)continue;
        Touched|=Bit;
        auto& Bin=Cases[Site];
        if(Bin.Elapsed<Bin.Duration)
        {
            Bin.Elapsed=FMath::Min(Bin.Duration,Bin.Elapsed+Dt);
            Refresh(Run,Site);
        }
    }
}

int32 FFogStock::Finish(AFogRun& Run,FFogRunner& W,EFogOutcome Outcome)
{
    if(!Trip.IsValid()||!W.IsActive()||Finished.Contains(W.Id))return 0;
    Finished.Add(W.Id);
    const bool Safe=Outcome==EFogOutcome::Evacuated;
    FFogSlip Receipt;
    Receipt.Trip=Trip;Receipt.Map=Run.R().MapId;
    Receipt.Award=500;
    for(int Site=0;Site<Cases.Num();++Site)
    {
        bool Changed=false;
        for(auto& Entry:Cases[Site].Stock)if(Entry.Holder==W.Id&&!Entry.bSettled)
        {
            if(Safe)
            {
                Entry.bSettled=true;
                Receipt.Award+=Entry.Row.Price;
                Receipt.Kept.Add(Entry.Row);
            }
            else
            {
                Entry.Holder=INDEX_NONE;
                Entry.Row.Tag=NextTag++;
                Changed=true;
            }
        }
        if(Changed)Refresh(Run,Site);
    }
    if(W.Body.IsValid())
    {
        auto& Aid=*W.Body->Buddy;
        Aid.Cargo.Close();
        if(Safe)
        {
            Receipt.Gate=Aid.LeavingAt;
            if(Aid.Cargo.Copy==100)Receipt.Witness=W.Id;
            Aid.ReceiveSlip(Receipt);
        }
        else Aid.Cargo.Bag.Reset();
        Run.ApplyCargo(W);
    }
    return Safe?Receipt.Award:0;
}
