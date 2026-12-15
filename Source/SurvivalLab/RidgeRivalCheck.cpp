#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
namespace RidgeCompetitionTest
{
    // Use only BETWEEN tests with the race stopped. There are no transforms,
    // route corrections or direct state/score writes during any measured run.
    static bool Place(ARidgeCharacter& Ch,const FVector& Start,float Yaw)
    {
        if(Ch.Transit.IsBusy()||!Ch.GetController())return false;
        if(Ch.Stance!=ERidgeStance::Standing&&!Ch.SetPosture(ERidgeStance::Standing,false))return false;
        const auto* Capsule=Ch.GetCapsuleComponent();
        if(Ch.GetWorld()->OverlapBlockingTestByChannel(Start,FQuat::Identity,ECC_Pawn,
           Capsule->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(RivalStart),false,&Ch)))return false;
        const FRotator Heading(0,Yaw,0);
        Ch.GetCharacterMovement()->StopMovementImmediately();
        if(!Ch.SetActorLocationAndRotation(Start,Heading,false,nullptr,ETeleportType::TeleportPhysics))return false;
        Ch.GetController()->SetControlRotation(Heading);
        Ch.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Ch.ResetCamera();
        return true;
    }

    static bool SameKit(const URidgePack& A,const URidgePack& B)
    {
        return A.Items==B.Items&&A.bScanner==B.bScanner&&A.bLeftHand==B.bLeftHand
            &&A.Occupied()==B.Occupied()&&FMath::IsNearlyEqual(A.Kg(),B.Kg());
    }

    static void FrameFrom(ACameraActor& Camera,const FVector& Eye,const FVector& Subject,float Angle)
    {
        Camera.SetActorLocationAndRotation(Eye,(Subject-Eye).Rotation());
        Camera.GetCameraComponent()->SetFieldOfView(Angle);
        Camera.GetCameraComponent()->SetConstraintAspectRatio(false);
    }

    // Independent ray between fixed test heights, rather than reusing the controller's sensor.
    static bool ScreenBetween(const ARidgeCharacter& Rival,const ARidgeCharacter& Player)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CompetitionScreen),false,&Rival);
        Query.AddIgnoredActor(&Player);
        return Rival.GetWorld()->LineTraceTestByChannel(Rival.FootPoint()+FVector(0,0,159),
            Player.FootPoint()+FVector(0,0,110),ECC_Visibility,Query);
    }
}

