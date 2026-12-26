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
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FogBasin.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void FogSignSurvey(ARidgeController& PC)
{
    int Field=-1;FParse::Value(FCommandLine::Get(),TEXT("SignMap="),Field);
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
    const bool Night=FParse::Param(FCommandLine::Get(),TEXT("SignNight"));
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.6f||Phase)return;
        if(!Guard(Field>=0&&Field<6&&PC.Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank34"))&&
            !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated wayfinding route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Field;
        auto Fixture=V->Ledger;Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->Choose(FogStore::Pack,1)&&V->Choose(FogStore::Rig,1)&&V->Choose(FogStore::Primary,1)&&
            V->FitReady()&&V->DepartureBlock(true).IsEmpty(),TEXT("issue carried rifle for optical sign test")))return;
        const auto TargetShift=Night?EFogShift::Night:EFogShift::Day;
        for(int I=0;I<2&&V->Shift!=TargetShift;++I)V->CycleShift();
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    if(!Phase)
    {
        if(Wait<.66f)return;
        if(!Guard(S.MapId==Field&&V->Shift==(Night?EFogShift::Night:EFogShift::Day)&&Run->Node(Fog::West)&&Run->Node(Fog::East),TEXT("district, gate pair and lighting")))return;
        for(auto& R:S.Runners)if(R.Id&&R.Pilot.IsValid())
        {R.Pilot->StopRace();R.Pilot->SetActorTickEnabled(false);R.NextPlan=1.e5f;}
        Ch->View=ERidgeCamera::Eye;
        Advance();return;
    }
    struct FPost {const TCHAR* Label; FVector Feet,Board; bool Sight=false;};
    TArray<FPost,TInlineAllocator<14>> Shots;
    const FVector West=Run->Spot(Fog::West),East=Run->Spot(Fog::East);
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFirstHelp")))
    {
        auto& W=Run->Player();
        auto Place=[&](FVector Feet,float Yaw=0.f)
        {
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation(FRotator(0,Yaw,0));Ch->ResetCamera();
            Advance();
        };
        if(Wait<.42)return;
        const FVector Pad=West+FVector(103,0,0);
        const FVector Between(13800,0,0);
        auto& Tips=PC.FirstSteps;
        if(Phase==1)
        {
            if(!Guard(Field==0&&S.bIntroduction&&Tips.Learned==FFogFirst::Prepare&&PC.bDepartureHints,
                TEXT("deployment saved only preparation through level switch")))return;
            PC.FieldBindings={{EKeys::M,EKeys::NumPadTwo},{EKeys::F,EKeys::V},{EKeys::V,EKeys::F}};
            Place(Between);return;
        }
        if(Phase==2)
        {
            if(!Guard(Tips.LastLine.StartsWith(PC.KeyName(EKeys::M))&&Tips.LastLine.Contains(TEXT("换区"))&&
                !(Tips.Learned&FFogFirst::Cross),TEXT("first connector uses bound chart key without marking arrival")))return;
            if(!Guard(Run->FieldFeed.Banner(S.Elapsed,Run->FieldFeed.Welcome,false,!Tips.LastLine.IsEmpty()).IsEmpty(),
                TEXT("early contextual line supersedes stale arrival hint")))return;
            PC.TakeFrame(TEXT("11-passage"));Advance();return;
        }
        if(Phase==3){if(Wait<3.f)return;Place(FVector(15980,0,0));return;}
        if(Phase==4)
        {
            if(!Guard((Tips.Learned&FFogFirst::Cross)&&Tips.LastLine.IsEmpty(),TEXT("arrival clears connector advice")))return;
            Place(Between);return;
        }
        if(Phase==5)
        {
            if(!Guard(Tips.LastLine.IsEmpty(),TEXT("same crossing no longer nags")))return;
            PC.TakeFrame(TEXT("12-return"));Advance();return;
        }
        if(Phase==6){Place(Pad,180);return;}
        if(Phase==7)
        {
            if(!Guard(Run->Near(W)==Fog::West&&Tips.LastLine.IsEmpty()&&!Run->GateReady(Fog::West,W),
                TEXT("empty cargo shows requirement, no false boarding instruction")))return;
            W.Cargo.Add(1);Run->ApplyCargo(W);Advance();return;
        }
        if(Phase==8)
        {
            if(!Guard(Run->GateReady(Fog::West,W)&&Tips.LastLine.StartsWith(TEXT("V "))&&Tips.LastLine.Contains(TEXT("留在范围"))&&!(Tips.Learned&FFogFirst::Exit),
                TEXT("eligible passenger sees the current bound use key")))return;
            PC.TakeFrame(TEXT("13-boarding"));Advance();return;
        }
        if(Phase==9){PC.Hotkey(EKeys::F);Advance();return;}
        if(Phase==10)
        {
            if(!Guard(W.Exit==Fog::West&&W.Waiting>0&&Tips.LastLine.IsEmpty(),TEXT("progress replaces the suggestion")))return;
            PC.Hotkey(EKeys::F);Advance();return;
        }
        if(Phase==11)
        {
            if(Wait<1.8f)return;
            if(!Guard(W.Exit<0&&!S.bEnded&&!(Tips.Learned&FFogFirst::Exit)&&Tips.LastLine.StartsWith(TEXT("V ")),
                TEXT("cancel keeps advice until a real evacuation")))return;
            PC.Hotkey(EKeys::F);Advance();return;
        }
        if(!S.bEnded&&Wait<23.f)return;
        Guard(S.bEnded&&W.Outcome==EFogOutcome::Evacuated&&(Tips.Learned&FFogFirst::Exit)&&V->Ledger.Returns==1,
            TEXT("only evacuation completes exit tip"));
        PC.EndBench();return;
    }
    Shots.Add({TEXT("01-west"),West+FVector(Field<2?1320:729,0,0),West+FVector(0,0,311)});
    Shots.Add({TEXT("02-east"),East-FVector(Field<2?1320:754,0,0),East+FVector(0,0,311)});
    Shots.Add({TEXT("03-aim"),East-FVector(Field<2?1320:754,0,0),East+FVector(0,0,311),true});
    if(Field==0||Field==1)
    {
        Shots.Add({TEXT("04-relay"),{0,-2550,0},{0,-3570,241}});
        Shots.Add({TEXT("05-train"),{606,3010,0},{0,3570,224}});
        Shots.Add({TEXT("06-air"),{4090,3050,0},{4830,3180,182}});
        if(!Field)
        {
            Shots.Add({TEXT("07-fork"),{3880,-410,0},{4520,-670,258}});
            Shots.Add({TEXT("08-fork-back"),{4980,-403,0},{4520,-670,258}});
            Shots.Add({TEXT("09-market"),{6890,0,0},{7900,-712,310}});
            Shots.Add({TEXT("10-passage"),{6020,0,0},{5380,0,301}});
        }
        else
        {
            Shots.Add({TEXT("07-pump"),{1110,0,0},{0,0,310}});
            Shots.Add({TEXT("08-pier"),{-3920,-1910,0},{-4660,-1680,201}});
        }
    }
    else if(Field==Fog::Hall)
    {
        Shots.Add({TEXT("04-floor"),{446,-72,0},{1035,-153,12}});
        Shots.Add({TEXT("05-up"),{1710,77,0},{1035,163,12}});
        Shots.Add({TEXT("06-stair"),{1770,0,0},{2503,0,248}});
        Shots.Add({TEXT("07-return"),{4640,0,-320},{3680,0,-202}});
        Shots.Add({TEXT("08-turn"),{2254,0,0},{3347,0,-69}});
        Shots.Add({TEXT("09-upper"),{-512,-701,0},{-509,-1669,433}});
    }
    else if(Field==Fog::Lab)
    {
        Shots.Add({TEXT("04-archive"),{-482,0,0},{281,0,286}});
        Shots.Add({TEXT("05-return"),{1034,0,0},{361,0,286}});
        Shots.Add({TEXT("06-corridor"),{3280,0,0},{4920,212,237}});
    }
    else if(Field==Fog::Tiger)
    {
        Shots.Add({TEXT("04-westroad"),{-2790,0,0},{-2790,-420,10}});
        Shots.Add({TEXT("05-eastroad"),{930,0,0},{930,420,10}});
        Shots.Add({TEXT("06-goods"),{4700,0,0},{5380,0,302}});
        Shots.Add({TEXT("07-platform"),{7890,2010,0},{8490,2010,12}});
    }
    else
    {
        Shots.Add({TEXT("04-ground"),{-4850,0,0},{-4420,-3,27}});
        Shots.Add({TEXT("05-inbound"),{780,0,0},{160,4,26}});
        Shots.Add({TEXT("06-stop"),{3220,-100,0},{3400,-950,233}});
    }
    if(Field==Fog::Hall||Field==Fog::Tiger)
        Shots.Add({TEXT("10-wharf"),West-FVector(110,0,0),West+FVector(-540,0,244)});
    const bool Cargo=Field==0&&FParse::Param(FCommandLine::Get(),TEXT("CargoSurvey"));
    if(Cargo)
    {
        Shots.Reset();
        Shots.Add({TEXT("01-unload"),{-2825,107,0},{-2440,850,53}});
        Shots.Add({TEXT("02-shed"),{1270,172,0},{2040,45,75}});
        Shots.Add({TEXT("03-stock"),{-2885,-431,0},{-3090,-515,51}});
        Shots.Add({TEXT("04-return"),{3286,-2783,0},{3890,-3380,52}});
        Shots.Add({TEXT("05-hold"),{-1360,127,0},{-60,721,73}});
        Shots.Add({TEXT("06-sort"),{3981,-392,0},{2931,-802,46}});
        Shots.Add({TEXT("07-gate"),{8732,902,0},{9706,1456,116}});
        Shots.Add({TEXT("08-bay"),{9725,1746,0},{10165,1551,63}});
        Shots.Add({TEXT("09-back"),{10178,1883,0},{9673,2087,66}});
        Shots.Add({TEXT("10-corner"),{2181,451,0},{2478,793,67}});
        Shots.Add({TEXT("11-floor"),{-2675,649,0},{-2430,855,30}});
        if(Phase==1)for(const auto& C:S.Caches)
            UE_LOG(LogTemp,Display,TEXT("CARGO_SITE id=%d at=%s"),C.Serial,*C.Position.ToString());
    }
    const bool Hall=Field==Fog::Hall&&FParse::Param(FCommandLine::Get(),TEXT("HallSurvey"));
    if(Hall)
    {
        if(Phase==1)
        {
            int Lining=0,Shades=0;
            for(const auto& Entry:PC.GetWorld()->PersistentLevel->Actors)
            {
                auto* A=Entry.Get();
                if(!IsValid(A)||!A->ActorHasTag(TEXT("DispatchUpper")))continue;
                TInlineComponentArray<UStaticMeshComponent*> Panels(A);
                for(auto* Part:Panels)if(Part->ComponentHasTag(TEXT("HallLining")))
                {
                    ++Lining;
                    if(!Guard(Part->IsRegistered()&&Part->GetStaticMesh()&&Part->IsVisible()&&!Part->IsCollisionEnabled()&&
                        Part->GetRelativeTransform().Equals(FTransform::Identity),TEXT("lining seated clear of collision")))return;
                }
                TInlineComponentArray<USpotLightComponent*> Spots(A);
                for(auto* Lamp:Spots)if(Lamp->ComponentHasTag(TEXT("DispatchTube")))
                {
                    ++Shades;
                    if(!Guard(Lamp->GetForwardVector().Z<-.94&&(Lamp->GetComponentLocation().X< -400.?
                        (Lamp->CastShadows||Lamp->AttenuationRadius<=187.f):Lamp->GetComponentLocation().Z-Lamp->AttenuationRadius>392.),
                        TEXT("upper cones do not reach the floor below")))return;
                }
            }
            if(!Guard(Lining==3&&Shades==24,TEXT("one set of three floors and 24 shielded lamps")))return;
        }
        Shots.Reset();
        Shots.Add({TEXT("01-lobby"),{-210,0,0},{1020,0,136}});
        Shots.Add({TEXT("02-wicket"),{312,-32,0},{1150,590,138}});
        Shots.Add({TEXT("03-card"),{1180,80,0},{1970,590,134}});
        Shots.Add({TEXT("04-file"),{2221,1430,0},{3230,1360,119}});
        Shots.Add({TEXT("05-down"),{2110,0,0},{3220,0,-126}});
        Shots.Add({TEXT("06-half"),{2861,-20,-160},{3710,65,-199}});
        Shots.Add({TEXT("07-below"),{3540,-6,-320},{4810,0,-192}});
        Shots.Add({TEXT("08-return"),{4610,59,-320},{3350,-20,-151}});
        Shots.Add({TEXT("09-up"),{3535,0,-320},{2460,0,126}});
        Shots.Add({TEXT("10-rail"),{2785,14,-128},{2430,-170,158}});
        Shots.Add({TEXT("11-above"),{-511,-718,0},{-509,-1460,371}});
        Shots.Add({TEXT("12-landing"),{-718,-1510,252},{-740,-940,631}});
        Shots.Add({TEXT("13-dispatch"),{-150,-660,504},{1100,-750,595}});
        Shots.Add({TEXT("14-glazing"),{475,-1109,504},{860,-1790,640}});
        Shots.Add({TEXT("15-back"),{-725,-705,504},{-726,-1450,339}});
        Shots.Add({TEXT("16-below"),{-508,-1517,252},{-505,-778,86}});
    }
    const bool Port=Field==Fog::Tiger&&FParse::Param(FCommandLine::Get(),TEXT("PortSurvey"));
    if(Port)
    {
        if(Phase==1)
        {
            int Count=0,Instances=0;
            for(const auto& Entry:PC.GetWorld()->PersistentLevel->Actors)
            {
                auto* A=Entry.Get();
                if(!IsValid(A))continue;
                TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(A);
                for(auto* Part:Parts)if(Part->ComponentHasTag(TEXT("TigerStreetFittings")))
                {
                    ++Count;Instances+=Part->GetInstanceCount();
                    if(!Guard(Part->GetStaticMesh()&&Part->IsRegistered()&&Part->IsVisible()&&
                        !Part->IsCollisionEnabled()&&Part->Bounds.GetBox().Min.Z>250.,
                        FString::Printf(TEXT("harbour detail above travel lane %s"),*GetNameSafe(Part->GetStaticMesh()))))return;
                }
            }
            if(!Guard(Count==8&&Instances==25,TEXT("one lantern, customs and gantry, thirteen extended shades, nine service bays")))return;
        }
        Shots.Reset();
        Shots.Add({TEXT("01-west"),{-4640,0,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("02-fork"),{-3875,-1770,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("03-canal"),{-1110,-2335,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("04-custom-turn"),{4510,-2380,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("05-dockback"),{8090,-2390,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("06-east"),{9170,2375,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("07-yard-turn"),{4490,2320,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("08-shed"),{-1165,2340,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("09-south"),{-3740,2130,0},{-2720,-1180,1570}});
        Shots.Add({TEXT("10-arcade"),{-3230,-2130,0},{-1840,-2900,378}});
        Shots.Add({TEXT("11-shop"),{-980,-2184,0},{-340,-2790,252}});
        Shots.Add({TEXT("12-awning"),{1650,2085,0},{2470,2790,278}});
        Shots.Add({TEXT("13-customs"),{362,30,0},{2020,-736,450}});
        Shots.Add({TEXT("14-inspection"),{1810,-310,0},{2750,-746,290}});
        Shots.Add({TEXT("15-span"),{4380,410,0},{5420,0,370}});
        Shots.Add({TEXT("16-stack"),{5335,619,0},{6110,1470,170}});
        Shots.Add({TEXT("17-wharf"),{6840,411,0},{5880,-1190,175}});
        Shots.Add({TEXT("18-southfront"),{8580,2260,0},{7225,2890,368}});
        Shots.Add({TEXT("19-clock"),{-3130,-2060,0},{-2720,-1180,1510}});
        Shots.Add({TEXT("20-clock-gate"),{-1800,-592,0},{-2720,-1180,890}});
    }
    const bool Lab=Field==Fog::Lab&&FParse::Param(FCommandLine::Get(),TEXT("LabSurvey"));
    if(Lab)
    {
        if(Phase==1)
        {
            auto* Core=Run->Node(Fog::CoreCase);
            auto* Entry=Run->Node(Fog::AccessDesk);
            if(!Guard(Core&&Entry&&Core->Frame->GetStaticMesh()&&Core->Lid->GetStaticMesh()&&
                Core->Frame->GetStaticMesh()->GetName()==TEXT("SM_LabRecorder")&&
                Core->Lid->GetStaticMesh()->GetName()==TEXT("SM_LabRecorderLid")&&
                Core->Lid->GetAttachParent()==Core->Frame&&Core->Lid->GetRelativeLocation().Equals(FVector(32,0,58),.1)&&
                Entry->Frame->GetStaticMesh()!=Core->Frame->GetStaticMesh()&&S.Cache(17)&&S.Cache(17)->Contents.Contains(7),
                TEXT("identified recorder is one closed hinged cache, separate from admission")))return;
            TInlineComponentArray<UStaticMeshComponent*> Interiors(Run);
            TSet<FName> Trim;
            for(auto* Part:Interiors)if(Part->ComponentHasTag(TEXT("LabInterior")))
            {
                if(!Guard(Part->GetStaticMesh()&&Part->IsRegistered()&&Part->IsVisible()&&!Part->IsCollisionEnabled()&&
                   Part->GetComponentLocation().IsNearlyZero(.1),TEXT("lab fixtures on room datum")))return;
                Trim.Add(Part->GetStaticMesh()->GetFName());
            }
            if(!Guard(Trim.Num()==4&&Trim.Contains(TEXT("SM_LabAdmission"))&&Trim.Contains(TEXT("SM_LabStation"))&&
                Trim.Contains(TEXT("SM_LabDock")),TEXT("original shell and all three service zones")))return;
        }
        Shots.Reset();
        Shots.Add({TEXT("01-lobby"),{-2150,40,0},{-1490,933,147}});
        Shots.Add({TEXT("02-wait"),{-1745,755,0},{-1140,1230,140}});
        Shots.Add({TEXT("03-entry"),{-1300,40,0},{-118,300,170}});
        Shots.Add({TEXT("04-reader"),{-443,139,0},{-300,357,133}});
        Shots.Add({TEXT("05-archive"),{1580,-741,0},{1990,-1220,128}});
        Shots.Add({TEXT("06-run"),{4665,67,0},{6355,40,205}});
        Shots.Add({TEXT("07-booth"),{6670,-102,0},{6770,-1180,178}});
        Shots.Add({TEXT("08-side"),{6933,-1180,0},{6770,-1180,119}});
        Shots.Add({TEXT("09-side"),{6602,-1144,0},{6770,-1180,119}});
        Shots.Add({TEXT("10-case"),{6770,-832,0},{6770,-1180,119}});
        Shots.Add({TEXT("11-inner"),{6770,-1056,0},{6878,-886,150}});
        Shots.Add({TEXT("12-work"),{6060,-650,0},{6530,-1135,163}});
        Shots.Add({TEXT("13-load"),{7790,56,0},{8420,437,113}});
        Shots.Add({TEXT("14-lift"),{8044,1377,0},{8870,2040,148}});
        Shots.Add({TEXT("15-pick"),{7547,2010,0},{8770,2020,125}});
        Shots.Add({TEXT("16-reverse"),{8637,1864,0},{7970,460,110}});
    }
    const bool Bay=Field==1&&FParse::Param(FCommandLine::Get(),TEXT("BasinSurvey"));
    if(Bay)
    {
        Shots.Reset();
        Shots.Add({TEXT("01-motor"),{3320,-915,0},{3105,-1040,113}});
        Shots.Add({TEXT("02-gallery"),{3470,-1340,0},{3869,-1540,95}});
        Shots.Add({TEXT("03-drip"),{3148,-1450,0},{3043,-1214,31}});
        Shots.Add({TEXT("04-east"),{3480,1914,0},{3110,1636,87}});
        Shots.Add({TEXT("05-mark"),{1810,2364,0},{1991,2725,58}});
        Shots.Add({TEXT("06-spill"),{1420,2213,0},{1772,2678,73}});
        Shots.Add({TEXT("07-cross"),{1396,445,0},{1672,150,23}});
        Shots.Add({TEXT("08-dock"),{-4540,-927,0},{-4880,-1103,70}});
        Shots.Add({TEXT("09-slip"),{-3570,-2453,0},{-3260,-2237,43}});
        Shots.Add({TEXT("10-road"),{-2836,858,0},{-3260,1103,87}});
        Shots.Add({TEXT("11-west"),{-1670,-2290,0},{-1991,-2725,50}});
        Shots.Add({TEXT("12-board"),{-1380,-1193,0},{-1820,-1610,8}});
        if(FParse::Param(FCommandLine::Get(),TEXT("SurveyRepeat")))
        {
            // Hold each angle again at walking distance for sub-pixel swimming
            // on the pan, contact edge, walkway and post. Keep head motion on.
            Shots.Reset();
            for(const auto* Name:{TEXT("01-drain-a"),TEXT("02-drain-b"),TEXT("03-drain-c")})
                Shots.Add({Name,{3148,-1450,0},{3043,-1214,31}});
            for(const auto* Name:{TEXT("04-spill-a"),TEXT("05-spill-b"),TEXT("06-spill-c")})
                Shots.Add({Name,{1810,2364,0},{1991,2725,58}});
            for(const auto* Name:{TEXT("07-road-a"),TEXT("08-road-b"),TEXT("09-road-c")})
                Shots.Add({Name,{-2836,858,0},{-3260,1103,87}});
            for(const auto* Name:{TEXT("10-step-a"),TEXT("11-step-b"),TEXT("12-step-c")})
                Shots.Add({Name,{1396,445,0},{1672,150,23}});
        }
        if(Phase==1&&FParse::Param(FCommandLine::Get(),TEXT("SurveyOvercast")))S.Elapsed=41.f;
    }
    if(Bay||Lab)
    {
        if(Phase==1&&FParse::Param(FCommandLine::Get(),TEXT("SurveyBeam")))
        {
            // Inspection lamp for a grazing-light test only. No player equipment change.
            auto* Beam=NewObject<USpotLightComponent>(Ch,NAME_None,RF_Transient);
            Beam->ComponentTags.Add(TEXT("InspectionBeam"));
            Beam->SetMobility(EComponentMobility::Movable);
            Beam->SetCastShadows(true);
            Beam->SetSourceRadius(3);
            Beam->SetAttenuationRadius(1100.f);
            Beam->SetInnerConeAngle(12.f);Beam->SetOuterConeAngle(25.f);
            Beam->SetIntensityUnits(ELightUnits::Candelas);
            Beam->SetIntensity(FParse::Param(FCommandLine::Get(),TEXT("SurveyDiffuse"))?15.f:215.f);
            Beam->RegisterComponent();
        }
    }
    const int I=(Phase-1)/2;
    if(I>=Shots.Num()){PC.EndBench();return;}
    auto& P=Shots[I];
    if((Bay||Lab)&&FParse::Param(FCommandLine::Get(),TEXT("SurveyBeam")))
    {
        auto* Beam=Ch->FindComponentByTag<USpotLightComponent>(TEXT("InspectionBeam"));
        if(!Beam){Guard(false,TEXT("inspection lamp unavailable"));return;}
        const FVector Eye=P.Feet+FVector(0,0,158);
        const FVector Ray=(P.Board-Eye).GetSafeNormal();
        Beam->SetWorldLocationAndRotation(Eye+Ray*47.+FVector::CrossProduct(FVector::UpVector,Ray)*29.,Ray.Rotation());
    }
    if(Phase%2)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(P.Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        PC.SetControlRotation((P.Board-(P.Feet+FVector(0,0,162))).Rotation());Ch->ResetCamera();
        if(Cargo&&I==Shots.Num()-1)Ch->PressProne();
        if(P.Sight)PC.Inject(EKeys::RightMouseButton,true);
        Advance();return;
    }
    PC.SetControlRotation((P.Board-Ch->FieldEye()).Rotation());
    if(Wait<(P.Sight?1.36f:1.04f))return;
    const auto Feet=Ch->FootPoint();
    UE_LOG(LogTemp,Display,TEXT("SIGN_SHOT map=%d night=%d key=%s at=%s dist=%.2f focus=%.2f"),Field,int(Night),P.Label,*Feet.ToString(),
        FVector::Dist(Feet,P.Board)/100.,Ch->Pose.Focus);
    if(!Guard(S.MapId==Field&&!S.bEnded&&PC.Page==EFogPage::Field&&(!P.Sight||(Ch->bClose&&Ch->Pose.Focus>.96f)),FString::Printf(TEXT("first person sight line %s"),P.Label)))return;
    if(Bay)
    {
        auto* Details=Run->BasinDrains.Get();
        auto* Damp=Run->EbbTrace.Get();
        if(!Guard(Details&&Details->IsRegistered()&&Details->IsVisible()&&!Details->IsCollisionEnabled()&&Damp&&
            Details->GetComponentLocation().Equals(Run->BayOrigin(),.1)&&FVector::Dist2D(Feet,P.Feet)<9.,
            FString::Printf(TEXT("loaded and accessible %s"),P.Label)))return;
        const auto Depth=Damp->K2_GetVectorParameterValue(TEXT("BasinDepth"));
        if(!Guard(FMath::Abs(Depth.R-Fog::Basin::Height(Fog::Basin::Flow(0,S.Elapsed)))<.11f&&
                  FMath::Abs(Depth.G-Fog::Basin::Height(Fog::Basin::Flow(1,S.Elapsed)))<.11f,
            FString::Printf(TEXT("contact depth %.2f / %.2f at %s"),Depth.R,Depth.G,P.Label)))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("SurveyBeam"))&&
            !Guard(Ch->FindComponentByTag<USpotLightComponent>(TEXT("InspectionBeam"))!=nullptr,TEXT("lamp follows view")))return;
    }
    if(Lab&&!Guard(FVector::Dist2D(Feet,P.Feet)<9.&&FMath::Abs(Feet.Z-P.Feet.Z)<10.&&Ch->GetCharacterMovement()->IsMovingOnGround(),
        FString::Printf(TEXT("walkable room at %s"),P.Label)))return;
    if(Hall&&!Guard(FVector::Dist2D(Feet,P.Feet)<9.&&FMath::Abs(Feet.Z-P.Feet.Z)<10.&&Ch->GetCharacterMovement()->IsMovingOnGround(),
        FString::Printf(TEXT("dispatch floor and headroom %s"),P.Label)))return;
    if(Port&&!Guard(FVector::Dist2D(Feet,P.Feet)<10.&&Ch->GetCharacterMovement()->IsMovingOnGround(),FString::Printf(TEXT("port street can be stood on %s"),P.Label)))return;
    if(Cargo&&!Guard(FVector::Dist2D(Feet,P.Feet)<8.&&Ch->GetCharacterMovement()->IsMovingOnGround()&&
        (I!=Shots.Num()-1||Ch->Stance==ERidgeStance::Prone),FString::Printf(TEXT("yard viewpoint %s"),P.Label)))return;
    PC.TakeFrame(P.Label);
    if(P.Sight)PC.Inject(EKeys::RightMouseButton,false);
    Advance();
}
#endif
