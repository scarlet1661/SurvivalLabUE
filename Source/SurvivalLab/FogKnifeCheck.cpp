#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::BladeBench()
{
    using namespace FogStore;
    auto* Ch=Runner();
    auto* Run=Fog();
    auto& S=Run->R();
    auto& W=Run->Player();
    const auto& P=Ch->Pose;
    auto Check=[&](bool Passed,const FString& Line)
    {
        Require(Passed,Line);
        if(!Passed)
        {
            UE_LOG(LogTemp,Error,TEXT("BLADE_FAIL stage=%d page=%d out=%d return=%d hand=%.1f draw=%.2f sling=%.2f phase=%.2f rounds=%d hits=%d"),
                Stage,int(Page),int(Ch->bKnifeOut),int(Ch->bReturnFromKnife),P.HandSide,P.Blade,P.Sling,P.BladeSwing,W.Charge,S.Hits);
            EndBench();
        }
        return Passed;
    };
    auto Tap=[&](FKey Key){Inject(Key,true);Inject(Key,false);};
    auto Grip=[&](const TCHAR* Hand)
    {
        auto* Part=Ch->KnifeProp.Get();
        return Part&&Part->IsVisible()&&Part->GetAttachParent()==Ch->GetMesh()&&
            Part->GetAttachSocketName()==FName(Hand)&&Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
            FVector::Dist(Part->GetComponentLocation(),Ch->GetMesh()->GetSocketLocation(Hand))<18.;
    };
    auto CheckPreview=[&](const TCHAR* Hand)
    {
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H&&H->Stand&&H->StandKnife&&H->FitLens&&H->StandKnife->IsVisible()&&
            H->StandKnife->GetAttachParent()==H->Stand&&H->StandKnife->GetAttachSocketName()==FName(Hand)&&
            H->StandKnife->GetStaticMesh()==Ch->KnifeProp->GetStaticMesh()&&
            H->StandKnife->GetRelativeTransform().Equals(Ch->KnifeProp->GetRelativeTransform(),.001),
            TEXT("inventory mirrors the held knife at its active wrist")))return false;
        // The long axis of the actual dock tool is +X. A blade pointing
        // straight into the portrait lens is lost against the thumb.
        const auto Visible=FVector::VectorPlaneProject(H->StandKnife->GetForwardVector(),H->FitLens->GetForwardVector());
        return Check(Visible.Size()>.90,FString::Printf(TEXT("default %s inventory retains %.1f percent of the knife length"),Hand,100.*Visible.Size()));
    };
    if(Stage==660)
    {
        if(Elapsed<.75f)return;
        if(!Check(Ch->bKnifeOut&&Grip(TEXT("Hand_R"))&&P.Sling>.98f&&P.Blade>.99f&&W.Charge==30,
            TEXT("0 draws a right-hand tool after slinging a loaded rifle")))return;
        TakeFrame(TEXT("blade-right"));
        if(!Check(Ch->GetMesh()->GetMorphTarget(TEXT("Clasp_R"))>.98f&&
            Ch->GetMesh()->GetMorphTarget(TEXT("Clasp_L"))<.01f&&Ch->GetMesh()->GetMorphTarget(TEXT("Wield_R"))<.01f&&
            Ch->GetMesh()->GetMorphTarget(TEXT("Grip_R"))<.01f,TEXT("right glove closes on the smaller tool handle alone")))return;
        Tap(EKeys::Tab);Advance(679);return;
    }
    if(Stage==679)
    {
        if(Elapsed<.8f)return;
        TakeFrame(TEXT("blade-inventory-right"));
        if(!Check(Page==EFogPage::Inventory&&Ch->bKnifeOut&&Grip(TEXT("Hand_R")),TEXT("opening Tab preserves the right blade pose"))||
            !CheckPreview(TEXT("Hand_R")))return;
        Tap(EKeys::Tab);
        Tap(EKeys::R);
        Tap(EKeys::H);
        Tap(EKeys::Five);
        Inject(EKeys::RightMouseButton,true);
        Advance(672);return;
    }
    if(Stage==672)
    {
        if(Elapsed<.1f)return;
        if(!Check(Page==EFogPage::Field&&bWasActive,TEXT("closing the right preview requests the prior field controls")))return;
        // SetCapture deliberately leaves the desktop alone in unattended
        // runs. Restore just the controller flag used by this input replay.
        if(bTesting)bCaptured=bWasActive;
        if(!Check(!Ch->bClose&&!Ch->bSingleAim&&W.Activity==EFogActivity::None&&
            !Run->Pulse(0)&&!bLiveTrigger&&W.Charge==30,TEXT("knife blocks reload, handoff, grenade, ADS and rifle fire")))return;
        Inject(EKeys::RightMouseButton,false);
        Inject(EKeys::MiddleMouseButton,true);
        Advance(673);return;
    }
    if(Stage==673)
    {
        if(Elapsed<.1f)return;
        Tap(EKeys::LeftMouseButton);
        Advance(674);return;
    }
    if(Stage==674)
    {
        if(Elapsed<.1f)return;
        if(!Check(Ch->bFreeLook&&P.BladeSwing<0.f,TEXT("free look remains independent and cannot aim a swing")))return;
        Inject(EKeys::MiddleMouseButton,false);
        if(!Check(S.Runners.Num()>1&&S.Runners[1].Body.IsValid(),TEXT("practice rival available")))return;
        auto& Target=S.Runners[1];
        auto* Opponent=Target.Body.Get();
        Opponent->GetCharacterMovement()->StopMovementImmediately();
        Opponent->SetActorLocation(Ch->GetActorLocation()+FVector(106,0,0),false,nullptr,ETeleportType::TeleportPhysics);
        Opponent->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        SetControlRotation(FRotator(-9,0,0));
        KitOrigin=FVector(W.Bullets(),S.Hits,Target.Link);
        Advance(661);return;
    }
    if(Stage==661)
    {
        if(Elapsed<.35f)return;
        Inject(EKeys::LeftMouseButton,true);
        Advance(675);return;
    }
    if(Stage==675)
    {
        if(Elapsed<.08f)return;
        if(!Check(P.BladeSwing>=0.f&&S.Hits==KitOrigin.Y&&W.Charge==30,TEXT("wind-up does not instantly damage or shoot")))return;
        Advance(662);return;
    }
    if(Stage==662)
    {
        if(Elapsed<.17f)return;
        TakeFrame(TEXT("blade-touch"));
        Advance();return;
    }
    if(Stage==663)
    {
        if(Elapsed<1.02f)return;
        Inject(EKeys::LeftMouseButton,false);
        if(!Check(S.Hits==KitOrigin.Y+1&&S.Runners[1].LastFamily==Fog::KnifeHit&&S.Runners[1].Link<KitOrigin.Z&&
            P.BladeSwing<0.f&&W.Bullets()==KitOrigin.X&&W.Charge==30&&!bLiveTrigger,
            TEXT("one held click registers one contact with no cartridge consumed")))return;
        auto* Wall=NewObject<UStaticMeshComponent>(Run);
        Wall->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Wall->SetWorldLocation(Ch->GetActorLocation()+FVector(52,0,0));
        Wall->SetWorldScale3D(FVector(.06,1.2,2.2));
        Wall->SetCollisionProfileName(TEXT("BlockAll"));
        Wall->SetCanEverAffectNavigation(false);
        Wall->RegisterComponent();
        Tap(EKeys::LeftMouseButton);
        Advance(676);return;
    }
    if(Stage==676)
    {
        if(Elapsed<.1f)return;
        if(!Check(P.BladeSwing>=0.f,TEXT("second click initiates a separate swing")))return;
        Advance(664);return;
    }
    if(Stage==664)
    {
        if(Elapsed<.71f)return;
        if(!Check(S.Hits==KitOrigin.Y+1&&P.BladeSwing<0.f,TEXT("a real solid prop stops contact with the same rival")))return;
        SetControlRotation(FRotator(0,90,0));
        Tap(EKeys::Zero);
        Inject(EKeys::LeftMouseButton,true);
        Advance();return;
    }
    if(Stage==665)
    {
        if(Elapsed<.9f)return;
        if(!Check(!Ch->HandlingKnife()&&!Ch->KnifeProp->IsVisible()&&P.Sling==0.f&&W.Charge==30&&
            W.Bullets()==KitOrigin.X&&!bLiveTrigger,TEXT("held click during sheath never fires the restored rifle")))return;
        Inject(EKeys::LeftMouseButton,false);
        Tap(EKeys::H);
        Advance();return;
    }
    if(Stage==666)
    {
        if(Elapsed<.66f)return;
        if(!Check(P.HandSide<0.f,TEXT("hand change remains available with rifle")))return;
        Tap(EKeys::Zero);
        Advance();return;
    }
    if(Stage==667)
    {
        if(Elapsed<.74f)return;
        TakeFrame(TEXT("blade-left"));
        if(!Check(Ch->GetMesh()->GetMorphTarget(TEXT("Clasp_L"))>.98f&&
            Ch->GetMesh()->GetMorphTarget(TEXT("Clasp_R"))<.01f&&Ch->GetMesh()->GetMorphTarget(TEXT("Wield_L"))<.01f&&
            Ch->GetMesh()->GetMorphTarget(TEXT("IndexOut_L"))<.01f,TEXT("left hand closes around the tool with no extended rifle index")))return;
        if(!Check(Grip(TEXT("Hand_L"))&&P.Blade==1.f,TEXT("left wrist socket receives the same tool")))return;
        Tap(EKeys::Tab);
        Subtest=0;
        Advance();return;
    }
    if(Stage==668)
    {
        if(Elapsed<(Subtest==0?.8f:.2f))return;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H&&Page==EFogPage::Inventory&&Ch->bKnifeOut&&Grip(TEXT("Hand_L")),TEXT("left blade remains equipped throughout inventory inspection")))return;
        if(Subtest==0)
        {
            TakeFrame(TEXT("blade-inventory"));
            if(!CheckPreview(TEXT("Hand_L")))return;
            KitPeak=H->FitAzimuth;
            ++Subtest;Advance(668);return;
        }
        if(Subtest==1)
        {
            BeginFitDrag({310,300});
            MoveFitDrag({406,300},true);
            ++Subtest;Advance(668);return;
        }
        if(Subtest==2)
        {
            if(!Check(!bFitDrag&&FMath::Abs(FRotator::NormalizeAxis(H->FitAzimuth-KitPeak)-60.f)<.5f,
                TEXT("drag changes the left-hand view by the full requested angle")))return;
            Tap(EKeys::Home);
            ++Subtest;Advance(668);return;
        }
        if(!Check(FMath::Abs(FRotator::NormalizeAxis(H->FitAzimuth-KitPeak))<.5f&&FMath::Abs(FitYaw)<.01f,
            TEXT("Home restores the active hand view"))||!CheckPreview(TEXT("Hand_L")))return;
        Subtest=0;
        Tap(EKeys::Tab);
        Advance(677);return;
    }
    if(Stage==677)
    {
        if(Elapsed<.1f)return;
        Tap(EKeys::Three);
        Advance(669);return;
    }
    if(Stage==669)
    {
        if(Elapsed<.76f)return;
        if(!Check(!Ch->HandlingKnife()&&W.bEquipped&&W.Charge==30&&W.Bullets()==KitOrigin.X,
            TEXT("3 returns to the original loaded primary")))return;
        if(!Check(Run->ChangeWear(Kind(Primary,W.Worn.Rank[Primary]),INDEX_NONE,true)&&!W.bEquipped,
            TEXT("stow primary in the backpack for unarmed trial")))return;
        Advance();return;
    }
    if(Stage==670)
    {
        if(Elapsed<.6f)return;
        Tap(EKeys::Zero);
        Advance();return;
    }
    if(Stage==671)
    {
        if(Elapsed<.5f)return;
        TakeFrame(TEXT("blade-no-rifle"));
        if(!Check(Ch->bKnifeOut&&Ch->KnifeProp->IsVisible()&&P.Blade==1.f&&P.Carry==0.f&&!W.bEquipped,
            TEXT("unarmed player can draw the fixed tool without creating a gun")))return;
        Tap(EKeys::Zero);
        Advance(678);return;
    }
    if(Elapsed<.5f)return;
    if(!Check(!Ch->HandlingKnife()&&!Ch->KnifeProp->IsVisible(),TEXT("knife field controls verified")))return;
    EndBench();
}
#endif
