#include "FogReach.h"
#include "FogCabin.h"
#include "FogCamp.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "GameFramework/CharacterMovementComponent.h"

int FFogReach::Nearby(const AFogCabin& Cabin)const
{
    using namespace FogReach;
    const auto* V=Cabin.PC->Voyage();
    const int Lot=Here(Cabin);
    const auto Owner=Member(*Cabin.PC);
    if(!V||!bValid||Lot<0||!Owner.IsValid()||Owner!=Book.Owners[Lot])return INDEX_NONE;
    const auto& C=V->Ledger.Camp;
    if(!C.Pitched())return Clearing;
    if(!C.Home(Owner,Lot)||!Site.Active())return INDEX_NONE;
    const FVector D=Local(Cabin)-Center(Lot);
    // The lock is reached from the aisle, never through the rear or side walls.
    if(D.Z< -5.||D.Z>18.)return INDEX_NONE;
    if(D.X>=-54.&&D.X<68.&&FMath::Abs(D.Y)<133.&&(C.Has(FogCamp::Rack)||D.Y<54.))return Chest;
    if(FMath::Abs(D.X)<116.&&FMath::Abs(D.Y)>282.&&FMath::Abs(D.Y)<401.)
    {
        if(D.Y>0&&C.Has(FogCamp::Tools))return Bench;
        if(D.Y<0&&C.Has(FogCamp::Mast))return Beacon;
    }
    return INDEX_NONE;
}

void FFogReach::OpenCamp(AFogCabin& Cabin,int Tab)
{
    Page=Tab;Column=Row=0;
    Manifest.Reset();
    if(Page==Transit)Manifest=FFogTransfer::Manifest(Cabin.PC->Voyage()->Ledger);
    Rev=Tab>=0?Cabin.PC->Voyage()->Ledger.Revision:INDEX_NONE;
    Cabin.Hint.Reset();
    FogReach::Menu(*Cabin.PC,Tab>=0);
}

bool FFogReach::RunOrder(AFogCabin& Cabin,FogCamp::Order Action)
{
    using namespace FogCamp;
    using namespace FogReach;
    auto& PC=*Cabin.PC;
    auto* V=PC.Voyage();
    const int Lot=Here(Cabin);
    const auto Owner=Member(PC);
    const int Required=Action==Order::Pitch?Clearing:Action<=Order::Relay?Upgrades:
        Action<=Order::Shells?Bench:Action<=Order::Service?Beacon:Action>=Order::Fly?Transit:Chest;
    if(!Active()||!Cabin.Inside()||!V||!V->CanEditWatch()||V->Suspended()||
       V->Ledger.Revision!=Rev||Page!=Required||!PC.Runner()->GetCharacterMovement()->IsMovingOnGround()||
       !(bValid=Book.Read(Area(*V)))||Nearby(Cabin)!=Place())
    {
        OpenCamp(Cabin,INDEX_NONE);
        Cabin.Tell(TEXT("地契或物品状态已改变，请重新靠近查看"));
        return false;
    }
    auto Draft=V->Ledger;
    FString Reason;
    if(!Prepare(Draft,Owner,Lot,Action,Row,FDateTime::UtcNow().ToUnixTimestamp(),Reason))
    {Cabin.Tell(Reason);return false;}
    const bool Rebuild=Action<=Order::Relay;
    FFogCampScene Pending;
    const FVector Base=CenterWorld(Cabin,Lot);
    if(Rebuild&&!Pending.Build(Cabin,Base-Cabin.GetActorLocation(),Draft.Camp.Built))
    {Cabin.Tell(TEXT("营地设施未能载入，材料已保留"));return false;}
    if(!V->Commit(MoveTemp(Draft)))
    {
        Pending.Clear();Cabin.Tell(V->Report);return false;
    }
    if(Rebuild)
    {
        Pending.Step(Site.Open*.5f,Place()==Chest,V->Ledger.Camp.Power>0);
        Site.Clear();Site=MoveTemp(Pending);
    }
    Rev=V->Ledger.Revision;
    PC.Runner()->Cue(TEXT("seal"),.28f);
    if(Action==Order::Pitch)
    {
        OpenCamp(Cabin,INDEX_NONE);
        Move(PC,Base-FVector(480,0,0),0);
        Cabin.Tell(TEXT("帐篷已搭好，走进帐篷靠近主箱按 F"));
    }
    else if(Action==Order::Store||Action==Order::Take)
    {
        Row=FMath::Max(0,FMath::Min(Row,(Column?V->Ledger.Camp.Cargo.Num():V->Ledger.Shelves.Num())-1));
        Cabin.Tell(Action==Order::Store?TEXT("已存入带锁主箱"):TEXT("已放回储物柜"));
    }
    else if(Action>=Order::Fly)
    {
        OpenCamp(Cabin,Action==Order::Fly?Transit:Chest);
        Cabin.Tell(Action==Order::Fly?TEXT("已启运，离开后可在主箱继续签收"):Action==Order::Sign?
            TEXT("已签收，本批物资已存入主箱"):Action==Order::Settle?TEXT("已在自己的地块安家，舰上旧物资保留"):
            V->Ledger.Waiting()?TEXT("已退回，部分物资在舰上待入库"):TEXT("货物已退回舰上储物柜"));
    }
    else Cabin.Tell(FString(Offer(Action).Title)+TEXT("完成"));
    return true;
}

