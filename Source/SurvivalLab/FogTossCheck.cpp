#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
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
    auto ArmBurst=[&](int Id,FVector At)
    {
        auto& Cast=S.Flights.AddDefaulted_GetRef();
        Cast.Author=0;Cast.Kind=Id;Cast.At=At;Cast.Fuse=.027f;Cast.bResting=true;
    };
    const bool Active=W.Activity==EFogActivity::Toss;
    const auto IntoLane=FVector::ForwardVector;
    const auto Foot=Ch->FootPoint();
    const auto Eye=Ch->FieldEye();
    if(Elapsed>5.4f){Test(false,TEXT("toss step timed out"));return;}
    switch(Stage)
    {
        case 0:
        {
            if(Elapsed<.86f)return;
            if(!Test(Page==EFogPage::Field&&S.bPractice&&W.bEquipped&&W.Charge==12&&Grid.Rank[Rig]==2&&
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
                Grid.PutPocket(Full,0),TEXT("two single slots occupied once beside the full length magazine")))return;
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
                P.Fetch>.98f&&P.Sling>.98f&&W.Charge==12&&S.Flights.IsEmpty()&&Grid.Pouches.Num()==3,
                TEXT("side button selects the breaker and leaves the safety on")))return;
            if(!Test(T.Model->GetAttachSocketName()==TEXT("Hand_R")&&
                FVector::Dist(Ch->GetMesh()->GetSocketLocation(TEXT("Hand_R")),T.Model->GetComponentLocation())<11.,
                TEXT("visible model follows the right glove")))return;
            Snapshot(TEXT("01-ready"));Inject(EKeys::LeftMouseButton,true);
            Advance();return;
        case 2:
            if(T.Pull<.204f)return;
            if(!Test(P.Pinch>.84f&&T.Tab.IsValid()&&T.Tab->IsVisible()&&T.Swing==0.f&&S.Sent==0,
                TEXT("pulling hand and tab move before release, no rifle fire")))return;
            Snapshot(TEXT("02-tab"));Advance();return;
        case 3:
            if(T.Pull>=.26f&&T.Pull-GetWorld()->GetDeltaSeconds()<.26f)Snapshot(TEXT("02b-lift"));
            if(Elapsed<3.01f)return;
            if(!Test(Active&&P.Wind>.98f&&T.Model.IsValid()&&!T.Tab->IsVisible()&&S.Flights.IsEmpty()&&
                !Run->MoveReserve(Wake,T.Slot)&&W.Charge==12&&W.Link==100,
                TEXT("holding past a full fuse cannot explode or move the reserved item")))return;
            Snapshot(TEXT("03-wind"));Inject(EKeys::LeftMouseButton,false);
            Advance();return;
        case 4:
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights.Num()==1&&W.Charge==12&&T.bFlying&&!T.Model.IsValid()&&S.Flights[0].Model.IsValid()&&
                !S.Flights[0].Model->GetAttachParent()&&S.Flights[0].Velocity.Z>100&&S.Flights[0].Kind==Wake&&
                Grid.Pouches==TArray<int32>{Whitecap,Full}&&Grid.PocketCells==TArray<int32>{4,0}&&S.Sent==0,
                TEXT("one handoff into upward flight, take exactly one cell, keep selected magazine")))return;
            KitPeak=S.Flights[0].Velocity.Size();
            KitOrigin=S.Flights[0].At;
            UE_LOG(LogTemp,Display,TEXT("TOSS_HIGH speed=%.2f hand=%s pitch=%.2f"),KitPeak,*KitOrigin.ToString(),S.Flights[0].Velocity.Rotation().Pitch);
            Snapshot(TEXT("04-release"));Advance();return;
        case 5:
            if(Elapsed<1.47f)return;
            if(!Test(S.Flights.Num()==1&&S.Flights[0].Bounces>0&&S.Flights[0].Model.IsValid()&&!S.Flights[0].Light.IsValid()&&
                S.Flights[0].Age<S.Flights[0].Fuse&&W.Activity==EFogActivity::None&&P.Sling<.05f,
                TEXT("ground contact bounces, with independent timer and recovered rifle")))return;
            Hotkey(EKeys::Tab);
            Advance();return;
        case 6:
            if(Elapsed<1.82f)return;
            if(!Test(S.Flights.IsEmpty()&&Page==EFogPage::Inventory&&W.Link==100&&Grid.Pouches==TArray<int32>{Whitecap,Full},
                TEXT("projectile used its fuse during the live backpack, leaving no duplicate")))return;
            Hotkey(EKeys::Tab);Hotkey(EKeys::H);
            Advance();return;
        case 7:
            if(Elapsed<.86f)return;
            if(!Test(P.HandSide<0&&P.SwitchHands<.01f,TEXT("changed shoulder before low cast")))return;
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            Inject(EKeys::ThumbMouseButton2,true);Inject(EKeys::ThumbMouseButton2,false);Advance();return;
        case 8:
            if(Elapsed<.68f)return;
            if(!Test(T.Kind==Whitecap&&T.Model.IsValid()&&T.Model->GetAttachSocketName()==TEXT("Hand_L"),
                TEXT("other side button selects a real left handed flash prop")))return;
            Snapshot(TEXT("05-left"));Key(EKeys::RightMouseButton);
            Hotkey(EKeys::LeftMouseButton);
            KeyUp(EKeys::RightMouseButton);
            Advance();return;
        case 9:
            if(S.Flights.IsEmpty())return;
            if(!Test(S.Flights.Num()==1&&S.Flights[0].Kind==Whitecap&&S.Flights[0].Velocity.Z<0&&
                S.Flights[0].Velocity.Size()<KitPeak*.67&&Grid.Pouches==TArray<int32>{Full}&&W.Charge==12,
                TEXT("quick click survives the pull animation and goes low without spending ammunition")))return;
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
                W.Charge==12&&Grid.Pouches==TArray<int32>{Full},TEXT("gesture speed increases range and release heading stays locked during follow-through")))return;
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
            ArmBurst(Wake,Foot+FVector(260,0,42));
            Advance();return;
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
