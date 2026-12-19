#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::HandsBench()
{
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Ch->LinkProp||!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const auto& P=Ch->Pose;
    auto* Body=Ch->GetMesh();
    auto At=[&](FName N){return Body->GetSocketLocation(N);};
    const auto F=Ch->LinkProp->GetComponentTransform();
    auto Left=At(TEXT("Hand_L")),RightHand=At(TEXT("Hand_R"));
    const bool IsLeft=P.HandSide<0;
    const auto A=F.InverseTransformPosition(IsLeft?Left:RightHand);
    const auto B=F.InverseTransformPosition(IsLeft?RightHand:Left);
    auto Check=[&](bool Ok,const FString& Why)
    {
        Require(Ok,Why);
        if(!Ok){UE_LOG(LogTemp,Error,TEXT("HANDS_FAIL stage=%d page=%d"),Stage,int(Page));EndBench();}
        return Ok;
    };
    auto Next=[&]()
    {
        Advance();KitMin=1000;KitPeak=0;KitHand=F;ProbeOrigin=Left;KitOrigin=RightHand;
    };
    auto Report=[&]()
    {
        const auto Chest=At(TEXT("Chest")),Hip=At(TEXT("Pelvis")),Neck=At(TEXT("Neck"));
        double Clearance=100,Thigh=100;
        for(const auto& Pt:{Left,RightHand,F.GetLocation(),F.TransformPosition(FVector(11,0,-3)),F.TransformPosition(FVector(23,0,1))})
        {
            Clearance=FMath::Min(Clearance,FMath::PointDistToSegment(Pt,Hip,Neck));
            for(bool L:{true,false})Thigh=FMath::Min(Thigh,FMath::PointDistToSegment(Pt,
                At(L?TEXT("Thigh_L"):TEXT("Thigh_R")),At(L?TEXT("Shin_L"):TEXT("Shin_R"))));
        }
        const auto Head=At(TEXT("Head"));
        const auto To=F.GetLocation()-Chest;
        UE_LOG(LogTemp,Display,TEXT("HAND_FIT %d pitch=%.2f side=%.1f wrists=%s %s gap=%.2f leg=%.2f center=%s eye=%s"),
            Stage,F.Rotator().Pitch,P.HandSide,*A.ToCompactString(),*B.ToCompactString(),Clearance,Thigh,*To.ToCompactString(),
            *(Ch->LastCam-Head).ToCompactString());
        const double Side=IsLeft?-1.:1.;
        // Patrol 06 glove fit in the prop's local frame, measured independently
        // of GripTarget. Bound the total wrist error, including diagonal drift.
        const double MainError=FVector::Dist(A,FVector(-7.9,3.78*Side,-.96));
        // Bare-handguard datum from the side wrap, distinct from the lower vertical-grip wrist.
        const double SupportError=FVector::Dist(B,FVector(15.3,-7.41*Side,1.89));
        if(!Check(!P.bFrontGrip&&MainError<=.8&&SupportError<=.8,
            TEXT("both wrists meet their mirrored grips in weapon space")))return false;
        if(!Check(Clearance>19.&&Thigh>14.,TEXT("hands and fore-end clear chest and bent thighs")))return false;
        TakeFrame(FString::Printf(TEXT("hands-%02d"),Stage));
        return true;
    };
    auto Swap=[&]()
    {
        const float Step=FMath::Max3(FVector::Dist(F.GetLocation(),KitHand.GetLocation()),FVector::Dist(Left,ProbeOrigin),
            FVector::Dist(RightHand,KitOrigin));
        KitPeak=FMath::Max(KitPeak,Step);
        KitMin=FMath::Min(KitMin,float(FVector::Dist(Left,RightHand)));
        KitHand=F;ProbeOrigin=Left;KitOrigin=RightHand;
        if(!bObserved&&P.SwitchHands<.55f&&P.SwitchHands>.3f)
        {
            TakeFrame(FString::Printf(TEXT("hands-%02d-swap"),Stage));bObserved=true;
        }
        if(Elapsed<.58f)return false;
        UE_LOG(LogTemp,Display,TEXT("HAND_SWAP %d closest=%.3f largest=%.3f"),Stage,KitMin,KitPeak);
        if(!Check(KitMin>7.f&&KitPeak<2.f+310.f*GetWorld()->GetDeltaSeconds(),
            TEXT("no instant hand teleport and no wrist collision during H")))return false;
        return Check(P.SwitchHands==0&&Ch->LinkProp->IsVisible()&&bObserved,TEXT("transfer initiates and finishes without hiding either hand"));
    };
    auto View=[&](double Pitch){SetControlRotation(FRotator(Pitch,0,0));};
    auto Tap=[&](FKey Key){Inject(Key,true);Inject(Key,false);};
    switch(Stage)
    {
    case 0:
        if(Elapsed<.74f)return;
        if(!Check(Run->R().bPractice&&Page==EFogPage::Field&&W.bEquipped&&W.Charge==30,TEXT("isolated hand motion fixture")))return;
        View(0);MessageEnd=0;Next();break;
    case 1:
        if(Elapsed<.53f)return;
        if(!Report())return;
        Tap(EKeys::H);Next();break;
    case 2:
        if(!Swap()||!Check(IsLeft,TEXT("H changes to left"))||!Report())return;
        Next();break;
    case 3:
        View(-68);
        if(Elapsed<.45f||!Report())return;
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 4:
        if(Elapsed<.6f||!Report())return;
        Tap(EKeys::LeftShift);Next();break;
    case 5:
        if(Elapsed<.63f||!Report())return;
        if(!Check(P.Crouch>.97f,TEXT("left, low, focused")))return;
        Inject(EKeys::RightMouseButton,false);Next();break;
    case 6:
        if(Elapsed<.58f||!Report())return;
        Tap(EKeys::H);Next();break;
    case 7:
        if(!Swap()||!Check(!IsLeft,TEXT("H changes back on a low pitch"))||!Report())return;
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 8:
        View(-72);
        if(Elapsed<.63f||!Report())return;
        if(!Check(P.Crouch>.97f&&P.Focus>.98f&&!IsLeft,TEXT("right shoulder clears the raised knee at full depression")))return;
        Inject(EKeys::RightMouseButton,false);Next();break;
    case 9:
        if(Elapsed<.55f||!Report())return;
        Tap(EKeys::Z);Next();break;
    case 10:
        View(-20);
        if(Elapsed<1.1f||!Report())return;
        if(!Check(P.Prone>.97f,TEXT("prone hands")))return;
        Tap(EKeys::H);Next();break;
    case 11:
        if(!Swap()||!Report())return;
        View(0);Tap(EKeys::Z);Next();break;
    case 12:
        if(Elapsed<1.2f)return;
        if(Ch->Stance==ERidgeStance::Low){Tap(EKeys::LeftShift);Elapsed=0;return;}
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 13:
        if(Elapsed<.59f||!Report())return;
        Run->Pulse(0);Next();break;
    case 14:
        if(!bObserved&&Elapsed>.048f){TakeFrame(TEXT("hands-12-attack"));bObserved=true;}
        if(Elapsed<.18f)return;
        if(!Check(W.Charge==29,TEXT("single input produces just one presentation event")))return;
        Run->Pulse(0);Next();break;
    case 15:
        if(Elapsed>.195f&&W.Charge>23)
        {
            const int Before=W.Charge;
            Run->Pulse(0);if(W.Charge<Before)Elapsed=0;
            return;
        }
        if(W.Charge>23||Elapsed<.79f)return;
        if(!Report())return;
        if(!Check(W.Charge==23&&Run->R().Sent==7,TEXT("motion does not create extra pulses")))return;
        EndBench();break;
    }
}
#endif
