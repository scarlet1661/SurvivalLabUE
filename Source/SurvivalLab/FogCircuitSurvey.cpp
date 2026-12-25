#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "FogDistrict.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "Engine/Level.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
namespace FogRouteTest
{
    struct FStep
    {
        FVector P;
        int District=INDEX_NONE;
    };

    // Survey the flat portions after the actual doors, equipment and collision
    // components have loaded. No navigation request can move the pawn.
    bool Plot(UWorld& World,FVector Start,FVector End,const FCollisionQueryParams& Q,TArray<FStep>& Out)
    {
        auto Free=[&](FVector A,FVector B)
        {
            const FVector Mid(0,0,96);
            return !World.SweepTestByChannel(A+Mid,B+Mid,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(41,87),Q)&&World.LineTraceTestByChannel(B+Mid,B-FVector(0,0,22),ECC_Pawn,Q);
        };
        if(Free(Start,End))return true;
        struct FOption{FIntPoint Index;double Cost;};
        auto Before=[](const FOption& A,const FOption& B){return A.Cost<B.Cost;};
        TArray<FOption> Open;
        TMap<FIntPoint,FIntPoint> From;
        TMap<FIntPoint,double> Score;
        const FIntPoint First(0,0);
        From.Add(First,First);Score.Add(First,0.);
        Open.Add({First,0});
        auto At=[&](FIntPoint I){return Start+FVector(44.*I.X,44.*I.Y,0);};
        while(!Open.IsEmpty()&&From.Num()<38000)
        {
            FOption Current;
            Open.HeapPop(Current,Before,EAllowShrinking::No);
            const FVector Here=At(Current.Index);
            if(Free(Here,End))
            {
                TArray<FVector> Back;
                for(FIntPoint K=Current.Index;K!=First;K=From.FindChecked(K))Back.Add(At(K));
                FVector Last=Start;
                for(int I=Back.Num()-1;I>=0;--I)
                {
                    if(Free(Last,End))break;
                    while(I>0&&Free(Last,Back[I-1]))--I;
                    Last=Back[I];Out.Add({Last});
                }
                return true;
            }
            for(int DX=-1;DX<=1;++DX)for(int DY=-1;DY<=1;++DY)
            {
                if(!DX&&!DY)continue;
                auto Key=Current.Index+FIntPoint(DX,DY);
                const double D=Score.FindChecked(Current.Index)+(DX&&DY?62.2254:44.);
                if(Score.Contains(Key)&&Score.FindChecked(Key)<=D)continue;
                const FVector P=At(Key);
                if(D>FVector::Dist2D(Start,End)+5200||!Free(Here,P))continue;
                From.Add(Key,Current.Index);Score.Add(Key,D);
                Open.HeapPush(FOption{Key,D+FVector::Dist2D(P,End)},Before);
            }
        }
        UE_LOG(LogTemp,Warning,TEXT("RING_NOPATH from=%s goal=%s"),*Start.ToString(),*End.ToString());
        return false;
    }

    // Inward-facing checkpoints, not the outside edge of the outgoing road.
    // The spur reaches B1 past the last stair then returns to the same landing.
    TArray<FStep> Itinerary(int Field,bool Back)
    {
        const TArray<FStep> Ring={
            {{-4810,2140,0},0},{{5290,920,0}},{{8150,920,0}},{{11970,0,0}},{{15870,0,0},2},
            {{15870,3170,0}},{{16150,3500,0}},{{16150,4260,0}},{{17140,5510,0}},{{18260,6470,0}},
            {{18260,7800,0}},{{18260,9800,0}},{{18780,10800,0}},{{22590,10800,0},3},
            {{25970,12780,0}},{{27152,12780,0}},{{27152,13970,0}},{{27152,18080,0},5},
            {{27152,20310,0}},{{24700,21016,0}},{{14100,20916,0}},{{11450,20916,0}},
            {{8060,20916,-126}},{{5940,20916,-128}},{{4690,20916,-128},1},{{-5000,17030,-128}},
            {{-5700,17030,-128}},{{-7660,17030,-128}},{{-7660,8800,-128}},
            {{-7660,5600,-384}},{{-7660,2140,-384}},{{-6440,2140,-192}},{{-5700,2140,0}}};
        const TArray<FStep> Spur={{{22960,10800,0}},{{24120,10800,-320}},{{25390,10800,-320}},
            {{26090,10800,-320}},{{26840,10800,-416}},{{27870,10800,-416}},{{28730,10800,-416}},
            {{30400,10800,-416}},{{31290,10800,-416}},{{32100,10630,-416},4}};
        TArray<FStep> Path;
        const int First=Ring.IndexOfByPredicate([&](const FStep& S){return S.District==(Field==4?3:Field);});
        if(Field==4)for(int I=Spur.Num()-1;I>=0;--I)Path.Add(Spur[I]);
        for(int I=0;I<=Ring.Num();++I)
        {
            const auto& Point=Ring[(First+Ring.Num()+(Back?-I:I))%Ring.Num()];
            Path.Add(Point);
            if(Point.District==3&&Field!=4&&I<Ring.Num())
            {
                Path.Append(Spur);
                for(int J=Spur.Num()-2;J>=0;--J)Path.Add(Spur[J]);
                Path.Add(Point);
            }
        }
        if(Field==4)Path.Append(Spur);
        return Path;
    }
}