void ARidgeController::RivalBench()
{
    using namespace RidgeCompetitionTest;
    ARidgeCharacter* Human=Runner();
    ARidgeRivalController* Rival=nullptr;
    for(TActorIterator<ARidgeRivalController> It(GetWorld());It;++It)
    {
        if(Rival){Require(false,TEXT("expected one isolated rival"));EndBench();return;}
        Rival=*It;
    }
    auto* Ai=Rival?Cast<ARidgeCharacter>(Rival->GetPawn()):nullptr;
    auto* Camera=Cast<ACameraActor>(GetViewTarget());
    auto Report=[&](const TCHAR* Phase)
    {
        UE_LOG(LogTemp,Display,TEXT("RIDGE_RIVAL %s stage=%d time=%.2f at=%s %s"),Phase,Stage,Overall,
            Ai?*Ai->GetActorLocation().ToString():TEXT("none"),Rival?*Rival->GetActionSummary():TEXT("no controller"));
    };
    auto Failed=[&](const TCHAR* Reason)
    {
        Require(false,Reason);Report(TEXT("failed"));EndBench();
    };
    if(Overall>73||(Stage==4&&Elapsed>39)){Failed(TEXT("competition scenario timeout"));return;}
    if(Stage>=3&&(!Ai||!Ai->Record()||!Ai->Pack()||!Camera)){Failed(TEXT("rival setup or camera lost"));return;}

    // Controller replay on the human's normal starter character, then the AI
    // collects and equips the exact same kit from an empty personal inventory.
    if(Stage==0)
    {
        if(Elapsed<.85f)return;
        if(!HasAuthority()||Rival||GetNetMode()!=NM_Standalone||!GetWorld()->GetMapName().EndsWith(TEXT("Ridge06")))
        {Failed(TEXT("competition check requires standalone Ridge06"));return;}
        if(!Place(*Human,FVector(-770,-155,93),-62)){Failed(TEXT("human supply setup"));return;}
        Inject(EKeys::F,true);Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.32f)return;
        Inject(EKeys::F,false);Inject(EKeys::One,true);Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.29f)return;
        Inject(EKeys::One,false);
        Require(Human->Record()->bSupplied&&Human->Pack()->bScanner
            &&Human->Pack()->Pieces(ERidgeItem::Canteen)==2,TEXT("human F and 1 collect and equip standard kit"));
        if(!Place(*Human,FVector(1160,1043,93),-110)){Failed(TEXT("spectator parking"));return;}
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        Ai=GetWorld()->SpawnActor<ARidgeCharacter>(Human->GetClass(),FVector(-1098,-143,93),FRotator::ZeroRotator,Spawn);
        Rival=GetWorld()->SpawnActor<ARidgeRivalController>();
        Camera=GetWorld()->SpawnActor<ACameraActor>();
        if(!Ai||!Rival||!Camera){Failed(TEXT("spawn competition participants"));return;}
        Rival->Possess(Ai);
        FrameFrom(*Camera,FVector(-305,-315,149),FVector(-20,0,127),55);
        SetViewTarget(Camera);
        if(GetHUD())GetHUD()->bShowHUD=false;
        Advance();return;
    }

    auto* Record=Ai->Record();
    auto* Pack=Ai->Pack();
    if(Stage==3)
    {
        if(Elapsed<.5f)return;
        Require(Record!=Human->Record()&&Pack!=Human->Pack()&&Ai->Vitals!=Human->Vitals&&Record->IsABot()
            &&!Ai->bMannequin&&!Record->bSupplied&&Pack->Occupied()==0,TEXT("AI owns independent empty player state"));
        Require(Ai->GetClass()==Human->GetClass()&&Ai->BodyAsset==Human->BodyAsset
            &&Ai->GetCharacterMovement()->GetClass()==Human->GetCharacterMovement()->GetClass()
            &&Ai->Spec.Sprint==Human->Spec.Sprint&&Ai->Spec.JumpVelocity==Human->Spec.JumpVelocity
            &&Pack->Capacity==Human->Pack()->Capacity&&Pack->MaxKg==Human->Pack()->MaxKg,
            TEXT("same playable body, movement component and load limits"));
        // A non-contested lap. The parked observer is outside the short view radius.
        Rival->SightRadius=850;
        Rival->SetRoute({{-772,-158,0},{-592,-10,0},{-278,0,0},{246,0,0},{675,0,0},
            {601,-424,0},{280,-424,0},{-335,-424,0},{-454,-105,0},{-785,0,0},{-939,43,0},{-982,212,0}},false,36);
        Rival->SetInteractionStops({0,4,11});
        Subtest=0;MaxZ=0;ProbeOrigin=Ai->GetActorLocation();
        Advance();return;
    }
    if(Stage==4)
    {
        const FVector Pos=Ai->GetActorLocation();
        if(FVector::Dist2D(Pos,ProbeOrigin)>34){Failed(TEXT("rival discontinuity during route"));return;}
        ProbeOrigin=Pos;
        MaxZ=FMath::Max(MaxZ,float(Ai->FootPoint().Z));
        if(!(Subtest&1)&&Record->bSupplied&&Pack->bScanner)
        {
            Require(SameKit(*Pack,*Human->Pack()),TEXT("autonomous restock and equip match the player's inventory"));
            Subtest|=1;
        }
        if(!(Subtest&2)&&Ai->Transit.Kind==ERidgeAction::Climb&&Ai->TransitAlpha()>.55f)
        {
            Require(Ai->Transit.Lane==1,TEXT("outbound climb found the measured 95 cm lane"));
            TakeFrame(TEXT("rival-01-climb"));Subtest|=2;
        }
        if(!(Subtest&4)&&Pack->Pieces(ERidgeItem::Relay))
        {
            Require(Record->LaneBits==2&&Record->Finishes==0&&Pack->Pieces(ERidgeItem::Relay)==1,
                TEXT("AI earned a lane before collecting relay"));
            FrameFrom(*Camera,FVector(-198,-676,103),FVector(52,-424,100),63);
            Subtest|=4;
        }
        if(!(Subtest&8)&&Ai->Transit.Kind==ERidgeAction::Vault&&Ai->TransitAlpha()>.50f)
        {
            Require(Ai->Transit.Lane==0&&Pack->Pieces(ERidgeItem::Relay)==1,
                TEXT("inbound vault carries the real log across the 48 cm lane"));
            TakeFrame(TEXT("rival-02-vault"));Subtest|=8;
        }
        if(Rival->IsRacing())return;
        Report(TEXT("full-route"));
        Require(Subtest==15&&MaxZ>94&&Rival->GetLapCount()==1&&Rival->GetActionCount(TEXT("Climb"))==1
            &&Rival->GetActionCount(TEXT("Vault"))==1,TEXT("complete route traversed both ways without teleport"));
        Require(Rival->GetActionCount(TEXT("Interact"))==3&&Record->Finishes==1&&Record->BestSeconds>8
            &&Record->Passed()==0&&!Pack->Pieces(ERidgeItem::Relay),TEXT("three real interactions and one settlement"));
        Require(Human->Record()->Finishes==0&&Human->Record()->Passed()==0&&!Human->Pack()->Pieces(ERidgeItem::Relay)
            &&Human->Partner()&&Human->Partner()->Vitals->Status.bDrill,TEXT("player and medical dummy remain independent"));
        Rival->SightRadius=GetDefault<ARidgeRivalController>()->SightRadius;
        Advance();return;
    }

    // Each pair starts on a level pad with the other participant in front.
    // The first two differ only by lane. A solid staircase screens the first.
    struct FEncounter
    {
        const TCHAR* Name;
        float X,StartY,HumanY,Duration;
        int32 Seed;
    };
    static const FEncounter Encounters[]={
        {TEXT("screen"),192,-249,1080,1.18f,6},
        {TEXT("open-step"),950,-249,1080,1.18f,6},
        {TEXT("dive"),950,-350,480,2.08f,1},
        {TEXT("jump"),950,-340,540,1.18f,3},
        {TEXT("slide"),950,-825,947,2.13f,2}
    };
    const int32 CaseIndex=(Stage-5)/3;
    const int32 PhaseIndex=(Stage-5)%3;
    if(CaseIndex>=int32(UE_ARRAY_COUNT(Encounters)))
    {
        Require(Record->Finishes==1&&Human->Record()->Finishes==0&&!bCaptured,
            TEXT("practice encounters left the finish ledger and mouse alone"));
        Rival->OnSignal.Unbind();
        SetViewTarget(Human);
        EndBench();return;
    }
    const FEncounter& Encounter=Encounters[CaseIndex];
    if(PhaseIndex==0)
    {
        if(Elapsed<.28f||Ai->Transit.IsBusy()||!Ai->GetCharacterMovement()->IsMovingOnGround())return;
        Rival->StopRace();
        if(!Place(*Human,FVector(Encounter.X,Encounter.HumanY,93),-90)
            ||!Place(*Ai,FVector(Encounter.X,Encounter.StartY,93),90))
        {Failed(TEXT("encounter start blocked"));return;}
        if(CaseIndex==1)FrameFrom(*Camera,FVector(1160,10,118),FVector(923,-234,75),61);
        Advance();return;
    }
    if(PhaseIndex==1)
    {
        if(Elapsed<.4f)return;
        const FVector Separation=Human->GetActorLocation()-Ai->GetActorLocation();
        Require(Ai->GetCharacterMovement()->IsMovingOnGround()&&Human->GetCharacterMovement()->IsMovingOnGround()
            &&Separation.Size()<Rival->SightRadius&&(Rival->GetControlRotation().Vector()|Separation.GetSafeNormal())>.95,
            FString::Printf(TEXT("%s grounded and in the view cone"),Encounter.Name));
        Require((CaseIndex==0)==ScreenBetween(*Ai,*Human),
            FString::Printf(TEXT("%s independent visibility ray"),Encounter.Name));
        Subtest=0;MaxZ=0;ClockProbe=-1;ProbeOrigin=Ai->GetActorLocation();
        // Count the real input edge. The practice lab never awards match points.
        Rival->OnSignal.BindWeakLambda(this,[this](){
            if(!Subtest)ClockProbe=Elapsed;
            ++Subtest;
        });
        Rival->SetRoute({FVector(Encounter.X,Encounter.HumanY-118,0)},false,Encounter.Seed);
        Rival->SetInteractionStops({});
        Advance();return;
    }

    const FVector Displacement=Ai->GetActorLocation()-ProbeOrigin;
    MaxZ=FMath::Max(MaxZ,float(CaseIndex==2?FMath::Abs(Displacement.X):Displacement.Z));
    if(CaseIndex==1&&!bObserved&&Ai->Stance==ERidgeStance::Low&&Ai->Reach&&Ai->Lean
        &&FMath::Abs(Ai->Pose.Reach)>.76f&&Ai->Pose.Crouch>.55f)
    {
        TakeFrame(TEXT("rival-03-step"));bObserved=true;
    }
    if(CaseIndex==2&&Ai->Stance==ERidgeStance::Prone
        &&(Ai->Transit.Kind==ERidgeAction::DodgeLeft||Ai->Transit.Kind==ERidgeAction::DodgeRight))bObserved=true;
    if(CaseIndex==4&&Ai->Transit.Kind==ERidgeAction::Slide&&Ai->Stance==ERidgeStance::Low)bObserved=true;
    if(Elapsed<Encounter.Duration)return;
    Report(Encounter.Name);
    const int32 Signals=Rival->GetActionCount(TEXT("Signal"));
    if(CaseIndex==0)
    {
        Require(ScreenBetween(*Ai,*Human)&&Displacement.Y>220&&!Subtest&&!Signals
            &&!Rival->GetActionCount(TEXT("Step")),TEXT("screened player triggers neither signal nor step"));
    }
    else
    {
        Require(Subtest>0&&Signals==Subtest&&ClockProbe>=.12,
            FString::Printf(TEXT("%s visible signal follows a reaction delay (%.3f s)"),Encounter.Name,ClockProbe));
    }
    switch(CaseIndex)
    {
    case 1:
        Require(bObserved&&Rival->GetActionCount(TEXT("Step"))&&Rival->GetActionCount(TEXT("SlowLean"))
            &&Rival->GetActionCount(TEXT("Crouch")),TEXT("slow lean and step survive crouch together"));break;
    case 2:
        Require(bObserved&&Rival->GetActionCount(TEXT("Prone"))&&Rival->GetActionCount(TEXT("Dodge"))&&MaxZ>75,
            FString::Printf(TEXT("prone then lateral dodge (%.1f cm)"),MaxZ));break;
    case 3:
        Require(Rival->GetActionCount(TEXT("Jump"))&&MaxZ>56&&MaxZ<66,
            FString::Printf(TEXT("standard grounded jump arc (%.1f cm)"),MaxZ));break;
    case 4:
        Require(bObserved&&Rival->GetActionCount(TEXT("Sprint"))&&Rival->GetActionCount(TEXT("Slide"))
            &&Displacement.Y>458,TEXT("build sprint speed then slide"));break;
    }
    Rival->StopRace();Advance();
}
#endif
