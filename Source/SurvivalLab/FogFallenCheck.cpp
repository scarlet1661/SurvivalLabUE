#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogPointerCheck.h"
#include "Algo/Count.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::FallenBench()
{
    using namespace FogStore;
    using namespace FogProbe;
    auto* Run=Fog();
    auto* Ch=Runner();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!Run||!Run->bReady||!Ch||!H)return;
    auto& S=Run->R();
    auto& W=Run->Player();
    auto Check=[&](bool Good,const FString& Name)
    {
        Require(Good,Name);
        if(!Good){UE_LOG(LogTemp,Error,TEXT("FALL_FAIL stage=%d page=%d"),Stage,int(Page));EndBench();}
        return Good;
    };
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto Move=[](ARidgeCharacter* Actor,FVector Feet)
    {
        Actor->GetCharacterMovement()->StopMovementImmediately();
        Actor->SetActorLocation(Feet+FVector(0,0,95),false,nullptr,ETeleportType::TeleportPhysics);
        Actor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    };
    auto Make=[&](FVector At,FVector Size,float Slope=0.f)
    {
        auto* Pad=NewObject<UStaticMeshComponent>(Run);
        Pad->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Pad->SetWorldLocationAndRotation(At,FRotator(Slope,0,0));
        Pad->SetWorldScale3D(Size/100.);
        Pad->SetCollisionProfileName(TEXT("BlockAll"));
        Pad->SetCanEverAffectNavigation(false);
        Pad->RegisterComponent();
    };
    if(Stage==0)
    {
        if(Elapsed<.72f)return;
        if(!Check(S.bPractice&&S.Runners.Num()>=4&&Page==EFogPage::Field,
            TEXT("three real rivals in the isolated practice world")))return;
        KitOrigin=Ch->FootPoint()+FVector(245,0,0);
        ProbeOrigin=FVector(0,0,1900);
        Make(ProbeOrigin-FVector(0,0,21),{1350,1150,42});
        Make(ProbeOrigin+FVector(0,265,76),{530,380,42},-15.f);
        Make(ProbeOrigin+FVector(-119,-265,19),{270,380,38});
        SetControlRotation(FRotator(-18,0,0));
        for(int Id=1;Id<=3;++Id)
        {
            auto& R=S.Runners[Id];
            if(!Check(R.IsActive()&&R.Body.IsValid(),TEXT("rival starts in a live pose")))return;
            if(auto* Pilot=R.Pilot.Get())Pilot->StopRace();
            R.NextPlan=1.e5f;
            if(Id==1&&S.MapId==1)
            {
                R.Worn.Rank[Helmet]=2;R.Worn.Rank[Mask]=2;R.Worn.Rank[Vest]=2;
                Run->ApplyCargo(R);
            }
            R.Body->SetActorRotation(FRotator(0,Id==1?133.f:167.f,0));
            Move(R.Body.Get(),Id==1?KitOrigin:ProbeOrigin+(Id==2?FVector(0,265,116):FVector(-10,-265,43)));
        }
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.34f)return;
        TakeFrame(TEXT("fallen-01-before"));
        Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.12f)return;
        Subtest=S.NextSerial;
        for(int Id=1;Id<=3;++Id)
        {
            auto& R=S.Runners[Id];
            const int Before=R.Bullets()+(R.bMagazine?R.Charge:0);
            R.Link=1;
            if(Id>1)R.Body->GetCharacterMovement()->Velocity=FVector(72,0,0);
            Run->Tag(Id,0,EFogZone::Limb);
            const auto* C=S.Cache(Subtest+Id-1);
            auto* P=Run->Node(Subtest+Id-1);
            if(!Check(!R.IsActive()&&C&&P&&C->FallenId==Id&&!C->bSearched&&P->Falling&&
               !P->Frame->GetStaticMesh()&&P->Falling->IsSimulatingPhysics(TEXT("Pelvis"))&&
               P->Falling->GetPhysicsAsset()->SkeletalBodySetups.Num()==16&&
               P->Falling->GetPhysicsAsset()->ConstraintSetup.Num()==15,
               TEXT("one physical skeleton at the site, no substitute box")))return;
            int Sum=0;
            for(int K:C->Extras)if(IsMag(K)||IsBox(K))Sum+=Rounds(K);
            for(int K:C->Rating.Pouches)Sum+=Rounds(K);
            if(!Check(R.Worn.Empty()&&Sum==Before&&C->Rank(Pack)>0&&P->WornLayers[Pack]&&P->FallenProp,
                TEXT("the physical contents transfer once and still dress the body")))return;
            if(Id==1)KitPeak=(P->Falling->GetSocketLocation(TEXT("Head"))-KitOrigin).Z;
        }
        Advance();return;
    }
    auto* P=Run->Node(Subtest);
    auto* C=S.Cache(Subtest);
    if(!C||!P){Check(false,TEXT("stable body identity"));return;}
    if(Stage==3)
    {
        if(Elapsed<.38f)return;
        if(!Check(P->Falling&&P->Falling->IsAnyRigidBodyAwake()&&
            (P->Falling->GetSocketLocation(TEXT("Head"))-KitOrigin).Z<KitPeak-8,
            TEXT("actual motion and height change before rest")))return;
        TakeFrame(TEXT("fallen-02-falling"));Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<.48f)return;
        SetControlRotation(FRotator(-28,0,0));TakeFrame(TEXT("fallen-03-contact"));Advance();return;
    }
    if(Stage==5)
    {
        if(Elapsed<5.6f)return;
        for(int Id=1;Id<=3;++Id)
        {
            auto* Site=Run->Node(Subtest+Id-1);
            const auto* Stock=S.Cache(Subtest+Id-1);
            auto* Skeletal=Site->Falling?static_cast<USkinnedMeshComponent*>(Site->Falling.Get()):Site->Rest.Get();
            if(!Check(Skeletal!=nullptr,TEXT("a body remains after pawn destruction")))return;
            const auto Pelvis=Skeletal->GetSocketLocation(TEXT("Pelvis"));
            const auto Head=Skeletal->GetSocketLocation(TEXT("Head"));
            const auto Foot=Skeletal->GetSocketLocation(TEXT("Foot_R"));
            const auto Offset=Pelvis-Stock->Position;
            UE_LOG(LogTemp,Display,TEXT("FALL_REST %d head=%s hip=%s foot=%s floor=%s age=%.2f"),
                Id,*Head.ToString(),*Pelvis.ToString(),*Foot.ToString(),*Stock->Position.ToString(),Site->FallAge);
            if(!Check(Site->Rest&&!Site->Falling&&Offset.Size2D()<2&&Offset.Z>2&&Offset.Z<39&&
                (Head-Pelvis).Size()>41&&(Head-Pelvis).Size()<89&&(Foot-Pelvis).Size()<113&&
                Site->GetActorLocation().Equals(Stock->Position,1)&&Site->WornLayers[Pack]->LeaderPoseComponent.Get()==Site->Rest.Get(),
                TEXT("settled joints, wearable layer and search anchor agree")))return;
        }
        Move(Ch,C->Position-FVector(128,0,0));SetControlRotation(FRotator(-42,0,0));Advance();return;
    }
    if(Stage==6)
    {
        if(Elapsed<.52f)return;
        if(!Check(Run->Near(W)==Subtest&&W.Body->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("walk-up prompt targets final pelvis location")))return;
        KitHand=P->Rest->GetSocketTransform(TEXT("Head"));
        TakeFrame(TEXT("fallen-04-searchable"));Advance();return;
    }
    if(Stage==7)
    {
        if(Elapsed<.16f)return;
        Tap(EKeys::F);Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<.14f)return;
        if(!Check(Page==EFogPage::Transfer&&SearchId==Subtest&&C->ClaimedBy==0&&
            W.Activity==EFogActivity::Search&&H->SearchBoard.Tiles.IsEmpty()&&H->SearchSide==0,
            TEXT("F opens the search grid immediately with no leaked contents")))return;
        FFogCache Snapshot=*C;Snapshot.PendingFinds.Reset();
        const int Total=Snapshot.SearchList(Snapshot.Shelf(Run->MailAt(Subtest))).Num();
        if(!Check(FMath::IsNearlyEqual(W.ActivityTime,.35f*Total*(W.Module==Fog::Coupler?.65f:1.f),.0001f),
            FString::Printf(TEXT("body search counts all %d accessible pieces exactly once in %.4f s"),Total,W.ActivityTime)))return;
        TakeFrame(TEXT("fallen-05-reading"));Tap(EKeys::F);Advance(90);return;
    }
    if(Stage==90)
    {
        if(H->SearchItems.Num()<3&&Elapsed<5.f)return;
        if(!Check(W.Activity==EFogActivity::Search&&H->BodyHits.Num()>=3&&H->SearchBoard.Tiles.IsEmpty()&&
            !C->PendingFinds.IsEmpty(),TEXT("body reveals individual worn items before inspecting the bag")))return;
        TakeFrame(TEXT("fallen-05-worn"));Advance(9);return;
    }
    if(Stage==9)
    {
        if(Elapsed<.86f||W.Activity==EFogActivity::Search)return;
        if(H->SearchSide==0&&Elapsed<6.f&&C->bSearched)return;
        if(!Check(Page==EFogPage::Transfer&&C->bSearched&&C->ClaimedBy<0&&H->SearchSide>0&&
            C->Rank(Pack)==1&&W.Worn.Rank[Pack]==2&&H->SearchItems.Num()>=4&&H->BodyHits.Num()>=4&&H->FallenSurface&&
            !H->SearchBoard.Tiles.ContainsByPredicate([](const FFogTile& T){return IsGear(T.Kind);}),
            TEXT("repeat F does not cancel, collect or equip")))return;
        if(!Check(H->GroundLens&&H->GroundSurface,TEXT("same-world ground capture for the fallen panel")))return;
        int Pins=0;
        for(int I=0;I<H->BodyHits.Num();++I)
        {
            const auto& Hit=H->BodyHits[I];
            if(Hit.Size.X!=26)continue;
            ++Pins;
            for(int J=0;J<I;++J)if(H->BodyHits[J].Size.X==26&&
                !Check((Hit.Pos-H->BodyHits[J].Pos).Size()>26.,TEXT("separate equipment markers")))return;
        }
        if(!Check(Pins>=4&&(S.MapId!=1||Pins==7),TEXT("each worn piece has an independent anatomical hit")))return;
        TakeFrame(TEXT("fallen-06-inventory"));Tap(EKeys::F);Advance(40);return;
    }
    if(Stage==40)
    {
        if(Elapsed<.16)return;
        const int I=H->SearchItems.IndexOfByPredicate([](const FFogTile& T)
            {return T.Cell==INDEX_NONE&&IsGear(T.Kind)&&SlotOf(T.Kind)==Rig;});
        const auto* Hit=H->BodyHits.FindByPredicate([&](const auto& Pick){return Pick.Pick==I&&Pick.Size.X>32;});
        if(!Check(Hit!=nullptr,TEXT("rig card is accessible")))return;
        const auto A=FVector2D(H->Left,H->Top)+(Hit->Pos+Hit->Size*.5)*H->Scale;
        const auto B=FVector2D(H->Left,H->Top)+(H->BoardAt+FVector2D(106,122))*H->Scale;
        if(!Check(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),A,EProbe::Up,A)&&
            ProbePointer(GetWorld(),B,EProbe::Move,A),TEXT("click the rig and move off the search panel")))return;
        Advance();return;
    }
    if(Stage==41)
    {
        if(Elapsed<.17)return;
        if(!Check(C->Rank(Rig)>0&&H->SearchItems.IsValidIndex(SearchPick)&&H->SearchItems[SearchPick].Cell==INDEX_NONE&&
            Choice==Kind(Rig,C->Rank(Rig))&&!H->Dragging(),TEXT("the chosen rig survives pointer leave with no transfer")))return;
        TakeFrame(TEXT("fallen-06-rig"));Advance(10);return;
    }
    if(Stage==10)
    {
        if(Elapsed<.14f)return;
        if(!Check(Page==EFogPage::Transfer&&C->Rank(Pack)==1&&W.Worn.Rank[Pack]==2&&P->WornLayers[Pack],
            TEXT("F after revealing contents cannot collect anything")))return;
        const int K=Kind(Headset,1);
        const int Pick=H->SearchItems.IndexOfByPredicate([&](const FFogTile& T){return T.Kind==K&&T.Cell==INDEX_NONE;});
        const auto* Source=H->BodyHits.FindByPredicate([&](const auto& Hit){return Hit.Pick==Pick;});
        FFogGrid Bag(BagWidth,Ch->Pack()->Capacity);
        if(!Check(Source&&Bag.Restore(W.Layout)&&Bag.Insert(K),TEXT("choose a physical item and legal destination")))return;
        auto Physical=[&](FVector2D At){return FVector2D(H->Left,H->Top)+At*H->Scale;};
        const int D=Bag.Tiles.Last().Cell;
        const auto A=Physical(Source->Pos+Source->Size*.5);
        const auto B=Physical(H->BoardAt+FVector2D(D%5+.44,D/5+.44)*H->CellSide);
        if(!Check(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
            ProbePointer(GetWorld(),B,EProbe::Up,A),TEXT("drag one worn item through the actual offscreen viewport")))return;
        Advance();return;
    }
    if(Stage==11)
    {
        if(Elapsed<.23f)return;
        const int K=Kind(Headset,1);
        if(!Check(Algo::Count(W.Spares,K)==1&&!P->WornLayers[Headset]&&!C->StockCount(K)&&
            !Run->CollectExtra(Subtest,K,false)&&W.Worn.Rank[Headset]==2,
            TEXT("one looted piece vanishes from the real body and cannot be taken twice")))return;
        Tap(EKeys::G);Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<.34f)return;
        if(!Check(Page==EFogPage::Field&&P->Rest->GetSocketTransform(TEXT("Head")).Equals(KitHand,.02),
            TEXT("closing the panel preserves the exact settled pose")))return;
        TakeFrame(TEXT("fallen-07-taken"));Tap(EKeys::F);Advance();return;
    }
    if(Stage==13)
    {
        if(Elapsed<.13f)return;
        if(!Check(Page==EFogPage::Transfer&&W.Activity==EFogActivity::None&&H->SearchSide>0&&
            Algo::Count(W.Spares,Kind(Headset,1))==1&&!C->StockCount(Kind(Headset,1)),
            TEXT("reopening a searched body never rerolls stock or restarts the bar")))return;
        // Add one exact duplicate to the bag. Identical state, different owner.
        KitMin=W.Worn.Pouches.Num();
        C->AddExtra(Kind(Rig,C->Rank(Rig)),{});
        Advance();return;
    }
    if(Elapsed<.17)return;
    auto MoveItem=[&](FVector2D From,FVector2D To,bool Turn=false)
    {
        const FVector2D A=FVector2D(H->Left,H->Top)+From*H->Scale;
        const FVector2D B=FVector2D(H->Left,H->Top)+To*H->Scale;
        if(!ProbePointer(GetWorld(),A,EProbe::Down,A)||!ProbePointer(GetWorld(),B,EProbe::Move,A))return false;
        if(Turn)Tap(EKeys::R);
        return ProbePointer(GetWorld(),B,EProbe::Up,A);
    };
    auto Spot=[&](int Pick)
    {
        if(H->SearchBoard.Tiles.IsValidIndex(Pick))
        {
            const int J=H->SearchBoard.Tiles[Pick].Cell;
            return H->SearchAt+FVector2D(J%H->SearchBoard.Width+.4,J/H->SearchBoard.Width+.4)*H->SearchSide;
        }
        for(const auto& Hit:H->BodyHits)if(Hit.Pick==Pick)return Hit.Pos+Hit.Size*.4;
        return FVector2D(-100,-100);
    };
    auto LeftBag=[&](int Cell){return H->BoardAt+FVector2D(Cell%BagWidth+.4,Cell/BagWidth+.4)*H->CellSide;};
    const int PackKind=Kind(Rig,1);
    if(Stage==14)
    {
        const int Loose=H->SearchBoard.Tiles.IndexOfByPredicate([&](const auto& T){return T.Kind==PackKind;});
        auto Trial=H->Board;
        if(!Check(Loose>=0&&C->StockCount(PackKind)==2&&Trial.Insert(PackKind),TEXT("same item available in both positions")))return;
        const auto& Target=Trial.Tiles.Last();
        const bool Turn=H->SearchBoard.Tiles[Loose].bTurned!=Target.bTurned;
        const auto End=LeftBag(Target.Cell);
        if(Turn&&!Check(MoveItem(Spot(Loose),End)&&C->StockCount(PackKind)==2&&!W.Spares.Contains(PackKind),
            TEXT("unrotated copy cannot overhang into adjacent cells")))return;
        if(!Check(MoveItem(Spot(Loose),End,Turn),TEXT("select the loose copy of exactly the worn kit")))return;
        Advance();return;
    }
    if(Stage==15)
    {
        if(!Check(C->StockCount(PackKind)==1&&P->WornLayers[Rig]&&C->Rank(Rig)==1&&
            W.Spares.Contains(PackKind)&&!C->HasExtra(PackKind,{}),TEXT("bag copy leaves the visible worn kit untouched")))return;
        const int I=H->SearchItems.IndexOfByPredicate([](const auto& T){return T.Cell==FFogCache::FirstPocket;});
        if(!Check(I>=0&&C->Rating.Pouches.Num()==2&&MoveItem(Spot(I),Spot(I)),
            TEXT("select the first of two ready items without moving it")))return;
        Advance();return;
    }
    if(Stage==16)
    {
        if(!Check(H->SearchItems.IsValidIndex(SearchPick)&&H->SearchItems[SearchPick].Cell==FFogCache::FirstPocket&&
           C->Rating.Pouches.Num()==2,TEXT("one click retains selection of the exact occupied pocket")))return;
        TakeFrame(TEXT("fallen-08-pocket"));
        Advance();return;
    }
    if(Stage==17)
    {
        const int I=SearchPick;
        if(!Check(H->SearchItems.IsValidIndex(I),TEXT("pocket selection remains stable for a second frame")))return;
        const int K=H->SearchItems[I].Kind;
        auto Trial=W.Worn;
        if(!Check(Trial.PutPocket(K),TEXT("a matching player pocket is available")))return;
        const int At=Trial.PocketCells.Last();
        if(!Check(MoveItem(Spot(I),H->PocketSites[At]+FVector2D(.42,.42)*H->QuickSide),
            TEXT("move a physical magazine directly between the two chest rigs")))return;
        Advance();return;
    }
    if(Stage==18)
    {
        if(!Check(C->Rating.Pouches.Num()==1&&C->Rating.PocketCells.Num()==1&&C->Rating.PocketCells[0]==1&&
            ReservePick==W.Worn.Pouches.Num()-1&&W.Worn.Pouches.IsValidIndex(ReservePick),
            TEXT("other identical item retains its pocket and the transfer only has one owner")))return;
        const int At=W.Worn.PocketCells[ReservePick];
        if(!Check(MoveItem(H->PocketSites[At]+FVector2D(.4,.4)*H->QuickSide,
            H->FallenPocketOrigin+FVector2D(.4,.4)*H->FallenPocketSide),TEXT("put selected magazine back into the empty pocket")))return;
        Advance();return;
    }
    if(Stage==19)
    {
        if(!Check(C->Rating.Pouches.Num()==2&&C->Rating.PocketCells.Last()==0&&W.Worn.Pouches.Num()==int(KitMin)&&
            H->SearchBoard.Width==BagWidth&&H->SearchBoard.Capacity==PackSize(C->Rank(Pack)),
            TEXT("round trip preserves count, the exact pocket and the worn backpack capacity")))return;
        Tap(EKeys::G);Move(Ch,S.Cache(0)->Position-FVector(116,0,0));Advance(750);return;
    }
    if(Stage==750)
    {
        if(Elapsed<.38f)return;
        if(!Check(Run->Near(W)==0&&S.Cache(0)->StockCount(Full)==2,TEXT("fresh supply case with identical magazines")))return;
        Tap(EKeys::F);Advance();return;
    }
    auto* Entry=S.Cache(0);
    if(Stage==751||Stage==754)
    {
        const int Pick=H->SearchItems.IndexOfByPredicate([](const FFogTile& T){return T.Kind==Full;});
        if(Pick<0&&Elapsed<4.f)return;
        auto Trial=W.Worn;
        if(!Check(Pick>=0&&H->SearchItems[Pick].Cell==6&&W.Activity==EFogActivity::Search&&
            (Stage==754||Entry->PendingFinds.ContainsByPredicate([](const auto& D){return D.Tile.Kind==Full&&D.Tile.Cell==14;}))&&
            Trial.PutPocket(Full),Stage==751?TEXT("the second identical magazine is still hidden in cell 14"):TEXT("cell 6 remains the source across later reveals")))return;
        const int At=Trial.PocketCells.Last();
        const auto Source=Spot(Pick),Target=H->PocketSites[At]+FVector2D(.41,.41)*H->QuickSide;
        const FVector2D A=FVector2D(H->Left,H->Top)+Source*H->Scale,B=FVector2D(H->Left,H->Top)+Target*H->Scale;
        if(Stage==751)
        {
            TakeFrame(TEXT("fallen-08-stock"));
            if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A),TEXT("press on first available magazine")))Advance(754);
            return;
        }
        if(!Check(H->DragSearch==Pick&&SearchPick==Pick&&Choice==Full&&H->SearchCellAt(Source)==6&&
            H->PocketCellAt(Target)==At&&Entry->Readable(W)&&W.Layout==H->Board.Tiles,
            FString::Printf(TEXT("grab revealed tile %d drag=%d chosen=%d kind=%d/%d cell=%d quick=%d/%d readable=%d layout=%d"),
                Pick,H->DragSearch,SearchPick,Choice,int(Full),H->SearchCellAt(Source),H->PocketCellAt(Target),At,
                int(Entry->Readable(W)),int(W.Layout==H->Board.Tiles))))return;
        if(Check(ProbePointer(GetWorld(),B,EProbe::Move,A)&&ProbePointer(GetWorld(),B,EProbe::Up,A),
            TEXT("release the magazine inside a specific rig pocket")))Advance(755);
        return;
    }
    if(Stage==755)
    {
        if(!Check(Entry->StockCount(Full)==1&&W.Worn.Pouches.Num()==int(KitMin)+1&&
            W.Activity==EFogActivity::Search&&Page==EFogPage::Transfer,
            FString::Printf(TEXT("take just the visible magazine during search: left=%d pockets=%d/%d action=%d reserve=%d %s"),
                Entry->StockCount(Full),W.Worn.Pouches.Num(),int(KitMin)+1,int(W.Activity),ReservePick,*Message)))return;
        Tap(EKeys::G);Advance(752);return;
    }
    if(Stage==752)
    {
        if(!Check(!Entry->bSearched&&Entry->ClaimedBy<0&&Page==EFogPage::Field&&Entry->PendingFinds.Num()>0,
            TEXT("closing a partial search keeps its remaining finds")))return;
        KitMin=Entry->PendingFinds.Num();
        Tap(EKeys::F);Advance(756);return;
    }
    if(Stage==756)
    {
        const int Left=int(KitMin);
        if(!Check(Page==EFogPage::Transfer&&FMath::IsNearlyEqual(W.ActivityTime,.35f*Left*(W.Module==Fog::Coupler?.65f:1.f),.0001f),
            TEXT("reopen only charges time for the undiscovered items")))return;
        Advance(753);return;
    }
    if(Stage==753)
    {
        if((!Entry->bSearched||H->SearchItems.Num()<5)&&Elapsed<4.f)return;
        if(!Check(Entry->bSearched&&Entry->StockCount(Full)==1&&H->SearchItems.ContainsByPredicate(
            [](const FFogTile& T){return T.Kind==Full&&T.Cell==14;})&&
            !H->SearchItems.ContainsByPredicate([](const FFogTile& T){return T.Cell==6;}),
            TEXT("after two searches only the magazine that was not taken remains, in its original cell")))return;
        TakeFrame(TEXT("fallen-09-resume"));EndBench();
    }
}