void FogCircuitSurvey(ARidgeController& PC)
{
    int Field=-1;FParse::Value(FCommandLine::Get(),TEXT("Origin="),Field);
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
        if(!Guard(Field>=0&&Field<6&&PC.Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank125"))&&
                  V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                  TEXT("fresh isolated circuit")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Field;
        FFogLedger Fixture;Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("deploy to district")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night&&!FParse::Param(FCommandLine::Get(),TEXT("CircuitNight")))V->CycleShift();
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    auto* World=PC.GetWorld();
    auto& Ring=Run->Circuit;
    const FVector Origin=Ring.Origin(Field);
    using namespace FogRouteTest;
    static TArray<FStep> Route;
    static int Visited=0,Next=0,Frames=0;
    static double Gap=0,Mass=0,Clock=0,Since=0,Distance=0;
    static FVector Last,Rest;
    static TWeakObjectPtr<ARidgeCharacter> Player;
    static TWeakObjectPtr<UWorld> Instance;
    const bool Back=FParse::Param(FCommandLine::Get(),TEXT("ReturnRing"));
    const bool Approach=FParse::Param(FCommandLine::Get(),TEXT("CircuitPads"));
    if(!Phase)
    {
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        Ch->View=ERidgeCamera::Eye;
        if(Approach)
        {
            const FVector Start[]={{-4810,2140,0},{4690,20916,-128},{16150,3170,0},
                                    {27152,13970,0},{31290,10800,-416},{27152,18080,0}};
            const double Yaw[]={180,0,90,90,180,-90};
            Rest=Start[Field]-Origin;
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Rest+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation({0.,Yaw[Field],0.});
            PC.Side=PC.Forward=0;
        }
        Advance();return;
    }
    if(Phase==1)
    {
        if(Approach&&!Ring.Ready)
        {
            if(Wait>35||Ring.Failed){Guard(false,FString::Printf(TEXT("natural streaming from district %d at %s"),Field,*Ch->FootPoint().ToString()));return;}
            const bool Native=Field==0||Field==1?Run->bLeveeOpen:Field==2?Run->bWharfOpen:
                              Field==5?Run->bCourtOpen:Run->bWalkOpen;
            PC.Forward=Native&&!Ring.Requested&&Wait>.6f?.71f:0.f;
            return;
        }
        PC.Forward=0;
        if(Approach)
        {
            UE_LOG(LogTemp,Display,TEXT("RING_APPROACH home=%d time=%.2f at=%s"),Field,Wait,*Ch->FootPoint().ToString());
            if(!Guard(Ring.Requested&&Ch->GetCharacterMovement()->IsMovingOnGround()&&
                FVector::Dist2D(Ch->FootPoint(),Rest)>235.,TEXT("enter by foot without forcing a load")))return;
        }
        if(!Approach&&!Ring.Advance(*Run))
        {
            if(Wait>90||Ring.Failed)Guard(false,TEXT("load continuous circuit"));
            return;
        }
        if(!Guard(S.EntryMap()==Field&&V->Ledger.Expeditions==1&&!S.bPractice,TEXT("one departure")))return;
        FCollisionQueryParams Q;
        for(auto& P:S.Runners)if(P.Body.IsValid())Q.AddIgnoredActor(P.Body.Get());
        struct FGate{int X,Y,Z,Axis;};
        const FGate Gates[]={{12270,0,0,0},{15400,0,0,0},{16150,3680,0,1},{18260,7120,0,1},
            {27152,14480,0,1},{27152,17420,0,1},{12800,20916,0,0},{5370,20916,-128,0},
            {-5370,17030,-128,0},{-5370,2140,0,0},{25684,10800,-320,0},{31070,10800,-416,0}};
        int Clear=0;
        for(const auto& Door:Gates)
        {
            const FVector P=FVector(Door.X,Door.Y,Door.Z+94)-Origin;
            FVector D=Door.Axis?FVector(0,102,0):FVector(102,0,0);
            FHitResult Hit;
            if(World->SweepSingleByChannel(Hit,P-D,P+D,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,90),Q))
            {
                UE_LOG(LogTemp,Warning,TEXT("RING_OBSTACLE field=%d door=%d,%d actor=%s %s"),Field,Door.X,Door.Y,
                    *GetNameSafe(Hit.GetActor()),Hit.GetActor()?*(Hit.GetActor()->GetActorLocation()+Origin).ToString():TEXT("-"));
            }
            else if(!World->LineTraceTestByChannel(P,P-FVector(0,0,122),ECC_Pawn,Q))
            {
                UE_LOG(LogTemp,Warning,TEXT("RING_GAP %d %d"),Door.X,Door.Y);
            }
            else ++Clear;
        }
        UE_LOG(LogTemp,Display,TEXT("RING_PORTS home=%d clear=%d"),Field,Clear);
        if(!Guard(Clear==UE_ARRAY_COUNT(Gates),TEXT("all twelve ends supported and open")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitMap")))
        {
            const FVector Landmark=Field==0?FVector(15870,0,0):FVector(22590,10800,0);
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Landmark-Origin+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC.Advance(8);return;
        }
        if(Approach)
        {
            auto& W=Run->Player();
            S.Freight=1; S.Watch.bCopied=false;
            S.TrainAt=S.Elapsed;S.AirAt=S.Elapsed;S.RelayBy=0;
            S.bLabAdmit=true;S.LabTravel=1;
            W.Spares.Reset();W.Vault.Reset();W.bMail=false;
            const double Half=Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            for(int G=Fog::West;G<=(S.City()?Fog::East:Fog::Air);++G)
            {
                if(!Guard(Run->Node(G)!=nullptr,TEXT("pickup marker in home district")))return;
                auto At=[&](FVector Offset)
                {
                    Ch->SetActorLocation(Run->Spot(G)+FVector(0,0,Half)+Offset,false,nullptr,ETeleportType::TeleportPhysics);
                    return Run->OnBoardingPad(G,*Ch);
                };
                W.Cargo.Reset();W.Order=0;W.bEcho=false;
                const bool Refused=!Run->GateReady(G,W);
                W.Cargo={0,7};W.Order=2;W.bEcho=true;
                const bool Eligible=Run->GateReady(G,W);
                const bool Center=At(FVector::ZeroVector);
                const bool Edge=At({0,212,0}),Height=At({0,0,62});
                UE_LOG(LogTemp,Display,TEXT("RING_PAD home=%d gate=%d held=%d ready=%d supported=%d far=%d high=%d"),
                       Field,G,Refused,Eligible,Center,Edge,Height);
                if(!Guard(Refused&&Eligible&&Center&&!Edge&&!Height,TEXT("one supported berth, two exclusions and a cargo check")))return;
            }
            PC.EndBench();return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("GatesOnly"))){PC.EndBench();return;}
        const auto Plan=Itinerary(Field,Back);
        Route.Add(Plan[0]);
        for(int I=1;I<Plan.Num();++I)
        {
            const auto& A=Plan[I-1].P;
            const auto& B=Plan[I].P;
            if(A.Z==B.Z&&A.Z>=-128.&&((A.Y!=B.Y&&FVector::Dist2D(A,B)>1950)||
                (A.Y==B.Y&&FMath::Abs(A.X-B.X)>3000)))
            {
                TArray<FStep> Extra;
                if(!Guard(Plot(*World,A-Origin,B-Origin,Q,Extra),
                    FString::Printf(TEXT("capsule route to marker %d"),I)))return;
                for(auto& Way:Extra){Way.P+=Origin;Route.Add(Way);}
            }
            Route.Add(Plan[I]);
        }
        // Only the isolated fixture is positioned. Every subsequent frame
        // uses the normal controller and walking component, in either direction.
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Route[0].P-Origin+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Instance=World;Player=Ch;
        PC.SetControlRotation((Route[1].P-Route[0].P).Rotation());
        Advance();return;
    }
    const FVector Here=Ch->FootPoint()+Origin;
    if(Phase==8&&Wait>.5f)
    {
        if(!Guard(Ring.Region(Here)==(Field==0?2:3)&&Ch->GetCharacterMovement()->IsMovingOnGround(),TEXT("remote chart anchor")))return;
        Shot(TEXT("arrival"));PC.Hotkey(EKeys::M);Advance();return;
    }
    if(Phase==9&&Wait>.6f)
    {
        if(!Guard(PC.Page==EFogPage::District,TEXT("M opens circuit chart")))return;
        Shot(TEXT("circuit"));PC.Hotkey(EKeys::M);Advance();return;
    }
    if(Phase==10&&Wait>.3f)
    {
        if(Guard(PC.Page==EFogPage::Field&&!S.bEnded,TEXT("M resumes walk")))PC.EndBench();
        return;
    }
    if(Phase==2)
    {
        if(Wait<.5f)return;
        if(!Guard(FVector::Dist(Here,Route[0].P)<14&&Ch->GetCharacterMovement()->IsMovingOnGround(),
                  FString::Printf(TEXT("supported start at %s"),*Here.ToString())))return;
        Last=Rest=Here;Clock=S.Elapsed;Mass=Run->Player().WornMass()+Ch->Pack()->Kg();Advance();return;
    }
    if(Phase==3)
    {
        ++Frames;
        Gap=FMath::Max(Gap,FVector::Dist(Last,Here));Distance+=FVector::Dist2D(Last,Here);Last=Here;
        if(FVector::Dist2D(Rest,Here)>45){Rest=Here;Since=Wait;}
        const auto& Step=Route[Next];
        const auto Delta=Step.P-Here;
        const float Weight=Run->Player().WornMass()+Ch->Pack()->Kg();
        if(Gap>42||Player!=Ch||Instance!=World||S.bEnded||S.Elapsed<Clock||V->Ledger.Expeditions!=1||
           Run->Player().Exit!=INDEX_NONE||Run->Player().Waiting>0||Here.Z< -512||Wait-Since>4.f||
           FMath::Abs(Mass-Weight)>.01||V->CrossingReady()||S.EntryMap()!=Field)
        {
            UE_LOG(LogTemp,Warning,TEXT("RING_BREAK home=%d next=%d at=%s want=%s gap=%.1f mode=%d seconds=%.2f stalled=%.2f mass=%.3f"),
                Field,Next,*Here.ToString(),*Step.P.ToString(),Gap,int(Ch->GetCharacterMovement()->MovementMode),S.Elapsed,Wait-Since,Weight-Mass);
            Shot(TEXT("defect"));Guard(false,TEXT("continuity of the physical traversal"));return;
        }
        Clock=S.Elapsed;
        if(Delta.Size2D()<12.)
        {
            PC.Forward=0;
            if(!Guard(FMath::Abs(Delta.Z)<42,FString::Printf(TEXT("road marker %d supported %.1f"),Next,Here.Z)))return;
            if(Step.District>=0)
            {
                if(!Guard(Ring.Region(Here)==Step.District&&Ch->GetCharacterMovement()->IsMovingOnGround(),TEXT("walked inside district")))return;
                Visited|=1<<Step.District;
                UE_LOG(LogTemp,Display,TEXT("RING_VISIT home=%d back=%d region=%d at=%s time=%.2f m=%.2f"),Field,Back,Step.District,*Here.ToString(),S.Elapsed,Distance/100.);
                Shot(*FString::Printf(TEXT("stop-%02d-%d"),Next,Step.District));
            }
            ++Next;
            if(Next==Route.Num())
            {
                UE_LOG(LogTemp,Display,TEXT("RING_RETURN home=%d back=%d frames=%d mask=%d m=%.2f gap=%.2f duration=%.2f"),Field,Back,Frames,Visited,Distance/100.,Gap,Wait);
                if(!Guard(Visited==63&&FVector::Dist2D(Here,Route[0].P)<20&&S.MapId==Field&&!S.bSaved,
                    TEXT("all districts reached and original landing recovered before settlement")))return;
                PC.EndBench();return;
            }
            return;
        }
        PC.SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
        PC.Side=0;PC.Forward=FMath::Clamp(Delta.Size2D()/79.,.19,1.);return;
    }
}
#endif
