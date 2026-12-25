#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::LineContestBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    if(!bTesting||!V||!Ch||bChangingWorld||Stage==9999)return;
    auto Check=[&](bool OK,const TCHAR* Why)
    {
        Require(OK,Why);
        if(!OK)EndBench();
        return OK;
    };
    auto Shot=[&](const FString& Title)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(Title);
    };
    if(!InFog())
    {
        if(Elapsed<.3f||Stage)return;
        if(!Check(Page==EFogPage::Depot&&V->Slot<0&&!V->bPractice&&
            V->SlotName(0).StartsWith(TEXT("Test_Fog_LineContest_")),TEXT("separate relay observation slot")))return;
        BenchTaps.Add(EKeys::G);BenchTaps.Add(EKeys::Enter);Advance();return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    auto& S=Run->R();auto& L=S.Line;auto& W=Run->Player();
    const bool Observe=FParse::Param(FCommandLine::Get(),TEXT("RidgeStationView"));
    auto Toward=[&](FVector EyeTarget,float Add=0.f)
    {
        auto Look=(EyeTarget-Ch->GetActorLocation()).Rotation();
        Look.Pitch=FMath::Clamp(Look.Pitch+Add,-15.,38.);SetControlRotation(Look);
    };
    if(Stage==0&&Elapsed>.3f)
    {
        if(!GetBenchKit())return;
        if(!Check(S.bPractice&&S.Active()==5&&L.CacheId==1&&!Run->Open(42,W)&&
            Run->Passes.Num()==5&&Run->Holds[2]&&Run->Holds[2]->IsVisible()&&
            Run->Leaves.Num()==6&&Run->Meters.Num()==4&&Run->Clasp&&Run->Clasp->IsVisible()&&
            Run->Waybill&&Run->Waybill->GetAttachParent()==Run->Node(1)->Frame,
            TEXT("initial gate state and courier saddle match the contract")))return;
        SamplePatches=S.Visitor;
        if(Observe)
        {
            const auto* Bin=S.Cache(10);
            if(!Check(!DebugField()&&S.Seed==44131&&Bin&&!Bin->bSearched&&Bin->Contents.Contains(0)&&
                Run->RestockKind(S.Runners[1])==0&&!S.HeardStation(),TEXT("public HUD and sealed restock case before arrival")))return;
            KitMin=Bin->Contents.Num();Subtest=0;
            FFogRound Early;
            Early.Elapsed=18;Early.Line.bVerified=false;Early.CarrierLeft(3);
            if(!Check(Early.HeardStation()&&Early.RadioLog.Contains(TEXT("未核验"))&&!Early.RadioLog.Contains(TEXT("已交付"))&&
                Fog::LineHint(Early,W).Contains(TEXT("未核验")),TEXT("unverified parcel departure never advertised as a delivery")))return;
        }
        // Observe from the entry after equipping the scanner. Competitors still
        // use their normal spawn, route, inventory, contact and escape rules.
        Ch->SetActorEnableCollision(false);Ch->SetActorHiddenInGame(true);
        Ch->GetCharacterMovement()->DisableMovement();
        Toward(Run->Spot(1));
        Advance();return;
    }
    if(Stage==1)
    {
        if(S.Elapsed>2&&V->Phase==0)
        {
            V->Phase=1;Toward(Run->Lift->GetComponentLocation(),1);
        }
        if(S.Elapsed>2.36f&&V->Phase==1){V->Phase=2;Shot(TEXT("zone-00-flyover"));Toward(Run->Spot(1));}
        const int Id=S.MailCarrier();
        if(Observe)
        {
            // Observe the unmodified reference roster, from outside their perception.
            const auto& Buyer=S.Runners[1];
            if(Subtest==0&&Buyer.Count(0)&&Buyer.Target>=Fog::West&&Buyer.Target<=Fog::Air)
            {
                const auto* C=S.Cache(10);
                auto* P=Run->Node(10);
                if(!Check(Buyer.IsActive()&&Buyer.Visited.Contains(10)&&C&&C->bSearched&&C->Contents.Num()==KitMin-1&&
                    !C->Contents.IsEmpty()&&P&&P->LidOpen>.98f&&P->Lid->IsVisible()&&P->Tray&&
                    P->Inserts.ContainsByPredicate([](const auto& Item){return Item&&Item->IsVisible();})&&
                    !S.HeardStation()&&!Run->Prompt().Contains(TEXT("剩 ")),TEXT("physical lid, one pickup and leftovers, no remote stock or advance call")))return;
                UE_LOG(LogTemp,Display,TEXT("CASE_TRACE case=10 before=%d remain=%d gate=%d at=%.2f"),
                    int(KitMin),C->Contents.Num(),Buyer.Target,S.Elapsed);
                Subtest=1;
            }
            if(Subtest==1&&Buyer.Outcome==EFogOutcome::Evacuated&&S.Elapsed>S.RadioAt+.35f)
            {
                if(!Check(S.HeardStation()&&S.RadioLog.Contains(S.NameOf(1))&&S.RadioLog.Contains(TEXT("补齐物资，提前撤离"))&&
                    !S.RadioLog.Contains(Fog::Site(10))&&!S.RadioLog.Contains(TEXT("纤维")),TEXT("station announces restock only on extraction, no private list or coordinates")))return;
                UE_LOG(LogTemp,Display,TEXT("RADIO_TRACE %s"),*S.RadioLog);
                Shot(TEXT("station-1-stock"));Subtest=2;
            }
            if(Subtest==2&&Id>0&&S.Elapsed>S.RadioAt+.36f&&S.Runners[Id].Target==Fog::NextDesk(S,S.Runners[Id]))
            {
                if(!Check(S.HeardStation()&&S.RadioLog.Contains(S.NameOf(Id))&&S.bRadioMail&&
                    !L.bVerified&&Run->LineTarget(W)==Fog::Broadcast,TEXT("courier heads to desk, observer has last broadcast only")))return;
                UE_LOG(LogTemp,Display,TEXT("CARRIER_TRACE desk=%d at=%.2f %s"),S.Runners[Id].Target,S.Elapsed,*S.RadioLog);
                KitOrigin=L.Echo;ClockProbe=L.LastPing;Shot(TEXT("station-2-parcel"));Subtest=3;
            }
            if(Subtest==3&&Id>0&&S.Elapsed-ClockProbe>1.4f)
            {
                if(!Check(L.LastPing==ClockProbe&&L.Echo.Equals(KitOrigin)&&Run->Spot(Fog::Broadcast).Equals(KitOrigin)&&
                    FVector::Dist2D(KitOrigin,S.Runners[Id].Body->FootPoint())>90.,TEXT("sample stays fixed as carrier moves")))return;
                Subtest=4;
            }
            if(Subtest==4&&L.bVerified&&S.Elapsed>S.RadioAt+.3f&&!L.bGone&&S.HeardStation())
            {
                if(!Check(S.RadioLog.Contains(TEXT("核验通过")),TEXT("verification precedes delivery")))return;
                Shot(TEXT("station-3-seal"));Subtest=5;
            }
            if((Subtest==4||Subtest==5)&&L.bGone&&Fog::Quiet(S))
            {
                if(!Check(L.bVerified&&!S.HeardStation()&&S.RadioAt>S.Elapsed&&
                    Fog::LineHint(S,W)==TEXT("浓雾静默")&&!Fog::LineDetail(S,W).Contains(TEXT("撤离")),
                    TEXT("radio and district notes stay quiet until weather clears")))return;
                UE_LOG(LogTemp,Display,TEXT("RADIO_TRACE silent=%.2f receive=%.2f"),S.Elapsed,S.RadioAt);
                Subtest=6;
            }
            if(Subtest==6&&S.Elapsed>S.RadioAt+.45f)
            {
                if(!Check(S.HeardStation()&&S.RadioLog.Contains(TEXT("已交付"))&&!S.bRadioMail,
                    TEXT("latest verified delivery reappears after blackout, no live tracking")))return;
                UE_LOG(LogTemp,Display,TEXT("RADIO_TRACE %s"),*S.RadioLog);
                Shot(TEXT("station-4-received"));Subtest=7;
            }
            if(S.Elapsed>=67.5f&&Subtest!=7)
            {
                Require(false,FString::Printf(TEXT("missing observed stage=%d notice=%s"),Subtest,*S.RadioLog));EndBench();return;
            }
        }
        if(!bObserved&&(Id>0||L.bGone||L.CacheId>=Fog::FirstDrop))
        {
            bObserved=true;
            UE_LOG(LogTemp,Display,TEXT("FOG_LINE_PILOT carrier=%d at=%.2f"),Id,S.Elapsed);
            Shot(TEXT("zone-01-carrier"));
        }
        if(S.Elapsed>44&&V->Phase==2)
        {
            V->Phase=3;const float Was=W.ToolReady,Clock=S.LastPing;
            Run->Tool(0);
            if(!Check(Fog::Quiet(S)&&Fog::FogFront(S)>.99&&S.LastPing==Clock&&W.ToolReady==Was,
                TEXT("fog suppresses scanning without spending cooldown")))return;
            Shot(TEXT("zone-02-weather"));
        }
        if(S.Elapsed>56&&V->Phase==3)
        {
            V->Phase=4;Run->Tool(0);
            if(!Check(!Fog::Quiet(S)&&W.ToolReady>S.Elapsed+31&&S.LastPing==S.Elapsed&&S.bAnnounced,
                TEXT("fog releases, scanning and public delivery operate again")))return;
        }
        if(S.Elapsed<68.f)return;
        UE_LOG(LogTemp,Display,TEXT("FOG_MAIL_OBSERVED seen=%d gone=%d checked=%d cached=%d population=%d escapes=%d"),
            bObserved,L.bGone,L.bVerified,L.CacheId,S.Active(),S.Escaped);
        Require(bObserved,TEXT("at least one autonomous competitor claims the parcel in the reference round"));
        if(!Check(S.Visitor==SamplePatches&&S.SupplyWave==0&&Run->Parcel&&Run->Lift&&Run->Lift->IsVisible()&&
            Run->Fans.Num()==4&&Run->Sling&&Run->Sling->IsVisible()&&S.Cache(S.NextFocus)==nullptr,
            TEXT("one rare roll and an inbound load that cannot yet be opened")))return;
        if(!Check(S.CalledIn==1&&S.Runners.Num()>5&&S.Runners.Num()<=7&&S.Active()<=5,
            TEXT("new wave enters exactly once without exceeding the population cap")))return;
        for(const auto& Other:S.Runners)if(Other.Flight)
        {
            if(!Check(Other.Flight==1&&Other.Id>4&&Other.IsActive()&&Other.Pilot.IsValid()&&Other.Body.IsValid()&&
                Other.Body->GetClass()==Ch->GetClass()&&!Other.Pilot->bExpert&&FVector::Dist2D(Other.Landing,Ch->FootPoint())>2000&&
                FVector::Dist2D(Other.Landing,Run->SupplyLocation())>1110,TEXT("independent new entrant at a distant gate, no elite reroll")))return;
        }
        V->SampleCount=S.Runners.Num();
        ProbeOrigin=Run->SupplyLocation();
        // Inspect the real cable and crate from a fixed viewpoint behind the drop.
        const FVector CameraAt=ProbeOrigin+FVector(-1510,1100,408);
        auto* Camera=GetWorld()->SpawnActor<ACameraActor>(CameraAt,(ProbeOrigin+FVector(0,0,750)-CameraAt).Rotation());
        if(!Check(IsValid(Camera),TEXT("fixed survey camera ready")))return;
        Camera->GetCameraComponent()->SetFieldOfView(79);
        SetViewTarget(Camera);
        Advance();return;
    }
    if(Stage==2&&S.Elapsed>76.8f)
    {
        if(!Check(Run->Parcel&&Run->Hook->IsVisible()&&Run->Lift->GetComponentLocation().Z>1290&&
            // Compare the feet of the new lifting shoes to the 71.6 cm case rim.
            FVector::Dist(Run->Hook->GetComponentLocation()-FVector(0,0,32.5),
                Run->Parcel->GetActorLocation()+FVector(0,0,71.6))<2&&
            S.SupplyWave==0&&!S.bSupply,TEXT("spreader remains attached during descent, no duplicate stock")))return;
        Shot(TEXT("zone-03-landing"));Advance();return;
    }
    if(Stage==3&&S.Elapsed>80.35f)
    {
        auto* Stock=S.Cache(S.NextFocus);
        if(!Check(Stock&&Stock->bSupply&&Stock->Contents.Contains(7)&&Run->Node(S.NextFocus)&&
            S.SupplyWave==1&&!Run->Parcel&&FVector::Dist(Stock->Position,ProbeOrigin)<1,
            TEXT("the actual suspended load releases exactly one searchable black box at the pad")))return;
        if(auto* Camera=Cast<ACameraActor>(GetViewTarget()))
        {
            Camera->SetActorRotation((ProbeOrigin+FVector(0,0,225)-Camera->GetActorLocation()).Rotation());
            Camera->GetCameraComponent()->SetFieldOfView(49);
        }
        Advance();return;
    }
    if(Stage==4&&Elapsed>.25f){Shot(TEXT("zone-04-supplies"));Advance();return;}
    if(Stage==5&&S.Elapsed>91.4f)
    {
        bool Travelled=false,Reached=false;
        for(const auto& Opp:S.Runners)if(Opp.Flight)
        {
            Travelled|=FVector::Dist2D(Opp.Landing,Opp.LastSafe)>480.;
            Reached|=Opp.bSpecial||Opp.Visited.Contains(S.NextFocus)||Opp.Target==S.NextFocus;
        }
        if(!Check(S.Runners.Num()==V->SampleCount&&Travelled&&Reached&&S.Visitor==SamplePatches,
            TEXT("arrivals physically contest the landed crate without multiplying or rerolling the field")))return;
        if(!Check(!Run->Lift->IsVisible()&&!Run->Sling->IsVisible()&&!Run->Hook->IsVisible()&&
            V->Slot<0&&!V->Ledger.Expeditions&&!V->Ledger.LineRuns,TEXT("aircraft departed after release, practice never wrote career values")))return;
        Advance();return;
    }
    if(Stage==6)
    {
        const int Wave=S.Elapsed>=282.4f?3:S.Elapsed>=172.4f?2:1;
        if(S.Active()>5||S.Runners.Num()>11||S.Visitor!=SamplePatches)
        {Check(false,TEXT("population and elite limits hold throughout all deliveries"));return;}
        if(Wave==1||(Wave==2&&V->Phase==5))return;
        int Count=0;TSet<int32> Ids;TSet<FString> Names;
        for(const auto& Bin:S.Caches)if(Bin.bSupply)++Count;
        int Flights[4]={};
        for(const auto& Rival:S.Runners)
        {
            Ids.Add(Rival.Id);Names.Add(S.NameOf(Rival.Id));
            if(!Check(Rival.Flight>=0&&Rival.Flight<=Wave,TEXT("valid reinforcement ticket")))return;
            ++Flights[Rival.Flight];
        }
        if(!Check(Ids.Num()==S.Runners.Num()&&Names.Num()==S.Runners.Num()&&S.SupplyWave==Wave&&
            Count==Wave&&S.CalledIn==Wave&&Flights[0]==5&&Flights[1]<=2&&Flights[2]<=2&&Flights[3]<=2,
            TEXT("each new wave adds a unique case, unique runners and at most two entrants")))return;
        UE_LOG(LogTemp,Display,TEXT("FOG_DELIVERY wave=%d entrants=%d,%d,%d active=%d returned=%d"),
            Wave,Flights[1],Flights[2],Flights[3],S.Active(),S.Escaped);
        V->Phase=5;
        if(Wave==3)
        {
            if(!Observe){EndBench();return;}
            SetViewTarget(Ch);
            BenchTaps.Add(EKeys::M);Advance();return;
        }
    }
    if(Stage==7&&Elapsed>.32f)
    {
        if(!Check(Page==EFogPage::District&&S.HeardStation()&&S.Elapsed-S.RadioAt>5.f,TEXT("last public receipt available on standard district map")))return;
        Shot(TEXT("station-5-map"));BenchTaps.Add(EKeys::M);Advance();return;
    }
    if(Stage==8&&Elapsed>.24f)
    {
        if(!Check(Page==EFogPage::Field,TEXT("map returns to observer")))return;
        const auto Here=Run->Spot(10);
        const auto Face=Run->Node(10)->GetActorForwardVector();
        Ch->SetActorLocation(Here-Face*140.+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-35,Face.Rotation().Yaw,0));
        Advance();return;
    }
    if(Stage==9&&Elapsed>.55f)
    {
        const auto* C=S.Cache(10);
        UE_LOG(LogTemp,Display,TEXT("CASE_TRACE near=%d prompt=%s"),Run->Near(W),*Run->Prompt());
        if(!Check(Run->Near(W)==10&&C&&C->bSearched&&C->Picks().Num()&&
            Run->Prompt().Contains(FString::Printf(TEXT("剩 %d 种"),C->Picks().Num())),
            TEXT("walking up to opened case reveals only current distinct types")))return;
        Shot(TEXT("station-6-open"));BenchTaps.Add(EKeys::F);Advance();return;
    }
    if(Stage==10&&Elapsed>.4f)
    {
        if(!Check(Page==EFogPage::Transfer&&SearchId==10&&W.Activity==EFogActivity::None&&
            S.Cache(10)->StockCount(0)==0,TEXT("F reopens this same shared inventory with the collected part missing")))return;
        Shot(TEXT("station-7-shelf"));BenchTaps.Add(EKeys::G);Advance();return;
    }
    if(Stage==11&&Elapsed>.35f)
    {
        if(!Check(Page==EFogPage::Field,TEXT("close local observation")))return;
        // Counterfactual after the real round. Substitute a visited empty
        // shelf for this scope only. No actor, cargo or ledger is replaced.
        auto* C=S.Cache(10);
        FFogCache Empty;
        Empty.Position=C->Position;Empty.Serial=10;Empty.bSearched=true;Empty.Opening=1;
        TGuardValue<FFogCache> Back(*C,Empty);
        FFogRunner Shopper=W;Shopper.Id=1;Shopper.Visited.Reset();Shopper.Decision=1;
        if(!Check(Run->Near(Shopper)==10&&Run->Prompt().Contains(TEXT("已取空"))&&Shopper.Count(0)==0,
            TEXT("empty shelf obvious nearby without a remote manifest")))return;
        const int Before=Run->RestockBid(Shopper,90);
        Run->GatherAtCase(Shopper,10);
        const int After=Run->RestockBid(Shopper,90);
        UE_LOG(LogTemp,Display,TEXT("CASE_TRACE before=%d next=%d visited=%d count=%d"),Before,After,Shopper.Visited.Contains(10),Shopper.Count(0));
        if(!Check(Before==10&&After>=0&&After!=10&&After<Fog::Relay&&Shopper.Visited.Contains(10)&&Shopper.Count(0)==0,
            TEXT("prior stock unknown, visit reveals empty tray and redirects buyer with no forged cargo")))return;
        EndBench();return;
    }
}
#endif