// Test route helper only. Dispatch the same per-item keys as the player.
// Leave the container open on a failure so the first missing piece is visible.
bool ARidgeController::PackCaseForBench()
{
    auto* Run=Fog();
    if(!bTesting||Page!=EFogPage::Transfer||!Run||!Run->bReady||SearchId<0)return false;
    auto& W=Run->Player();
    const int Id=SearchId;
    auto* C=Run->R().Cache(Id);
    if(!C||!C->bSearched||C->ClaimedBy>=0||Run->Near(W)!=Id)return false;
    if(!W.bHasPack&&C->Rank(FogStore::Pack))Hotkey(EKeys::Two);
    C=Run->R().Cache(Id);
    if(!W.bEquipped&&C&&C->Rank(FogStore::Primary))Hotkey(EKeys::One);
    C=Run->R().Cache(Id);
    if(!C||!W.bHasPack)return false;
    const auto Before=C->Contents;
    for(int K:Before)
    {
        const auto Shelf=C->Shelf(Run->MailAt(Id));
        const int I=Shelf.Tiles.IndexOfByPredicate([&](const auto& T){return T.Kind==K;});
        if(I<0)return false;
        const int Old=W.Count(K);
        PickRow(K);SearchPick=I;
        Hotkey(EKeys::Three);
        if(W.Count(K)!=Old+1)
        {
            UE_LOG(LogTemp,Display,TEXT("FOG_BENCH_PACK rejected kind=%d index=%d choice=%d bag=%d row=%d size=%d kg=%d"),
                K,I,Choice,BagPick,SearchPick,W.Layout.Num(),W.KgTenths());
            return false;
        }
    }
    Hotkey(EKeys::G);
    return Page==EFogPage::Field;
}
#endif
