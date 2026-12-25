#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "FogRoom.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void FogHallSurvey(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    auto* Run=PC.Fog();
    auto* Ch=PC.Runner();
    auto& S=V->Round;
    const int Phase=PC.Stage;
    const auto Wait=PC.Elapsed;
    auto Advance=[&](){PC.Advance();};
    auto Guard=[&](bool Ok,const FString& Msg)
    {
        PC.Require(Ok,Msg);
        if(!Ok)PC.EndBench();
        return Ok;
    };
    auto Shot=[&](const TCHAR* Stem)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))PC.TakeFrame(Stem);
    };
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.6f||Phase)return;
        if(!Guard(PC.Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank121"))&&
                  V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                  TEXT("fresh isolated hall route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Fog::Hall;
        FFogLedger Fixture;Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("deploy to actual dispatch")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night&&!FParse::Param(FCommandLine::Get(),TEXT("UpperNight")))V->CycleShift();
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    const auto Here=Ch->FootPoint();
    static FVector Last;
    static int Frames;
    if(!Phase)
    {
        if(Wait<.7f)return;
        if(!Guard(S.MapId==Fog::Hall&&S.Caches.Num()==35&&Run->Points.Num()==37,TEXT("dispatch and all stores intact")))return;
        for(auto& P:S.Runners)if(P.Id&&P.Pilot.IsValid())
        {P.Pilot->StopRace();P.Pilot->SetActorTickEnabled(false);P.NextPlan=1.e5f;}
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HallSection),false,Ch);
        auto Plane=[&](FVector P,FVector To,double H)
        {
            FHitResult Hit;
            return PC.GetWorld()->LineTraceSingleByChannel(Hit,P,To,ECC_Pawn,Q)&&FMath::Abs(Hit.ImpactPoint.Z-H)<.6;
        };
        for(int I=0;I<28;++I)
        {
            const double Z=(I+1)*18.;
            const FVector P(I<14?-512:-727,I<14?-892-36.*I:-1360.+36.*(I-14),Z);
            if(!Guard(Plane(P+FVector(0,0,50),P-FVector(0,0,10),Z)&&
                !PC.GetWorld()->LineTraceTestByChannel(P+FVector(0,0,4),P+FVector(0,0,225),ECC_Pawn,Q),
                FString::Printf(TEXT("tread height and head clearance %d"),I)))return;
        }
        for(int I=0;I<7;++I)for(int Sign:{-1,1})
        {
            const double X=59.+790.*I;
            if(!Guard(Plane({X,Sign*1610.,661},{X,Sign*1610.,440},504)&&
                Plane({X,Sign*1610.,661},{X,Sign*1610.,920},855)&&
                PC.GetWorld()->LineTraceTestByChannel({X,Sign*1540.,680},{X,Sign*1910.,680},ECC_Pawn,Q),
                TEXT("bay has floor roof and solid actual glazing")))return;
        }
        if(!Guard(Plane({4690,15,672},{4690,15,440},504)&&Plane({4690,15,-160},{4690,15,-340},-320)&&
            !Fog::FStreet::InWell({4690,15,504})&&!Fog::FStreet::InsideLabDoor({4890,0,504}),TEXT("top does not enter B1 at identical XY")))return;
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation({-2176,-2441,92},false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        Last=FVector(-2176,-2441,0);Frames=0;Advance();return;
    }
    ++Frames;
    if(FVector::Dist(Here,Last)>57.||Ch->GetCharacterMovement()->Velocity.Z< -710.f)
    {Guard(false,FString::Printf(TEXT("discontinuity %d %s"),Phase,*Here.ToString()));return;}
    Last=Here;
    struct FStop{FVector At;const TCHAR* Frame=nullptr;FVector View=FVector::ZeroVector;};
    const FStop Route[]={
        {{-2176,-2441,0},TEXT("01-approach"),{910,-1640,429}},
        {{-2176,0,0}},{{-572,0,0}},{{-509,0,0}},{{390,0,0}},{{390,-791,0},TEXT("02-duty"),{383,521,180}},
        {{390,0,0}},{{-515,0,0},TEXT("03-entry"),{-511,-890,227}},
        {{-512,-701,0},TEXT("03-stair"),{-509,-1669,433}},{{-512,-1521,252},TEXT("04-landing"),{-723,-991,514}},
        {{-723,-1521,252},TEXT("04-up"),{-723,-617,686}},{{-723,-724,504},TEXT("05-arrive"),{311,-728,696}},
        {{100,-724,504}},{{100,0,504},TEXT("06-dispatch"),{2176,-476,685}},
        {{1625,0,504}},{{1625,-1530,504},TEXT("07-window"),{1823,-2478,517}},
        {{1625,0,504}},{{4770,0,504},TEXT("08-west"),{3318,0,713}},
        {{120,0,504}},{{120,-724,504},TEXT("09-return"),{-507,-724,766}},
        {{-722,-724,504},TEXT("09-down"),{-720,-1450,356}},{{-722,-1521,252}},{{-514,-1521,252}},{{-514,-706,0}},
        {{-514,0,0}},{{390,0,0},TEXT("10-archive"),{475,564,244}},{{390,890,0}},
        {{390,0,0}},{{2254,0,0},TEXT("11-below"),{3369,0,-92}},
        {{4189,0,-320},TEXT("12-passage"),{5345,0,-137}},{{4720,0,-320},TEXT("13-back"),{3290,0,-67}},
        {{2100,0,0}},{{1520,0,0},TEXT("14-lobby"),{-367,0,181}}
    };
    if(Phase>int(UE_ARRAY_COUNT(Route)))
    {
        UE_LOG(LogTemp,Display,TEXT("HALL_SECTION frames=%d z=%g"),Frames,Here.Z);
        if(Guard(Frames>330&&Run->bWalkOpen&&Here.Z<4&&S.MapId==Fog::Hall,TEXT("continuous upstairs, archive, B1 and lobby")))PC.EndBench();
        return;
    }
    const auto& Stop=Route[Phase-1];const auto Delta=Stop.At-Here;
    static float Rest;
    if(Wait>30){PC.Forward=0;Guard(false,FString::Printf(TEXT("hall obstructed %d at %s"),Phase,*Here.ToString()));return;}
    if(Delta.Size2D()>=15.)
    {
        Rest=0;
        PC.SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
        PC.Forward=Wait<.17?0:FMath::Clamp(Delta.Size2D()/145.,.17,1.);return;
    }
    PC.Forward=0;
    if(Stop.Frame)PC.SetControlRotation((Stop.View-Ch->FieldEye()).Rotation());
    if(!Rest)Rest=Wait;
    if(Wait-Rest<(Stop.Frame?.59f:.19f))return;
    if(!Guard(FMath::Abs(Delta.Z)<5.,FString::Printf(TEXT("level %d at %s"),Phase,*Here.ToString())))return;
    if(Stop.Frame)Shot(Stop.Frame);
    Rest=0;Advance();
}
#endif