bool FFogReach::CampKey(AFogCabin& Cabin,FKey K)
{
    using namespace FogCamp;
    auto& PC=*Cabin.PC;
    if(K==EKeys::G||K==EKeys::F6){Leave(Cabin);return true;}
    if(K==EKeys::LeftMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&H->Scale>0&&PC.PointerDownAt.X>=0)
        {
            const auto Pt=PC.PointerDownAt;
            if(!SelectCampRow(Cabin,(Pt.X-H->Left)/H->Scale-(H->Width-1366)*.5f,
                (Pt.Y-H->Top)/H->Scale-(H->Height-768)*.5f))
                H->DispatchClick(Pt.X,Pt.Y);
        }
        return true;
    }
    if(K==EKeys::Escape||K==EKeys::RightMouseButton||K==EKeys::F)
    {OpenCamp(Cabin,Page==Upgrades||Page==Transit?Chest:INDEX_NONE);return true;}
    if(K==EKeys::U&&(Page==Chest||Page==Upgrades))
    {OpenCamp(Cabin,Page==Chest?Upgrades:Chest);return true;}
    const auto& D=PC.Voyage()->Ledger;
    if(K==EKeys::P&&(Page==Chest||Page==Transit))
    {OpenCamp(Cabin,Page==Chest?Transit:Chest);return true;}
    if(Page==Transit)
    {
        if(D.Revision!=Rev){OpenCamp(Cabin,Chest);Cabin.Tell(TEXT("物资已变化，请重新查看清单"));return true;}
        const auto& Pass=D.Transfer;
        const int N=Pass.Flying()?Pass.Freight.Num():Manifest.Num();
        const int Limit=FMath::Max(0,N-Rows);
        if(K==EKeys::Down||K==EKeys::MouseScrollDown||K==EKeys::PageDown)
            Row=FMath::Min(Limit,Row+(K==EKeys::PageDown?Rows:1));
        if(K==EKeys::Up||K==EKeys::MouseScrollUp||K==EKeys::PageUp)
            Row=FMath::Max(0,Row-(K==EKeys::PageUp?Rows:1));
        if(K==EKeys::R&&Pass.Flying())RunOrder(Cabin,Order::Recall);
        if(K==EKeys::Enter&&Pass.Issued())RunOrder(Cabin,D.Duty.Way==FogDuty::Buried?
            Order::Settle:Pass.Flying()?Order::Sign:Order::Fly);
        return true;
    }
    if(Page==Chest&&(K==EKeys::Left||K==EKeys::Right||K==EKeys::Tab))
    {
        Column=K==EKeys::Tab?1-Column:int(K==EKeys::Right);
        Row=0;return true;
    }
    int Count=Page==Chest?(Column?D.Camp.Cargo.Num():D.Shelves.Num()):Page==Clearing?1:Page==Upgrades?4:2;
    const int Last=FMath::Max(0,Count-1);
    if(K==EKeys::Up||K==EKeys::MouseScrollUp)Row=FMath::Max(0,Row-1);
    else if(K==EKeys::Down||K==EKeys::MouseScrollDown)Row=FMath::Min(Last,Row+1);
    else if(K==EKeys::PageDown)Row=FMath::Min(Last,Row+6);
    else if(K==EKeys::PageUp)Row=FMath::Max(0,Row-6);
    else if(K==EKeys::Enter)
    {
        const Order First=Page==Upgrades?Order::Secure:Page==Bench?Order::Gauze:Page==Beacon?Order::Redeem:Order::Pitch;
        if(Count>0&&Row>=0&&Row<Count)
            RunOrder(Cabin,Page==Chest?(Column?Order::Take:Order::Store):Order(int(First)+Row));
    }
    return true;
}
