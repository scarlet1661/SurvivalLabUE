#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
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
void FogEdgeSurvey(ARidgeController& PC)
{
    int Field=-1;FParse::Value(FCommandLine::Get(),TEXT("EdgeMap="),Field);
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
        if(!Guard(Field>=0&&Field<6&&PC.Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank124"))&&
                  V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                  TEXT("fresh isolated edge route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Field;
        FFogLedger Fixture;Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("deploy to district")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night&&!FParse::Param(FCommandLine::Get(),TEXT("EdgeNight")))V->CycleShift();
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    if(!Phase)
    {
        if((Field<2||Field==5)&&!Run->bLeveeOpen)Run->OpenLevee();
        const bool Ready=Field<2?Run->bLeveeOpen:Field==2?Run->bWharfOpen:
            Field==3?(Run->bCourtOpen&&Run->bWalkOpen):Field==4?Run->bWalkOpen:Run->bCourtOpen;
        if(!Ready&&Wait<55)return;
        if(!Guard(Ready&&S.MapId==Field,TEXT("expected streamed handoffs")))return;
        auto* World=PC.GetWorld();
        FCollisionQueryParams Q;
        for(auto& P:S.Runners)if(P.Body.IsValid())Q.AddIgnoredActor(P.Body.Get());
        struct FBounds{int MinX,MaxX,MaxY;};
        constexpr FBounds Bounds[]={{-5370,12270,3925},{-5370,5370,3925},{-5100,10100,3680},
            {-5100,10100,3680},{-5030,9580,2700},{-5100,10100,3680}};
        const auto Box=Bounds[Field];
        // Approved passages, in map coordinates. The east cut-through narrows
        // at the freight stacks, so survey its actual rim rather than the void.
        struct FOpening{int Map,Side,Lo,Hi;};
        constexpr FOpening Gates[]={{0,0,1960,2320},{0,1,-320,320},{1,0,-1840,-1490},{1,1,2090,2720},
            {2,0,-320,320},{2,3,-4560,-4140},{3,2,-2460,-2020},{3,3,6540,7050},
            {4,0,-150,150},{5,0,-300,65},{5,2,9140,9660}};
        int Samples=0,Leaks=0;
        int GateUse[UE_ARRAY_COUNT(Gates)]{};
        for(int Half:{35,90})for(int Side=0;Side<4;++Side)
        {
            int Start=INT_MIN;
            const bool AlongY=Side<2;
            const int Span=Field==0&&Side==1?3040:Box.MaxY;
            const int Min=AlongY?-Span:Box.MinX,Max=AlongY?Span:Box.MaxX;
            const int Sign=Side%2?1:-1;
            const FVector Across=AlongY?FVector(160*Sign,0,0):FVector(0,160*Sign,0);
            for(int I=Min;I<=Max+16;I+=16)
            {
                const int Y=Field==0&&I>5480?(I<7930?1390:3040):Span;
                const FVector P=AlongY?FVector(Side?Box.MaxX:Box.MinX,I,Half+3):FVector(I,Sign*Y,Half+3);
                const bool Free=I<=Max&&!World->SweepTestByChannel(P-Across,P+Across,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(34,Half),Q);
                ++Samples;
                if(Free)
                {
                    bool Legal=false;
                    for(int K=0;K<UE_ARRAY_COUNT(Gates);++K)
                    {
                        const auto& G=Gates[K];
                        if(G.Map!=Field||G.Side!=Side||I<G.Lo||I>G.Hi)continue;
                        Legal=true;GateUse[K]|=Half==35?1:2;
                    }
                    if(!Legal)++Leaks;
                }
                if(Free&&Start==INT_MIN)Start=I;
                if(!Free&&Start!=INT_MIN)
                {
                    UE_LOG(LogTemp,Display,TEXT("EDGE_GATE %d %d %d %d:%d"),Field,Half,Side,Start,I-16);
                    Start=INT_MIN;
                }
            }
        }
        TArray<ARidgeBarrier*> Rows;
        for(AActor* A:World->PersistentLevel->Actors)
            if(auto* Block=Cast<ARidgeBarrier>(A);Block&&
                Block->HalfSize.Equals(FVector(396,440.5,560),1.0))Rows.Add(Block);
        int Pairs=0,Holes=0;
        for(auto* Left:Rows)for(auto* Right:Rows)
        {
            const FVector D=Right->GetActorLocation()-Left->GetActorLocation();
            if(D.X<900||D.X>925||FMath::Abs(D.Y)>.5||FMath::Abs(D.Z)>.5)continue;
            const FVector Mid=Left->GetActorLocation()+D*.5;
            const int Was=Holes;
            for(int Height:{45,155,570,1070})for(int Direction:{-1,1})
            {
                const FVector Centre(Mid.X,Mid.Y,Height),Delta(0,Direction*408,0);
                if(!World->LineTraceTestByChannel(Centre-Delta,Centre+Delta,ECC_Visibility,Q))++Holes;
            }
            if(Was!=Holes)UE_LOG(LogTemp,Display,TEXT("EDGE_HOLE %.0f %.0f %d"),Mid.X,Mid.Y,Holes-Was);
            ++Pairs;
        }
        UE_LOG(LogTemp,Display,TEXT("EDGE_SCAN %d samples=%d rows=%d pairs=%d holes=%d"),Field,Samples,Rows.Num(),Pairs,Holes);
        constexpr int Expected[]={2,0,13,8,0,18};
        if(!Guard(Pairs==Expected[Field]&&!Holes,TEXT("bidirectional front and rear joint cover"))||
           !Guard(!Leaks,TEXT("no outer crossing off designated links")))return;
        for(int K=0;K<UE_ARRAY_COUNT(Gates);++K)if(Gates[K].Map==Field&&
            !Guard(GateUse[K]==3,TEXT("standing and prone passage remain open")))return;
        int Loaded=0;
        for(auto* L:World->GetLevels())for(auto& Obj:L->Actors)
        {
            if(!Obj||!Obj->ActorHasTag(TEXT("WallJoint")))continue;
            const auto* M=Obj->FindComponentByClass<UStaticMeshComponent>();
            if(!Guard(M&&M->IsRegistered()&&M->IsVisible()&&!M->bHiddenInGame&&M->GetStaticMesh()&&
                Obj->GetActorEnableCollision(),TEXT("wall joint skin and blocker loaded")))return;
            ++Loaded;
        }
        UE_LOG(LogTemp,Display,TEXT("EDGE_ACCESS seams=%d all=%d leaks=%d"),Pairs,Loaded,Leaks);
        if(!Guard(Loaded>=Pairs,TEXT("at least local joints registered")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))){PC.EndBench();return;}
        auto* Camera=World->SpawnActor<ACameraActor>();
        Camera->GetCameraComponent()->bConstrainAspectRatio=false;
        Camera->GetCameraComponent()->SetFieldOfView(76.f);
        PC.SetViewTarget(Camera);if(auto* Hud=PC.GetHUD())Hud->bShowHUD=false;
        Advance();return;
    }
    struct FView{FVector At,Aim;};
    const FView Views[][3]={
        {{{8830,-1830,50},{8975,-2470,180}},{{6360,-820,161},{7880,-1210,135}},{{11300,350,340},{12270,0,95}}},
        {{{-4650,-1450,162},{-5760,-1710,132}},{{4840,2190,56},{5680,2470,67}},{{0,-3060,498},{-1060,-4120,34}}},
        {{{-3260,-2090,56},{-3451,-2840,249}},{{-3390,-2440,152},{-3451,-2840,186}},{{-2900,-3960,830},{-3451,-3350,510}}},
        {{{300,-1980,175},{679,-2840,342}},{{698,2630,80},{679,2830,140}},{{-2840,2400,1300},{-3501,3350,900}}},
        {{{-4400,42,162},{-5320,0,149}},{{6200,-2010,52},{7210,-2630,83}},{{8670,1970,158},{9560,2540,144}}},
        {{{-900,-1900,189},{-1347,-3100,345}},{{-1250,-2480,55},{-1347,-2840,119}},{{-1580,-4030,632},{-1347,-3500,461}}}};
    if(Phase>6){PC.EndBench();return;}
    const int I=(Phase-1)/2;
    if(Phase%2)
    {
        auto* Cam=Cast<ACameraActor>(PC.GetViewTarget());
        if(!Guard(!!Cam,TEXT("survey camera active")))return;
        const auto& Vw=Views[Field][I];
        Cam->SetActorLocationAndRotation(Vw.At,(Vw.Aim-Vw.At).Rotation());
        Advance();return;
    }
    if(Wait<1.15)return;
    Shot(I==0?TEXT("01-line"):I==1?TEXT("02-low"):TEXT("03-edge"));
    Advance();
}
#endif
