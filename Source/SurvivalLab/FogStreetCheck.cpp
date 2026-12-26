#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogPoint.h"
#include "FogChartMarks.h"
#include "FogRun.h"
#include "FogCabin.h"
#include "FogOrigin.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "RidgeSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#if WITH_EDITOR
#include "RidgeArticulation.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#endif

#if !UE_BUILD_SHIPPING
void ARidgeController::StreetTest()
{
    auto* V=Voyage();
    if(bChangingWorld||bStartDepot||(Elapsed<.1f&&Stage<500))return;
    if(!bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_")))
    {Require(false,TEXT("street tests require their own cabin"));EndBench();return;}
    FString Option;
    FParse::Value(FCommandLine::Get(),TEXT("Street="),Option);
    const bool Cross=Option.StartsWith(TEXT("Hall"))&&Option.Len()>5;
    const bool TrainingPass=Option==TEXT("HallTrainingB");
    if(Cross&&PassageTest(Option))return;
    const bool Landing=Cross&&V->Round.bFromHall;
    const bool East=!Landing&&Option.EndsWith(TEXT("B"));
    const bool Hall=!Landing&&Option.StartsWith(TEXT("Hall"));
    const bool Lab=Option.StartsWith(TEXT("Lab"));
    const bool MoveTest=Option.StartsWith(TEXT("LabMove"));
    const bool Campus=Option.StartsWith(TEXT("Campus"));
    const int Map=Campus?Fog::Campus:Lab?Fog::Lab:Hall?Fog::Hall:Fog::Tiger;
    const int Gate=East?Fog::East:Fog::West;
    const int Mark=Campus&&V->Phase!=2?Fog::AidHall:Lab&&East&&V->Phase!=2?Fog::AccessDesk:Hall?Fog::LabAccess:Gate;
    const auto& L=V->Ledger;
    auto& Phase=V->Phase;
    auto Proof=[&](bool OK,const TCHAR* Label)
    {
        Require(OK,Label);
        if(OK)return true;
        UE_LOG(LogTemp,Error,TEXT("STREET_ERROR %s phase=%d step=%d page=%d xyz=%s reason=%s %s"), Label,Phase,Stage,int(Page),
            *GetPawn()->GetActorLocation().ToCompactString(),*V->Report,*DepartureReason);
        EndBench();return false;
    };
    auto Frame=[&](const TCHAR* Key)
    {
        if(bObserved||FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))return false;
        TakeFrame(Key);bObserved=true;return true;
    };
    auto Home=[&]()
    {
        if(Elapsed<.6f)return;
        if(Campus&&!Proof(L.Count(FogStore::Water)>=1&&L.Count(FogStore::CareGauze)>=1&&
             (!East||L.Count(FogStore::CareRation)>=1),TEXT("aid and freight articles delivered to the same save")))return;
        if(MoveTest&&!Proof(L.Duty.Met()&&L.Duty.Checked==1&&L.Duty.bWarrant==East&&!L.Duty.Way&&
            !L.Transfer.Issued(),TEXT("only successful recovery of both articles yields unsigned relocation proof")))return;
        if(Lab&&!Proof(L.Count(7)==int(East)&&L.Count(6)==int(East),TEXT("locker has exact rewards, no reward granted on short return")))return;
        Proof(L.Returns==1&&L.Expeditions==1&&L.Placed()&&!L.Wearing.Gear.IsEmpty()&&L.Total()>0,
            TEXT("one settled street run with recovered kit, balanced storage and no duplicate"));
        EndBench();
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"))&&(!Cross||!InFog())){Home();return;}
    if(!InFog())
    {
        if(Elapsed<.5f)return;
        if(Phase==3){Home();return;}
        if(Phase==1)
        {
            if(!Proof(V->Suspended()&&V->Round.MapId==Map&&!L.Returns&&V->Round.Runners[0].Cargo.Num()==V->SampleCount,
                TEXT("cabin holds the unfinished street and its exact carried items")))return;
            Phase=2;ViewPage(EFogPage::Depot);Hotkey(EKeys::Enter);
            Proof(bChangingWorld,TEXT("resume same street from cabin"));return;
        }
        if(Stage==0)
        {
            if(MoveTest)
            {
                auto* S0=PersonalStory.Get();
                if(!Proof(S0&&!S0->Signed()&&V->Slot<0,TEXT("fresh signed-provenance lab test")))return;
                S0->Identity=FGuid::NewGuid();S0->Alias=TEXT("BERTH7");
                if(!Proof(S0->Store(*this,true),TEXT("issue a test badge for laboratory route")))return;
                S0->Path=FogOrigin::Leaver;
                if(!Proof(S0->Store(*this,false)&&V->VisitLeader(S0,L.Revision,FogDuty::Meet),TEXT("register duty on the ship")))return;
                int N=0;
                while(N<3&&!L.Duty.Copy(N).Matches(L.Duty.Original()))++N;
                if(!Proof(V->VisitLeader(S0,L.Revision,FogDuty::Compare,N)&&!L.Duty.bWarrant,TEXT("first matching duty slip before lab")))return;
            }
            auto Seed=L;Seed.Cabin.Issued=Seed.Expeditions;
            if(!Proof(!L.Expeditions&&V->Commit(Seed),TEXT("fresh isolated ledger with departure allowance")))return;
            V->Kit=(Hall&&!East)||Cross?1:0;V->Contract=-1;V->Module=-1;V->Level=0;V->MapId=0;V->bPractice=false;
            if(Hall&&FParse::Param(FCommandLine::Get(),TEXT("RidgeHallSteps"))&&
                FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast")))
            {
                V->Kit=1;
                if(!Proof(V->Choose(FogStore::Pack,1),TEXT("bring a real patrol pack")))return;
            }
            if(Cross&&!Proof(V->Choose(FogStore::Vest,1)&&V->Choose(FogStore::Safe,1),
                TEXT("reserve a real stored vest and personal safe before deployment")))return;
            V->Shift=EFogShift::Live;V->CycleShift();if(!East)V->CycleShift();
            ViewPage(EFogPage::Depot);Hotkey(EKeys::PageDown);Hotkey(EKeys::D);
            if(!Proof(V->MapId==0&&Page==EFogPage::Depot,TEXT("retired shortcuts do not change departure")))return;
            Hotkey(EKeys::O);Hotkey(EKeys::Three);
            if(!Proof(V->MapId==0&&Page==EFogPage::Itinerary&&PreviewField==Fog::Tiger,TEXT("Tiger Mouth preview does not set the departure")))return;
            Hotkey(EKeys::Escape);Hotkey(EKeys::O);
            for(int I=0;I<Map;++I)Hotkey(EKeys::Right);
            if(!Proof(PreviewField==Map&&V->MapId==0,TEXT("fresh preview starts from the actual origin")))return;
            Hotkey(EKeys::Enter);
            if(!Proof(Page==EFogPage::Depot&&V->MapId==Map&&!bChangingWorld,TEXT("reached desired origin using only itinerary keys")))return;
            Advance();return;
        }
        if(Frame(TEXT("street-01-plan")))return;
        if(TrainingPass)V->bPractice=true;
        Phase=1;Hotkey(EKeys::Enter);Proof(bChangingWorld,TEXT("departure through ordinary confirm"));return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady||Run->R().Runners.IsEmpty())return;
    auto& S=Run->R();
    auto& W=Run->Player();
    const FVector Here=Runner()->FootPoint();
    auto HasPin=[&](int Id)
    {
        auto* UI=Cast<ARidgeHUD>(GetHUD());
        return UI&&UI->Buttons.ContainsByPredicate([&](const auto& B){return B.Key==EKeys::F8&&B.Index==Id;});
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSitePrint")))
    {
        // Offline departure artwork. The editor runs a separate isolated case.
        // No lens, UI state, staging actor or capture code enters a player's run.
        struct FShot { FVector Eye; FVector Aim; float Angle; };
        const FShot Plates[][3]={
            { {{-4720,1720,338},{-2020,-1220,874},57}, {{-498,715,517},{-3290,-1230,1020},56}, {{-4568,-290,851},{-2450,-1290,1211},66} },
            { {{-1940,-734,193},{-310,58,270},67}, {{-1100,116,134},{-405,15,194},72}, {{-154,70,164},{1700,-164,179},67} },
            { {{-620,-104,149},{313,28,201},64}, {{-260,-59,143},{324,15,189},74}, {{4667,-158,146},{5600,64,183},72} },
            { {{-2880,195,171},{-2100,-1116,203},70}, {{-1640,2140,223},{280,-1041,203},73}, {{3022,108,184},{4600,-69,237},67} }
        };
        static_assert(UE_ARRAY_COUNT(Plates)==Fog::FieldCount-Fog::Tiger);
        if(!Stage)
        {
            if(!Proof(S.MapId==Map&&S.City()&&!S.bEnded&&Fog::DistrictRaid(Map)&&
                !FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")),TEXT("editor card view in chosen street")))return;
            ACameraActor* Cam=GetWorld()->SpawnActor<ACameraActor>();
            if(!Proof(Cam!=nullptr,TEXT("created site artwork lens")))return;
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            for(auto& Guest:S.Runners)if(Guest.Id>0)Guest.NextSignal=S.Limit;
            Cam->GetCameraComponent()->bConstrainAspectRatio=false;
            SetViewTarget(Cam);
            Advance();return;
        }
        if(Stage>6){EndBench();return;}
        auto* Cam=Cast<ACameraActor>(GetViewTarget());
        if(Stage%2==0&&Elapsed<1.35f)return;
        if(!Proof(Cam!=nullptr&&!S.bEnded,TEXT("site view holds for exposure")))return;
        const auto& Shot=Plates[Map-Fog::Tiger][(Stage-1)/2];
        if(Stage%2)
        {
            Cam->SetActorLocationAndRotation(Shot.Eye,(Shot.Aim-Shot.Eye).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(Shot.Angle);
            Advance();return;
        }
        TakeFrame(FString::Printf(TEXT("card-%d-%d"),Map,Stage/2));
        Advance();return;
    }
    // A route-only fixture isolates geometry, packaging and receipts from a firefight.
    // TigerA, TigerB, HallA and LabA retain live opponent attacks.
    // Both clearance comparisons need a living evacuee, with and without the proof.
    if(Cross||MoveTest||(Campus&&East)||(Lab&&East)||Option==TEXT("TigerRouteB")||Option==TEXT("HallB"))
        for(auto& Rival:S.Runners)if(Rival.Id>0)Rival.NextSignal=S.Limit;
#if WITH_EDITOR
#include "FogHallStepCheck.inl"
#endif
    if(S.bEnded)
    {
        if(!Proof(S.bSaved&&S.bReceiptValid&&S.ExitUsed==Gate&&L.Returns==1&&W.Outcome==EFogOutcome::Evacuated&&
            S.Trip>(East?129:18),TEXT("walked to chosen gate and took recovered supplies back exactly once")))return;
        if(Frame(TEXT("street-06-receipt")))return;
        UE_LOG(LogTemp,Display,TEXT("STREET_SETTLED %s gate=%d walked=%.1f cargo=%d returns=%d"),*Option,Gate,S.Trip,V->SampleCount,L.Returns);
        Phase=3;Run->SendHome(false);return;
    }
    const bool CheckTurns=FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnCheck"));
    if(Stage==430||Stage==431||Stage==432)
    {
        if(Elapsed<.4f)return;
        if(!Proof(Page==EFogPage::Field&&!S.bRouteMuted&&Run->NextTurn.IsSet(),
            TEXT("world marker survives turning away from the selected route")))return;
        const double Heading=(Run->NextTurn.GetValue()-Here).Rotation().Yaw;
        const double Error=FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw,Heading));
        if(!Proof(Stage==430?Error>150.:Error<25.,TEXT("wrong turn and facing the first leg are distinguishable")))return;
        if(Frame(Stage==430?TEXT("turn-back"):Stage==431?TEXT("turn-forward"):TEXT("turn-ground")))return;
        const double Pitch=Stage==431?(Run->NextTurn.GetValue()-Runner()->FieldEye()).Rotation().Pitch+6.:-15.;
        SetControlRotation(FRotator(Pitch,Heading,0));
        Advance(Stage==432?6:Stage+1);return;
    }
    const bool bVerifyFloors=FParse::Param(FCommandLine::Get(),TEXT("RidgeLayerCheck"));
    if(Stage==420||Stage==421||Stage==422)
    {
        if(Elapsed<.33f)return;
        auto* HUD=Cast<ARidgeHUD>(GetHUD());
        if(!Proof(Page==EFogPage::District&&HUD&&HUD->ImageSite==S.MapId&&HUD->bFloorImage&&
            HasPin(Fog::West)&&HasPin(Fog::East)&&HasPin(Fog::LabAccess)==Hall&&
            !FogMarks::Below(Map,Here),TEXT("actual floor slate, exits and local marks on return")))return;
        if(Stage==422&&!Proof(W.Exit==Gate&&W.Waiting>1.f,TEXT("opening the map does not restart the actual countdown")))return;
        if(Frame(Stage==420?TEXT("return-surface"):Stage==421?TEXT("lab-after-crossing"):TEXT("active-evacuation")))return;
        Hotkey(EKeys::M);Advance(Stage==422?10:7);return;
    }
    if(Stage==0)
    {
        if(Elapsed<.55f)return;
        if(Landing)
        {
            if(CheckTurns&&!Proof(S.bRouteMuted&&Run->Hint.IsEmpty()&&!Run->NextTurn.IsSet(),TEXT("no forced guidance on the other side of the passage")))return;
            Hotkey(EKeys::M);Hotkey(EKeys::One);
            if(CheckTurns&&!Proof(!S.bRouteMuted&&!Run->Hint.IsEmpty()&&Run->Objective()==Fog::West,TEXT("selecting the new local gate resumes guidance")))return;
            if(bVerifyFloors){Advance(421);return;}
            Hotkey(EKeys::M);Advance(7);return;
        }
        if(Phase==2)
        {
            if(!Proof(S.City()&&S.MapId==Map&&S.Cache(0)->bSearched&&S.Cache(0)->Contents.IsEmpty()&&
                W.Cargo.Num()==V->SampleCount&&S.MarkNode==Mark,TEXT("resume preserves empty chest, pack and pin")))return;
            Advance(Campus?70:Lab&&East?55:Hall?29:7);return;
        }
        if(Frame(TEXT("street-02-entry")))return;
        if(!Proof(S.MapId==Map&&S.City()&&S.bPractice==TrainingPass&&Run->Points.Num()==37&&S.Caches.Num()==35&&
            Run->YardLamps.Num()==(Campus?37:Lab?49:Hall?56:18)&&Run->IndoorPower.Num()==Run->YardLamps.Num()&&
            Run->NightPower.Num()==Run->YardLamps.Num()&&S.Limit==(Campus?930:Landing?960:Lab?780:Hall?960:870)&&S.Contract<0&&S.Line.bGone&&!S.Line.bScheduled&&S.Runners.Num()>1,
            TEXT("fixed 35 district cases, two gates, timed free raid with rivals, no trial schedule")))return;
        int32 KeyFixtures=0;
        for(const auto& Lamp:Run->YardLamps)KeyFixtures+=Lamp&&Lamp->CastShadows?1:0;
        if(!Proof(KeyFixtures==((Lab||Hall)?3:2),TEXT("district uses shadow-casting pools at the intended fittings")))return;
        int32 FixedHour=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("RidgeLightHour="),FixedHour)&&
            !Proof(Run->SolarHour==FixedHour,TEXT("district camera samples requested local hour")))return;
        for(int I=0;I<Fog::Relay;++I)
        {
            auto* Bin=Run->Node(I);auto* Cache=S.Cache(I);
            if(!Proof(Bin&&Cache&&Bin->FindCaseWall(*Cache),TEXT("one paired physical case wall")))return;
            if(Cache->bLabDisplay&&!Proof(Bin->DisplayShelf&&Cache->Exposed()&&!Bin->CaseWall->GetActorEnableCollision()&&
                Bin->ExposedItems.Num()==Cache->StockPieces(false).Num(),TEXT("instead of a blocker every item is shown")))return;
            const auto Way=Run->Path.To(Here,Run->Spot(I),true,false);
            if(Lab&&Run->Spot(I).X>320)
            {
                if(!Proof(Way.IsEmpty(),TEXT("no access to locked core or records")))return;
                continue;
            }
            if(Way.IsEmpty())UE_LOG(LogTemp,Error,TEXT("STREET_UNREACHABLE %d at %s"),I,*Run->Spot(I).ToString());
            if(!Proof(!Way.IsEmpty()&&FVector::Dist2D(Way.Last(),Run->Spot(I))<=145,TEXT("walkable supply path from spawn")))return;
        }
        if(!Proof(!Run->Path.To(Here,Run->Spot(Fog::West),false,false).IsEmpty()&&
            Run->Path.To(Here,Run->Spot(Fog::East),false,false).IsEmpty()==Lab&&
            (Campus?(Run->Spot(17).Z==15&&S.Cache(5)->Extras.Contains(FogStore::Water)&&
                S.Cache(5)->Extras.Contains(FogStore::CareGauze)&&S.Cache(17)->Extras.Contains(FogStore::CareRation)):
             Lab?(GetWorld()->LineTraceTestByChannel({150,0,142},{501,0,142},ECC_Visibility)&&!S.bLabAdmit&&
                !Run->Open(Fog::East,W)&&Run->Open(Fog::West,W)&&S.Cache(17)->Contents.Contains(7)&&S.Cache(9)->Contents.Contains(6)):
             Hall?!Run->Path.To(Here,Fog::FStreet::Lower(),false,false).IsEmpty():Run->Path.To(Here,FVector(2200,-1240,0),false,true).IsEmpty())&&
            Run->GateTime(Fog::West)==7&&Run->GateTime(Fog::East)==4&&
            !Run->Open(Fog::Train,W)&&!Run->Open(Fog::Air,W),TEXT("perimeter connected with the expected interior access restrictions")))return;
        // Compare live gate actors and the player-facing route titles, not
        // just the catalogue. West is north-west on each of these four maps.
        static const TCHAR* ALabels[]={TEXT("货站栈桥"),TEXT("主楼渡口"),TEXT("后勤出口"),TEXT("校区西门")};
        static const TCHAR* BLabels[]={TEXT("南线接驳"),TEXT("后院车道"),TEXT("货运井"),TEXT("装卸站")};
        for(int32 PortIndex=0;PortIndex<2;++PortIndex)
        {
            const int32 Port=Fog::West+PortIndex;
            const FVector Location=Run->Spot(Port);
            const FString Display=Run->PlaceName(Port);
            if(!Proof(Display.StartsWith(PortIndex?TEXT("B "):TEXT("A "))&&
                Display.Contains((PortIndex?BLabels:ALabels)[Map-Fog::Tiger])&&
                Display==Fog::FStreet::Sector(Map,Location)&&
                (PortIndex?(Location.X>8000&&Location.Y>1700):(Location.X< -3650&&Location.Y< -1650)),
                TEXT("physical gate, route title and near-location banner agree")))return;
        }
        if(Campus&&!Proof(Run->PlaceName(5)==TEXT("06  救济点")&&Run->PlaceName(7)==TEXT("08  失物招领")&&
            Run->PlaceName(17)==TEXT("18  远岬站玉米货柜")&&Run->Spot(5).X<0&&Run->Spot(7).X>0&&
            Run->Spot(17).X>6300&&Run->Spot(17).Y<0&&Run->PlaceName(17)==Fog::FStreet::Sector(Map,Run->Spot(17)),
            TEXT("relief, lost property and grain names agree with painted numbers and entrance side")))return;
        if(Lab&&!Proof(Run->PlaceName(5)==TEXT("06  门禁台")&&Run->Spot(5).X<320&&
            Run->PlaceName(9)==TEXT("10  档案机房")&&Run->Spot(9).X>320&&
            Run->PlaceName(17)==TEXT("18  核心机柜")&&Run->Spot(17).X>5580,
            TEXT("06 desk before the locked door, 10 and 18 behind it")))return;
        if(Hall&&!Proof(Run->PlaceName(Fog::LabAccess)==TEXT("B1  实验室入口")&&
            Run->PlaceName(Fog::LabAccess)==Fog::FStreet::Sector(Map,Run->Spot(Fog::LabAccess))&&
            Run->Spot(Fog::LabAccess).Z== -320,TEXT("B1 passage is separate from ground-floor exits")))return;
        UE_LOG(LogTemp,Display,TEXT("STREET_ROUTES %s cases=35 gates=2 walls=%d actors=%d"),*Option,Run->Path.Blocks.Num(),S.Runners.Num());
        SetControlRotation(FRotator::ZeroRotator);Inject(EKeys::W,true);Advance();return;
    }
    if(Stage==1)
    {
        if(Lab)
        {
            if(Here.X< -4485&&Elapsed<2.f)return;
            Inject(EKeys::W,false);SetControlRotation(FRotator(0,90,0));Inject(EKeys::W,true);
            Advance(781);return;
        }
        if(Here.X< -4455&&Elapsed<1.8f)return;
        Inject(EKeys::W,false);SetControlRotation(FRotator(0,90,0));Inject(EKeys::W,true);
        Advance(782);return;
    }
    if(Stage==782)
    {
        if(Here.Y<294&&Elapsed<2.5f)return;
        Inject(EKeys::W,false);SetControlRotation(FRotator::ZeroRotator);Advance(2);return;
    }
    if(Stage==781)
    {
        if(Here.Y<325&&Elapsed<2.5f)return;
        Inject(EKeys::W,false);Advance(2);return;
    }
    if(Stage==2&&Elapsed>.5f)
    {
        if(Lab)
        {
            const auto* P=Run->Node(0);
            if(!Proof(P&&P->ExposedItems.Num()>0,TEXT("open seat instead of entry case")))return;
            const int Pick=P->ExposedItems.IndexOfByPredicate([](const FFogTile& T)
                {return FogStore::IsGear(T.Kind)&&FogStore::SlotOf(T.Kind)==FogStore::Pack;});
            if(!Proof(Pick>=0,TEXT("starter bag is a visible piece")))return;
            SetControlRotation((P->Inserts[Pick]->Bounds.Origin-Runner()->FieldEye()).Rotation());
            if(!Proof(Run->Near(W)==0&&Run->Prompt().Contains(W.bHasPack?TEXT("拾取"):TEXT("穿上")),TEXT("walk from landing to real exposed item")))return;
            Hotkey(EKeys::G);Advance();return;
        }
        if(!Proof(Run->Near(W)==0,TEXT("walk from landing to first case through visible space")))return;
        Hotkey(EKeys::F);Advance();return;
    }
    if(Stage==3&&Elapsed>.25f)
    {
        if(Lab)
        {
            if(!Proof(Page==EFogPage::Transfer&&SearchId==0&&W.Activity==EFogActivity::None,TEXT("G opens only the items in reach without a search timer")))return;
        }
        else if(!Proof(Page==EFogPage::Transfer&&W.Activity==EFogActivity::Search,TEXT("ordinary F starts gradual street search")))return;
        Advance();return;
    }
    if(Stage==4&&(S.Cache(0)->bSearched||Elapsed>11))
    {
        if(Frame(TEXT("street-03-case")))return;
        V->SampleCount=S.Cache(0)->Contents.Num();
        if(!Proof(V->SampleCount>0&&PackCaseForBench()&&W.bHasPack&&W.Cargo.Num()==V->SampleCount,TEXT("each selected street item goes into bag")))return;
        Hotkey(EKeys::M);Hotkey(Hall||Campus?EKeys::Four:East?EKeys::Two:EKeys::One);Advance();return;
    }
    if(Stage==5&&Elapsed>.45f)
    {
        if(!Proof(Page==EFogPage::District&&S.MarkNode==Mark&&Run->Objective()==Mark&&!Run->Hint.IsEmpty()&&
            FVector::Dist2D(Run->Hint.Last(),Run->Spot(Mark))<=(Campus||(Lab&&East)?145:48)&&(!Hall||Run->Hint.Last().Z== -320),
            TEXT("map response and an obstacle-aware route to selected destination")))return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))&&!Proof(!FogMarks::Below(Map,Here)&&HasPin(Fog::West)&&HasPin(Fog::East)&&
            HasPin(Fog::LabAccess)==Hall&&(!Lab||!East||Run->LabGateBlocker()),
            TEXT("street floor exposes actual surface gates and only the local connection")))return;
        if(Frame(TEXT("street-04-map")))return;
        if(CheckTurns)
        {
            if(!Proof(Run->NextTurn.IsSet()&&FVector::Dist2D(Here,Run->NextTurn.GetValue())<=650.1&&
                FMath::Abs(Run->NextTurn.GetValue().Z-Here.Z)<45.,TEXT("the first turn is near, supported, and on this floor")))return;
            Hotkey(EKeys::BackSpace);
            Run->Track(1);Run->RefreshRoute();
            if(!Proof(S.bRouteMuted&&Run->Hint.IsEmpty()&&!Run->NextTurn.IsSet()&&Run->Objective()==Mark,
                TEXT("cancel keeps the pin, suppresses passive selection and clears every arrow")))return;
            Hotkey(EKeys::BackSpace);
            if(!Proof(!S.bRouteMuted&&Run->NextTurn.IsSet()&&Run->Objective()==Mark,TEXT("restore route from the same map")))return;
            if(Lab&&East)
            {
                Hotkey(EKeys::Six);
                if(!Proof(Run->NextTurn.IsSet()&&Run->Objective()==Fog::AccessDesk&&S.BeyondLabGate==Fog::CoreCase,
                    TEXT("locked target points to the desk and remembers the selected cabinet")))return;
            }
            Hotkey(EKeys::M);
            UE_LOG(LogTemp,Display,TEXT("TURN_TRACE origin=%s marker=%s bend=%s goal=%s count=%d"),*Here.ToString(),*Run->NextTurn.GetValue().ToString(),
                *Run->Hint[0].ToString(),*Run->Spot(Run->Objective()).ToString(),Run->Hint.Num());
            SetControlRotation(FRotator(0,(Run->NextTurn.GetValue()-Here).Rotation().Yaw+180.,0));
            Advance(430);return;
        }
        Hotkey(EKeys::M);Advance();return;
    }
    auto Navigate=[&](FVector Goal,int Next)
    {
        StreetSteps=Run->Path.To(Here,Goal,false,false);
        if(Proof(!StreetSteps.IsEmpty(),TEXT("route can be followed without a jump")))Advance(Next);
    };
    auto Walk=[&]()
    {
        if(Elapsed>50)
        {
            if(!StreetSteps.IsEmpty())UE_LOG(LogTemp,Error,TEXT("STREET_BLOCK missed %s health=%.1f awake=%d mobile=%d"),
                *StreetSteps[0].ToString(),W.Link,W.Condition.Sim.S.Abilities().bAwake,W.Condition.Sim.S.Abilities().bMove);
            Proof(false,TEXT("blocked on the indicated path"));return false;
        }
        while(!StreetSteps.IsEmpty()&&FVector::Dist2D(Here,StreetSteps[0])<(Lab||Campus?21:43))StreetSteps.RemoveAt(0);
        Side=0;Forward=StreetSteps.IsEmpty()?0:1;
        if(StreetSteps.IsEmpty())return true;
        if(Lab||Campus)Forward=FMath::Clamp(FVector::Dist2D(Here,StreetSteps[0])/115.,.2,1.);
        const auto Angle=(StreetSteps[0]-Here).Rotation();
        SetControlRotation(FRotator(0,Angle.Yaw,0));return false;
    };
