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
#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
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
        return Pad;
    };
    if(auto* Trip=Voyage();Trip&&Trip->Phase==782)
    {
        if(Elapsed<.48f)return;
        auto* Supply=S.Cache(0);
        auto* Crate=Run->Node(0);
        auto* Wear=S.Cache(Trip->Expected);
        auto* Fallen=Run->Node(Trip->Expected);
        if(!S.MapId&&Fallen&&Fallen->Rest&&Elapsed<.98f)
        {
            SetControlRotation((Fallen->Rest->GetSocketLocation(TEXT("Pelvis"))-Ch->FieldEye()).Rotation());
            return;
        }
        if(!Check(!S.bAway&&Supply&&Crate&&Supply->bRelocated&&Crate->CaseWall.IsValid()&&
            Supply->Position.Equals(Trip->Sample,.2)&&Crate->GetActorLocation().Equals(Supply->Position,.3)&&
            Crate->CaseWall->GetActorLocation().Equals(Trip->Sample+FVector(0,0,33),.4)&&
            Supply->StockCount(RifleFull)==1&&Supply->bSearched&&Supply->ClaimedBy<0,
            TEXT("F6 restores changed box, collision and actual cargo together")))return;
        if(!Check(Wear&&Fallen&&Fallen->Rest&&Fallen->GetActorLocation().Equals(Wear->Position,.3)&&
            FVector::Dist2D(Fallen->Rest->GetSocketLocation(TEXT("Pelvis")),Wear->Position)<3.&&
            Wear->Rating.Pouches.Num()==2&&Wear->ClaimedBy<0&&Run->Near(W)==Trip->Expected,
            TEXT("F6 returns to the same moved body, not the old death spot")))return;
        if(!S.MapId)
        {
            const auto Hip=Fallen->Rest->GetSocketLocation(TEXT("Pelvis"));
            FVector Grab;FName GrabBone;
            if(!Check(Hip.Y>525&&Run->FindGrip(Grab,GrabBone)==Trip->Expected&&Grab.Equals(Hip,.5)&&GrabBone==TEXT("Pelvis"),
                FString::Printf(TEXT("reloaded grip follows paving pose at %s"),*Hip.ToString())))return;
        }
        if(!Check(Run->Weathering&&Run->Weathering->IsVisible()&&!Run->Weathering->IsCollisionEnabled()&&
            Run->Weathering->GetStaticMesh()->GetFName()==(S.MapId?TEXT("SM_WearBasin"):TEXT("SM_WearNorth")),
            TEXT("correct non-blocking site details in the restored world")))return;
        EndBench();return;
    }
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
        // Keep stray fire from later spawns out of a measured pull. The
        // first three actors still take the scripted impacts below.
        for(auto& Other:S.Runners)if(Other.Id>3)
        {
            if(auto* AI=Other.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
            Other.NextSignal=Other.NextPlan=1.e5f;
        }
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
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeHitView")))
    {
        auto& Target=S.Runners[1];
        auto* Rival=Target.Body.Get();
        if(!Rival||!Target.IsActive()){Check(false,TEXT("nonlethal hit leaves the runner live"));return;}
        auto* TargetRig=Rival->GetMesh();
        const bool Clip=FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
        if(Clip&&Stage<=6)
            TakeFrame(FString::Printf(TEXT("hit-frame-%04d"),Subtest++));
        const auto& Anim=Rival->Pose;
        const auto Upper=TargetRig->GetSocketTransform(TEXT("Chest"),RTS_Component);
        const auto Waist=TargetRig->GetSocketTransform(TEXT("Pelvis"),RTS_Component);
        const auto Incoming=Rival->FootPoint()-Ch->FootPoint();
        using B=FFogBodyState;
        if(Stage==1)
        {
            if(Elapsed<.38f)return;
            if(!Check(TargetRig->DoesSocketExist(TEXT("Chest"))&&TargetRig->DoesSocketExist(TEXT("Pelvis"))&&
                Anim.ImpactLoad.Offset.IsZero(),TEXT("uninjured runner has no reaction")))return;
            KitHand=Upper;ProbeOrigin=Rival->FootPoint();
            if(!Clip)TakeFrame(TEXT("hit-01-rest"));
            Advance();return;
        }
        if(Stage==2)
        {
            if(Elapsed<.1f)return;
            Rival->ReactToImpact(Incoming,B::ArmL,0,0);
            if(!Check(Anim.ImpactTurn.Rate.IsZero(),TEXT("no invented reaction from a zero impact")))return;
            Run->Tag(1,0,EFogZone::Limb,0,1,INDEX_NONE,B::ArmL,Incoming);
            if(!Check(Target.LastDamage>0&&Anim.ImpactTurn.Rate.Y<0&&Ch->Pose.ImpactTurn.Rate.IsZero(),
                TEXT("damage starts left shoulder turn only on the rival")))return;
            Advance();return;
        }
        if(Stage==3)
        {
            if(Elapsed<.071f)return;
            const double TurnDeg=FMath::RadiansToDegrees(KitHand.GetRotation().AngularDistance(Upper.GetRotation()));
            if(!Check(TurnDeg>2.&&TurnDeg<18.&&FVector::Dist(Rival->FootPoint(),ProbeOrigin)<1.5&&
                Anim.ImpactTurn.Offset.Y<0,FString::Printf(TEXT("shoulder turns on actual rig, no capsule shift, %.2f deg"),TurnDeg)))return;
            if(!Clip)TakeFrame(TEXT("hit-02-shoulder"));
            Advance();return;
        }
        if(Stage==4)
        {
            if(Elapsed<.58f)return;
            if(!Check(Anim.ImpactTurn.Offset.Size()<.08&&Anim.ImpactLoad.Offset.Size()<.05,
                TEXT("shoulder control recovers without a pose reset")))return;
            KitHand=Waist;
            Run->Tag(1,0,EFogZone::Limb,0,1,INDEX_NONE,B::ThighR,Incoming);
            if(!Check(Anim.ImpactTurn.Rate.Y>0&&Target.LastDamage>0,TEXT("opposite leg responds on the other side")))return;
            Advance();return;
        }
        if(Stage==5)
        {
            if(Elapsed<.071f)return;
            const double Drop=KitHand.GetTranslation().Z-Waist.GetTranslation().Z;
            if(!Check(Drop>1.6&&Drop<7.&&FVector::Dist(Rival->FootPoint(),ProbeOrigin)<1.5&&
                Target.Activity==EFogActivity::None,FString::Printf(TEXT("leg yields %.2f cm without a stun"),Drop)))return;
            if(!Clip)TakeFrame(TEXT("hit-03-knee"));
            Advance();return;
        }
        if(Stage==6)
        {
            if(Elapsed<.4f)return;
            for(int i=0;i<15;i++)Rival->ReactToImpact(Incoming,B::Head,36,15);
            if(!Check(Anim.ImpactTurn.Rate.Size()<545.01&&Anim.ImpactLoad.Rate.Size()<411.01,
                TEXT("simultaneous impulses stay bounded")))return;
            Advance();return;
        }
        if(Stage==8){if(Elapsed>.12f)EndBench();return;}
        if(Elapsed<.75f)return;
        if(!Check(Anim.ImpactTurn.Offset.Size()<.05&&Anim.ImpactLoad.Offset.Size()<.05&&
            Target.IsActive()&&Rival->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("burst leaves no lasting hit pose or movement lock")))return;
        if(!Clip)TakeFrame(TEXT("hit-04-recovered"));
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
        // The third rival has a live parcel. The public signal must not
        // change on the server-side outcome, only on the radio cadence.
        TGuardValue<bool> Raid(S.bPractice,false);
        TGuardValue<FFogLine> Route(S.Line,S.Line);
        S.Line.CacheId=INDEX_NONE;
        S.Line.Echo=KitOrigin;S.Line.LastPing=S.Elapsed;S.Line.NextPing=S.Elapsed+12.f;
        S.Runners[3].bMail=true;
        TGuardValue<int32> Terminal(S.EchoBy,2);
        TGuardValue<float> Report(S.EchoReportAt,-1.f);
        S.Runners[2].bEcho=true;
        const auto BeforeHint=Fog::LineHint(S,W),BeforeDetail=Fog::LineDetail(S,W);
        const auto BeforeEvents=S.Events;
        const auto BeforeMessage=Message;
        const auto BeforeMsgEnd=MessageEnd;
        const auto BeforeHits=S.Hits,BeforeScore=W.Tags;
        const auto BeforeTag=S.LastTag,BeforeBreak=S.RecentBreak;
        for(int Id=1;Id<=3;++Id)
        {
            auto& R=S.Runners[Id];
            // Patrol jobs choose a mixture of supplies. This duplicate-item drag
            // probe needs exactly two identical magazines in adjacent cells.
            if(Id==1)
            {
                auto& RigSet=R.Worn;
                while(!RigSet.Pouches.IsEmpty())RigSet.RemovePocket(RigSet.Pouches.Num()-1);
                if(!Check(RigSet.PutPocket(RifleFull,0)&&RigSet.PutPocket(RifleFull,1),
                   TEXT("two matching magazines fit in the defeated runner's rig")))return;
            }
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
            if(Id==1&&!Check(C->Rating.Pouches.Num()==2&&C->Rating.Pouches[0]==RifleFull&&
                C->Rating.Pouches[1]==RifleFull,TEXT("the two physical rig magazines survive the drop")))return;
            int Sum=0;
            for(int K:C->Extras)if(IsMag(K)||IsBox(K))Sum+=Rounds(K);
            for(int K:C->Rating.Pouches)Sum+=Rounds(K);
            if(!Check(R.Worn.Empty()&&Sum==Before&&C->Rank(Pack)>0&&P->WornLayers[Pack]&&P->FallenProp,
                TEXT("the physical contents transfer once and still dress the body")))return;
            if(Id==1)KitPeak=(P->Falling->GetSocketLocation(TEXT("Head"))-KitOrigin).Z;
        }
        if(!Check(S.Hits==BeforeHits+3&&W.Tags==BeforeScore+3&&S.LastTag==BeforeTag&&S.RecentBreak==BeforeBreak&&
            S.Events==BeforeEvents&&Message==BeforeMessage&&MessageEnd==BeforeMsgEnd,
            TEXT("live raid credits three hits and eliminations without snap timestamp, toast or event feed")))return;
        if(!Check(Run->MailAt(Subtest+2)&&Run->LineTarget(W)==Fog::Broadcast&&
            Fog::LineHint(S,W)==BeforeHint&&Fog::LineDetail(S,W)==BeforeDetail&&S.Line.Echo==KitOrigin,
            TEXT("U, M and 8 keep the previous radio report when a rival courier falls")))return;
        if(!Check(S.EchoBy<0&&S.EchoReportedTaken(),TEXT("echo station available without disclosing the outcome on remote routes")))return;
        {
            TGuardValue<float> Sample(S.Elapsed,S.EchoReportAt);
            if(!Check(!S.EchoReportedTaken(),TEXT("next regular report releases the remote echo route")))return;
        }
        Run->TickLine(0.f);
        if(!Check(S.Line.Echo==KitOrigin,TEXT("no early signal after the carrier is lost")))return;
        S.Line.NextPing=S.Elapsed;
        Run->TickLine(0.f);
        if(!Check(S.Line.Echo==S.Cache(Subtest+2)->Position&&S.Line.NextPing>S.Elapsed+11.9f,
            TEXT("normal parcel broadcast still works after loss")))return;
        if(!Check(!S.Cache(Subtest)->ChartedFor(W)&&!S.Cache(Subtest+2)->ChartedFor(W)&&
            (Run->Objective()<Subtest||Run->Objective()>Subtest+2),
            TEXT("scan and nearest-item routing hide unvisited remains")))return;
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
        Tap(EKeys::M);Advance(87);return;
    }
    if(Stage==87)
    {
        if(Elapsed<.16f)return;
        if(!Check(Page==EFogPage::District&&
            H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::F8&&B.Index==0;})&&
            !H->Buttons.ContainsByPredicate([this](const auto& B){return B.Key==EKeys::F8&&B.Index>=Subtest&&B.Index<Subtest+3;}),
            TEXT("M retains normal sites but offers no hidden mouse target for three unsearched rivals")))return;
        Tap(EKeys::M);
        Move(Ch,C->Position-FVector(128,0,0));SetControlRotation(FRotator(-42,0,0));Advance(6);return;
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
        if(!Check(C->ChartedFor(W)&&!S.Cache(Subtest+1)->ChartedFor(W),
            TEXT("personal F search reveals exactly the visited site")))return;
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
        TakeFrame(TEXT("fallen-06-inventory"));Tap(EKeys::F);Advance(91);return;
    }
    if(Stage>=91&&Stage<=95)
    {
        if(Elapsed<.17)return;
        const int Pouch=H->SearchItems.IndexOfByPredicate([](const FFogTile& T){return T.Cell==FFogCache::FirstPocket;});
        if(!Check(Pouch>=0&&!H->SearchBoard.Tiles.IsEmpty(),TEXT("both containers have visible contents for leader checks")))return;
        const int BagCell=H->SearchBoard.Tiles[0].Cell;
        const auto* PocketHit=H->BodyHits.FindByPredicate([&](const auto& Hit){return Hit.Pick==Pouch;});
        if(!Check(PocketHit!=nullptr,TEXT("pocket tile has its own hit region")))return;
        auto Pixel=[&](FVector2D Pos){return FVector2D(H->Left,H->Top)+Pos*H->Scale;};
        const auto BagAt=Pixel(H->SearchAt+FVector2D(BagCell%H->SearchBoard.Width+.5,BagCell/H->SearchBoard.Width+.5)*H->SearchSide);
        const auto PouchAt=Pixel(PocketHit->Pos+PocketHit->Size*.5);
        auto Click=[&](FVector2D At){return ProbePointer(GetWorld(),At,EProbe::Down,At)&&ProbePointer(GetWorld(),At,EProbe::Up,At);};
        if(Stage==91)
        {
            if(!Check(SearchPick<0&&ProbePointer(GetWorld(),BagAt,EProbe::Hover,PouchAt),TEXT("hover a loose bag item before selecting anything")))return;
        }
        else
        {
            const int Expected=(Stage==92||Stage==94)?Pack:Rig;
            const int Pick=Stage<=93?INDEX_NONE:Stage==94?0:Pouch;
            // Capture this hover before moving the viewport pointer again.
            if(!bObserved){TakeFrame(FString::Printf(TEXT("fallen-links-%d"),Stage));bObserved=true;return;}
            if(!Check(H->LitEquipmentSlot==Expected&&SearchPick==Pick&&!H->Dragging(),
                FString::Printf(TEXT("container leader %d shows slot %d (actual %d), selection %d (actual %d)"),
                    Stage,Expected,H->LitEquipmentSlot,Pick,SearchPick)))return;
            if(Stage==92&&!Check(ProbePointer(GetWorld(),PouchAt,EProbe::Hover,BagAt),TEXT("hover a rig item without pressing")))return;
            if(Stage==93&&!Check(Click(BagAt)&&ProbePointer(GetWorld(),PouchAt,EProbe::Hover,BagAt),TEXT("select a bag tile and move to rig")))return;
            if(Stage==94&&!Check(Click(PouchAt)&&ProbePointer(GetWorld(),BagAt,EProbe::Hover,PouchAt),TEXT("select a rig tile and move to bag")))return;
        }
        if(Stage==95)Advance(40);else Advance();
        return;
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
            Choice==Kind(Rig,C->Rank(Rig))&&!H->Dragging()&&H->LitEquipmentSlot==Rig,TEXT("the chosen rig survives pointer leave with no transfer")))return;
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
    auto ContextInput=[&](FVector2D Point,FKey Key)
    {
        const auto A=FVector2D(H->Left,H->Top)+Point*H->Scale;
        return ProbePointer(GetWorld(),A,EProbe::Down,A,Key)&&ProbePointer(GetWorld(),A,EProbe::Up,A,Key);
    };
    const auto& Menu=H->ItemMenu;
    auto UseLine=[&](EFogItemOp Action)
    {
        const int Row=Menu.Lines.IndexOfByPredicate([&](const auto& L){return L.Op==Action&&L.Enabled;});
        return Menu.Open()&&Row>=0&&ContextInput(Menu.At+FVector2D(Menu.Width*.5,Menu.Top()+(Row+.5)*Menu.Step),EKeys::LeftMouseButton);
    };
    if(Stage==757)
    {
        const int I=H->SearchItems.IndexOfByPredicate([&](const auto& T){return T.Kind==PackKind&&T.Cell==INDEX_NONE;});
        if(Check(I>=0&&ContextInput(Spot(I),EKeys::RightMouseButton),TEXT("open menu over a worn item on the searched body")))Advance();return;
    }
    if(Stage==758)
    {
        if(!Check(Menu.Place==EFogItemPlace::Cache&&Menu.Tile.Cell==INDEX_NONE&&Menu.Tile.Kind==PackKind&&
            Menu.At.X+Menu.Width<=H->Width&&Menu.At.Y+Menu.Height()<=H->Height&&
            Menu.Lines.ContainsByPredicate([](const auto& L){return L.Op==EFogItemOp::Equip;})&&
            !Menu.Lines.ContainsByPredicate([](const auto& L){return L.Op==EFogItemOp::Discard;}),
            TEXT("worn source at the right margin offers equip without personal discard")))return;
        if(!Check(Menu.Extent.X>0&&Menu.Extent.Y>0&&
            (Menu.At.X+Menu.Width<=Menu.Origin.X||Menu.Origin.X+Menu.Extent.X<=Menu.At.X),
            TEXT("context avoids the full searched equipment hit box even without a grid cell")))return;
        TakeFrame(TEXT("fallen-menu-rig"));Tap(EKeys::Escape);Advance();return;
    }
    if(Stage==759)
    {
        if(!Check(!Menu.Open()&&Page==EFogPage::Transfer&&C->Rank(Rig)==1&&W.Spares.Contains(PackKind),
            TEXT("closing the body menu leaves both rigs in place")))return;
        Tap(EKeys::G);Move(Ch,S.Cache(0)->Position-FVector(116,0,0));Advance(750);return;
    }
    if(Stage==760)
    {
        const int I=H->SearchItems.IndexOfByPredicate([](const auto& T){return T.Kind==RifleFull&&T.Cell==14;});
        KitPeak=Algo::Count(W.Spares,RifleFull);
        if(Check(I>=0&&ContextInput(Spot(I),EKeys::RightMouseButton),TEXT("open actual right button over the remaining supply magazine")))Advance();return;
    }
    if(Stage==761)
    {
        if(!Check(Menu.Place==EFogItemPlace::Cache&&Menu.Tile.Kind==RifleFull&&Menu.Tile.Cell==14&&Menu.Container==0&&
            !Menu.Lines.ContainsByPredicate([](const auto& L){return L.Op==EFogItemOp::Strip;}),
            TEXT("unowned ammunition has a take menu and cannot be unloaded remotely")))return;
        TakeFrame(TEXT("fallen-menu-crate"));
        if(Check(UseLine(EFogItemOp::Take),TEXT("click take into bag")))Advance();return;
    }
    if(Stage==762)
    {
        const int Pick=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==RifleFull;});
        if(!Check(!Menu.Open()&&Pick>=0&&!S.Cache(0)->StockCount(RifleFull)&&Algo::Count(W.Spares,RifleFull)==int(KitPeak)+1&&
                  ContextInput(LeftBag(W.Layout[Pick].Cell),EKeys::RightMouseButton),
            TEXT("newly acquired magazine is in exactly one backpack")))return;
        Advance();return;
    }
    if(Stage==763)
    {
        if(Check(Menu.Place==EFogItemPlace::Pack&&Menu.Tile.Kind==RifleFull&&UseLine(EFogItemOp::Return),
            TEXT("return the actual backpack tile through the menu")))Advance();return;
    }
    if(Stage==764)
    {
        if(Check(S.Cache(0)->StockCount(RifleFull)==1&&Algo::Count(W.Spares,RifleFull)==int(KitPeak)&&!Menu.Open(),
            TEXT("context round trip restores counts before dragging the world object")))Advance(769);return;
    }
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
        Advance(757);return;
    }
    if(Stage==750)
    {
        if(Elapsed<.38f)return;
        if(!Check(Run->Near(W)==0&&S.Cache(0)->StockCount(RifleFull)==2,TEXT("fresh supply case with identical magazines")))return;
        Tap(EKeys::F);Advance();return;
    }
    auto* Entry=S.Cache(0);
    if(Stage==751||Stage==754)
    {
        const int Pick=H->SearchItems.IndexOfByPredicate([](const FFogTile& T){return T.Kind==RifleFull;});
        if(Pick<0&&Elapsed<4.f)return;
        auto Trial=W.Worn;
        if(!Check(Pick>=0&&H->SearchItems[Pick].Cell==6&&W.Activity==EFogActivity::Search&&
            (Stage==754||Entry->PendingFinds.ContainsByPredicate([](const auto& D){return D.Tile.Kind==RifleFull&&D.Tile.Cell==14;}))&&
            Trial.PutPocket(RifleFull),Stage==751?TEXT("the second identical magazine is still hidden in cell 14"):TEXT("cell 6 remains the source across later reveals")))return;
        const int At=Trial.PocketCells.Last();
        const auto Source=Spot(Pick),Target=H->PocketSites[At]+FVector2D(.41,.41)*H->QuickSide;
        const FVector2D A=FVector2D(H->Left,H->Top)+Source*H->Scale,B=FVector2D(H->Left,H->Top)+Target*H->Scale;
        if(Stage==751)
        {
            TakeFrame(TEXT("fallen-08-stock"));
            if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A),TEXT("press on first available magazine")))Advance(754);
            return;
        }
        if(!Check(H->DragSearch==Pick&&SearchPick==Pick&&Choice==RifleFull&&H->SearchCellAt(Source)==6&&
            H->PocketCellAt(Target)==At&&Entry->Readable(W)&&W.Layout==H->Board.Tiles,
            FString::Printf(TEXT("grab revealed tile %d drag=%d chosen=%d kind=%d/%d cell=%d quick=%d/%d readable=%d layout=%d"),
                Pick,H->DragSearch,SearchPick,Choice,int(RifleFull),H->SearchCellAt(Source),H->PocketCellAt(Target),At,
                int(Entry->Readable(W)),int(W.Layout==H->Board.Tiles))))return;
        if(Check(ProbePointer(GetWorld(),B,EProbe::Move,A)&&ProbePointer(GetWorld(),B,EProbe::Up,A),
            TEXT("release the magazine inside a specific rig pocket")))Advance(755);
        return;
    }
    if(Stage==755)
    {
        if(!Check(Entry->StockCount(RifleFull)==1&&W.Worn.Pouches.Num()==int(KitMin)+1&&
            W.Activity==EFogActivity::Search&&Page==EFogPage::Transfer,
            FString::Printf(TEXT("take just the visible magazine during search: left=%d pockets=%d/%d action=%d reserve=%d %s"),
                Entry->StockCount(RifleFull),W.Worn.Pouches.Num(),int(KitMin)+1,int(W.Activity),ReservePick,*Message)))return;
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
        if(!Check(Entry->bSearched&&Entry->StockCount(RifleFull)==1&&H->SearchItems.ContainsByPredicate(
            [](const FFogTile& T){return T.Kind==RifleFull&&T.Cell==14;})&&
            !H->SearchItems.ContainsByPredicate([](const FFogTile& T){return T.Cell==6;}),
            TEXT("after two searches only the magazine that was not taken remains, in its original cell")))return;
        TakeFrame(TEXT("fallen-09-resume"));Advance(760);return;
    }
    if(Stage==769){Tap(EKeys::G);Advance();return;}
    if(Stage==781)
    {
        if(Page!=EFogPage::Field)return;
        // Isolated elevated collision fixture, removed on travel. Use the
        // production sweep for a wall, a step, a slope, and an edge.
        const FVector High(300,800,3110);
        Make(High-FVector(0,0,20),{410,360,40});
        Make(High+FVector(110,0,55),{12,190,110});
        Make(High+FVector(-130,0,6),{90,140,12});
        const FVector Ramp=High+FVector(0,480,0);
        Make(Ramp,{410,360,40},12);
        FFogCache Trial;
        Trial.bSupply=true;Trial.Serial=Fog::FirstDrop+998;
        Trial.Position=High;
        auto* Example=GetWorld()->SpawnActor<AFogPoint>(High,FRotator::ZeroRotator);
        if(!Check(Example&&Example->FindCaseWall(Trial),TEXT("training blocker for stepped deck")))return;
        bool Advanced=true;
        for(int I=0;I<25;++I)if(!Example->TowStep(Trial,{5,0,0})){Advanced=false;break;}
        if(!Check(!Advanced&&Trial.Position.X>=High.X+58&&Trial.Position.X<=High.X+71,
            TEXT("box cannot pass through a narrow wall")))return;
        Example->MoveCase(Trial,High,FQuat::Identity);
        for(int I=0;I<24;++I)if(!Example->TowStep(Trial,{-5,0,0}))break;
        if(!Check(Trial.Position.X<High.X-110&&FMath::IsNearlyEqual(Trial.Position.Z,High.Z+12.,1.),
            TEXT("short step can support the whole footprint")))return;
        Example->MoveCase(Trial,High,FQuat::Identity);
        for(int I=0;I<45;++I)if(!Example->TowStep(Trial,{0,5,0}))break;
        if(!Check(Trial.Position.Y>High.Y+117&&Trial.Position.Y<=High.Y+139,TEXT("supported edge stops before a drop")))return;
        const auto Tilt=FRotator(12,0,0).Quaternion();
        Example->MoveCase(Trial,Ramp+Tilt.RotateVector({0,0,20}),Tilt);
        for(int I=0;I<20;++I)if(!Example->TowStep(Trial,{5,0,0}))break;
        if(!Check(Trial.Position.X>Ramp.X+88&&Trial.Position.Z>Ramp.Z+39&&
            Example->GetActorUpVector().Dot(Tilt.GetUpVector())>.996,TEXT("shell, collider and ground align on 12 degree ramp")))return;
        Example->CaseWall->Destroy();
        Example->Destroy();
        auto* Trip=Voyage();
        Trip->Phase=781;
        Trip->Expected=Subtest;
        Trip->Sample=Entry->Position;
        Tap(EKeys::F6);
        Advance(783);return;
    }
    if(Stage>=770)
    {
        auto* Case=Run->Node(0);
        FName Joint;
        FVector Grip;
        auto Press=[&](int ExpectedId,bool Body)
        {
            const int SelectedId=Run->FindGrip(Grip,Joint);
            if(!Check(SelectedId==ExpectedId&&Body!=Joint.IsNone(),FString::Printf(
                TEXT("grip selection at a real handle or joint id=%d expected=%d bone=%s camera=%s heading=%s"),
                SelectedId,ExpectedId,*Joint.ToString(),*Ch->FieldEye().ToString(),*Ch->AimHeading().ToString())))return false;
            Inject(EKeys::V,true);
            return true;
        };
        auto Secured=[&](bool Across)
        {
            TInlineComponentArray<UStaticMeshComponent*> BeltParts(Run);
            const UStaticMeshComponent* Strap=nullptr;
            const UStaticMeshComponent* Clip=nullptr;
            for(auto* Part:BeltParts)
            {
                if(!Part->IsVisible()||!Part->GetStaticMesh())continue;
                const FName Key=Part->GetStaticMesh()->GetFName();
                if(Key==TEXT("SM_HaulWeb"))Strap=Part;
                if(Key==TEXT("SM_HaulHook"))Clip=Part;
            }
            if(!Strap||!Clip)return Check(false,TEXT("both hauling components visible"));
            const bool LeftGrip=Ch->Pose.Carry>.1f&&Ch->Pose.HandSide>0.f;
            const auto Wrist=Ch->GetMesh()->GetSocketLocation(LeftGrip?TEXT("Hand_L"):TEXT("Hand_R"));
            const double Reach=FVector::Dist(Wrist,Strap->GetComponentLocation());
            const auto Tip=Strap->GetComponentTransform().TransformPosition(FVector(100,0,0));
            const auto Mouth=Clip->GetComponentTransform().TransformPosition(FVector(-5,0,0));
            const double Gap=FVector::Dist(Tip,Mouth);
            const auto Attachment=Case->GetActorTransform().InverseTransformPosition(Clip->GetComponentLocation());
            const FVector Expected=Across?FVector(0,-46,49):FVector(-34,0,30);
            const bool Fits=Attachment.Equals(Expected,.5);
            const double Roll=FMath::Abs(Clip->GetComponentQuat().GetAxisY().Dot(Strap->GetComponentQuat().GetAxisY()));
            if(!Check(Reach>4.&&Reach<16.&&Gap<.35&&Fits&&Roll>.71&&Ch->Pose.TowGrip>.88f,
                FString::Printf(TEXT("strap to %s hand %.2f, buckle gap %.2f, alignment %.3f, anchor %s grip %.3f"),
                  LeftGrip?TEXT("left"):TEXT("right"),Reach,Gap,Roll,*Attachment.ToString(),Ch->Pose.TowGrip)))return false;
            KitHand=Ch->GetMesh()->GetSocketTransform(LeftGrip?TEXT("Hand_L"):TEXT("Hand_R"));
            return true;
        };
        if(Stage==770)
        {
            if(Elapsed<.5f)return;
            ProbeOrigin=Entry->Position;
            SetControlRotation((ProbeOrigin+FVector(-34,0,30)-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==771)
        {
            if(Elapsed<.34f)return;
            if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeGripCheck")))
            {
                if(!Press(0,false))return;
                Advance();return;
            }
            if(!Check(Run->Near(W)==0&&Run->FindGrip(Grip,Joint)==0,TEXT("same case for interaction and grip")))return;
            Tap(EKeys::V);
            if(!Check(!Run->Hauling()&&Run->GripSite<0&&Entry->ClaimedBy<0&&Entry->Position.Equals(ProbeOrigin),
                TEXT("tap never reserves or moves the crate")))return;
            if(!Press(0,false))return;
            Advance(4501);return;
        }
        if(Stage==4501)
        {
            if(Elapsed<.09f)return;
            if(!Check(Run->GripSite==0&&Run->GripTime>0.f&&!Run->Hauling()&&Entry->ClaimedBy<0,
                TEXT("pending grip has feedback but no claim")))return;
            SetControlRotation(FRotator(0,180,0));
            Advance();return;
        }
        if(Stage==4502)
        {
            if(Elapsed<.31f)return;
            if(!Check(Run->GripSite<0&&!Run->Hauling()&&Run->GripTime==0.f&&Entry->ClaimedBy<0,
                TEXT("looking away while held cancels without claiming another object")))return;
            Inject(EKeys::V,false);
            SetControlRotation((ProbeOrigin+FVector(-34,0,30)-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==4503)
        {
            // As with the pelvic grip, update the ray while the shoulder settles.
            SetControlRotation((ProbeOrigin+FVector(-34,0,30)-Ch->FieldEye()).Rotation());
            if(Elapsed<.48f)return;
            if(!Press(0,false))return;
            auto* Screen=Make(ProbeOrigin+FVector(-61,0,97),{4,167,194});
            Run->UpdateGrip(.32f);
            const bool Blocked=Run->Near(W)!=0&&Run->GripSite<0&&!Run->Hauling()&&Entry->ClaimedBy<0;
            Inject(EKeys::V,false);Screen->DestroyComponent();
            if(!Check(Blocked,TEXT("intervening partition inside the old 82 cm tolerance blocks both actions")))return;
            Advance();return;
        }
        if(Stage==4504)
        {
            SetControlRotation((ProbeOrigin+FVector(-34,0,30)-Ch->FieldEye()).Rotation());
            if(Elapsed<.29f)return;
            if(!Press(0,false))return;
            Advance(772);return;
        }
        if(Stage==772)
        {
            if(Elapsed<.52f)return;
            if(!Check(Run->Hauling()&&Ch->bHauling&&Entry->ClaimedBy==0,FString::Printf(TEXT("V grabs one container claim=%d wall=%d flags=%d%d%d%d"),Entry->ClaimedBy,Case->CaseWall.IsValid(),Ch->bFreeLook,Ch->bClose,Ch->Sprinting(),W.Condition.Sim.S.Abilities().bReload)))return;
            if(!Check(Ch->Pose.DeskReach>.95f&&Case->CaseWall.IsValid(),TEXT("reaching arm and independently authored solid bound to the shell")))return;
            if(!Check(Ch->StepSound(Entry->Position+FVector(0,0,66),0,Case->CaseWall.Get())==TEXT("plate0"),
                TEXT("supply case has a metal lid even before its first move")))return;
            if(!Secured(false))return;
            TakeFrame(TEXT("haul-01-case"));
            Inject(EKeys::S,true);
            Advance();return;
        }
        if(Stage==773)
        {
            if(Elapsed<1.45f)return;
            Inject(EKeys::S,false);
            const auto At=Entry->Position;
            if(!Check(Run->Hauling()&&At.X<ProbeOrigin.X-30&&FMath::Abs(At.Z-ProbeOrigin.Z)<8&&
                Case->GetActorLocation().Equals(At,.2)&&Case->CaseWall->GetActorLocation().Equals(At+FVector(0,0,33),.3),
                FString::Printf(TEXT("box follows actual backwards walking on floor shift=%s player=%s"),*(At-ProbeOrigin).ToString(),*(Ch->FootPoint()-ProbeOrigin).ToString())))return;
            if(!Check(Ch->StepSound(At+FVector(0,0,66),3,Case->CaseWall.Get())==TEXT("plate3")&&
                Ch->StepSound(ProbeOrigin+FVector(0,0,66),3)!=TEXT("plate3"),TEXT("metal contact moves with the shell")))return;
            Inject(EKeys::V,false);Advance(790);return;
        }
        if(Stage==790)
        {
            if(Elapsed<.08f)return;
            if(!Check(Ch->Pose.DeskReach<.01f&&Ch->Pose.Reaching()>.15f&&Ch->Pose.Reaching()<.99f,
                FString::Printf(TEXT("hand releases the loose strap over time %.2f"),Ch->Pose.Reaching())))return;
            TakeFrame(TEXT("haul-03-release"));
            Advance(793);return;
        }
        if(Stage==793)
        {
            if(Elapsed<.6f)return;
            if(!Check(Ch->Pose.Reaching()<.08f,TEXT("letting go fully restores the support hand")))return;
            if(!Check(!Run->Hauling()&&!Ch->bHauling&&Entry->ClaimedBy<0&&Entry->StockCount(RifleFull)==1&&Entry->bSearched,
                TEXT("key-up keeps the last physical location and same discovered contents")))return;
            const int UnderHand=Run->FindGrip(Grip,Joint);
            const int Ahead=Run->Near(W);
            if(!Check(Ahead==0,FString::Printf(TEXT("released handle=%d facing site=%d crate=%.1f body=%.1f"),
                UnderHand,Ahead,FVector::Dist2D(Ch->FootPoint(),Entry->Position),FVector::Dist2D(Ch->FootPoint(),C->Position))))return;
            // In the basin the body can be slightly closer than the case.
            // Before opening, each one should be selectable just by turning.
            const FVector Behind=C->Position-Ch->FootPoint();
            if(Behind.X< -70.&&Behind.Size2D()<175.)
            {
                const FRotator Previous=GetControlRotation();
                SetControlRotation((C->Position-Ch->FieldEye()).Rotation());
                const int Other=Run->Near(W);
                SetControlRotation(Previous);
                if(!Check(Other==Subtest&&Run->Near(W)==0,TEXT("turning between the body and the case switches the unopened target")))return;
            }
            Tap(EKeys::F);Advance(791);return;
        }
        if(Stage==791)
        {
            if(!Check(Page==EFogPage::Transfer&&SearchId==0&&W.Activity==EFogActivity::None,
                FString::Printf(TEXT("search immediately follows the relocated box id=%d action=%d known=%d"),
                    SearchId,int(W.Activity),Entry->bSearched?1:0)))return;
            const FRotator Previous=GetControlRotation();
            SetControlRotation((C->Position-Ch->FieldEye()).Rotation());
            if(!Check(Run->Near(W)==0,TEXT("looking away never retargets the open case")))return;
            SetControlRotation(Previous);
            Tap(EKeys::G);
            Move(Ch,Case->GetActorTransform().TransformPosition(FVector(0,-137,0)));
            Tap(EKeys::H);
            Advance(794);return;
        }
        if(Stage==794)
        {
            if(Elapsed<.62f)return;
            Tap(EKeys::C);
            Advance(795);return;
        }
        if(Stage==795)
        {
            if(Elapsed<.51f)return;
            const auto ToSide=Case->GetActorTransform().TransformPosition(FVector(0,-46,49))-Ch->FootPoint();
            SetControlRotation(FRotator(-45,ToSide.Rotation().Yaw,0));
            Advance(796);return;
        }
        if(Stage==796)
        {
            if(Elapsed<.43f)return;
            // The live eye pivots around the hips as the operator finishes turning.
            const FVector Target=Case->GetActorTransform().TransformPosition(FVector(0,-46,49));
            SetControlRotation((Target-Ch->FieldEye()).Rotation());
            Advance(806);return;
        }
        if(Stage==806)
        {
            if(Elapsed<.4f)return;
            const FVector Target=Case->GetActorTransform().TransformPosition(FVector(0,-46,49));
            const FVector Toward=Target-Ch->FieldEye();
            const auto Aim=Ch->AimHeading().Vector();
            const auto Off=(Toward-Toward.Dot(Aim)*Aim).Size();
            if(!Check(Ch->Stance==ERidgeStance::Low&&Off<19,FString::Printf(
                TEXT("low stance facing the long-side handle target %s missed %.2f eye %s actor %s"),*Target.ToString(),Off,
                *Ch->FieldEye().ToString(),*Ch->FootPoint().ToString())))return;
            if(!Press(0,false))return;
            Advance(797);return;
        }
        if(Stage==797)
        {
            if(Elapsed<.57f)return;
            if(!Check(Run->Hauling()&&Ch->bHauling&&Entry->ClaimedBy==0,TEXT("long side gripped while low")))return;
            if(!Secured(true))return;
            TakeFrame(TEXT("haul-04-side"));
            Advance(798);return;
        }
        if(Stage==798)
        {
            if(Elapsed<.16f)return;
            const auto NowHand=Ch->GetMesh()->GetSocketTransform(Ch->Pose.Carry>.1f&&Ch->Pose.HandSide>0.f?TEXT("Hand_L"):TEXT("Hand_R"));
            const double Shake=FMath::RadiansToDegrees(NowHand.GetRotation().AngularDistance(KitHand.GetRotation()));
            if(!Check(Shake<3.,FString::Printf(TEXT("quiet wrist during a stationary haul %.2f degrees"),Shake)))return;
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGripCheck")))
            {
                Run->Tag(0,S.Runners.Num()-1,EFogZone::Front,0,1);
                if(!Check(!Run->Hauling()&&!Ch->bHauling&&Entry->ClaimedBy<0,
                    TEXT("a controlled impact releases the clasp even before key-up")))return;
            }
            Inject(EKeys::V,false);
            Advance(799);return;
        }
        if(Stage==799)
        {
            if(Elapsed<.55f)return;
            Tap(EKeys::C);Tap(EKeys::H);
            Move(Ch,C->Position-FVector(122,0,0));
            Advance(774);return;
        }
        if(Stage==774)
        {
            if(Elapsed<.51f)return;
            if(!Check(P->Rest&&C->Rating.Pouches.Num()==2,TEXT("settled body and pockets before dragging")))return;
            ProbeOrigin=C->Position;
            SetControlRotation((P->Rest->GetSocketLocation(TEXT("Pelvis"))-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==775)
        {
            // The crouched eye moves as the body follows the turn from the previous grab.
            if(!P->Rest){Check(false,TEXT("resting pose still available to aim at"));return;}
            const auto Eye=Ch->FieldEye(),Pelvis=P->Rest->GetSocketLocation(TEXT("Pelvis"));
            SetControlRotation((Pelvis-Eye).Rotation());
            if(Elapsed<.31f)return;
            const auto SightDir=Ch->AimHeading().Vector();
            const double Miss=FVector::Distance(Pelvis,Eye+SightDir*((Pelvis-Eye)|SightDir));
            if(!Check(Miss<3.,FString::Printf(TEXT("aim tracks settled pelvis after turn, miss=%.2f"),Miss)))return;
            if(!Press(Subtest,true))return;
            Advance();return;
        }
        if(Stage==776)
        {
            if(Elapsed<.44f)return;
            if(!Check(P->Falling&&!P->Rest&&P->bTowed&&P->Falling->IsSimulatingPhysics(TEXT("Pelvis"))&&
                FVector::Dist(C->Position,ProbeOrigin)<74,FString::Printf(TEXT("Chaos wakes at the saved joints without a jump, shift=%s"),*(C->Position-ProbeOrigin).ToString())))return;
            TakeFrame(TEXT("haul-02-harness"));
            Inject(EKeys::S,true);Advance();return;
        }
        if(Stage==777)
        {
            if(Elapsed<1.46f)return;
            Inject(EKeys::S,false);
            if(!Check(P->Falling&&Run->Hauling()&&C->Position.X<ProbeOrigin.X-25&&
               P->WornLayers[Pack]->LeaderPoseComponent.Get()==P->Falling.Get()&&P->GetActorLocation().Equals(C->Position,.5),
               FString::Printf(TEXT("torso travels with harness, rig and search position shift=%s reach=%s"),*(C->Position-ProbeOrigin).ToString(),*(Ch->FootPoint()-C->Position).ToString())))return;
            TakeFrame(TEXT("haul-03-pull"));
            Tap(EKeys::Tab);Advance(792);return;
        }
        if(Stage==792)
        {
            if(!Check(Page==EFogPage::Inventory&&!P->bTowed&&!Run->Hauling()&&C->ClaimedBy<0,TEXT("open bag interrupts hauling without leaving a stale claim")))return;
            Inject(EKeys::V,false);
            Tap(EKeys::Tab);Advance(778);return;
        }
        if(Stage==778)
        {
            if(Elapsed<1.6f||(!P->Rest&&Elapsed<7.f))return;
            if(!Check(P->Rest&&!P->Falling&&C->Rating.Pouches.Num()==2&&P->GetActorLocation().Equals(C->Position,.3)&&
                P->WornLayers[Pack]->LeaderPoseComponent.Get()==P->Rest.Get(),TEXT("resettled pose and contents have one owner")))return;
            Move(Ch,C->Position-FVector(125,0,0));Advance();return;
        }
        if(Stage==779)
        {
            if(Elapsed<.48f)return;
            Tap(EKeys::F);Advance();return;
        }
        if(Stage==780)
        {
            if(Elapsed<.56f)return;
            if(!Check(Page==EFogPage::Transfer&&SearchId==Subtest,TEXT("search body again after release")))return;
            TakeFrame(TEXT("haul-04-search"));
            if(!Check(W.Worn.Rank[Primary]>0&&C->FallenId>=0&&C->Readable(W),
                TEXT("searched body and a real carried weapon ready for fitting")))return;
            KitMin=W.Worn.Details[Primary].Sight==1?2:1;
            C->AddExtra(LensKind(int(KitMin)),{});
            Advance(850);return;
        }
        if(Stage==850)
        {
            const int K=LensKind(int(KitMin));
            const int Pick=H->SearchBoard.Tiles.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
            const auto* Card=H->Buttons.FindByPredicate([](const auto& B)
                {return B.Key==EKeys::BackSpace&&B.Index==Primary&&!B.bPin;});
            if(!Check(Card&&Pick>=0&&C->StockCount(K)==1&&!W.Spares.Contains(K)&&
                MoveItem(Spot(Pick),Card->P+Card->Size*.5),TEXT("drag loose optic from ragdoll backpack onto worn gun")))return;
            Advance();return;
        }
        if(Stage==851)
        {
            const int K=LensKind(int(KitMin));
            if(!Check(W.Worn.Details[Primary].Sight==int(KitMin)&&!C->StockCount(K)&&!W.Spares.Contains(K)&&
                !H->SearchBoard.Tiles.ContainsByPredicate([K](const auto& T){return T.Kind==K;})&&
                C->Rating.Pouches.Num()==2&&P->Rest&&((Ch->WornCode>>26)&3)==int(KitMin),
                TEXT("body fitting changed only the weapon, preserving rig, ragdoll and physical ownership")))return;
            TakeFrame(TEXT("haul-05-equipped"));Advance();return;
        }
        if(Stage==852)
        {
            if(!Check(H->GroundLens&&H->FallenLens&&H->CapturedBody.Get()==P->Rest.Get(),
                TEXT("before second haul the search views show the current body")))return;
            if(!Check(H->GroundLens->ShowOnlyComponents.ContainsByPredicate([&](const auto& Ref){return Ref.Get()==Run->Weathering.Get();}),
                TEXT("initial search includes the correct area's nonblocking ground detail")))return;
            KitOrigin=H->GroundLens->GetComponentLocation();
            ProbeOrigin=C->Position;
            TakeFrame(TEXT("haul-road-before"));
            Advance(860);return;
        }
        if(Stage==860)
        {
            Tap(EKeys::G);
            if(S.MapId){Advance(781);return;}
            // North apron in transfer.py. The asphalt reaches |Y|=400, then
            // lighter paving. Start at the same remains and pull past the line.
            if(!Check(FMath::Abs(C->Position.Y)<250&&P->Rest,TEXT("start the crossing on the actual road")))return;
            const FVector StandAt(115,34,0);
            Move(Ch,C->Position+StandAt);
            // The viewport test sets the view directly. Orient the capsule
            // as well, as the movement axes follow the player, not the eyes.
            Ch->SetActorRotation((-StandAt).Rotation(),ETeleportType::TeleportPhysics);
            SetControlRotation((-StandAt).Rotation());
            Advance();return;
        }
        if(Stage==861||Stage==864)
        {
            if(!P->Rest){Check(false,TEXT("settled joint available before targeting"));return;}
            const auto Hip=P->Rest->GetSocketLocation(TEXT("Pelvis"));
            SetControlRotation((Hip-Ch->FieldEye()).Rotation());
            if(Elapsed<.74)return;
            if(!Check(Run->FindGrip(Grip,Joint)==Subtest&&Joint==TEXT("Pelvis")&&Grip.Equals(Hip,.5)&&
                FVector::Dist2D(Grip,C->Position)<3.,FString::Printf(TEXT("grip on settled pelvis at %s from %s"),
                *Hip.ToString(),*Ch->FootPoint().ToString())))return;
            if(Stage==861){Inject(EKeys::V,true);Advance();return;}
            if(!Check(Run->Near(W)==Subtest&&FVector::Dist2D(Ch->FootPoint(),ProbeOrigin)>400.,
                TEXT("old site out of reach, new location owns the search and grab")))return;
            Tap(EKeys::F);Advance();return;
        }
        if(Stage==862)
        {
            if(Elapsed<.43)return;
            if(!Check(P->Falling&&P->bTowed&&Run->Hauling(),TEXT("second grab restarts the settled ragdoll")))return;
            if(!Check(Ch->GetActorForwardVector().X<-.84,FString::Printf(TEXT("backpedal across the shoulder, body %.1f view %.1f"),
                Ch->GetActorRotation().Yaw,Ch->AimHeading().Yaw)))return;
            Inject(EKeys::S,true);
            Advance();return;
        }
        if(Stage==863)
        {
            // Back out of the west gate before turning past its real side
            // wall (x=-4482 at y=230). Do not relocate either end of the strap.
            const double Turn=FMath::SmoothStep(-4440.,-4340.,Ch->FootPoint().X);
            SetControlRotation(FRotator(-42.,FMath::Lerp(-163.5,-91.,Turn),0));
            if(Elapsed<20&&Run->Hauling()&&C->Position.Y<553)return;
            if(!Check(C->Position.Y>=553&&P->Falling&&P->bTowed&&Run->Hauling()&&C->ClaimedBy==0,
                FString::Printf(TEXT("pulled from asphalt onto paving %s to %s, player %s in %.2f s"),
                *ProbeOrigin.ToString(),*C->Position.ToString(),*Ch->FootPoint().ToString(),Elapsed)))return;
            Inject(EKeys::S,false);Inject(EKeys::V,false);
            TakeFrame(TEXT("haul-paving-release"));Advance(869);return;
        }
        if(Stage==869)
        {
            if(!Check(!P->bTowed&&!Run->Hauling()&&C->ClaimedBy<0,
                FString::Printf(TEXT("release after crossing clears grip and claim (tow=%d run=%d owner=%d)"),
                    int(P->bTowed),int(Run->Hauling()),C->ClaimedBy)))return;
            Advance(868);return;
        }
        if(Stage==868)
        {
            if(Elapsed<1.6f||(!P->Rest&&Elapsed<7.f))return;
            if(!Check(P->Rest&&!P->Falling&&C->Position.Y>525&&C->Position.Y<3000&&C->Rating.Pouches.Num()==2&&
                P->GetActorLocation().Equals(C->Position,.3)&&P->WornLayers[Pack]->LeaderPoseComponent.Get()==P->Rest.Get(),
                TEXT("resting pose, clothes and contents on the paved side")))return;
            Advance(864);return;
        }
        if(Stage==865)
        {
            if(Elapsed<.6f)return;
            const auto* Floor=H->GroundLens.Get();
            const auto* Subject=H->FallenLens.Get();
            if(!Check(Page==EFogPage::Transfer&&SearchId==Subtest&&P->Rest&&Floor&&Subject&&
                H->CapturedBody.Get()==P->Rest.Get()&&Floor->GetComponentTransform().Equals(Subject->GetComponentTransform(),.01)&&
                FMath::IsNearlyEqual(Floor->OrthoWidth,Subject->OrthoWidth,.01f)&&
                FVector::Dist2D(KitOrigin,Floor->GetComponentLocation())>395.&&
                (Floor->GetComponentLocation()+Floor->GetForwardVector()*380.-C->Position).Size2D()<90.,
                TEXT("new body, floor and shadow use the same moved framing")))return;
            const auto* Hit=H->BodyHits.FindByPredicate([&](const auto& Region)
            {
                return Region.Size.X==26&&H->SearchItems.IsValidIndex(Region.Pick)&&
                    SlotOf(H->SearchItems[Region.Pick].Kind)==Pack;
            });
            if(!Check(Hit&&ContextInput(Hit->Pos+Hit->Size*.5,EKeys::LeftMouseButton),
                TEXT("click moved backpack at the projected body pin")))return;
            Advance();return;
        }
        if(Stage==866)
        {
            TakeFrame(TEXT("haul-paving-search"));
            Advance();return;
        }
        if(Stage==867)
        {
            const auto* Floor=H->GroundLens.Get();
            const auto Contains=[Floor](const UPrimitiveComponent* Part)
            {
                return Part&&Floor->ShowOnlyComponents.ContainsByPredicate([Part](const auto& Ref){return Ref.Get()==Part;});
            };
            if(!Check(Floor&&H->LitEquipmentSlot==Pack&&Contains(P->Rest.Get())&&Contains(P->WornLayers[Pack].Get()),
                TEXT("moved pack and its owner registered in the floor capture")))return;
            if(!Check(Contains(Run->Weathering.Get())&&P->Rest->CastShadow,
                FString::Printf(TEXT("map wear layer %d and body shadow %d under the moved selection"),
                    int(Contains(Run->Weathering.Get())),int(P->Rest->CastShadow))))return;
            Tap(EKeys::G);Advance(781);return;
        }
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
