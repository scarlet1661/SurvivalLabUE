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
#if WITH_EDITOR
#include "RidgeGloveCheck.h"
#include "RidgePropShell.h"
namespace
{
    bool TossContact(USkeletalMeshComponent* Mesh,UStaticMeshComponent* Model,bool Left,int Trial,const TCHAR* Name)
    {
        TArray<FVector3f> Skin;
        TArray<int8> Parts;
        if(!RidgeTest::GloveSurface(Mesh,Left,Skin,Parts))return false;
        const auto Local=Mesh->GetComponentTransform().GetRelativeTransform(Model->GetComponentTransform());
        const RidgeTest::FPropShell Shell(Model);
        if(Shell.Faces.IsEmpty())return false;
        double Gap[]={30.,30.,30.,30.,30.,30.},Depth=0.;
        int Seen=0;
        for(int J=0;J<Parts.Num();++J)
        {
            const int D=Parts[J];
            if(D<0||D>=6)continue;
            Seen|=1<<D;
            const FVector X=Local.TransformPosition(FVector(Skin[J]));
            Gap[D]=Shell.Nearest(Shell.Faces,X,Gap[D]);
            Depth=FMath::Max(Depth,Shell.Inset(X));
        }
        UE_LOG(LogTemp,Display,TEXT("TOSS_GRIP %d %s palm=%.2f thumb=%.2f fingers=%.2f %.2f %.2f %.2f depth=%.2f"),
            Trial,Name,Gap[0],Gap[1],Gap[2],Gap[3],Gap[4],Gap[5],Depth);
        return Seen==63&&Depth<.55&&Gap[0]<.2&&Gap[1]<.25&&
            FMath::Max(FMath::Max(Gap[2],Gap[3]),FMath::Max(Gap[4],Gap[5]))<.24;
    }
}
#endif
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
        if(Motion->EvaluatedPose().TabDraw>.001f)
        {
            if(!Test(Gap<.12,TEXT("ring tracks the hooked fingertip throughout moving contact")))return;
#if WITH_EDITOR
            // Check the glove itself too. The wrist calibration above
            // would not notice a missing or displaced index-finger pose.
            TArray<FVector3f> Skin;
            TArray<int8> Digits;
            if(!RidgeTest::GloveSurface(Mesh,PullSide<0,Skin,Digits))
            {Test(false,TEXT("missing glove surface for hook test"));return;}
            const auto Local=Mesh->GetComponentTransform().GetRelativeTransform(T.Tab->GetComponentTransform());
            double Tip=50.;
            for(int J=0;J<Digits.Num();++J)if(Digits[J]==2)
                Tip=FMath::Min(Tip,Local.TransformPosition(FVector(Skin[J])).Size());
            UE_LOG(LogTemp,Display,TEXT("TOSS_TIP cm=%.3f"),Tip);
            // PullTab06 has a 1.10 cm centreline and a 0.12 cm rim.
            if(!Test(Tip<.98,TEXT("skinned index reaches inside the ring")))return;
#endif
        }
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
    // Follow the real keys through a corner. 8..11 use the hand opposite
    // the exposed side, 12..13 close the gap before release.
    const bool Corner=Subtest>=8,Shut=Subtest>=12;
    const int Outward=Subtest%2?-1:1;
    const auto PeekKey=Outward>0?EKeys::E:EKeys::Q;
    if(Stage==67)
    {
        if(Elapsed<.48f)return;
        if(!Test(KitWall.IsValid()&&Ch->ActionDistance<.01f&&P.bFirst&&FMath::Abs(P.Lean)<.01f,
            TEXT("a closed corner does not grant a camera before the body moves")))return;
        Inject(PeekKey,true);
        Advance(62);return;
    }
    if(Stage==68)
    {
        if(Elapsed<.63f)return;
        if(!Test(Ch->ActionDistance<.01f&&P.bFirst&&FMath::Abs(P.Lean)<.01f&&!Active&&KitWall.IsValid(),
            TEXT("release peek and recover the physical eye on both sides")))return;
        KitWall->DestroyComponent();
        ++Subtest;Advance(61);return;
    }
    if(Stage==66)
    {
        if(Elapsed<.14f)return;
        if(!Test(S.Flights.Num()==1&&S.Flights[0].Model.IsValid()&&S.Flights[0].Age>0.f&&
            FVector::Distance(S.Flights[0].At,KitOrigin)>10.,TEXT("released body moves freely past the opening fingers")))return;
        if(Corner)
        {
            const auto Rel=S.Flights[0].At-Foot;
            UE_LOG(LogTemp,Display,TEXT("CORNER_EXIT %d x=%.1f edge=%.1f camera=%.1f"),Subtest,Rel.X,Outward*Rel.Y-22.,Ch->ActionDistance);
            if(!Test(Rel.X>82&&Rel.Y*Outward>26&&S.Flights[0].Velocity.X>300&&Ch->ActionDistance>60,
                TEXT("free prop passes the edge without bounce during follow-through")))return;
            Inject(PeekKey,false);
        }
        // Only the extra handoff probes stop here. The three live
        // casts and the independent impact tests still run to completion.
        S.Flights[0].Model->DestroyComponent();
        S.Flights.Reset();
        if(Corner){Advance(68);return;}
        ++Subtest;Advance(61);return;
    }
    if(Stage>=60&&Stage<=65)
    {
        const bool Left=(Subtest&1)==0,Low=(Subtest&2)!=0,White=(Subtest&4)!=0;
        const auto Item=White?Whitecap:Wake;
        auto Capture=[&](const TCHAR* Phase)
        {
            TakeFrame(FString::Printf(TEXT("cast-%d-%s"),Subtest,Phase));
        };
        if(Stage==60||Stage==61)
        {
            if(Elapsed<.9f||!S.Flights.IsEmpty()||W.Condition.Sim.S.Dazzle>.01)return;
            if(!Test(!Active&&P.Fetch<.01f&&P.Sling<.01f&&Grid.Pouches==TArray<int32>{RifleFull}&&W.Link==100,
                TEXT("follow through clears hands and inventory once")))return;
            if(Subtest==8&&Stage==61){Advance(14);return;}
            if(Subtest>=14){Advance(69);return;}
            SetControlRotation(FRotator::ZeroRotator);
            if((P.HandSide<0)!=Left)Hotkey(EKeys::H);
            if(Corner)
            {
                auto* Edge=NewObject<UStaticMeshComponent>(Run,NAME_None,RF_Transient);
                KitWall=Edge;
                Edge->SetMobility(EComponentMobility::Movable);
                Edge->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
                Edge->SetWorldScale3D(FVector(.20,2.24,2.32));
                Edge->SetWorldLocation(Foot+FVector(68,-90*Outward,110));
                Edge->SetCanEverAffectNavigation(false);
                Edge->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Edge->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
                Edge->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Edge->RegisterComponent();
                Advance(67);return;
            }
            Advance();return;
        }
        if(Stage==62)
        {
            if(Elapsed<.72f)return;
            if(!Test((P.HandSide<0)==Left&&P.SwitchHands<.01f&&Grid.PutPocket(Item,3),
                TEXT("selected shoulder and a single physical quick slot")))return;
            if(Corner)
            {
                if(!Test(KitWall.IsValid()&&P.Lean*Outward>.96f&&!P.bFirst&&Ch->ActionDistance>55&&
                    Outward*(Eye.Y-Foot.Y)>26&&Ch->LastCam.Z<=Eye.Z,
                    TEXT("real lean reveals the edge before pulling back the camera")))return;
                Capture(TEXT("peek"));
            }
            Hotkey(White?EKeys::Six:EKeys::Five);
            if(Low)Key(EKeys::K);
            if(!Test(W.Activity==EFogActivity::Toss,TEXT("enter toss through field keyboard")))return;
            Advance();return;
        }
        if(!Motion){Test(false,TEXT("missing evaluated glove pose"));return;}
        const auto& Visible=Motion->EvaluatedPose();
        if(Stage==63)
        {
            if(!T.Model.IsValid()||!T.Model->IsVisible())return;
            if(!bObserved)
            {
                UE_LOG(LogTemp,Display,TEXT("TOSS_PICK %d fetch=%.3f sling=%.3f"),Subtest,Visible.Fetch,Visible.Sling);
                if(!Test(Ch->GetMesh()->GetMorphTarget(Left?TEXT("Enclose_L"):TEXT("Enclose_R"))>.95f,
                         TEXT("grip closes by the first visible pickup frame")))return;
                Capture(TEXT("pickup"));bObserved=true;
            }
            if(Elapsed<.62f)return;
            if(!Test(T.Kind==Item&&T.bLow==Low&&T.Model->GetAttachSocketName()==(Left?TEXT("Hand_L"):TEXT("Hand_R"))&&
               T.Tab.IsValid()&&T.Tab->IsVisible()&&Grid.Pouches.Num()==2,TEXT("item and separate ring on selected glove, reserved")))return;
#if WITH_EDITOR
            if(!Test(TossContact(Ch->GetMesh(),T.Model.Get(),Left,Subtest,TEXT("ready")),TEXT("throw glove measured")))return;
#endif
            Key(EKeys::J);Advance();return;
        }
        if(Stage==64)
        {
            if(!bObserved&&Visible.Pinch>.99f&&Visible.TabDraw>.14f)
            {
                Hotkey(EKeys::H);
                if(!Test((Visible.HandSide<0)==Left&&P.SwitchHands<.01f&&T.Model.IsValid(),
                    TEXT("shoulder key cannot teleport an occupied throwing hand")))return;
                Capture(TEXT("pull"));bObserved=true;
            }
            if(Elapsed<.54f)return;
            if(!Test(bObserved&&T.Tab.IsValid()&&!T.Tab->IsVisible()&&T.Model.IsValid()&&T.Model->IsVisible()&&
                !T.bFlying&&S.Flights.IsEmpty()&&Grid.Pouches.Num()==2,TEXT("visible pull before held pose without early throw")))return;
            Capture(TEXT("wind"));
            if(Corner)
            {
                KitOrigin=T.Model->GetComponentLocation();
                UE_LOG(LogTemp,Display,TEXT("CORNER_WIND %d hold=%.2f lens=%.1f"),Subtest,Outward*(KitOrigin.Y-Eye.Y),Ch->ActionDistance);
                if(!Test(KitWall.IsValid()&&Ch->ActionDistance>55&&!P.bFirst&&P.Lean*Outward>.95f,
                    TEXT("holding the ring through windup retains the legal view")))return;
                if(Shut)KitWall->SetWorldLocation(Foot+FVector(45,0,110));
            }
            KeyUp(EKeys::J);if(Low)KeyUp(EKeys::K);
            Advance();return;
        }
        if(Shut)
        {
            // Sample a full camera update before the arm can complete its swing.
            if(Elapsed>.075f&&!bObserved)
            {
                if(!Test(Ch->ActionDistance<.01f&&P.bFirst&&S.Flights.IsEmpty(),
                    TEXT("closing cover cuts off the over-shoulder view before release")))return;
                bObserved=true;
            }
            if(Elapsed<.32f)return;
            if(!Test(bObserved&&!Active&&S.Flights.IsEmpty()&&Ch->ActionDistance<.01f&&P.bFirst&&Grid.Pouches.Num()==2&&
                Grid.Pouches[1]==Item&&Grid.PocketCells[1]==3&&!T.Model.IsValid(),
                TEXT("occluded arm retracts the camera and preserves the exact unused item")))return;
            Capture(TEXT("closed"));
            Grid.RemovePocket(1);Inject(PeekKey,false);Advance(68);return;
        }
        if(S.Flights.IsEmpty())return;
        const auto& Shot=S.Flights[0];
        if(Corner)
        {
            const double Cross=Outward*(Shot.At.Y-KitOrigin.Y);
            UE_LOG(LogTemp,Display,TEXT("CORNER_RELEASE %d cross=%.2f fromEye=%.2f camera=%.1f"),
                Subtest,Cross,Outward*(Shot.At.Y-Eye.Y),Ch->ActionDistance);
            if(!Test(Cross>18.&&Outward*(Shot.At.Y-Eye.Y)>2.&&Ch->ActionDistance>55,
                TEXT("opposite wrist sweeps past the sight line in the direction of the opening")))return;
        }
        UE_LOG(LogTemp,Display,TEXT("TOSS_RELEASE %d swing=%.3f open=%.3f pitch=%.3f age=%.3f"),
            Subtest,T.Swing,Visible.OpenPalm,Visible.PitchOut,Shot.Age);
        if(!Test((Visible.HandSide<0)==Left&&Visible.OpenPalm>=.82f&&Visible.PitchOut>.68f&&Visible.Pinch<.01f&&
            Ch->GetMesh()->GetMorphTarget(Left?TEXT("Enclose_L"):TEXT("Enclose_R"))<.19f,
            TEXT("visible fingers have opened on the first flight frame")))return;
        if(!Test(Shot.Kind==Item&&Shot.Model.IsValid()&&Shot.At.Equals(Shot.Model->GetComponentLocation(),.1)&&
            !Shot.Model->GetAttachParent()&&T.bFlying&&!T.Model.IsValid()&&!T.Tab.IsValid()&&S.Flights.Num()==1&&
            (Shot.Velocity.Z<0.)==Low&&Grid.Pouches.Num()==1,TEXT("detached once and follows chosen arc")))return;
        Capture(TEXT("open"));
        KitOrigin=Shot.At;
        Advance(66);return;
    }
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
            Subtest=0;Advance(61);return;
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
            // Keep the clear-weather rival sequence at its established
            // world time. Corner inputs can now take as long as required.
            Subtest=8;Advance(60);return;
        case 69:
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
