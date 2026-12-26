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
#include "Engine/StaticMesh.h"
#include "Engine/Level.h"

#if !UE_BUILD_SHIPPING
void FogSchoolSurvey(ARidgeController& PC)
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
        if(!Guard(PC.Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank123"))&&
                  V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                  TEXT("fresh isolated school route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Fog::Campus;
        FFogLedger Fixture;Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("deploy to actual school")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night&&!FParse::Param(FCommandLine::Get(),TEXT("SchoolNight")))V->CycleShift();
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    const auto Here=Ch->FootPoint();
    static FVector Last;
    static int Frames;
    auto& Door=Run->ShopDoors[AFogRun::SchoolDoor];
    if(!Phase)
    {
        if(Wait<.7f)return;
        if(!Guard(S.MapId==Fog::Campus&&S.Caches.Num()==35&&Run->Points.Num()==37&&Door.Leaves.Num()==1&&
            Door.Fraction==0.&&S.Cache(5)->Extras.Contains(FogStore::CareGauze)&&S.Cache(17)->Extras.Contains(FogStore::CareRation),
            TEXT("school door, relief, cargo and all fixed cases present")))return;
        for(auto& P:S.Runners)if(P.Id&&P.Pilot.IsValid())
        {P.Pilot->StopRace();P.Pilot->SetActorTickEnabled(false);P.NextPlan=1.e5f;}
        FCollisionQueryParams Q(SCENE_QUERY_STAT(SchoolSection),false,Ch);
        for(int I=0;I<24;++I)
        {
            const double Z=(I+1)*18.;
            const FVector P(I<12?1707:1996,I<12?-1778-36.*I:-2174.+36.*(I-12),Z);
            FHitResult Hit;
            if(!Guard(PC.GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,50),P-FVector(0,0,10),ECC_Pawn,Q)&&
                FMath::Abs(Hit.ImpactPoint.Z-Z)<.6&&!PC.GetWorld()->LineTraceTestByChannel(P+FVector(0,0,4),P+FVector(0,0,225),ECC_Pawn,Q),
                FString::Printf(TEXT("school tread height and clearance %d"),I)))return;
        }
        for(auto& P:S.Runners)if(P.Body.IsValid())Q.AddIgnoredActor(P.Body.Get());
        int32 Fittings=0;
        for(const AActor* A:PC.GetWorld()->PersistentLevel->Actors)
        {
            if(!IsValid(A)||!A->ActorHasTag(TEXT("SchoolWing")))continue;
            TInlineComponentArray<UStaticMeshComponent*> Parts(A);
            for(const auto* Part:Parts)if(Part->GetStaticMesh()&&Part->IsRegistered()&&Part->IsVisible()&&
                Part->GetStaticMesh()->GetName().StartsWith(TEXT("SM_School"))&&Part->GetComponentLocation().IsNearlyZero())++Fittings;
        }
        if(!Guard(Fittings==6,TEXT("single campus wing with five visible aligned fittings")))return;
        FHitResult Support;
        if(!Guard(PC.GetWorld()->LineTraceSingleByChannel(Support,{1285,1610,165},{1285,1770,165},ECC_Pawn,Q)&&
                  FMath::Abs(Support.ImpactPoint.Y-1732)<.5,TEXT("padded eastern goalpost blocks on its visible face")))return;
        for(double X:{-1350.,-1520.})
        {
            FHitResult Block;
            if(!Guard(!PC.GetWorld()->SweepSingleByChannel(Block,{X,-302,114},{X,-1015,114},FQuat::Identity,ECC_Pawn,
                       FCollisionShape::MakeBox(FVector(58,110,107)),Q),TEXT("stretcher clears the relief entrance and the queue")))return;
        }
        const FVector Dock[]={{4110,-355,70},{4110,-1450,70},{2920,-1450,70},{2920,-2120,70}};
        for(int I=1;I<4;++I)
        {
            FHitResult H;
            if(!Guard(!PC.GetWorld()->SweepSingleByChannel(H,Dock[I-1],Dock[I],FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeBox(FVector(57,57,58)),Q),FString::Printf(TEXT("supply cart through receiving %d at %s"),I,*H.ImpactPoint.ToString())))return;
        }
        Ch->View=ERidgeCamera::Eye;
        Last=Here;Frames=0;Advance();return;
    }
    ++Frames;
    if(FVector::Dist(Here,Last)>57.||Ch->GetCharacterMovement()->Velocity.Z< -710.f)
    {Guard(false,FString::Printf(TEXT("school discontinuity %d %s"),Phase,*Here.ToString()));return;}
    Last=Here;
    struct FStop{FVector At;const TCHAR* Frame=nullptr;FVector View=FVector::ZeroVector;bool bDoor=false;};
    const FStop Route[]={
        {{-4650,170,0},TEXT("00-approach"),{2060,-760,336}},{{-1350,170,0},TEXT("01-aid"),{-1350,-1020,232}},{{-1350,-715,0},TEXT("02-register"),{-1340,-2190,149}},
        {{-1350,0,0}},{{2020,0,0},TEXT("03-school"),{3050,-942,340}},{{3030,0,0}},
        {{3030,-1410,0},TEXT("04-stores"),{2960,-2400,194}},{{2910,-1410,0}},{{2910,-1925,0},TEXT("05-racks"),{3430,-2460,167}},
        {{2910,-1445,0},TEXT("06-dock"),{3990,-1320,195}},{{1707,-1445,0},TEXT("07-stairs"),{1707,-2290,362}},
        {{1707,-2360,216},TEXT("08-turn"),{2020,-2030,469}},{{1996,-2360,216}},
        {{1996,-1230,432},TEXT("09-hall"),{2840,-1540,642}},{{2650,-1458,432},TEXT("10-door"),{2650,-1600,556},true},
        {{2650,-1956,432},TEXT("11-class"),{3620,-2190,578}},{{3700,-1956,432},TEXT("12-seats"),{2640,-2110,531}},
        {{2650,-1956,432}},{{2650,-1280,432},TEXT("13-window"),{2650,-700,514}},
        {{1996,-1280,432},TEXT("14-down"),{1996,-2210,522}},{{1996,-2360,216}},{{1707,-2360,216}},{{1707,-1450,0}},
        {{3020,-1450,0},TEXT("15-exit"),{3000,-912,211}},{{3020,0,0}},{{3020,1000,0},TEXT("16-yard"),{810,1490,153}},
        {{2830,1570,0},TEXT("17-clock"),{2855,-1066,518}},
        {{2000,1420,0},TEXT("18-basket"),{681,1720,214}},
        {{-355,1420,0},TEXT("19-return"),{-1272,-670,187}}
    };
    if(Phase>int(UE_ARRAY_COUNT(Route)))
    {
        UE_LOG(LogTemp,Display,TEXT("SCHOOL_SECTION frames=%d z=%g"),Frames,Here.Z);
        if(Guard(Frames>510&&Here.Z<4&&S.MapId==Fog::Campus&&Door.Fraction>.999&&
            S.Districts.FindChecked(Fog::Campus).ShopTravel[2]>.999,TEXT("classroom opened and returned to schoolyard on foot")))PC.EndBench();
        return;
    }
    const auto& Stop=Route[Phase-1];const auto Delta=Stop.At-Here;
    static float Rest;
    if(Wait>24){PC.Forward=0;Guard(false,FString::Printf(TEXT("school obstructed %d at %s"),Phase,*Here.ToString()));return;}
    if(Delta.Size2D()>=12.)
    {
        Rest=0;
        PC.SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
        PC.Forward=Wait<.17?0:FMath::Clamp(Delta.Size2D()/145.,.17,1.);return;
    }
    PC.Forward=0;
    if(Stop.Frame)PC.SetControlRotation((Stop.View-Ch->FieldEye()).Rotation());
    if(!Rest)Rest=Wait;
    if(Wait-Rest<(Stop.Frame?.59f:.19f))return;
    if(Stop.bDoor)
    {
        static bool Tapped=false;
        if(!Tapped)
        {
            if(!Guard(Run->FacingShopDoor()==AFogRun::SchoolDoor&&Run->Prompt().Contains(TEXT("开门")),TEXT("identified 02 latch from corridor")))return;
            Shot(Stop.Frame);PC.Inject(EKeys::F,true);PC.Inject(EKeys::F,false);Tapped=true;return;
        }
        if(Wait-Rest<2.05f)return;
        if(!Guard(!Door.Moving&&Door.Fraction>.999,TEXT("full swing clears desks and threshold")))return;
        Shot(TEXT("10-open"));
    }
    else if(Stop.Frame)Shot(Stop.Frame);
    if(!Guard(FMath::Abs(Delta.Z)<5.,FString::Printf(TEXT("school floor %d at %s"),Phase,*Here.ToString())))return;
    Rest=0;Advance();
}
#endif
