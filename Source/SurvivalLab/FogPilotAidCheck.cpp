#include "RidgeController.h"
#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::PilotAidBench()
{
    using namespace FogStore;
    using B=FFogBodyState;
    auto* Run=Fog();
    if(!Run||!Run->bReady||Elapsed<.055f)return;
    auto& S=Run->R();
    auto Need=[&](bool OK,const FString& Text)
    {
        Require(OK,Text);
        if(!OK){UE_LOG(LogTemp,Error,TEXT("PILOT_AID_FAIL stage=%d t=%.3f"),Stage,Elapsed);EndBench();}
        return OK;
    };
    if(!S.bPractice||!S.Runners.IsValidIndex(1)){Need(false,TEXT("isolated field crew"));return;}
    auto& Peer=S.Runners[1];
    auto* Ch=Peer.Body.Get();
    auto* AI=Peer.Pilot.Get();
    if(!Ch||!AI||!Ch->Pack()||!Peer.IsActive()){Need(false,TEXT("live opposing pawn"));return;}
    auto& C=Peer.Condition;
    auto& P=C.Sim.S;
    const float Guard=1.48f-.18f*AI->SkillRank;
    const bool Busy=Peer.Activity==EFogActivity::Mend;
    auto ResetPatient=[&](int HP)
    {
        Run->Abort(Peer);
        AI->StopRace();
        Peer.NextPlan=Peer.ToolReady=Peer.RushReady=1.e5f;
        Peer.Target=INDEX_NONE;Peer.LastHit=-10;
        C.Bind(*C.Sim.Rules,451,S.Limit,false,0.);
        P.HP=Peer.Link=HP;
        Peer.Saves=0;
        Peer.Worn.Pouches.Reset();Peer.Worn.PocketCells.Reset();
        Peer.Cargo.Reset();Peer.Spares.Reset();Peer.Layout.Reset();
        Peer.Worn.Rank[Rig]=2;
        Run->ApplyCargo(Peer);
    };
    auto Place=[&](FVector Spot)
    {
        auto* Move=Ch->GetCharacterMovement();
        Move->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(Spot+FVector(0,0,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        AI->SetControlRotation(FRotator::ZeroRotator);
        Move->SetMovementMode(MOVE_Walking);Move->bForceNextFloorCheck=true;
    };
    switch(Stage)
    {
    case 0:
        if(Elapsed<.83f)return;
        // Hold only steering and competing encounters in this fixture. The
        // live round owns the pilot's decisions, wound clock and inventory.
        for(auto& Other:S.Runners)if(Other.Id)
        {
            if(auto* Driver=Other.Pilot.Get()){Driver->StopRace();Driver->SetActorTickEnabled(false);}
            Other.NextPlan=1.e5f;
        }
        ResetPatient(29);
        if(!Need(Peer.AvailableCare(Patch)>0&&!P.Bleeding()&&Peer.Charge>0,TEXT("field issue contains a real patch and loaded rifle")))return;
        Subtest=Peer.Decision;KitOrigin.X=Peer.AvailableCare(Patch);Peer.NextPlan=0;
        Advance();return;
    case 1:
        if(Elapsed<.5f)return;
        Require(!Busy&&!P.Job.Active()&&Peer.Decision>Subtest&&Peer.AvailableCare(Patch)==KitOrigin.X,
            TEXT("low health without an eligible wound does not trap the pilot or spend a kit"));
        ResetPatient(89);
        C.Sim.Wound(B::ShinR,false);C.Sim.Wound(B::ArmL,true);C.Project();
        if(!Need(Peer.Worn.PutPocket(CareSeal)&&Peer.Worn.PutPocket(CareGauze)&&C.Injuries[B::ArmL].Major,
            TEXT("dedicated dressings fit real webbing alongside bag stock")))return;
        Peer.LastHit=S.Elapsed;KitOrigin.Y=Peer.WornMass();Advance();return;
    case 2:
        if(!Busy&&Elapsed<Guard+.27f)return;
        Require(Busy&&S.Elapsed-Peer.LastHit>Guard&&S.Elapsed-Peer.LastHit<Guard+.21f&&Peer.Link>70&&
            Peer.DressingSite==B::ArmL&&Peer.DressingItem==CareSeal&&Peer.bFromPocket&&P.Job.Active()&&
            Peer.AvailableCare(CareSeal)==1&&Peer.WornMass()==KitOrigin.Y,
            FString::Printf(TEXT("major bleed before the low-health threshold after %.2fs, no advance consumption"),S.Elapsed-Peer.LastHit));
        if(Busy)
        {
            const auto Before=Peer.Charge;
            Run->Pulse(1);
            Require(Peer.Charge==Before&&P.Job.Active(),TEXT("the treating rival cannot fire during the procedure"));
            Run->Tag(1,0,EFogZone::Limb,0,1,INDEX_NONE,B::ShinL);
            Require(Peer.Activity==EFogActivity::None&&!P.Job.Active()&&Peer.AvailableCare(CareSeal)==1&&
                !Peer.Saves&&C.Injuries[B::ArmL].Major,TEXT("a real hit stops treatment, with no charge and no early healing"));
        }
        // Start with a single major wound and a competing minor one.
        ResetPatient(89);
        C.Sim.Wound(B::ShinR,false);C.Sim.Wound(B::ArmL,true);C.Project();
        if(!Need(Peer.Worn.PutPocket(CareGauze)&&Peer.Worn.PutPocket(CareSeal),TEXT("opposite pocket order")))return;
        Peer.LastHit=S.Elapsed;KitOrigin.Y=Peer.WornMass();Advance();return;
    case 3:
        if(Busy&&S.Elapsed-Peer.LastHit<=Guard){Need(false,TEXT("hit cooldown cannot be bypassed"));return;}
        if(!Peer.Saves&&Elapsed<Guard+Product(CareSeal).Time+1.)return;
        Require(Peer.Saves==1&&!Busy&&Peer.AvailableCare(CareSeal)==0&&Peer.AvailableCare(Patch)==KitOrigin.X&&
            Peer.AvailableCare(CareGauze)==1&&C.Injuries[B::ShinR].Small&&!C.Injuries[B::ArmL].Major&&
            FMath::Abs(KitOrigin.Y-Peer.WornMass()-Mass(CareSeal))<.002,
            TEXT("pilot closes only the major wound and removes one exact pocket item"));
        P.HP=Peer.Link=30;Advance();return;
    case 4:
        if(P.Bleeding()&&Elapsed<Product(CareGauze).Time+1.1f)return;
        Require(!P.Bleeding()&&Peer.Saves==2&&Peer.AvailableCare(Patch)==KitOrigin.X&&
            !Peer.AvailableCare(CareGauze),TEXT("the injured pilot now closes the small wound with gauze"));
        ResetPatient(82);
        P.Parts[B::ArmR].Fracture=1;C.Project();
        Peer.Spares.Add(CareBrace);Run->ApplyCargo(Peer);
        Peer.LastHit=S.Elapsed;Advance();return;
    case 5:
        if(Busy&&S.Elapsed-Peer.LastHit<=Guard+2.f){Need(false,TEXT("splint waits for the longer quiet window"));return;}
        if(!Peer.Saves&&Elapsed<Guard+Product(CareBrace).Time+3.)return;
        Require(Peer.Saves==1&&!P.Parts[B::ArmR].Fracture&&!Peer.AvailableCare(CareBrace)&&Peer.AvailableCare(Patch)==KitOrigin.X,
            TEXT("a fracture uses an actual brace, not a spare dressing"));
        ResetPatient(50);
        if(!Need(Ch->Pack()->Change(ERidgeItem::Patch,-Peer.AvailableCare(Patch)),TEXT("remove the issued kit for the shortage fixture")))return;
        Peer.Cargo={0,2};Run->ApplyCargo(Peer);Advance();return;
    case 6:
        if(Elapsed<.59f)return;
        Require(!Peer.bRecycled&&!Peer.AvailableCare(Patch)&&Peer.Count(0)==1&&Peer.Count(2)==1,
            TEXT("a runner cannot dismantle material to treat an absent wound"));
        C.Sim.Wound(B::ShinR,true);C.Project();
        Advance();return;
    case 7:
        if(!Peer.Saves&&Elapsed<Product(Patch).Time+1.f)return;
        Require(!P.Bleeding()&&Peer.bRecycled&&Peer.Saves==1&&Peer.Cargo.IsEmpty()&&!Peer.AvailableCare(Patch),
            TEXT("one available pair makes one kit, reserved and used exactly once"));
        ResetPatient(83);
        if(!Need(S.Cache(3)&&!S.Cache(3)->bSearched&&S.Cache(3)->StockCount(CareSeal)==1,
            TEXT("local treatment stop has a single unopened dressing")))return;
        C.Sim.Wound(B::ArmR,true);C.Project();
        Place(Run->Spot(3)-FVector(128,0,0));Advance();return;
    case 8:
        if(Elapsed<.52f)return;
        if(!Need(Run->Near(Peer)==3&&Ch->GetCharacterMovement()->IsMovingOnGround()&&!Peer.AvailableCare(CareSeal),
            TEXT("unassisted bleeding pilot at a real unopened treatment case")))return;
        S.Cache(3)->ClaimedBy=0;Run->Use(1);
        Require(Peer.Activity==EFogActivity::None&&!Peer.AvailableCare(CareSeal)&&S.Cache(3)->StockCount(CareSeal)==1,
            TEXT("a player's active claim prevents the pilot taking a dressing"));
        S.Cache(3)->ClaimedBy=-1;Run->Use(1);
        if(!Need(Peer.Activity==EFogActivity::Search&&!Peer.AvailableCare(CareSeal)&&S.Cache(3)->StockCount(CareSeal)==1,
            TEXT("the pilot cannot use the dressing while still searching")))return;
        KitOrigin.Z=Peer.ActivityTime;Advance();return;
    case 9:
        if(Peer.Activity==EFogActivity::Search&&Elapsed<KitOrigin.Z+1.)return;
        Require(Peer.Visited.Contains(3)&&S.Cache(3)->bSearched&&!S.Cache(3)->StockCount(CareSeal)&&
            Peer.AvailableCare(CareSeal)==1&&Busy&&Peer.DressingItem==CareSeal,TEXT("only after searching can the runner start using the seal"));
        Advance();return;
    case 10:
    {
        if(!Peer.Saves&&Elapsed<Product(CareSeal).Time+1.f)return;
        Require(Peer.Saves==1&&!P.Bleeding()&&!Peer.AvailableCare(CareSeal)&&!S.Cache(3)->StockCount(CareSeal),
            TEXT("no second copy in the medicine cache, bag or rig after the actual job"));
        // Revisit an open cache with every cell occupied. Only a vacancy in
        // the actual bag allows a dressing to leave the shared stock.
        ResetPatient(76);
        C.Sim.Wound(B::ArmL,true);C.Project();
        auto* Stock=S.Cache(3);
        Stock->AddExtra(CareSeal,{});
        const auto* Bag=Ch->Pack();
        for(int I=0;I<32&&Peer.Worn.PutPocket(FogStore::Ammo);++I){}
        const int Spaces=Bag->Capacity-Bag->Occupied();
        for(int I=0;I<Spaces;++I)Peer.Spares.Add(FogStore::Ammo);
        Run->ApplyCargo(Peer);
        const auto Loaded=Peer.Worn.Pouches;
        if(!Need(Spaces>0&&Bag->Occupied()==Bag->Capacity&&Bag->Kg()<=Bag->MaxKg&&
            Peer.NeededAid()==CareSeal&&Run->Near(Peer)==3&&Stock->StockCount(CareSeal)==1,
            TEXT("return to the opened medicine case with both containers full")))return;
        Peer.Visited.Remove(3);Run->GatherAtCase(Peer,3);
        Require(Stock->StockCount(CareSeal)==1&&!Peer.AvailableCare(CareSeal)&&Peer.Worn.Pouches==Loaded&&
            Peer.BagPieces(FogStore::Ammo)==Spaces,TEXT("a full load leaves the real seal in its original case"));
        if(!Need(Peer.ChangeBagPiece(FogStore::Ammo,-1),TEXT("one packet leaves one free bag cell")))return;
        Run->ApplyCargo(Peer);
        Peer.Visited.Remove(3);Run->GatherAtCase(Peer,3);Run->GatherAtCase(Peer,3);
        Require(Peer.Worn.Pouches==Loaded&&Peer.BagPieces(CareSeal)==1&&!Stock->StockCount(CareSeal)&&
            Peer.BagPieces(FogStore::Ammo)==Spaces-1&&Bag->Occupied()==Bag->Capacity&&
            Peer.Layout.ContainsByPredicate([](const auto& T){return T.Kind==CareSeal;}),
            TEXT("only one bag tile changes after two requests with the rig still full"));
        ResetPatient(81);
        if(!Need(Peer.ChangeBagPiece(Patch,1),TEXT("reserve one physical patch for evacuation")))return;
        Peer.Cargo={0};Run->ApplyCargo(Peer);
        Place(Run->Spot(Fog::East)-FVector(25,0,0));Advance();return;
    }
    case 11:
        if(Elapsed<.55f)return;
        if(!Need(Peer.Exit==Fog::East&&Peer.Waiting>0,TEXT("active east departure counter")))return;
        KitOrigin.X=Peer.Waiting;C.Sim.Wound(B::ShinL,true);C.Project();Advance();return;
    case 12:
        if(Elapsed<.38f)return;
        Require(Busy&&Peer.DressingItem==Patch&&Peer.Exit==Fog::East&&Peer.Waiting>KitOrigin.X+.27f,
            TEXT("bag treatment leaves the ongoing evacuation countdown running"));
        KitOrigin.X=Peer.Waiting;Advance();return;
    case 13:
        if(!Peer.Saves&&Elapsed<Product(Patch).Time+.65f)return;
        Require(Peer.Exit==Fog::East&&Peer.Waiting>KitOrigin.X+.55f&&Peer.Saves==1&&!P.Bleeding()&&!Peer.AvailableCare(Patch),
            TEXT("bag treatment completes once without resetting the departure or consuming phantom stock"));
        EndBench();return;
    }
}
#endif
