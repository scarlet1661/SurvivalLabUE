#include "RidgeController.h"
#include "Components/BoxComponent.h"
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
        ResetPatient(100);
        Peer.Worn.Rank[Vest]=2;
        Peer.Worn.Details[Vest]={};
        Peer.Worn.Details[Primary].Sight=0;
        Peer.Worn.PocketLayers.Reset();
        Peer.Worn.Rank[SideSlot]=1;
        Peer.Worn.Details[SideSlot].Seated=Supply(0,2);
        Ch->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
        Ch->RefreshFieldProp();
        Place(Run->Spot(3)-FVector(128,0,0));
        Advance();return;
    case 14:
    {
        if(Elapsed<.27f)return;
        auto* Stock=S.Cache(3);
        Stock->Extras.Reset();Stock->ExtraDetails.Reset();
        Stock->AddExtra(PlateKind(2),{});Stock->AddExtra(LensKind(1),{});
        const auto& VestNow=Peer.Worn.Details[Vest];
        const auto& Barrel=Peer.Worn.Details[Primary];
        const auto User=S.Runners[0].Worn.Details[Primary];
        Peer.Visited.Remove(3);
        Stock->ClaimedBy=0;
        Run->GatherAtCase(Peer,3);
        if(!Need(!VestNow.Front.Rank&&!Barrel.Sight&&Stock->Extras.Num()==2,
            TEXT("claimed case denies both pilot upgrades")))return;
        Stock->ClaimedBy=INDEX_NONE;
        Run->GatherAtCase(Peer,3);
        if(!Need(VestNow.Front.Rank==2&&!Barrel.Sight&&Stock->Extras.Num()==1,
            TEXT("pilot fits one real plate from the near open case")))return;
        Peer.Visited.Remove(3);Peer.LastHit=S.Elapsed;
        Run->GatherAtCase(Peer,3);
        if(!Need(Stock->Extras.Num()==1&&!Barrel.Sight,TEXT("no fitting under recent fire")))return;
        Peer.Visited.Remove(3);Peer.LastHit=-10;
        Run->GatherAtCase(Peer,3);Run->GatherAtCase(Peer,3);
        if(!Need(Stock->Extras.IsEmpty()&&Barrel.Sight==1&&User==S.Runners[0].Worn.Details[Primary],
            TEXT("one lens goes to the opponent only and cannot be taken twice")))return;
        Peer.Worn.Pouches={Supply(0,6,true)};
        Peer.bMagazine=true;Peer.Charge=0;Peer.ActiveCapacity=RifleSize;Peer.LoadedType=0;Peer.LoadedLayers=0;
        Run->ApplyCargo(Peer);
        Advance();return;
    }
    case 15:
        if(!Peer.Pressing.Done&&Elapsed<4.8f)return;
        if(!Need(Peer.Activity==EFogActivity::PackRounds&&Peer.Pressing.Done==1&&Peer.Bullets()==5,
            TEXT("a calm opponent packs one real round when only loose stock remains")))return;
        Run->Tag(1,0,EFogZone::Limb,0,1,INDEX_NONE,B::ShinL);
        if(!Need(Peer.Activity==EFogActivity::None&&Peer.Bullets()+Peer.Charge==6,
            TEXT("a hit interrupts the pilot without discarding or duplicating rounds")))return;
        ResetPatient(100);
        Peer.Worn.PocketLayers.Reset();Peer.Charge=6;
        Peer.LoadedType=0;Peer.LoadedLayers=0;Peer.bMagazine=true;
        Peer.Visited.Remove(3);Peer.Target=3;Peer.LastHit=S.Elapsed-.55f;
        S.Cache(3)->bSearched=false;S.Cache(3)->Opening=0;
        S.Cache(3)->ClaimedBy=INDEX_NONE;
        AI->SetActorTickEnabled(true);AI->Watch();
        AI->SightRadius=0;
        ProbeOrigin=S.Cache(3)->Position;
        Advance();return;
    case 16:
        if(!Ch->bHauling&&Elapsed<1.f)return;
        if(!Need(Ch->bHauling&&Run->Hauling(1)&&!Run->Hauling()&&S.Cache(3)->ClaimedBy==1,
            TEXT("the exposed stop triggers the pilot's own grip and exclusive claim")))return;
        Advance();return;
    case 17:
        if(FVector::Dist2D(ProbeOrigin,S.Cache(3)->Position)<12.f&&Elapsed<.75f)return;
        UE_LOG(LogTemp,Display,TEXT("PILOT_HANDS pull=%.2f t=%.3f"),FVector::Dist2D(ProbeOrigin,S.Cache(3)->Position),Elapsed);
        if(!Need(Ch->bHauling&&FVector::Dist2D(ProbeOrigin,S.Cache(3)->Position)>=12.f&&
            !Run->Pulse(1)&&Peer.Charge==6,TEXT("physical case moves with a backstep and occupies both hands")))return;
        Peer.LastHit=S.Elapsed;Peer.Target=INDEX_NONE;
        Advance();return;
    case 18:
    {
        if(Elapsed<.16f)return;
        if(!Need(!Ch->bHauling&&!Run->Hauling(1)&&S.Cache(3)->ClaimedBy<0&&AI->PullCase<0,
            TEXT("a new hit releases the moved case without retaining the claim")))return;
        ResetPatient(100);
        auto* Slab=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
        Slab->SetBoxExtent(FVector(610,400,20));Slab->SetWorldLocation(FVector(-980,0,1880));
        Slab->SetCollisionProfileName(TEXT("BlockAll"));Slab->SetCanEverAffectNavigation(false);Slab->RegisterComponent();
        // Isolate perception from an unrelated courier reassignment at 44.5s.
        S.Line.NextBid=S.Limit;
        Place({-1100,0,1900});
        auto* User=Runner();
        User->GetCharacterMovement()->StopMovementImmediately();
        User->SetActorLocation(FVector(-908,0,1994),false,nullptr,ETeleportType::TeleportPhysics);
        Peer.Charge=0;Peer.bMagazine=true;
        Peer.NextSignal=S.Elapsed;AI->SightRadius=450;AI->Watch();
        KitPeak=0;
        Advance();return;
    }
    case 19:
    {
        auto& BeltWell=Peer.Worn.Details[SideSlot];
        KitPeak=FMath::Max(KitPeak,Ch->Pose.Single);
        const int RoundsLeft=Rounds(BeltWell.Seated);
        if(RoundsLeft>=2&&Elapsed<3.6f)return;
        UE_LOG(LogTemp,Display,TEXT("PILOT_HANDS side=%d draw=%.2f single=%.2f seen=%d t=%.3f charges=%d/%d"),
            Ch->bSideOut,Ch->Pose.SideDraw,KitPeak,AI->HasContact(),Elapsed,Peer.Charge,RoundsLeft);
        UE_LOG(LogTemp,Display,TEXT("PILOT_HANDS pos=%s target=%s aim=%s watch=%d busy=%d fire=%d"),*Ch->FootPoint().ToString(),
            *Runner()->FootPoint().ToString(),*AI->GetControlRotation().ToString(),AI->bWatching,AI->bHandsBusy,AI->GetActionCount(TEXT("Signal")));
        if(!Need(Ch->bSideOut&&Ch->bSingleAim&&KitPeak>.4f&&!Peer.Charge&&RoundsLeft==1&&
            Elapsed>AI->ReactionSeconds&&S.Runners[0].Worn.Details[SideSlot].Seated!=BeltWell.Seated,
            TEXT("reacts in sight, raises one handed and spends only a finite backup round")))return;
        if(!Need(Peer.Worn.PutPocket(Supply(2,4)),TEXT("reserve short magazine in a physical slot")))return;
        Advance();return;
    }
    case 20:
        if(Ch->Pose.PistolReload<.17f&&Elapsed<3.f)return;
        if(!Need(Ch->Pose.PistolReload>=.17f&&!Peer.Charge&&Rounds(Peer.Worn.Details[SideSlot].Seated)==0&&
            Peer.Worn.Pouches.Num()==1&&Peer.Worn.Pouches[0]==Supply(2,4),
            TEXT("pilot requests a real pistol reload without early seating")))return;
        Peer.Worn.Pouches[0]=Supply(1,3);
        Advance();return;
    case 21:
        if(Elapsed<.91f)return;
        if(!Need(!Rounds(Peer.Worn.Details[SideSlot].Seated)&&Peer.Worn.Pouches[0]==Supply(1,3),
            TEXT("moving the reserved magazine invalidates the old exchange")))return;
        Advance();return;
    case 22:
        if(!Rounds(Peer.Worn.Details[SideSlot].Seated)&&Elapsed<2.f)return;
        if(!Need(Peer.Worn.Details[SideSlot].Seated==Supply(1,3)&&Peer.Worn.Pouches.Num()==1&&
            Peer.Worn.Pouches[0]==Supply(0,0),TEXT("retry seats the replacement once and preserves the empty shell")))return;
        Runner()->SetActorLocation(FVector(-1430,0,1994),false,nullptr,ETeleportType::TeleportPhysics);
        AI->SetControlRotation(FRotator::ZeroRotator);Advance();return;
    case 23:
        if(Elapsed<.95f)return;
        if(!Need(!Ch->UsingSidearm()&&!Ch->bSingleAim&&Peer.Worn.Details[SideSlot].Seated==Supply(1,3),
            TEXT("loss of vision ends single aim and holsters the backup")))return;
        // Clear the prior gunshot's ongoing bleed before the independent
        // blade test. Track the discrete hit event as well as body health.
        S.Runners[0].Condition.Bind(*C.Sim.Rules,777,S.Limit,false,0.);
        S.Runners[0].Link=100;
        KitOrigin.X=S.Runners[0].LastHit;
        Peer.Worn.Details[SideSlot].Seated=Supply(1,0);
        Peer.Worn.Details[SideSlot].SeatedLayers=0;
        Runner()->SetActorLocation(FVector(-1009,0,1994),false,nullptr,ETeleportType::TeleportPhysics);
        AI->StopRace();AI->SetControlRotation(FRotator::ZeroRotator);AI->SightRadius=300;AI->Watch();KitMin=S.Runners[0].Link;
        Advance();return;
    case 24:
    {
        if(Ch->Pose.BladeSwing<0.f&&Elapsed<3.f)return;
        if(!Need(Ch->bKnifeOut&&Ch->Pose.BladeSwing>=0.f&&Ch->Pose.BladeSwing<.42f&&!Ch->bSideOut,
            TEXT("at contact distance an empty opponent draws and starts a real knife swing")))return;
        auto* Wall=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
        Wall->SetBoxExtent(FVector(2,56,111));Wall->SetWorldLocation(FVector(-1055,0,2011));
        Wall->SetCollisionProfileName(TEXT("BlockAll"));Wall->SetCanEverAffectNavigation(false);
        Wall->ComponentTags.Add(TEXT("BladeScreen"));Wall->RegisterComponent();
        Advance();return;
    }
    case 25:
        if(Elapsed<.91f)return;
        UE_LOG(LogTemp,Display,TEXT("PILOT_HANDS screen seen=%d knife=%d swing=%.2f hp=%.2f/%.2f last=%.3f/%.3f"),
            AI->HasContact(),Ch->bKnifeOut,Ch->Pose.BladeSwing,KitMin,S.Runners[0].Link,KitOrigin.X,S.Runners[0].LastHit);
        if(!Need(!AI->HasContact()&&KitMin==S.Runners[0].Link&&S.Runners[0].LastHit==KitOrigin.X&&!Ch->bKnifeOut,
            TEXT("intervening cover stops blade contact and ends the attempt")))return;
        for(auto* Wall:Run->GetComponentsByTag(UBoxComponent::StaticClass(),TEXT("BladeScreen")))Wall->DestroyComponent();
        AI->SetControlRotation(FRotator::ZeroRotator);
        Advance();return;
    case 26:
        if(KitMin==S.Runners[0].Link&&Elapsed<3.5f)return;
        Require(KitMin>S.Runners[0].Link&&S.Runners[0].LastFamily==Fog::KnifeHit&&
            S.Runners[0].LastHit>KitOrigin.X&&Peer.Charge==0&&Ch->bKnifeOut&&Ch->Pose.BladeSwing>=.42f,
            TEXT("unobstructed knife contact reaches the target only at the contact frame"));
        EndBench();return;
    }
}
#endif
