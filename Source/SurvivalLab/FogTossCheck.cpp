#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FogRun.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::TossBench()
{
    using namespace FogStore;
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Run||!Run->bReady)return;
    auto& S=Run->R();
    auto& W=Run->Player();
    auto& Grid=W.Worn;
    auto& T=W.Toss;
    const auto& P=Ch->Pose;
    auto Test=[&](bool Ok,const TCHAR* Note)
    {
        Require(Ok,Note);
        if(!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("TOSS_FAIL stage=%d page=%d age=%.3f pull=%.3f swing=%.3f slot=%d count=%d flying=%d link=%.1f flash=%.2f"),
                Stage,int(Page),T.Age,T.Pull,T.Swing,T.Slot,Grid.Pouches.Num(),S.Flights.Num(),W.Link,W.Condition.Sim.S.Dazzle);
            EndBench();
        }
        return Ok;
    };
    auto Snapshot=[&](const TCHAR* Stem){TakeFrame(FString(TEXT("toss-"))+Stem);};
    // Sample the rendered index pad against the separate moving ring.
    // The request timeline can lead the evaluated skeleton by one frame.
    const auto* Motion=Cast<USilverMotion>(Ch->GetMesh()->GetAnimInstance());
    if(W.Activity==EFogActivity::Toss&&T.Tab.IsValid()&&T.Tab->IsVisible()&&Motion&&Motion->EvaluatedPose().Pinch>.99f)
    {
        const float PullSide=-Motion->EvaluatedPose().HandSide;
        const FName Bone=PullSide>0?TEXT("Hand_R"):TEXT("Hand_L");
        auto* Mesh=Ch->GetMesh();
        const auto& Ref=Mesh->GetSkinnedAsset()->GetRefSkeleton();
        const int32 Id=Ref.FindBoneIndex(Bone);
        if(!Test(Id>=0,TEXT("hand bone for pulling the ring exists")))return;
        FQuat Bind=FQuat::Identity;
        for(int32 I=Id;I>=0;I=Ref.GetParentIndex(I))Bind=Ref.GetRefBonePose()[I].GetRotation()*Bind;
        auto Hand=Mesh->GetSocketTransform(Bone);
        Hand.SetRotation(Hand.GetRotation()*Bind.Inverse());
        // Midpoint of the two contacting loops measured on the exported Hook hand.
        const auto Pad=Hand.TransformPosition(FVector(3.355,-PullSide*4.695,-11.68));
        const double Gap=FVector::Dist(Pad,T.Tab->GetComponentLocation());
        if(PullSide>0)++ProbeOrigin.X;
        else ++ProbeOrigin.Y;
        UE_LOG(LogTemp,Display,TEXT("TOSS_HOOK hand=%.0f pull=%.4f gap=%.3f"),PullSide,T.Pull,Gap);
        if(!Test(Gap<1.1,TEXT("index pad stays inside the visible ring during the pull")))return;
    }
    auto ArmBurst=[&](int Id,FVector At)
    {
        auto& Cast=S.Flights.AddDefaulted_GetRef();
        Cast.Author=0;Cast.Kind=Id;Cast.At=At;Cast.Fuse=.027f;Cast.bResting=true;
    };
    const bool Active=W.Activity==EFogActivity::Toss;
    const auto* Readout=Cast<ARidgeHUD>(GetHUD());
    const auto IntoLane=FVector::ForwardVector;
    const auto Foot=Ch->FootPoint();
    const auto Eye=Ch->FieldEye();
    auto Place=[](ARidgeCharacter* Body,const FVector& At,double Yaw)
    {
        auto* Move=Body->GetCharacterMovement();
        Body->Modifiers(false,false,0,0,false);
        Body->SetPosture(ERidgeStance::Standing,false);
        Move->StopMovementImmediately();
        Body->SetActorLocationAndRotation(At+FVector(0,0,95),FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Body->GetController()->SetControlRotation(FRotator(0,Yaw,0));
        Move->SetMovementMode(MOVE_Walking);
        Move->bForceNextFloorCheck=true;
    };
    if(Elapsed>5.4f){Test(false,TEXT("toss step timed out"));return;}
    switch(Stage)
    {
        case 0:
        {
            if(Elapsed<.86f)return;
            ProbeOrigin=FVector::ZeroVector;
            if(!Test(Page==EFogPage::Field&&S.bPractice&&W.bEquipped&&W.Charge==30&&Grid.Rank[Rig]==2&&
                Run->FieldSounds.Contains(TEXT("flashcast"))&&Run->FieldSounds.Contains(TEXT("wakecast")),
                TEXT("practice kit and field sounds, no profile changes")))return;
            for(auto& Other:S.Runners)if(Other.Id)
            {
                if(auto* AI=Other.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
                Other.NextPlan=1.e5f;
            }
            SetControlRotation(FRotator::ZeroRotator);
            Grid.Pouches.Reset();Grid.PocketCells.Reset();
            if(!Test(W.ChangeBagPiece(Wake,1)&&W.ChangeBagPiece(Whitecap,1),TEXT("seed loose pieces in real backpack")))return;
            Run->ApplyCargo(W);
            Hotkey(EKeys::Five);
            if(!Test(W.Activity==EFogActivity::None&&W.BagPieces(Wake)==1,TEXT("bag-only grenade cannot be fired as a shortcut")))return;
            if(!Test(Run->MoveReserve(Wake,-1,-1,nullptr,3)&&Run->MoveReserve(Whitecap,-1,-1,nullptr,4)&&
                !W.BagPieces(Wake)&&!W.BagPieces(Whitecap)&&Grid.PocketCells==TArray<int32>{3,4}&&
                Grid.PutPocket(RifleFull,0),TEXT("two single slots occupied once beside the full length magazine")))return;
            Hotkey(EKeys::Six);
            if(!Test(T.Kind==Whitecap&&T.Slot==1&&T.Cell==4,TEXT("fallback key picks exact second slot")))return;
            Hotkey(EKeys::Tab);
            if(!Test(Page==EFogPage::Inventory&&W.Activity==EFogActivity::None&&Grid.Pouches.Num()==3&&
                !T.Model.IsValid()&&!T.Tab.IsValid(),TEXT("Tab cancels unthrown item and cleans both props")))return;
            Hotkey(EKeys::Tab);
            Key(EKeys::MiddleMouseButton);Key(EKeys::RightMouseButton);
            if(!Test(Ch->bSingleAim&&W.Activity==EFogActivity::None,TEXT("single hand combination still aims the rifle")))return;
            KeyUp(EKeys::MiddleMouseButton);KeyUp(EKeys::RightMouseButton);
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            MessageEnd=0;
            Inject(EKeys::ThumbMouseButton,true);Inject(EKeys::ThumbMouseButton,false);
            Advance();return;
        }
        case 1:
            if(Elapsed<.75f)return;
            if(!Test(Active&&T.Kind==Wake&&T.Cell==3&&T.Model.IsValid()&&T.Model->IsVisible()&&T.Tab.IsValid()&&T.Tab->IsVisible()&&
                P.Fetch>.98f&&P.Sling>.98f&&W.Charge==30&&S.Flights.IsEmpty()&&Grid.Pouches.Num()==3,
                TEXT("side button selects the breaker and leaves the safety on")))return;
            if(!Test(T.Model->GetAttachSocketName()==TEXT("Hand_R")&&
                FVector::Dist(Ch->GetMesh()->GetSocketLocation(TEXT("Hand_R")),T.Model->GetComponentLocation())<11.,
                TEXT("visible model follows the right glove")))return;
            if(!Test(Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_R"))>.96f&&Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_L"))<.02f&&
                Ch->GetMesh()->GetMorphTarget(TEXT("Grip_R"))<.035f&&Ch->GetMesh()->GetMorphTarget(TEXT("Cradle_R"))<.035f,
                TEXT("right hand wraps the round item without stacking rifle or magazine grips")))return;
            if(!Test(Readout&&Readout->OnscreenCount==1&&Readout->OnscreenModel==Model(Wake)&&
                Readout->OnscreenFeed==TEXT("高抛")&&!Readout->OnscreenTicks,
                TEXT("ready HUD counts only the selected throwable once and hides the rifle")))return;
            Snapshot(TEXT("01-ready"));Inject(EKeys::LeftMouseButton,true);
            Advance();return;
        case 2:
            if(T.Pull<.204f)return;
            if(!Test(P.Pinch>.84f&&T.Tab.IsValid()&&T.Tab->IsVisible()&&T.Swing==0.f&&S.Sent==0,
                TEXT("pulling hand and tab move before release, no rifle fire")))return;
            if(!Test(Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_R"))>.96f&&Ch->GetMesh()->GetMorphTarget(TEXT("Hook_L"))>.85f,
                TEXT("support fingers pull while the opposite thumb keeps contact")))return;
            Snapshot(TEXT("02-tab"));Advance();return;
        case 3:
            if(T.Pull>=.26f&&T.Pull-GetWorld()->GetDeltaSeconds()<.26f)Snapshot(TEXT("02b-lift"));
            if(Elapsed<3.01f)return;
            if(!Test(Active&&P.Wind>.98f&&T.Model.IsValid()&&!T.Tab->IsVisible()&&S.Flights.IsEmpty()&&
                !Run->MoveReserve(Wake,T.Slot)&&W.Charge==30&&W.Link==100,
                TEXT("holding past a full fuse cannot explode or move the reserved item")))return;
            Snapshot(TEXT("03-wind"));Inject(EKeys::LeftMouseButton,false);
            Advance();return;
        case 4:
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights.Num()==1&&W.Charge==30&&T.bFlying&&!T.Model.IsValid()&&S.Flights[0].Model.IsValid()&&
                !S.Flights[0].Model->GetAttachParent()&&S.Flights[0].Velocity.Z>100&&S.Flights[0].Kind==Wake&&
                Grid.Pouches==TArray<int32>{Whitecap,RifleFull}&&Grid.PocketCells==TArray<int32>{4,0}&&S.Sent==0,
                TEXT("one handoff into upward flight, take exactly one cell, keep selected magazine")))return;
            KitPeak=S.Flights[0].Velocity.Size();
            KitOrigin=S.Flights[0].At;
            UE_LOG(LogTemp,Display,TEXT("TOSS_HIGH speed=%.2f hand=%s pitch=%.2f"),KitPeak,*KitOrigin.ToString(),S.Flights[0].Velocity.Rotation().Pitch);
            Snapshot(TEXT("04-release"));Advance();return;
        case 5:
            if(Elapsed<1.47f)return;
            if(!Test(Readout&&Readout->OnscreenCount==30&&Readout->OnscreenTicks==30&&
                Readout->OnscreenModel!=Model(Wake),TEXT("weapon display returns with the unchanged magazine")))return;
            if(!Test(S.Flights.Num()==1&&S.Flights[0].Bounces>0&&S.Flights[0].Model.IsValid()&&!S.Flights[0].Light.IsValid()&&
                S.Flights[0].Age<S.Flights[0].Fuse&&W.Activity==EFogActivity::None&&P.Sling<.05f,
                TEXT("ground contact bounces, with independent timer and recovered rifle")))return;
            if(!Test(Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_R"))<.01f&&Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_L"))<.01f&&
                Ch->GetMesh()->GetMorphTarget(TEXT("Hook_R"))<.01f&&Ch->GetMesh()->GetMorphTarget(TEXT("Hook_L"))<.01f,
                TEXT("both hands release the round hold after throwing")))return;
            Hotkey(EKeys::Tab);
            Advance();return;
        case 6:
            if(Elapsed<1.82f)return;
            if(!Test(S.Flights.IsEmpty()&&Page==EFogPage::Inventory&&W.Link==100&&Grid.Pouches==TArray<int32>{Whitecap,RifleFull},
                TEXT("projectile used its fuse during the live backpack, leaving no duplicate")))return;
            Hotkey(EKeys::Tab);Hotkey(EKeys::H);
            Advance();return;
        case 7:
            if(Elapsed<.86f)return;
            if(!Test(P.HandSide<0&&P.SwitchHands<.01f,TEXT("changed shoulder before low cast")))return;
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            Inject(EKeys::ThumbMouseButton2,true);Inject(EKeys::ThumbMouseButton2,false);Advance();return;
        case 8:
            if(Elapsed>.42f&&!T.bLow)Key(EKeys::RightMouseButton);
            if(Elapsed<.68f)return;
            if(!Test(T.Kind==Whitecap&&T.Model.IsValid()&&T.Model->GetAttachSocketName()==TEXT("Hand_L"),
                TEXT("other side button selects a real left handed flash prop")))return;
            if(!Test(Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_L"))>.96f&&Ch->GetMesh()->GetMorphTarget(TEXT("Enclose_R"))<.02f&&
                Ch->GetMesh()->GetMorphTarget(TEXT("Grip_L"))<.035f,TEXT("flash prop uses the mirrored wrap on the left hand")))return;
            if(!Test(Readout&&Readout->OnscreenCount==1&&Readout->OnscreenModel==Model(Whitecap)&&
                Readout->OnscreenFeed==TEXT("低抛")&&!Readout->OnscreenTicks,
                TEXT("left-handed flash prop and low arc update together")))return;
            Snapshot(TEXT("05-left"));
            Hotkey(EKeys::LeftMouseButton);
            KeyUp(EKeys::RightMouseButton);
            Advance();return;
        case 9:
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights.Num()==1&&S.Flights[0].Kind==Whitecap&&S.Flights[0].Velocity.Z<0&&
                S.Flights[0].Velocity.Size()<KitPeak*.67&&Grid.Pouches==TArray<int32>{RifleFull}&&W.Charge==30,
                TEXT("quick click survives the pull animation and goes low without spending ammunition")))return;
            if(!Test(ProbeOrigin.X>=1&&ProbeOrigin.Y>=1,TEXT("both hands sampled against the moving tab before release")))return;
            UE_LOG(LogTemp,Display,TEXT("TOSS_LOW speed=%.2f hand=%s pitch=%.2f"),S.Flights[0].Velocity.Size(),*S.Flights[0].At.ToString(),S.Flights[0].Velocity.Rotation().Pitch);
            KitMin=0.f;
            Advance();return;
        case 10:
            KitMin=FMath::Max(KitMin,float(W.Condition.Sim.S.Dazzle));
            if(Elapsed<1.62f+1.1f)return;
            if(!Test(KitMin>.12f&&KitMin<1.0f,TEXT("rolling a flash down the open lane produces a short, bounded exposure")))return;
            if(!Test(S.Flights.IsEmpty()&&W.Link==100&&W.Condition.Sim.S.Dazzle<=.01,TEXT("distant whitecap clears without a wound")))return;
            if(!Test(Grid.PutPocket(Whitecap,3),TEXT("make second throw available for input sweep")))return;
            Hotkey(EKeys::Six);Key(EKeys::J);Advance();return;
        case 11:
            if(Elapsed<1.02f)return;
            if(Elapsed<1.14f){SetControlRotation(FRotator(0,(Elapsed-1.02)*345.,0));return;}
            KeyUp(EKeys::J);Advance();return;
        case 12:
            if(Elapsed<.069f)return;
            SetControlRotation(FRotator::ZeroRotator);
            Advance();return;
        case 13:
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights[0].Velocity.Size()>KitPeak*1.24&&S.Flights[0].Velocity.Rotation().Yaw>17.&&
                W.Charge==30&&Grid.Pouches==TArray<int32>{RifleFull},TEXT("gesture speed increases range and release heading stays locked during follow-through")))return;
            UE_LOG(LogTemp,Display,TEXT("TOSS_SWEEP speed=%.2f yaw=%.2f"),S.Flights[0].Velocity.Size(),S.Flights[0].Velocity.Rotation().Yaw);
            Advance();return;
        case 14:
        {
            if(Elapsed<2.2f)return;
            if(!Test(S.Flights.IsEmpty()&&W.Link==100&&!W.Condition.Sim.S.Bleeding(),TEXT("prepare controlled exposure with no injury")))return;
            auto* Wall=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
            Wall->ComponentTags.Add(TEXT("TossCheckWall"));
            Wall->SetBoxExtent(FVector(8,96,113));
            Wall->SetWorldLocation(Foot+FVector(101,0,105));
            Wall->SetCanEverAffectNavigation(false);
            Wall->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Wall->RegisterComponent();
            ArmBurst(Whitecap,Eye+IntoLane*190.);
            ArmBurst(Wake,Foot+FVector(210,0,35));
            Advance();return;
        }
        case 15:
        {
            if(Elapsed<.36f)return;
            if(!Test(S.Flights.IsEmpty()&&W.Link==100&&!W.Condition.Sim.S.Bleeding()&&W.Condition.Sim.S.Dazzle==0.,
                TEXT("solid wall blocks both exposures")))return;
            const auto Walls=Run->GetComponentsByTag(UBoxComponent::StaticClass(),TEXT("TossCheckWall"));
            if(!Test(Walls.Num()==1,TEXT("single test occluder restored")))return;
            Walls[0]->DestroyComponent();
            ArmBurst(Whitecap,Eye-IntoLane*109.);
            Advance();return;
        }
        case 16:
            if(Elapsed<.12f)return;
            KitMin=W.Condition.Sim.S.Dazzle;
            if(!Test(KitMin>0&&KitMin<.8f&&W.Link==100,TEXT("turning away attenuates light without HP damage")))return;
            ArmBurst(Whitecap,Eye+IntoLane*109.);
            Advance();return;
        case 17:
            if(Elapsed<.15f)return;
            if(!Test(W.Condition.Sim.S.Dazzle>1.5&&W.Condition.Sim.S.Dazzle>KitMin*2.5&&W.Link==100&&
                !W.Condition.Sim.S.Bleeding(),TEXT("facing flash feeds clinical vision state only")))return;
            Snapshot(TEXT("06-wash"));Advance();return;
        case 18:
            if(Elapsed<2.45f)return;
            if(!Test(W.Condition.Sim.S.Dazzle==0&&W.Link==100,TEXT("glare fully clears on clinical clock")))return;
            if(!Test(S.Runners.IsValidIndex(1)&&S.Runners[1].Body.IsValid()&&S.Runners[1].Pilot.IsValid()
                &&S.Cache(4)&&S.Cache(4)->StockCount(Whitecap)==1,TEXT("a living rival and one finite flash at the fifth field box")))return;
            ProbeOrigin=Foot;
            {
                auto& Other=S.Runners[1];
                // Use the actual supply case. The gear must come from its
                // completed search, not a copy granted by the tactical layer.
                Other.Worn.Pouches.Reset();
                Other.Worn.PocketCells.Reset();
                Other.Target=4;
                Place(Other.Body.Get(),Run->Spot(4)-IntoLane*128.,0);
            }
            Advance(30);return;
        case 30:
        {
            if(Elapsed<.4f)return;
            auto& Other=S.Runners[1];
            if(!Test(Run->Near(Other)==4&&Other.Body->GetCharacterMovement()->IsMovingOnGround()&&
                !S.Cache(4)->bSearched,TEXT("rival reaches real unopened box on foot")))return;
            Run->Use(1);
            if(!Test(Other.Activity==EFogActivity::Search&&Other.Worn.Pouches.IsEmpty()&&
                S.Cache(4)->StockCount(Whitecap)==1,TEXT("search time cannot be skipped by rival")))return;
            Advance();return;
        }
        case 31:
        {
            auto& Other=S.Runners[1];
            auto* Bin=S.Cache(4);
            if(!Bin->bSearched||Other.Activity!=EFogActivity::None)return;
            if(Bin->StockCount(Whitecap))Run->Use(1);
            if(!Test(Other.Worn.Pouches==TArray<int32>{Whitecap}&&!Other.BagPieces(Whitecap)&&
                Bin->StockCount(Whitecap)==0,TEXT("rival moves the single searched throw into a real pocket")))return;
            Other.Target=INDEX_NONE;
            // Real map floor, not an invisible raised test plane.
            KitOrigin=FVector(-525,0,0);
            Place(Ch,KitOrigin,0);
            Place(Other.Body.Get(),KitOrigin+IntoLane*1050.,180);
            auto* AI=Other.Pilot.Get();
            AI->SetActorTickEnabled(true);AI->Watch();
            // Keep the clear interval long enough to measure loss of the
            // first contact independently of the next reaction.
            AI->ReactionSeconds=.45f;
            KitMin=Other.Charge;
            Advance();return;
        }
        case 32:
        {
            auto& Other=S.Runners[1];
            auto* AI=Other.Pilot.Get();
            if(!AI->HasContact())return;
            if(!Test(Other.Charge==KitMin&&Other.Activity==EFogActivity::None,TEXT("rival initially sees but waits for reaction")))return;
            ArmBurst(Whitecap,Other.Body->FieldEye()-IntoLane*86.);
            Advance();return;
        }
        case 33:
        {
            auto& Other=S.Runners[1];
            if(Elapsed<.2f)return;
            if(!Test(Other.Condition.Sim.S.Dazzle>1.5&&!Other.Pilot->HasContact()&&
                Other.Activity==EFogActivity::None,TEXT("flash erases live contact even for a stationary observer")))return;
            KitPeak=Other.Pilot->GetControlRotation().Yaw;
            Place(Ch,KitOrigin+FVector(0,237,0),0);
            auto* Screen=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
            Screen->SetBoxExtent(FVector(14,260,167));
            Screen->SetWorldLocation(KitOrigin+FVector(545,120,167));
            Screen->SetCollisionProfileName(TEXT("BlockAll"));
            Screen->SetCanEverAffectNavigation(false);
            Screen->ComponentTags.Add(TEXT("SightDivider"));
            Screen->RegisterComponent();
            Advance();return;
        }
        case 34:
        {
            auto& Other=S.Runners[1];
            if(Elapsed<1.f)return;
            if(!Test(!Other.Pilot->HasContact()&&Other.Charge==KitMin&&
                FMath::Abs(FMath::FindDeltaAngleDegrees(double(KitPeak),Other.Pilot->GetControlRotation().Yaw))<.2,
                TEXT("dazzled observer cannot turn with a hidden change in position")))return;
            Advance(40);return;
        }
        case 40:
        {
            auto& Other=S.Runners[1];
            if(Other.Condition.Sim.S.Dazzle>0.)return;
            if(!Test(!Other.Pilot->HasContact()&&Other.Charge==KitMin&&Other.Activity==EFogActivity::None&&
                Ch->GetCharacterMovement()->IsMovingOnGround()&&Other.Body->GetCharacterMovement()->IsMovingOnGround(),
                TEXT("map floor under both actors, full vision recovery cannot reveal a player behind cover")))return;
            const auto Shields=Run->GetComponentsByTag(UBoxComponent::StaticClass(),TEXT("SightDivider"));
            if(!Test(Shields.Num()==1,TEXT("sight divider intact until physical obstruction removed")))return;
            Shields[0]->DestroyComponent();
            Advance(35);return;
        }
        case 35:
        {
            auto& Other=S.Runners[1];
            if(!Other.Pilot->HasContact())return;
            if(!Test(Other.Condition.Sim.S.Dazzle<=.28&&Other.Activity==EFogActivity::None&&Other.Charge==KitMin,
                TEXT("fresh sighting requires a second reaction after glare")))return;
            Advance();return;
        }
        case 36:
        {
            auto& Other=S.Runners[1];
            if(Other.Activity!=EFogActivity::Toss)return;
            if(!Test(Elapsed>=.30f&&Other.Toss.Kind==Whitecap&&Other.Toss.Model.IsValid()&&!Other.Toss.bReleased&&
                Other.Worn.Pouches.Num()==1&&Other.Charge==KitMin,TEXT("rival uses the same held prop after a new response interval")))return;
            Advance();return;
        }
        case 37:
        {
            auto& Other=S.Runners[1];
            if(Elapsed<.69f)return;
            if(!Test(Other.Toss.Tab.IsValid()&&Other.Toss.Model.IsValid()&&Other.Toss.Model->IsVisible()&&
                Other.Body->Pose.Fetch>.96f&&Other.Body->Pose.Pinch>.35f&&Other.Worn.Pouches.Num()==1&&
                S.Flights.IsEmpty(),TEXT("other-view hands telegraph a real, interruptible pull before spend")))return;
            if(!Test(Other.Body->GetMesh()->GetMorphTarget(Other.Body->Pose.HandSide>0?TEXT("Enclose_R"):TEXT("Enclose_L"))>.9f,
                TEXT("observed throw uses the same enclosing glove as first person")))return;
            Snapshot(TEXT("07-other"));
            Advance();return;
        }
        case 38:
        {
            auto& Other=S.Runners[1];
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights.Num()==1&&S.Flights[0].Author==1&&S.Flights[0].Kind==Whitecap&&
                S.Flights[0].Velocity.X< -850.&&Other.Charge==KitMin&&Other.Worn.Pouches.IsEmpty()&&
                W.Link==100&&W.Tags==0,TEXT("opponent spends only the recovered item, launches toward the new sightline")))return;
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);
            Place(Ch,ProbeOrigin,0);
            Advance();return;
        }
        case 39:
            if(Elapsed<2.25f)return;
            if(!Test(S.Flights.IsEmpty()&&S.Runners[1].Worn.Pouches.IsEmpty()&&W.Link==100,
                TEXT("spent cast does not return on recovery")))return;
            ArmBurst(Wake,Foot+FVector(260,0,42));
            Advance(19);return;
        case 19:
            if(Elapsed<.17f)return;
            if(!Test(W.IsActive()&&W.Link<100&&W.Condition.Sim.S.Bleeding()&&W.Tags==0&&W.LastFamily==-2,
                TEXT("a close blast causes real wound, bleeding and self damage without kill credit")))return;
            ArmBurst(Wake,Foot+FVector(12,0,25));
            Advance();return;
        case 20:
            if(Elapsed<.17f)return;
            if(!Test(S.bEnded&&W.Link==0&&W.Tags==0&&W.Outcome==EFogOutcome::Lost&&W.FallPush.Size()>100.&&
                Run->ShowingLoss()&&Voyage()->Slot<0,TEXT("lethal exposure enters existing ragdoll and leaves player save untouched")))return;
            EndBench();return;
    }
}
#endif