#include "FogLabFlow.inl"
    if(Campus&&(Stage==6||Stage>=60))
    {
        auto Approach=[&](int Id,int Step)
        {
            StreetSteps=Run->Path.To(Here,Run->Spot(Id),true,false);
            if(Proof(!StreetSteps.IsEmpty(),TEXT("campus route to marked supply")))Advance(Step);
        };
        auto Stand=[&](int Id)
        {
            if(!Walk())return;
            SetControlRotation((Run->Spot(Id)+FVector(0,0,65)-Runner()->FieldEye()).Rotation());
            Advance();
        };
        auto Search=[&](int Id)
        {
            if(Elapsed<.4f)return;
            if(!Proof(Run->Near(W)==Id,TEXT("target is accessible at normal pickup height")))return;
            Hotkey(EKeys::F);Advance();
        };
        auto Take=[&](int Id,int Kind)
        {
            const auto Shelf=S.Cache(Id)->Shelf(false);
            const int I=Shelf.Tiles.IndexOfByPredicate([&](const auto& A){return A.Kind==Kind;});
            if(!Proof(I>=0&&SearchId==Id&&Page==EFogPage::Transfer,TEXT("supply card is in the selected box")))return false;
            const int Before=W.BagPieces(Kind);
            PickRow(Kind);SearchPick=I;Hotkey(EKeys::Three);
            return Proof(W.BagPieces(Kind)==Before+1,TEXT("picked one real article from shelf into bag"));
        };
        if(Elapsed>59){Proof(false,TEXT("campus walk timeout"));return;}
        switch(Stage)
        {
            case 6:Approach(5,60);return;
            case 60:
                if(Here.X> -2930&&Here.X< -2210&&Frame(TEXT("campus-01-approach")))return;
                Stand(5);return;
            case 61:
                if(Elapsed>.31f&&Frame(TEXT("campus-02-aid")))return;
                Search(5);return;
            case 62:
                if(!S.Cache(5)->bSearched&&Elapsed<16)return;
                if(!Take(5,FogStore::CareGauze)||!Take(5,FogStore::Water))return;
                Hotkey(EKeys::G);Hotkey(EKeys::U);Hotkey(EKeys::Six);Hotkey(EKeys::Enter);
                if(!Proof(S.MarkNode==7&&W.AvailableCare(FogStore::CareGauze)>0,TEXT("medical supplies usable and lost property selected")))return;
                Approach(7,63);return;
            case 63:
                if(Option==TEXT("CampusTourB")&&Elapsed<1.1f)
                {
                    SetControlRotation((FVector(-1340,-2210,202)-Runner()->FieldEye()).Rotation());
                    if(Elapsed>.72f)Frame(TEXT("campus-06-register"));
                    return;
                }
                Stand(7);return;
            case 64:Search(7);return;
            case 65:
                if(!S.Cache(7)->bSearched&&Elapsed<16)return;
                Hotkey(EKeys::G);
                if(!Proof(W.Visited.Contains(7),TEXT("personal claim slip appears after an actual visit")))return;
                Hotkey(EKeys::M);Hotkey(East?EKeys::Five:EKeys::One);Advance();return;
            case 66:
                if(Elapsed<.34f)return;
                if(!Proof(Page==EFogPage::District&&S.MarkNode==(East?17:Gate),TEXT("east to cargo or return with relief")))return;
                if(Frame(TEXT("campus-03-claim")))return;
                Hotkey(EKeys::Enter);
                if(Option==TEXT("CampusTourB"))Navigate({-1590,1665,0},73);
                else if(East)Navigate({5500,-1420,0},71);
                else Run->SendHome(true);
                return;
            case 73:
                if(!Walk())return;
                SetControlRotation(FRotator(-8,3,0));Advance();return;
            case 74:
                if(Elapsed<.75f||Frame(TEXT("campus-07-court")))return;
                Navigate({-480,112,0},75);return;
            case 75:
                if(!Walk())return;
                SetControlRotation(FRotator(3,-90,0));Advance();return;
            case 76:
                if(Elapsed<.75f||Frame(TEXT("campus-08-notice")))return;
                Navigate({5500,-1420,0},71);return;
            case 71:
                if(!Walk())return;
                SetControlRotation(FRotator::ZeroRotator);Advance();return;
            case 72:
                if(Elapsed<.45f||Frame(TEXT("campus-04-maize")))return;
                Approach(17,67);return;
            case 67:Stand(17);return;
            case 68:
                if(Elapsed<.38f)return;
                if(!Proof(Here.X>6347&&FMath::Abs(Here.Y+1420)<80&&FMath::Abs(Here.Z-15)<3&&
                    W.BagPieces(FogStore::Water)>0,TEXT("inside actual freight shell at +15 cm with water")))return;
                if(Frame(TEXT("campus-05-floor")))return;
                Search(17);return;
            case 69:
                if(!S.Cache(17)->bSearched&&Elapsed<16)return;
                if(!Take(17,FogStore::CareRation))return;
                Hotkey(EKeys::G);Hotkey(EKeys::M);Hotkey(EKeys::Two);Hotkey(EKeys::Enter);
                if(!Proof(W.Visited.Contains(17)&&S.MarkNode==Gate,TEXT("grain manifest read in person and goods loaded")))return;
                UE_LOG(LogTemp,Display,TEXT("CAMPUS_VISIT floor=%.2f x=%.1f visits=%d"),Here.Z,Here.X,W.Visited.Num());
                Run->SendHome(true);return;
            case 70:
                if(!Proof(W.BagPieces(FogStore::Water)>0&&W.AvailableCare(FogStore::CareGauze)>0&&
                    W.Visited.Contains(7)&&(!East||(W.Visited.Contains(17)&&W.BagPieces(FogStore::CareRation)>0&&FMath::Abs(Here.Z-15)<4)),
                    TEXT("same campus stops, floor and medical supplies after break")))return;
                Advance(7);return;
        }
    }
    if(Lab&&Stage>=40&&Stage<=58)
    {
        if(Elapsed>55){Proof(false,TEXT("lab leg timeout"));return;}
        auto Approach=[&](int Id,int Step)
        {
            StreetSteps=Run->Path.To(Here,Run->Spot(Id),true,false);
            if(Proof(!StreetSteps.IsEmpty(),TEXT("lab search approach available")))Advance(Step);
        };
        auto AtCase=[&](int Id)
        {
            if(!Walk())return;
            SetControlRotation((Run->Spot(Id)+FVector(0,0,55)-Runner()->FieldEye()).Rotation());
            Advance();
        };
        auto Search=[&](int Id)
        {
            if(Elapsed<.5f)return;
            if(!Proof(Run->Near(W)==Id,TEXT("within hand reach of the expected cabinet")))return;
            Hotkey(EKeys::F);Advance();
        };
        auto Collect=[&](int Id,int Kind)
        {
            if(!S.Cache(Id)->bSearched&&Elapsed<18)return false;
            const auto Shelf=S.Cache(Id)->Shelf(false);
            const int I=Shelf.Tiles.IndexOfByPredicate([&](const auto& A){return A.Kind==Kind;});
            if(!Proof(Page==EFogPage::Transfer&&SearchId==Id&&I>=0&&S.Cache(Id)->bSearched,TEXT("real archive and core articles on shelf")))return false;
            if(Id==Fog::CoreCase)
            {
                const auto* Case=Run->Node(Id);
                if(!Proof(Case&&Case->LidOpen>.93f&&Case->Lid->GetRelativeRotation().Vector().Z<-.9&&
                    Case->Lid->GetRelativeLocation().Equals(FVector(32,0,58),.1),
                    TEXT("recorder cover actually pivots clear before retrieving the single item")))return false;
            }
            const int Before=W.Count(Kind);
            PickRow(Kind);SearchPick=I;Hotkey(EKeys::Three);
            if(!Proof(W.Count(Kind)==Before+1&&!S.Cache(Id)->Contents.Contains(Kind),TEXT("take unique article via ordinary inventory")))return false;
            Hotkey(EKeys::G);return true;
        };
        switch(Stage)
        {
            case 40:AtCase(5);return;
            case 41:Search(5);return;
            case 42:
                if(Elapsed<.2f)return;
                UE_LOG(LogTemp,Display,TEXT("LAB_READ at=%d searched=%d access=%d action=%d"),SearchId,S.Cache(5)->bSearched,S.bLabAdmit,int(W.Activity));
                if(!Proof(!S.bLabAdmit&&W.Activity==EFogActivity::Search,TEXT("starting a search does not grant admission")))return;
                Hotkey(EKeys::G);Advance();return;
            case 43:
                if(Elapsed<.31f)return;
                if(!Proof(!S.bLabAdmit&&Page==EFogPage::Field&&W.Activity==EFogActivity::None&&
                    Run->GateNote(Fog::East,W)==TEXT("先搜索 06 门禁台"),TEXT("abandoned access search is locked")))return;
                SetControlRotation(FRotator(4,(FVector(300,0,0)-Here).Rotation().Yaw,0));
                if(Frame(TEXT("lab-01-door")))return;
                Hotkey(EKeys::F);Advance();return;
            case 44:
                if(!S.bLabAdmit&&Elapsed<16)return;
                if(!Proof(S.Cache(5)->bSearched&&S.bLabAdmit&&S.LabTravel<.2f,TEXT("completed register starts both leaves")))return;
                Hotkey(EKeys::G);
                SetControlRotation(FRotator(0,(FVector(320,0,0)-Here).Rotation().Yaw,0));
                Advance();return;
            case 45:
                if(S.LabTravel<.4f&&Elapsed<2)return;
                if(!Proof(Run->GateNote(Fog::East,W)==TEXT("06 号门开启中")&&Run->Prompt()==TEXT("F   查看 06 门禁台")&&
                    S.LabTravel>.38f&&S.LabTravel<.76f&&Run->LabDoors[0]->GetActorLocation().Y< -100&&
                    Run->LabDoors[1]->GetActorLocation().Y>100,TEXT("two separate collision bodies slide into opposite pockets")))return;
                if(Frame(TEXT("lab-02-opening")))return;
                Advance();return;
            case 46:
                if(S.LabTravel<1&&Elapsed<3)return;
                if(!Proof(S.LabTravel==1&&!Run->Open(Fog::East,W)&&Run->Open(Fog::West,W)&&
                    !Run->LabGateBlocker()&&Run->GateNote(Fog::East,W)==TEXT("把核心区黑匣装进背包")&&
                    !GetWorld()->LineTraceTestByChannel({160,0,142},{501,0,142},ECC_Visibility,FCollisionQueryParams(NAME_None,false,Runner())),
                    TEXT("opening physically cleared, fast return still locked")))return;
                if(LabFlow&&!Proof(CartRoute(true),TEXT("cart clears both workbenches and turns toward the lift")))return;
                for(int I=0;I<35;++I)
                {
                    const auto Way=Run->Path.To(Here,Run->Spot(I),true,false);
                    if(Way.IsEmpty())UE_LOG(LogTemp,Error,TEXT("LAB_BLOCKED %d"),I);
                    if(!Proof(!Way.IsEmpty()&&FVector::Dist2D(Way.Last(),Run->Spot(I))<=145,TEXT("unlocked cabinet reachable")))return;
                }
                if(CheckTurns&&!Proof(S.BeyondLabGate==INDEX_NONE&&Run->Objective()==Fog::CoreCase&&!Run->Hint.IsEmpty(),
                TEXT("after clearance the original destination resumes, not the default records desk")))return;
            Hotkey(EKeys::M);Hotkey(EKeys::Five);Advance();return;
            case 47:
                if(Elapsed<.35f)return;
                if(!Proof(Run->Objective()==9&&Page==EFogPage::District&&!Run->Hint.IsEmpty(),TEXT("map offers records after admission")))return;
                if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))&&!Proof(!Run->LabGateBlocker()&&!Run->Open(Fog::East,W)&&HasPin(Fog::East)&&!HasPin(Fog::LabAccess),
            TEXT("06 passage open, B still locked and no main hall passage")))return;
        if(Frame(TEXT("lab-03-map")))return;
                Hotkey(EKeys::Enter);Approach(9,48);return;
            case 48:AtCase(9);return;
            case 49:
                if(Elapsed>.31f&&Frame(TEXT("lab-03b-archive")))return;
                Search(9);return;
            case 50:
                if(!Collect(9,6))return;
                if(!Proof(!Run->Open(Fog::East,W),TEXT("records-room reward alone cannot operate freight lift")))return;
                Hotkey(EKeys::U);Hotkey(EKeys::Six);Hotkey(EKeys::Enter);
                if(!Proof(S.MarkNode==17&&Run->Objective()==17,TEXT("secondary map key for core cabinet")))return;
                if(LabFlow){Navigate({6940,-1150,0},720);return;}
                Approach(17,51);return;
            case 51:
                if(Here.X>4250&&Frame(TEXT("lab-04-aisle")))return;
                if(Here.X>6710&&Frame(TEXT("lab-04b-core")))return;
                AtCase(17);return;
            case 52:
                if(Elapsed>.28f&&Frame(TEXT("lab-05-vault")))return;
                Search(17);return;
            case 53:
                if(!Collect(17,7))return;
                if(!Proof(Run->Open(Gate,W)&&W.Count(7)==1,TEXT("black box is in the real bag and releases B")))return;
                {
                    auto Without=W;Without.Cargo.Remove(7);
                    if(!Proof(!Run->Open(Gate,Without)&&Run->Open(Fog::West,Without),TEXT("remove it and B closes immediately, A stays open")))return;
                }
                V->SampleCount=W.Cargo.Num();
                Hotkey(EKeys::M);Hotkey(EKeys::Two);Hotkey(EKeys::Enter);
                Advance();return;
            case 54:
                if(Elapsed<.5f)return;
                if(!Proof(S.MarkNode==Gate&&W.Count(6)==1&&W.Count(7)==1,TEXT("both rewards packed and route pinned")))return;
                UE_LOG(LogTemp,Display,TEXT("LAB_LOAD count=%d travelled=%.1f"),W.Cargo.Num(),S.Trip);
                Run->SendHome(true);return;
            case 55:
                if(!Proof(S.LabTravel==1&&S.bLabAdmit&&Run->Open(Gate,W)&&W.Count(7)==1&&W.Count(6)==1&&
                    S.Cache(9)->bSearched&&S.Cache(17)->bSearched&&!S.Cache(17)->Contents.Contains(7)&&
                    !Run->Path.To(Here,Run->Spot(Fog::West),false,false).IsEmpty()&&Run->LabDoors[1]->GetActorLocation().Y>191,
                    TEXT("suspension retains pocket poses, return route, unique cargo and exit access")))return;
                Advance(7);return;
        }
    }
    // Offscreen day outing. The runner can return fire while crossing the two
    // open aisles. Use the same visibility traces, ammunition and inputs as normal.
    if(Hall&&!East&&Page==EFogPage::Field&&W.Activity==EFogActivity::None&&
        (Stage==35||Stage==20||Stage==23||Stage==24||Stage==25||Stage==33||Stage==32||Stage==8)&&(Elapsed<15||Stage==35))
    {
        auto* Body=Runner();
        const auto Eye=Body->FieldEye();
        for(const auto& Other:S.Runners)
        {
            auto* Rival=Other.Body.Get();
            if(!Rival||!Other.IsActive()||W.Id==Other.Id||W.Together(Other)||W.Charge<=0)continue;
            const auto Target=Rival->FieldEye()-FVector(0,0,21);
            const auto Delta=Target-Eye;
            if(Delta.Size()>2800.||(S.Elapsed-W.LastHit>1.6f&&FVector::DotProduct(Delta.GetSafeNormal(),Body->AimHeading().Vector())<.27))continue;
            FHitResult Hit;
            if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(StreetRouteCheck),false,Body))&&Hit.GetActor()!=Rival)continue;
            Forward=Side=0;
            if(bSprintLock)Hotkey(EKeys::CapsLock);
            SetControlRotation(Delta.Rotation());
            if(W.NextSignal+.13f<=S.Elapsed)
            {
                Hotkey(EKeys::J);
                if(W.NextSignal>S.Elapsed)UE_LOG(LogTemp,Display,TEXT("HALL_CONTACT t=%.2f stage=%d shot=%d rival=%d"),S.Elapsed,Stage,S.Sent,Other.Id);
            }
            return;
        }
    }
    if(Stage==20)
    {
        if(!East&&Here.X> -340&&bSprintLock){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
        if(Here.X> -1880&&Frame(TEXT("hall-01-canopy")))return;
        if(!Walk())return;
        SetControlRotation((Run->Spot(4)+FVector(0,0,51)-Runner()->FieldEye()).Rotation());Advance();return;
    }
    if(Stage==21&&Elapsed>.45f)
    {
        if(!Proof(Run->Near(W)==4&&Here.Z> -3&&FMath::Abs(Here.Y)>560,TEXT("arrived at the original register cabinet on the duty side")))return;
        if(Frame(TEXT("hall-02-duty")))return;
        Hotkey(EKeys::F);Advance();return;
    }
    if(Stage==22&&(S.Cache(4)->bSearched||Elapsed>14))
    {
        if(!Proof(S.Cache(4)->bSearched&&Page==EFogPage::Transfer,TEXT("duty station can really be searched")))return;
        Hotkey(EKeys::G);
        if(East){Navigate({1700,0,0},23);return;}
        Navigate({1948,-884,0},33);return;
    }
    if(Stage==33)
    {
        if(!Walk())return;
        // Leave by the second door and minimise time exposed in the centre aisle.
        Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);
        Navigate({2170,0,0},23);return;
    }
    if(Stage==23)
    {
        if(!Walk())return;
        if(bSprintLock){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
        SetControlRotation(FRotator(-7,0,0));Advance();return;
    }
    if(Stage==24&&Elapsed>.38f)
    {
        if(Frame(TEXT("hall-03-lobby")))return;
        Navigate({2880,0,-160},25);return;
    }
    if(Stage==25)
    {
        if(!Walk())return;
        SetControlRotation(FRotator(-18,0,0));Advance();return;
    }
    if((Stage==26||Stage==28)&&Elapsed>.45f&&!East)
    {
        if(W.Activity==EFogActivity::Mend)
        {
            if(Elapsed>20)Proof(false,TEXT("treatment timed out"));
            return;
        }
        const int Part=W.QuickCareSite();
        const auto& Trauma=W.Condition.Injuries[Part];
        if(Trauma.Bleed>0&&W.SuggestCare(Part)!=INDEX_NONE)
        {
            UE_LOG(LogTemp,Display,TEXT("HALL_WOUND health=%.2f site=%d bleed=%.2f patches=%d saves=%d"),W.Link,
                Part,Trauma.Bleed,W.AvailableCare(FogStore::Patch),W.Saves);
            Hotkey(EKeys::Four);
            Proof(W.Activity==EFogActivity::Mend,TEXT("use a real field dressing in cover"));
            return;
        }
    }
    if(Stage==26&&Elapsed>.45f)
    {
        if(!Proof(Here.Z< -110&&Here.Z> -230&&FMath::Abs(Fog::FStreet::Floor(Here)-Here.Z)<23,
            TEXT("walked down real half-flight without a teleport")))return;
        if(Frame(TEXT("hall-04-stair")))return;
        UE_LOG(LogTemp,Display,TEXT("HALL_FLIGHT measured=%.1f target=%.1f"),Here.Z,Fog::FStreet::Floor(Here));
        Navigate(Fog::FStreet::Lower(),27);return;
    }
    if(Stage==27)
    {
        if(!Walk())return;
        SetControlRotation(FRotator(6,0,0));Advance();return;
    }
    if(Stage==28&&Elapsed>.47f)
    {
        if(!Proof(Fog::FStreet::InsideLabDoor(Here)&&FMath::Abs(Here.Z+320)<3&&W.Exit<0&&!S.bSaved&&!L.Returns&&
             W.Cargo.Num()==V->SampleCount,TEXT("actual B1 threshold at -320, no invisible gate or payment")))return;
        if(Frame(TEXT("hall-05-threshold")))return;
        UE_LOG(LogTemp,Display,TEXT("HALL_THRESHOLD %.1f %.1f %.1f trip=%.2f shot=%d aid=%d link=%.1f"),Here.X,Here.Y,Here.Z,S.Trip,S.Sent,W.Saves,W.Link);
        if(Cross)
        {
            if(CheckTurns)
            {
                Hotkey(EKeys::M);Hotkey(EKeys::BackSpace);Hotkey(EKeys::M);
                if(!Proof(S.bRouteMuted&&!Run->NextTurn.IsSet(),TEXT("cancel before crossing B1")))return;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFocusCheck")))
            {
                auto* Probe=Run->Node(0);
                if(!Proof(Probe&&Run->PassageFocused(),TEXT("clear entrance owns F")))return;
                const FVector Old=Probe->GetActorLocation();
                Probe->SetActorLocation(Here+FVector(67,0,0));
                const bool CaseFirst=Run->Near(W)==0&&!Run->PassageFocused();
                Probe->SetActorLocation(Old);
                if(!Proof(CaseFirst&&Run->PassageFocused(),TEXT("a case by the B1 door takes focus and gives it back when removed")))return;
            }
            Hotkey(EKeys::F);
            if(!Proof(Run->bLabChoice,TEXT("physical B1 entry offers the choice before spending anything")))return;
            Advance(85);return;
        }
        Run->SendHome(true);return;
    }
    if(Stage==29)
    {
        if(!Proof(Fog::FStreet::InsideLabDoor(Here)&&S.Cache(4)->bSearched&&W.Cargo.Num()==V->SampleCount,
            TEXT("same B1 floor, visited desk and physical backpack after break")))return;
        SetControlRotation(FRotator(7,180,0));Advance();return;
    }
    if(Stage==30&&Elapsed>.4f)
    {
        if(Frame(TEXT("hall-06-return")))return;
        Hotkey(EKeys::U);Hotkey(East?EKeys::Two:EKeys::One);Advance();return;
    }
    if(Stage==31&&Elapsed>.38f)
    {
        if(!Proof(Page==EFogPage::FieldOrders&&S.MarkNode==Gate&&!Run->Hint.IsEmpty(),TEXT("return map routes up to the selected surface exit")))return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))&&!Proof(FogMarks::Below(Map,Here)&&!HasPin(Fog::West)&&!HasPin(Fog::East)&&!HasPin(0)&&
            HasPin(Fog::LabAccess)&&!FogMarks::Below(Fog::Lab,Here)&&
            !FogMarks::Below(Map,FVector(4890,0,0))&&!FogMarks::Below(Map,FVector(4890,324,-320)),
            TEXT("B1 offers the passage, not an exit, a case or a stale map")))return;
        if(CheckTurns&&!Proof(Run->NextTurn.IsSet()&&Run->NextTurn.GetValue().X<Here.X&&
            Run->NextTurn.GetValue().X>=3259.&&Run->NextTurn.GetValue().Z< -280.&&FMath::Abs(Run->NextTurn.GetValue().Y)<235.,
            TEXT("underground return marker leads to the stairs, not a point on the roof")))return;
        if(Frame(TEXT("hall-07-return-map")))return;
        Hotkey(EKeys::Enter);
        if(!East){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
        Navigate({2110,0,0},32);return;
    }
    if(Stage==32)
    {
        if(!Walk())return;
        if(!Proof(FMath::Abs(Here.Z)<4&&S.Trip>103,TEXT("back to 1F on foot, still carrying the haul")))return;
        UE_LOG(LogTemp,Display,TEXT("HALL_RETURN floor=%.1f cargo=%d trip=%.2f"),Here.Z,W.Cargo.Num(),S.Trip);
        if(bVerifyFloors){Hotkey(EKeys::M);Advance(420);return;}
        Advance(7);return;
    }
    if(Stage==6&&Elapsed>.32f)
    {
        if(LabFlow){Navigate({-3320,833,0},710);return;}
        if(Lab&&East)
        {
            ApproachLabFace(Fog::AccessDesk,40);return;
        }
        if(!Hall)
        {
            if(!East){Run->SendHome(true);return;}
            Advance(7);return;
        }
        if(East){Navigate(Run->Spot(4)-Run->Node(4)->GetActorForwardVector()*121.,20);return;}
        Navigate({-3610,-1280,0},34);return;
    }
    if(Stage==34)
    {
        // Observe the early crossing from behind the full-height freight box,
        // not while standing in the open at the spawn chest.
        if(!Walk())return;
        SetControlRotation(FRotator(0,20,0));Advance();return;
    }
    if(Stage==35&&S.Elapsed>127.f)
    {
        UE_LOG(LogTemp,Display,TEXT("HALL_COVER elapsed=%.1f recovered=%d"),S.Elapsed,W.Cargo.Num());
        Advance();return;
    }
    if(Stage==36)
    {
        // Approach through the freight aprons, breaking sight before entering the canopy.
        StreetSteps.Reset();
        for(FVector Stop:{FVector(-3160,-416,0),FVector(-2370,-471,0),FVector(-1450,-385,0),
            FVector(-684,-96,0),FVector(35,-192,0),FVector(550,-785,0),
            Run->Spot(4)-Run->Node(4)->GetActorForwardVector()*121.})
        {
            auto Leg=Run->Path.To(StreetSteps.IsEmpty()?Here:StreetSteps.Last(),Stop,false,false);
            if(!Proof(!Leg.IsEmpty(),TEXT("covered path to the duty hall")))return;
            StreetSteps.Append(Leg);
        }
        Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);
        Advance(20);return;
    }
    static FVector HallLegStart;
    int32 WalkHour=-1;
    const bool bShopWalk=Option==TEXT("TigerRouteB")&&
        FParse::Value(FCommandLine::Get(),TEXT("RidgeLightHour="),WalkHour)&&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    if(Stage==7)
    {
        StreetLook=0;
        StreetLookTime=-1.f;
        // Crossing the open freight straight is optional. A longer north arc uses the bonded wall as cover.
        if(Option==TEXT("TigerB"))
        {
            StreetSteps.Reset();
            for(FVector Stop:{FVector(-3880,-2370,0),FVector(8490,-2330,0),FVector(9700,-2400,0),
                FVector(9760,70,0),FVector(9700,1750,0),Run->Spot(Gate)})
            {
                auto Leg=Run->Path.To(StreetSteps.IsEmpty()?Here:StreetSteps.Last(),Stop,false,false);
                if(!Proof(!Leg.IsEmpty(),TEXT("north loop open on foot")))return;
                StreetSteps.Append(Leg);
            }
        }
        else if(bShopWalk)
        {
            StreetSteps.Reset();
            // The shortest path runs behind the post office. Only the isolated
            // lighting pass takes the public side of the same street.
            for(FVector Stop:{FVector(-2740,-120,0),FVector(-810,87,0),FVector(1520,47,0),Run->Spot(Gate)})
            {
                auto Leg=Run->Path.To(StreetSteps.IsEmpty()?Here:StreetSteps.Last(),Stop,false,false);
                if(!Proof(!Leg.IsEmpty(),TEXT("public frontage walk available")))return;
                StreetSteps.Append(Leg);
            }
        }
        else StreetSteps=Run->Path.To(Here,Run->Spot(Gate),false,false);
        if(!Proof(!StreetSteps.IsEmpty(),TEXT("continuation still has an exit route")))return;
        if(Hall)
        {
            // Compare the continuous route against actual level geometry independently of the grid.
            auto Prev=Here+FVector(0,0,55);
            HallLegStart=Here;
            for(auto Bend:StreetSteps)
            {
                Bend.Z=55;
                auto Q=FCollisionQueryParams(SCENE_QUERY_STAT(StreetClearance),false,Runner());
                for(const auto& Crew:S.Runners)if(Crew.Body.IsValid())Q.AddIgnoredActor(Crew.Body.Get());
                FHitResult Block;
                if(GetWorld()->SweepSingleByChannel(Block,Prev,Bend,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(34),Q))
                {
                    UE_LOG(LogTemp,Error,TEXT("HALL_OBSTACLE %s %s %s"),*GetNameSafe(Block.GetActor()),*Prev.ToString(),*Bend.ToString());
                    Proof(false,TEXT("capsule clipped exit route"));return;
                }
                UE_LOG(LogTemp,Display,TEXT("HALL_PLAN %s"),*Bend.ToCompactString());
                Prev=Bend;
            }
            UE_LOG(LogTemp,Display,TEXT("HALL_CLEAR radius=34 segments=%d"),StreetSteps.Num());
        }
        if((Hall||East)&&!bSprintLock){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
        Advance();return;
    }
    if(Stage==8)
    {
        if(LabFlow&&Here.X>7700&&Here.Y>640&&Frame(TEXT("work-06-turn")))return;
        if(Elapsed>85)
        {
            if(!StreetSteps.IsEmpty())UE_LOG(LogTemp,Error,TEXT("STREET_BLOCK aiming for %s v=%s"),
                *StreetSteps[0].ToCompactString(),*Runner()->GetVelocity().ToCompactString());
            Proof(false,TEXT("exit approach blocked"));return;
        }
        // Stop and turn on the existing non-combat route without resetting
        // its traversal clock, teleporting the player or advancing a mark.
        if(bShopWalk)
        {
            struct FLook{float Pass;FVector Target;const TCHAR* Name;};
            static const FLook Looks[]={
                {-2950,{-2720,-1180,505},TEXT("street-clock-walk")},
                {-1120,{-800,985,208},TEXT("street-post-walk")},
                {1180,{1320,-695,236},TEXT("street-customs-walk")}};
            if(StreetLook<UE_ARRAY_COUNT(Looks)&&Here.X>=Looks[StreetLook].Pass)
            {
                const auto& View=Looks[StreetLook];
                if(StreetLookTime<0)StreetLookTime=Elapsed;
                Forward=Side=0;
                SetControlRotation((View.Target-Runner()->FieldEye()).Rotation());
                if(Elapsed-StreetLookTime>.67f)
                {
                    TakeFrame(View.Name);
                    ++StreetLook;
                    StreetLookTime=-1.f;
                }
                return;
            }
        }
        if(East&&!LabFlow&&Here.X>4900&&Frame(TEXT("street-04b-yard")))return;
        // Do not drop a bend a full grid cell early when sprinting past crates.
        const double ReachCorner=(Hall&&East)||Lab||Campus?16.:45.;
        while(!StreetSteps.IsEmpty()&&FVector::Dist2D(Here,StreetSteps[0])<ReachCorner)
        {
            if(Hall&&East)HallLegStart=StreetSteps[0];
            StreetSteps.RemoveAt(0);
        }
        if((Run->Near(W)==Gate&&Run->GateReady(Gate,W))||StreetSteps.IsEmpty())
        {
            if(bSprintLock){Inject(EKeys::CapsLock,true);Inject(EKeys::CapsLock,false);}
            Forward=Side=0;Hotkey(EKeys::F);Advance();return;
        }
        FVector Aim=StreetSteps[0];
        if(Hall&&East)
        {
            // Follow the swept line even after being nudged by passing runners.
            // Aiming directly at the 98 m endpoint used to preserve lateral
            // drift all the way to the case. Keep sprint speed and every bend.
            const FVector Axis=(Aim-HallLegStart).GetSafeNormal2D();
            const double Ahead=FVector::DotProduct(Here-HallLegStart,Axis)+315.;
            if(Ahead>0.&&Ahead<FVector::Dist2D(HallLegStart,Aim))Aim=HallLegStart+Axis*Ahead;
        }
        auto Turn=(Aim-Here).Rotation();Turn.Pitch=0;SetControlRotation(Turn);
        Forward=1;Side=0;
        if((Hall&&East)||Lab||Campus)
        {
            const double Gap=FVector::Dist2D(Here,StreetSteps[0]);
            const bool Dash=Gap>360.;
            if(Dash!=bSprintLock)Hotkey(EKeys::CapsLock);
            Forward=FMath::Clamp(Gap/153.,.18,1.);
        }
        return;
    }
    if(Stage==9&&Elapsed>1)
    {
        if(!Proof(W.Exit==Gate&&W.Waiting>0,TEXT("countdown begins on foot with retrieved items")))return;
        if(bShopWalk&&!Proof(StreetLook==3,TEXT("observed the clock, post office and customs windows on foot")))return;
        if(Frame(TEXT("street-05-exit")))return;
        if(bVerifyFloors){Hotkey(EKeys::M);Advance(422);return;}
        Advance();return;
    }
    if(Stage==10&&Elapsed>10)Proof(false,TEXT("gate did not settle"));
}
#endif
