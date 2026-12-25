#include "RidgeController.h"
#include "FogWorkshop.h"
#include "FogRoom.h"
#include "FogShotFX.h"
#include "FogService.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "FogSun.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FogInjuryView.h"
#include "FogPoint.h"
#include "FogPointerCheck.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"
#include "Camera/PlayerCameraManager.h"
#if WITH_EDITOR
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"
#endif

#if !UE_BUILD_SHIPPING
namespace
{
    // One row per real variant, including zero contents, temporary goods,
    // loaners and the legacy training items. No access to player saves.
    bool ExportFieldCatalogue(const UFogVoyage& Voyage)
    {
        using namespace FogStore;
        // FName display case can change with the asset load order in a cooked
        // build. Emit stable keys for the item sheet on both runtimes.
        FString Rows=TEXT("id\tname\tslot\tgrade\twidth\theight\tcells\tkg\tbuy\tsell\trounds\teffect\tingredient1\tquantity\tingredient2\tcost\tstanding\tcue\tinitial\n");
        auto Ballistics=[](int Rank)
        {
            const auto Stats=Balance(Rank,{});
            return FString::Printf(TEXT("工效 %d，垂直后坐 %d，水平后坐 %d，稳定 %d，%.2f MOA，%d m/s，%d 发/分，威力 %d"),
                Stats.Ergonomics,Stats.Vertical,Stats.Horizontal,Stats.Stability,Stats.MOA,Stats.Velocity,Stats.RPM(),Stats.Power);
        };
        for(int I=0;I<Kinds;++I)
        {
            const int Slot=IsGear(I)?SlotOf(I):INDEX_NONE;
            const int Tier=IsGear(I)?GradeOf(I):0;
            const auto Size=Shape(I);
            if(Area(I)!=Size.X*Size.Y||Label(I).IsEmpty()||HandlingSound(I).IsNone())return false;
            int A=-1,N=0,B=-1,Cost=0,Standing=-1;
            FString Effect;
            if(Tier)Effect=Slot==Primary?Ballistics(Tier):FogStore::Effect(Slot,Tier);
            if(IsInsert(I)||PocketItem(I)||IsSidearm(I))Effect=Status(I,{});
            if(Tier>1&&Slot!=Primary)
            {
                const auto& P=Pattern(Slot,Tier);
                A=P.A;N=P.Need;B=P.B;Cost=P.Cost;
            }
            if(I>=Device&&I<Gear)
            {
                const auto& P=Fog::Recipe(I-Device);
                A=P.A;N=P.Qty;B=P.B;Standing=P.Level;Effect=P.Effect;
            }
            Rows+=FString::Printf(TEXT("%d\t%s\t%s\t%d\t%d\t%d\t%d\t%.3f\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%s\t%d\n"),
                I,*Label(I),Name(Slot),Tier,Size.X,Size.Y,Area(I),Mass(I),ShopCost(I),Resale(I),
                IsMag(I)||IsBox(I)?Rounds(I):-1,*Effect,A,N,B,Cost,Standing,*HandlingSound(I).ToString().ToLower(),I<Owned?Voyage.Ledger.Count(I):0);
        }
        for(int I:{Primary,Pack})
        {
            const int K=Kind(I,1);
            Rows+=FString::Printf(TEXT("L%d\t%s\t%s\t-1\t0\t0\t0\t%.3f\t0\t0\t%d\t%s\t-1\t0\t-1\t0\t-1\t%s\t0\n"),
                I,*Variant(I,-1),Name(I),Mass(K),I==Primary?6:-1,*(I==Primary?Ballistics(-1):FogStore::Effect(I,-1)),*HandlingSound(K).ToString().ToLower());
        }
        for(int I=0;I<int(ERidgeItem::Count);++I)
        {
            const auto Id=ERidgeItem(I);
            Rows+=FString::Printf(TEXT("T%d\t%s\t\t0\t0\t0\t%d\t%.3f\t0\t0\t-1\t\t-1\t0\t-1\t0\t-1\t\t0\n"),
                I,*URidgePack::Label(Id),URidgePack::Cells(Id),URidgePack::Mass(Id));
        }
        const auto File=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(Voyage.SlotName(0)+TEXT("-catalog.tsv"));
        if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true))return false;
        if(!FFileHelper::SaveStringToFile(Rows,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))return false;

        // Read the actual production definitions. The catalogue is a QA export,
        // never a source of prices, inventory or save data for the client.
        FString Jobs=TEXT("id\tloom\tname\toutput\tamount\tcost\tvalueIn\tvalueOut\teffect\tinputs\n");
        const FFogLedger Standard;
        auto Append=[&](const FFogLedger& L,int Id)
        {
            const auto Order=FogWorks::Plan(L,Id);
            if(!Order.Usable()||Order.Inputs.Num()>3)return false;
            FString Bill;
            for(auto I:Order.Inputs)
            {
                if(I.Count<=0||I.Kind<0||I.Kind>=Owned)return false;
                if(!Bill.IsEmpty())Bill+=TEXT(",");
                Bill+=FString::Printf(TEXT("%d*%d"),I.Kind,I.Count);
            }
            Jobs+=FString::Printf(TEXT("%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%s\t%s\n"),
                Id,int((L.Workshop&FogWorks::Loom)!=0),*Order.Name,Order.Output,Order.Amount,Order.Cost,
                Order.ValueIn(),Order.ValueOut(),*Order.Effect,*Bill);
            return true;
        };
        for(int Id=FogWorks::First;Id<FogWorks::Last;++Id)if(!Append(Standard,Id))return false;
        auto Loomed=Standard;
        Loomed.Workshop=FogWorks::Loom;
        if(!Append(Loomed,FogWorks::First))return false;
        for(int K=FirstCare;K<EndCare;++K)
        {
            const int Key=FogWorks::MedicalJob(K);
            if(FogWorks::Plan(Standard,Key).Usable()&&!Append(Standard,Key))return false;
        }
        for(int K=Gear;K<Mag;++K)
            if(FogWorks::Recycle(K)>=0&&!Append(Standard,FogWorks::Recycle(K)))return false;
        const auto JobsPath=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(Voyage.SlotName(0)+TEXT("-works.tsv"));
        if(!FFileHelper::SaveStringToFile(Jobs,*JobsPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))return false;

        // Ledger actions in the L menu are billed separately from workshop
        // jobs. Export their actual material, credit and item-state data too.
        using FogService::ETask;
        FString PartRows=TEXT("id\tname\toutput\tmaterial\tqty\tother\textra\tcost\tkg\teffect\n");
        auto Part=[&](ETask Task,int Option,int Output,const FString& Code)
        {
            const bool Finish=Task==ETask::Finish;
            auto Bill=FogService::Price(Task,Finish?Kind(Primary,1):INDEX_NONE,{},Option);
            if(Bill.Material<0||Bill.Other<0||Bill.Units<=0||Bill.Extra<=0||Bill.Fee<=0)return false;
            FFogSpec State;
            if(Finish)State.Mod=Option;
            const FString Title=Finish?FString(ModName(Option)):Label(Output);
            const FString Info=Finish?FogService::Style(Option):Status(Output,State);
            PartRows+=FString::Printf(TEXT("%s%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%.3f\t%s\n"),
                *Code,Option,*Title,Output,Bill.Material,Bill.Units,Bill.Other,Bill.Extra,Bill.Fee,
                Finish?State.MassDelta():Mass(Output),*Info);
            return true;
        };
        for(int N=0;N<3;++N)if(!Part(ETask::Make,N,PlateKind(N+1),TEXT("P")))return false;
        for(int N:{1,2})if(!Part(ETask::MakeLens,N,LensKind(N),TEXT("V")))return false;
        for(int N:{1,2})if(!Part(ETask::Finish,N,INDEX_NONE,TEXT("M")))return false;
        const auto PartPath=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(Voyage.SlotName(0)+TEXT("-parts.tsv"));
        return FFileHelper::SaveStringToFile(PartRows,*PartPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    // Offscreen-only geometry for repeatable shoulder-view occlusion checks.
    UStaticMeshComponent* TestBlock(AActor* Owner,FVector At,FVector Size)
    {
        auto* Block=NewObject<UStaticMeshComponent>(Owner);
        Block->SetMobility(EComponentMobility::Movable);
        Block->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Block->SetWorldLocation(At);
        Block->SetWorldScale3D(Size/100.);
        Block->SetCollisionProfileName(TEXT("BlockAll"));
        Block->SetCanEverAffectNavigation(false);
        Block->RegisterComponent();
        return Block;
    }
}

void ARidgeController::FieldKitBench()
{
    using namespace FogProbe;
    using namespace FogStore;
    auto* V=Voyage();
    auto* Ch=Runner();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!V||!Ch||!H||bChangingWorld||Stage==9999)return;
    auto Test=[&](bool OK,const FString& What)
    {
        Require(OK,What);
        if(!OK){UE_LOG(LogTemp,Display,TEXT("KIT_STAGE %d page=%d phase=%.3f"),Stage,int(Page),Ch->Pose.Phase);EndBench();}
        return OK;
    };
    auto Tap=[&](FKey Key){Inject(Key,true);Inject(Key,false);};
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(V->Phase==781&&(FParse::Param(FCommandLine::Get(),TEXT("RidgeFallen"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeRepair"))))
        {
            if(!Test(V->Suspended(),TEXT("away state survives haul recovery")))return;
            V->Phase=782;Deploy();return;
        }
        if(!Test(Page==EFogPage::Depot&&V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated new offscreen kit fixture")))return;
        if(!Test(ExportFieldCatalogue(*V),TEXT("export every physical kind before the equipment fixture")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCrowdProfile")))
        {
            int32 Grade=-1;
            if(!Test(FParse::Value(FCommandLine::Get(),TEXT("RidgeGrade="),Grade)&&Grade==2,
                TEXT("crowd test uses the full roster")))return;
            V->Level=Grade;
        }
        V->MapId=FParse::Param(FCommandLine::Get(),TEXT("RidgeKitBasin"))?1:0;
        for(int I=0;I<Slots;++I)
        {
            const int K=Kind(I,2);
            V->Ledger.Equipment[K-Gear]=1;V->Selected.Rank[I]=2;
        }
        V->Selected.Pouches={RifleFull,RifleFull,Box};
        if(!Test(!V->Choose(OtherPrimary,2)&&V->Selected.Rank[Primary]==2&&!V->Selected.Rank[OtherPrimary]&&
            V->FitReady(),TEXT("a single physical stock item cannot occupy both mounts")))return;
        if(!Test(V->FitReady(),TEXT("complete practice kit uses actual equipment rules")))return;
        Advance();Deploy();return;
    }
    auto* Run=Fog();if(!Run||!Run->bReady)return;
    #include "FogYardCheck.inl"
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeAcoustics"))){AcousticBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeWeather")))
    {
        // Same eye height and angle for both passes. Only the imported
        // wear mesh changes. No editor fly-through or alternate renderer.
        auto* Mesh=Run->Weathering.Get();
        const bool Basin=Run->R().MapId==1;
        if(Stage==0&&Elapsed>=.35f)
        {
            // A hit would tint the image and mask the color change being compared.
            for(auto& Other:Run->R().Runners)if(Other.Id&&Other.Pilot.IsValid())
            {
                Other.Pilot->StopRace();
                Other.Pilot->SetActorTickEnabled(false);
                Other.NextPlan=1.e5f;
            }
            int Finds=0,Drawers=0;
            for(const auto& Crate:Run->R().Caches)for(int Kind:Crate.Extras)
                if(FogStore::IsSidearm(Kind))
                {
                    // The independent armory is a loose drawer find. It must
                    // never count as the one paired supply cache on the route.
                    if(Crate.RoomSlot>=0)
                    {
                        if(!Test(Kind==FogStore::Sidearms+int(Basin)&&Crate.bSearched&&Crate.Extras.Num()==1&&
                            FString(FogRoom::Source(Crate.RoomSlot))==TEXT("武器库抽屉"),
                            TEXT("one local sidearm sits alone in the separate armory drawer")))return;
                        ++Drawers;
                        continue;
                    }
                    if(!Test(Kind==FogStore::Sidearms+int(Basin)&&Crate.Serial>=14&&
                        Crate.Serial<Fog::Relay&&Crate.Serial!=Run->R().Line.CacheId&&Crate.StockCount(FogStore::Supply(0,6))>=1,
                        TEXT("local sidearm and a compatible magazine share a cache off the entry and contract route")))return;
                    ++Finds;
                }
            if(!Test(Finds==1&&Drawers==1,TEXT("one paired collectible on the route and one independent drawer")))return;
            int LoadedCases=0,WithSidearm=0;
            for(const auto& Crate:Run->R().Caches)
            {
                if(!Crate.StockCount(FogStore::Full))continue;
                auto Trial=Crate;
                const auto HasShort=[](const FFogGrid& G)
                {
                    return G.Tiles.ContainsByPredicate([](const FFogTile& Piece)
                    {
                        return Piece.Kind==FogStore::Full&&FogStore::IsMag(Piece.Kind)&&
                            !FogStore::LongShell(Piece.Kind)&&FogStore::Rounds(Piece.Kind)==12;
                    });
                };
                Trial.BeginSearch(false,false);
                const bool Concealed=!HasShort(Trial.SeenShelf(false));
                Trial.Discover(1.f);
                if(!Test(Crate.Serial>0&&Crate.Serial<Fog::Relay&&Crate.Serial!=Run->R().Line.CacheId&&
                    Crate.StockCount(FogStore::Full)==1&&Concealed&&HasShort(Trial.SeenShelf(false)),
                    TEXT("a full twelve-round magazine is a real searchable tile outside contract cargo")))return;
                Trial.RemoveExtra(FogStore::Full);
                if(!Test(!Trial.StockCount(FogStore::Full)&&!HasShort(Trial.SeenShelf(false)),
                    TEXT("a removed short magazine cannot respawn by reopening the cache")))return;
                ++LoadedCases;
                WithSidearm+=Crate.StockCount(FogStore::ShoreSidearm(Run->R().MapId));
            }
            if(!Test(LoadedCases==3&&WithSidearm==1,FString::Printf(TEXT("full short magazines in three distinct cases, one with sidearm: %d / %d"),LoadedCases,WithSidearm)))return;
            int Lights=0,Breakers=0;
            for(const auto& Crate:Run->R().Caches)
                for(const int Id:Crate.Extras)if(FogStore::IsCast(Id))
                {
                    if(!Test(Crate.Serial>0&&Crate.Serial<Fog::Relay&&Crate.Serial!=Run->R().Line.CacheId&&
                        FogStore::PocketItem(Id)&&FogStore::Area(Id)==1&&!FogStore::IsCare(Id)&&!FogStore::Rounds(Id),
                        TEXT("loose castable is a real single-square pouch item outside story crates")))return;
                    Lights+=int(Id==FogStore::Whitecap);
                    Breakers+=int(Id==FogStore::Wake);
                }
            if(!Test(Lights==2&&Breakers==2,TEXT("both approaches issue finite castables")))return;
        }
        if(!Mesh||!Mesh->GetStaticMesh()){Test(false,TEXT("weathered mesh present"));return;}
        if(Stage>=80)
        {
            // Optional offscreen inspection using the standing controller. Every
            // stop is on walkable ground; no fly camera or forced detail level.
            struct FStop { int32 X,Y,Yaw,Pitch; const TCHAR* Label; };
            static constexpr FStop RidgeStops[]={
                {-3870,-115,181,7,TEXT("01-west")},
                {3800,-130,2,7,TEXT("02-east")},
                {100,-2650,-96,12,TEXT("03-north")},
                {-234,2710,76,12,TEXT("04-south")},
                {3880,3270,-5,10,TEXT("05-air")},
                {-4770,90,13,1,TEXT("06-lane")},
                {-2510,-2240,4,5,TEXT("07-bench")},
                {-480,398,-3,0,TEXT("08-echo")},
                {-3600,-870,-52,12,TEXT("09-store")},
                {1420,-1860,-26,8,TEXT("10-platform")},
                {-2350,-201,3,9,TEXT("11-ridge")},
                {2630,1550,24,17,TEXT("12-hold")},
                {-2920,-1390,10,12,TEXT("13-stock")},
                {-220,-1640,-51,0,TEXT("14-post")},
                {1950,405,-148,-14,TEXT("15-strap")},
                {2840,630,50,26,TEXT("16-east")},
                {-3660,-2940,-55,7,TEXT("17-fir")}
            };
            static constexpr FStop TidalStops[]={
                {-3870,-115,181,7,TEXT("01-west")},
                {3800,-130,2,7,TEXT("02-east")},
                {100,-2650,-96,12,TEXT("03-north")},
                {-234,2710,76,12,TEXT("04-south")},
                {3880,3270,-5,10,TEXT("05-air")},
                {-4770,90,13,1,TEXT("06-lane")},
                {-3350,1250,-126,11,TEXT("07-pier")},
                {-556,-910,-4,0,TEXT("08-echo")},
                {-2785,-810,-43,10,TEXT("09-water")},
                {2300,-1265,-6,12,TEXT("10-pump")},
                {-3520,2365,-122,8,TEXT("11-dock")},
                {-915,-1480,-86,36,TEXT("12-tower")},
                {-2130,535,-11,-26,TEXT("13-filled")},
                {2130,535,-168,-27,TEXT("14-empty")},
                {3080,-1370,56,10,TEXT("15-motor")},
                {94,-2365,-35,1,TEXT("16-power")},
                {3930,-2150,-99,8,TEXT("17-fir")}
            };
            constexpr int32 Stops=UE_ARRAY_COUNT(RidgeStops);
            static_assert(Stops==UE_ARRAY_COUNT(TidalStops));
            const int32 Index=(Stage-80)/2;
            if(Index<0||Index>=Stops){Test(false,TEXT("valid standing inspection stop"));return;}
            const auto& Stop=Basin?TidalStops[Index]:RidgeStops[Index];
            FVector Foot(Stop.X,Stop.Y,0);
            const bool Last=Index==Stops-1;
            if(Stage%2==0)
            {
                Run->PreviewHour=12.f;
                Ch->GetCharacterMovement()->StopMovementImmediately();
                Ch->SetActorLocation(Foot+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1),
                    false,nullptr,ETeleportType::TeleportPhysics);
                Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                SetControlRotation(FRotator(Stop.Pitch,Stop.Yaw,0));Ch->ResetCamera();
                Advance();return;
            }
            if(Elapsed<.71f)return;
            const bool Stable=Ch->GetCharacterMovement()->IsMovingOnGround()&&Mesh->IsVisible()&&
                FVector::Dist2D(Ch->LastCam,Foot)<41.&&FMath::IsNearlyEqual(Run->SolarHour,12.f);
            const FString Label=FString(TEXT("field-"))+Stop.Label;
            if(Last)
            {
                // A held interval separates the vegetation motion from the pan.
                // The treatment should be stable at both ends of either sweep.
                const float Turn=FMath::SmoothStep(1.61f,2.87f,float(Elapsed));
                SetControlRotation(FRotator(Stop.Pitch,Stop.Yaw+Turn*27.,0));
                const int32 Key=FMath::FloorToInt((Elapsed-.71f)*4.);
                if(Key==Subtest)
                {
                    if(!Test(Stable,FString::Printf(TEXT("steady tree capture %d"),Key)))return;
                    TakeFrame(FString::Printf(TEXT("%s-%02d"),*Label,Key));
                    ++Subtest;
                }
                if(Elapsed<3.49f)return;
                if(!Test(Subtest==12,TEXT("stationary foliage and pan include twelve samples")))return;
                // Restore the measured eye for the four solar reference shots.
                Ch->GetCharacterMovement()->StopMovementImmediately();
                Ch->SetActorLocation(ProbeOrigin,false,nullptr,ETeleportType::TeleportPhysics);
                Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                Subtest=0;
                Advance(14);return;
            }
            if(!Test(Stable,FString::Printf(TEXT("standing %s camera delta %.1f"),Stop.Label,FVector::Dist2D(Ch->LastCam,Foot))))return;
            TakeFrame(Label);Subtest=0;Advance();return;
        }

        if(Stage>=22)
        {
            auto& Observer=Run->Player();
            auto& Mate=Run->R().Runners[1];
            auto* Peer=Mate.Body.Get();
            if(Stage!=22&&Elapsed<.4f)return;
            if(!Peer||!Mate.IsActive()||Run->SolarHour!=1.f)
            { Test(false,TEXT("night visibility comparison needs a live pair in the loaded world"));return; }
            if(Stage==22)
            {
                for(auto It:{Ch,Peer})
                {
                    It->GetCharacterMovement()->StopMovementImmediately();
                    It->GetCharacterMovement()->DisableMovement();
                    const FVector At(It==Ch?-4610.:-3780.,It==Ch?-95.:-164.,
                        It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1.);
                    It->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
                }
                SetControlRotation(FRotator(1.,-4.,0.));Ch->ResetCamera();
                Advance();return;
            }
            FVector Badge;
            const auto Eye=Ch->FieldEye();
            const bool Visible=Run->CrewMarker(Observer,Mate,Eye,Badge);
            if(Stage==23)
            {
                if(!Test(!Visible&&Observer.CrewId<0&&Mate.CrewId<0&&Mate.Pilot.IsValid()&&
                    Mate.Pilot->SightRadius<.8f*(2200+Mate.Pilot->SkillRank*260),
                    TEXT("no enemy marker and reduced night acquisition range")))return;
                TakeFrame(TEXT("night-silhouette"));Advance();return;
            }
            if(Stage==24)
            {
                Observer.CrewId=Mate.CrewId=4;
                Advance();return;
            }
            if(Stage==25)
            {
                if(!Test(Visible&&FVector::Dist(Badge,Peer->FieldEye())<31.,TEXT("teammate tick attached to visible head only")))return;
                if(!Test(!Run->CrewMarker(Observer,Observer,Eye,Badge)&&
                    !Run->CrewMarker(Observer,Mate,Peer->FieldEye()-FVector(1901,0,0),Badge),
                    TEXT("self and out of range never receive the crew marker")))return;
                TakeFrame(TEXT("night-crew"));Advance();return;
            }
            if(Stage==26)
            {
                KitBlock=TestBlock(Run,(Eye+Peer->FieldEye())*.5,FVector(30,300,330));
                Advance();return;
            }
            if(Stage==27)
            {
                if(!Test(!Visible,TEXT("solid obstruction hides the crew identifier")))return;
                TakeFrame(TEXT("night-cover"));Advance();return;
            }
            if(Stage==28)
            {
                KitBlock->DestroyComponent();
                Observer.CrewId=Mate.CrewId=INDEX_NONE;
                Ch->SetActorLocation(FVector(2600,27,94),false,nullptr,ETeleportType::TeleportPhysics);
                SetControlRotation(FRotator(9,0,0));Ch->ResetCamera();
                Advance();return;
            }
            if(Stage==29){TakeFrame(TEXT("night-horizon"));Advance();return;}
            EndBench();return;
        }
        if(Stage>=14)
        {
            static constexpr float Hours[]={6.5f,12.f,17.75f,1.f};
            static const TCHAR* Names[]={TEXT("dawn"),TEXT("noon"),TEXT("dusk"),TEXT("night")};
            const int Index=(Stage-14)/2;
            if(Stage%2==0)
            {
                if(Index==0)
                {
                    const FDateTime StartUTC(2026,12,23,20,0,0);
                    if(!Test(FFogSun::HourUTC(StartUTC)==0&&FFogSun::HourUTC(StartUTC+FTimespan::FromHours(2))==12.f&&
                        FFogSun::HourUTC(StartUTC+FTimespan::FromHours(4))==0.f&&
                        FFogSun::Readout(FFogSun::HourUTC(StartUTC+FTimespan::FromSeconds(14399))).EndsWith(TEXT("23:59")),
                        TEXT("UTC coastal day is independent of travel and the raid counter and wraps across midnight")))return;
                    if(!Test(FFogSun(6).Ray.X>.999&&FFogSun(18).Ray.X<-.999&&FFogSun(12).Ray.Y>.6&&
                        FFogSun(12).Ray.Z>.79&&FFogSun(0).Ray.Z<-.79&&FFogSun(24).Ray.Equals(FFogSun(0).Ray,.001),
                        TEXT("sunrise east, noon south, sunset west and midnight below the map horizon")))return;
                    if(!Test(Run->Dome.IsValid()&&Run->FieldSky&&Run->Dome->GetMaterial(0)==Run->FieldSky&&
                        Run->Sun.IsValid()&&Run->Fill.IsValid()&&Run->FarLand,
                        FString::Printf(TEXT("runtime sky and rock surfaces, key and fill %d%d%d%d%d"),Run->Dome.IsValid(),
                        Run->FieldSky!=nullptr,Run->FarLand!=nullptr,Run->Sun.IsValid(),Run->Fill.IsValid())))return;
                    SetControlRotation(FRotator(2.5,Basin?-140:22.9,0));
                    Ch->ResetCamera();
                }
                Run->PreviewHour=Hours[Index];
                Advance();return;
            }
            if(Elapsed<.85f)return;
            const FFogSun SunPath(Hours[Index]);
            const auto& Grade=PlayerCameraManager->GetCameraCacheView().PostProcessSettings;
            if(!Test(Run->Sun->ContactShadowLengthInWS&&Run->Sun->ContactShadowLength>0.f&&
                Run->Sun->ContactShadowLength<8.f&&Run->Fill->ContactShadowLength==0.f&&
                Grade.bOverride_AmbientOcclusionRadiusInWS&&Grade.AmbientOcclusionRadiusInWS&&
                Grade.AmbientOcclusionRadius==36.f&&Grade.bOverride_ReflectionMethod&&
                Grade.ReflectionMethod==EReflectionMethod::ScreenSpace&&Grade.ScreenSpaceReflectionMaxRoughness<.65f,
                FString::Printf(TEXT("field light %s key %.1f fill %.1f GI %d reflection %d"),
                    Names[Index],Run->Sun->ContactShadowLength,Run->Fill->ContactShadowLength,
                    int(Grade.DynamicGlobalIlluminationMethod),int(Grade.ReflectionMethod))))return;
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGateView"))&&
                !Test(FVector::Dist2D(ProbeOrigin,Ch->LastCam)<41.,TEXT("gate trip returns to solar reference")))return;
            if(!Test(Run->FieldGlazing&&Run->FieldSky&&
                Run->FieldGlazing->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(SunPath.Direction(),.0001f)&&
                FMath::IsNearlyEqual(Run->FieldGlazing->K2_GetScalarParameterValue(TEXT("CoastCloud")),
                    Run->FieldSky->K2_GetScalarParameterValue(TEXT("CoastCloud"))),
                TEXT("building panes track the actual sun and local storm cover")))return;
            if(Basin)for(const auto& Channel:Run->WaterSkin)
            {
                auto* Surface=Channel.Get();
                if(!Test(Surface&&Surface->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(SunPath.Direction(),.0001f)&&
                    FMath::IsNearlyEqual(Surface->K2_GetScalarParameterValue(TEXT("CoastCloud")),
                        Run->FieldSky->K2_GetScalarParameterValue(TEXT("CoastCloud"))),
                    TEXT("tidal channel shares sun and cloud cover with field sky")))return;
            }
            if(!Test(Run->SolarHour==Hours[Index]&&Run->Sun->GetForwardVector().Equals(SunPath.LightRotation().Vector(),.0001)&&
                Run->FieldSky->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(SunPath.Direction(),.0001f)&&
                Run->FarLand->K2_GetVectorParameterValue(TEXT("CoastalLight")).Equals(SunPath.LandColor(),.0001f)&&
                Run->FarLand->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(SunPath.Direction(),.0001f)&&
                FMath::IsNearlyEqual(Run->FarLand->K2_GetScalarParameterValue(TEXT("CoastCloud")),
                    Run->FieldSky->K2_GetScalarParameterValue(TEXT("CoastCloud")))&&
                (Index!=1||Run->Sun->Intensity>1.f)&&(Index!=3||Run->Sun->Intensity<.5f),
                FString::Printf(TEXT("solar alignment %s hour %.2f ray %s light %.3f"),Names[Index],
                    Run->SolarHour,*Run->Sun->GetForwardVector().ToCompactString(),Run->Sun->Intensity)))return;
            int32 Keys=0;
            for(const auto& Lamp:Run->YardLamps)
            {
                if(!Test(Lamp&&Lamp->IsVisible()==Run->YardLamps[0]->IsVisible()&&
                    Lamp->IsVisible()==(Lamp->Intensity>.001f),TEXT("all fitted exterior pools track the exit daylight state")))return;
                Keys+=Lamp->CastShadows?1:0;
            }
            if(!Basin)
            {
                for(const double X:{-1180.,-611.,0.,611.,1180.})
                {
                    const bool Portal=FMath::Abs(X)>1000.;
                    const FVector Underside(X,0.,Portal?505.:614.);
                    int Fits=0;
                    for(const auto& Part:Run->YardLamps)
                    {
                        if(!Part->GetComponentLocation().Equals(Underside,.1))continue;
                        Fits+=Part->CastShadows==Portal&&Part->GetForwardVector().Z<-.95&&
                            Part->AttenuationRadius>Underside.Z+90.&&
                            (Index!=3||Part->Intensity>20.f)?1:0;
                    }
                    if(!Test(Fits==1,FString::Printf(TEXT("one downward concourse fitting %.0f reaches the aisle"),X)))return;
                }
            }
            if(!Test(Run->YardLamps.Num()==(Basin?13:19)&&Keys==(Basin?2:5)&&
                (Index!=1||!Run->YardLamps[0]->IsVisible())&&(Index!=3||Run->YardLamps[0]->IsVisible()),
                TEXT("physical exit lighting follows the sky on each route")))return;
            TakeFrame(FString(TEXT("solar-"))+Names[Index]);
            if(Index==3&&!Basin){EndBench();return;}
            Advance();return;
        }
        const int View=Stage/7;
        const int Phase=Stage%7;
        const FVector Start(-4440,-60,160);
        const FVector Eye=View==0?Start:Basin?FVector(-130,-420,160):FVector(-2290,-330,160);
        const FRotator Angle=View==0?FRotator(-1,Basin?10.4:7.7,0):Basin?FRotator(1,-140,0):FRotator(11.5,22.9,0);
        const FString Prefix=FString::Printf(TEXT("wear-%s-%d-"),Basin?TEXT("basin"):TEXT("north"),View);
        if(Phase==0)
        {
            if(Elapsed<.35f)return;
            if(!Test(!Mesh->IsCollisionEnabled()&&!Mesh->CanEverAffectNavigation()&&
                Mesh->GetComponentTransform().Equals(FTransform::Identity,.01)&&
                Mesh->GetStaticMesh()->GetFName()==(Basin?TEXT("SM_WearBasin"):TEXT("SM_WearNorth")),
                TEXT("non-blocking field layer at the authored origin")))return;
            ViewDegrees=80;
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Eye-FVector(0,0,160-Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-1),
                false,nullptr,ETeleportType::TeleportPhysics);
            Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            SetControlRotation(Angle);Ch->ResetCamera();
            Mesh->SetVisibility(false);
            Advance();return;
        }
        if(Phase==1)
        {
            if(Elapsed<1.14f)return;
            KitOrigin=Ch->LastCam;
            if(!Test(Ch->GetCharacterMovement()->IsMovingOnGround()&&FVector::Dist(Eye,KitOrigin)<35.,
                FString::Printf(TEXT("real standing camera delta %.1f at %s"),FVector::Dist(Eye,KitOrigin),*KitOrigin.ToString())))return;
            TakeFrame(Prefix+TEXT("before"));
            Advance();return;
        }
        if(Phase==2)
        {
            if(Elapsed<.22f)return;
            Mesh->SetVisibility(true);
            Advance();return;
        }
        if(Phase==3)
        {
            if(Elapsed<.68f)return;
            if(!Test(Mesh->IsVisible()&&FVector::Dist(Ch->LastCam,KitOrigin)<4.,
                TEXT("restored geometry with no extra displacement")))return;
            TakeFrame(Prefix+TEXT("after"));
            Advance();return;
        }
        if(Elapsed<.35f)return;
        // Compare normal distance selection against the same untouched eye,
        // framing and lights with all the near meshes. Only this fixture forces LOD.
        if(Phase==4)TakeFrame(Prefix+TEXT("hold"));
        if(Phase==5)TakeFrame(Prefix+TEXT("detail"));
        if(Phase==4||Phase==5)
        {
            int Valid=0;
            for(int Id=0;Id<35;++Id)
            {
                auto* Crate=Run->Node(Id);
                if(!Crate||!Crate->Lid||!Crate->Frame)continue;
                if(Crate->Fixture==EFogFixture::Freight&&!Crate->Lid->GetRelativeLocation().Equals(FVector(32,0,58),.05))continue;
                if(Crate->Fixture!=EFogFixture::Freight&&(!Crate->CaseWall.IsValid()||
                    !Crate->CaseWall->HalfSize.Equals(Crate->ShellHalf(),.05)))continue;
                for(auto* Part:{Crate->Frame.Get(),Crate->Lid.Get()})
                {
                    const UStaticMesh* Shape=Part->GetStaticMesh();
                    if(!Shape||Shape->GetNumLODs()!=4)continue;
                    Part->SetForcedLodModel(Phase==4?1:0);
                    if(Part->GetForcedLodModel()==(Phase==4?1:0))++Valid;
                }
            }
            if(!Test(Valid==70&&FVector::Dist(Ch->LastCam,KitOrigin)<4.,
                FString::Printf(TEXT("fixed and moving field parts with four LODs %d/70 forced=%d"),Valid,int(Phase==4))))return;
            Advance();return;
        }
        if(Stage==13&&FParse::Param(FCommandLine::Get(),TEXT("RidgeGateView")))
        {
            ProbeOrigin=Ch->GetActorLocation();
            Advance(80);return;
        }
        Advance();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFallen"))){FallenBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeHands"))){HandsBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMotion"))){MotionBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeToss"))){TossBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeAmmo"))){AmmoBench();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgePilotAid"))){PilotAidBench();return;}
    auto& S=Run->R();auto& W=Run->Player();auto* Bag=Ch->Pack();
    const auto& P=Ch->Pose;
    auto* Move=Ch->GetCharacterMovement();
    auto* Mesh=Ch->GetMesh();
    auto PoseAt=[&](const TCHAR* Bone){return Mesh->GetSocketLocation(Bone)-Ch->FootPoint();};
    auto Physical=[&](FVector2D A){return FVector2D(H->Left,H->Top)+A*H->Scale;};
    auto Drag=[&](FVector2D A,FVector2D B)
    {
        const auto From=Physical(A),To=Physical(B);
        return ProbePointer(GetWorld(),From,EProbe::Down,From)&&ProbePointer(GetWorld(),To,EProbe::Move,From)&&
            ProbePointer(GetWorld(),To,EProbe::Up,From);
    };
    auto Point=[&](FKey Key,int Index=-1)
    {
        for(const auto& Button:H->Buttons)if(Button.Key==Key&&Button.Index==Index)return Button.P+Button.Size*.5;
        return FVector2D(-100,-100);
    };
    auto ClickSwap=[&]()
    {
        for(const auto& Button:H->Buttons)
            if(Button.Key==EKeys::BackSpace&&Button.Index==OtherPrimary&&!Button.bPin)
            {
                const auto Corner=Button.P+FVector2D(Button.Size.X-28,16);
                return Drag(Corner,Corner);
            }
        return false;
    };
    auto DistinctLeaders=[&]()
    {
        // Test the clickable pins after collision resolution, including both
        // long-gun mounts when the second is present.
        int Count=0;
        for(int I=0;I<WearSlots;++I)if(W.Worn.Rank[I]||I==Rig)
        {
            const auto At=Point(EKeys::F9,I);
            if(At.X<0||At.Y<0||At.ContainsNaN())return false;
            for(int J=0;J<I;++J)if((W.Worn.Rank[J]||J==Rig)&&(Point(EKeys::F9,J)-At).Size()<26.)return false;
            ++Count;
        }
        return Count>=7;
    };
    auto Cell=[&](int I){return H->BoardAt+FVector2D(I%5+.5,I/5+.5)*H->CellSide;};
    auto ShelfCell=[&](int I)
    {
        const int Width=H->SearchBoard.Width;
        return H->SearchAt+FVector2D(I%Width+.5,I/Width+.5)*H->SearchSide;
    };
    #include "FogRoomCheck.inl"
    auto InCache=[&](int K,int Sight=0)
    {
        for(const auto& T:H->SearchBoard.Tiles)if(T.Kind==K&&T.State.Sight==Sight)return ShelfCell(T.Cell);
        return FVector2D(-100,-100);
    };
    auto Pocket=[&](int I){return H->PocketSites.IsValidIndex(I)?
        H->PocketSites[I]+FVector2D(.5,.5)*H->QuickSide:FVector2D(-100,-100);};
    auto VaultPoint=[&](int I){return H->SafeAt+FVector2D(I%2+.5,I/2+.5)*H->SafeSide;};
    auto FirstInBag=[&](int K)
    {
        for(const auto& Tile:W.Layout)if(Tile.Kind==K)return Cell(Tile.Cell);
        return FVector2D(-100,-100);
    };
    auto Shot=[&](const TCHAR* Name){MessageEnd=0;TakeFrame(FString(TEXT("kit09-"))+Name);};
    auto PreviewInside=[&]()
    {
        if(!H->FitLens||!H->Stand||H->FitCode!=Ch->WornCode||H->LiveSpan<=0||H->LivePins.Num()!=Slots)return false;
        const auto Lens=H->FitLens->GetComponentQuat();
        for(const auto* Bone:{TEXT("Head"),TEXT("Pelvis"),TEXT("Foot_L"),TEXT("Foot_R"),TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Chest")})
        {
            const FVector InFrame=Lens.UnrotateVector(H->Stand->GetSocketLocation(Bone)-H->FitOrigin);
            if(FMath::Abs(InFrame.Y)>H->LiveSpan*.36f||FMath::Abs(InFrame.Z)>H->LiveSpan*(Page==EFogPage::Health?275.f/720.f:.5f))
            {
                UE_LOG(LogTemp,Warning,TEXT("KIT_EDGE %s %.2f %.2f %.2f"),Bone,InFrame.Y,InFrame.Z,H->LiveSpan);
                return false;
            }
        }
        const auto HelmetCentre=Lens.UnrotateVector(H->Stand->GetSocketLocation(TEXT("Head"))-H->FitOrigin);
        const auto HeadsUp=FVector2D((H->Width-1298)*.5+(Page==EFogPage::Inventory?309:438),(H->Height-706)*.5+(Page==EFogPage::Inventory?315:376));
        const double PanelSize=Page==EFogPage::Inventory?465.:720.;
        const auto Pixel=HeadsUp+FVector2D(HelmetCentre.Y,-HelmetCentre.Z)*(PanelSize/H->LiveSpan);
        const float Offset=(Pixel-H->LivePins[Helmet]).Size()*H->LiveSpan/PanelSize;
        if(Offset>=17.5f)UE_LOG(LogTemp,Warning,TEXT("KIT_PIN %.2f"),Offset);
        return Offset<17.5f;
    };
    auto Regional=[&]()
    {
        using B=FFogBodyState;
        if(Page!=EFogPage::Health||!H->FitLens||H->RegionPins.Num()!=B::Count||
           H->RegionJoints.Num()!=12||!PreviewInside())return false;
        const FVector2D View((H->Width-1298)*.5+438,(H->Height-706)*.5+376);
        const FQuat Lens=H->FitLens->GetComponentQuat();
        auto At=[&](const TCHAR* Joint)
        {
            const auto Q=Lens.UnrotateVector(H->Stand->GetSocketLocation(Joint)-H->FitOrigin);
            return View+FVector2D(Q.Y,-Q.Z)*(720./H->LiveSpan);
        };
        if((H->RegionPins[B::Head]-At(TEXT("Head"))).Size()*H->LiveSpan/720.>8||
           (H->RegionPins[B::Thorax]-At(TEXT("Chest"))).Size()*H->LiveSpan/720.>3.5||
           (H->RegionPins[B::Abdomen]-FMath::Lerp(At(TEXT("Pelvis")),At(TEXT("Chest")),.34)).Size()>.16)return false;
        for(int I=0;I<2;++I)
        {
            const auto A=At(I?TEXT("Arm_R"):TEXT("Arm_L")),F=At(I?TEXT("Forearm_R"):TEXT("Forearm_L"));
            const auto T=At(I?TEXT("Thigh_R"):TEXT("Thigh_L")),K=At(I?TEXT("Shin_R"):TEXT("Shin_L"));
            const auto Ankle=At(I?TEXT("Foot_R"):TEXT("Foot_L"));
            if((H->RegionPins[B::ArmL+I]-FMath::Lerp(A,F,.62)).Size()>.2||
               (H->RegionPins[B::ThighL+I]-FMath::Lerp(T,K,.54)).Size()>.2||
               (H->RegionPins[B::ShinL+I]-FMath::Lerp(K,Ankle,.50)).Size()>.2)return false;
        }
        TArray<FBox2D> Labels;
        int RegionsSeen=0;
        for(const auto& Button:H->Buttons)if(Button.Key==EKeys::F9)
        {
            const int Wear=Button.Index==B::Head?Helmet:Button.Index==B::Thorax?Vest:INDEX_NONE;
            const float FullHeight=Wear>=0&&W.Worn.Rank[Wear]>0?(Wear==Helmet?90.f:111.f):48.f;
            FBox2D Bounds2D(Button.P,Button.P+FVector2D(Button.Size.X,FullHeight));
            if(Button.Index<0||Button.Index>=B::Count||Bounds2D.Min.X<View.X-419||Bounds2D.Max.X>View.X+428||
                Bounds2D.Min.Y<View.Y-245||Bounds2D.Max.Y>View.Y+251)return false;
            for(const auto& Rect:Labels)if(Bounds2D.Intersect(Rect))return false;
            for(const auto Dot:H->RegionPins)if(Bounds2D.IsInside(Dot))
            {UE_LOG(LogTemp,Warning,TEXT("KIT_LABEL overlap %d (%s) box %s %s"),Button.Index,*Dot.ToString(),*Bounds2D.Min.ToString(),*Bounds2D.Max.ToString());return false;}
            Labels.Add(Bounds2D);
            RegionsSeen|=1<<Button.Index;
        }
        return RegionsSeen==(1<<B::Count)-1&&Labels.Num()==B::Count;
    };
    auto MatchesSkeleton=[&]()
    {
        if(!H->Stand)return false;
        for(const auto* Joint:{TEXT("Head"),TEXT("Chest"),TEXT("Pelvis"),TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Foot_L"),TEXT("Foot_R")})
        {
            const auto Actual=Mesh->GetSocketTransform(Joint,RTS_Component);
            const auto Preview=H->Stand->GetSocketTransform(Joint,RTS_Component);
            if(!Actual.GetLocation().Equals(Preview.GetLocation(),.08)||!Actual.GetRotation().Equals(Preview.GetRotation(),.001))
            {
                UE_LOG(LogTemp,Warning,TEXT("KIT_POSE %s delta %.3f angle %.3f actual %s copy %s"),Joint,
                    (Actual.GetLocation()-Preview.GetLocation()).Size(),Actual.GetRotation().AngularDistance(Preview.GetRotation()),
                    *Actual.GetLocation().ToString(),*Preview.GetLocation().ToString());
                return false;
            }
        }
        return true;
    };
    auto MatchesField=[&](){return PreviewInside()&&MatchesSkeleton();};
    auto MountedBands=[&]()
    {
        if(Ch->CarryBands.Num()!=8||H->StandBands.Num()!=8)return false;
        for(int I=0;I<Ch->CarryBands.Num();++I)
        {
            auto* A=Ch->CarryBands[I].Get();
            auto* B=H->StandBands[I].Get();
            if(!A||!B||A->GetAttachParent()!=Ch->Slung||B->GetAttachParent()!=H->StandSlung||
               !A->GetStaticMesh()||A->GetStaticMesh()!=B->GetStaticMesh()||
               !A->GetRelativeTransform().Equals(B->GetRelativeTransform(),.01)||
               A->IsCollisionEnabled()||B->IsCollisionEnabled()||!A->IsVisible()||!B->IsVisible())return false;
        }
        return true;
    };
    auto RememberPose=[&]()
    {
        KitReference.Reset();
        for(int I=0;I<H->Stand->GetNumBones();++I)KitReference.Add(H->Stand->GetBoneTransform(I));
        KitHand=H->StandItem->GetComponentTransform();
    };
    auto RetainsSnapshot=[&]()
    {
        if(!PreviewInside()||!H->StandItem||KitReference.IsEmpty()||
           KitReference.Num()!=H->Stand->GetNumBones()||
           !KitHand.Equals(H->StandItem->GetComponentTransform(),.01))return false;
        for(int I=0;I<KitReference.Num();++I)
        {
            if(!KitReference[I].Equals(H->Stand->GetBoneTransform(I),.01))return false;
        }
        return true;
    };
    // The viewport delivers the queued input on the following controller tick.
    // Inventory must neither freeze the simulation nor introduce a second tick.
    if(Stage==11&&!bObserved&&Page==EFogPage::Inventory&&!UGameplayStatics::IsGamePaused(this))
    {
        if(!Test(S.Elapsed-V->CheckClock<=FApp::GetFixedDeltaTime()+.001,TEXT("Tab is dispatched by next tick")))return;
        V->CheckClock=S.Elapsed;bObserved=true;
    }
    if(((Stage==11&&bObserved)||Stage==12||Stage==13)&&
        (UGameplayStatics::IsGamePaused(this)||Page!=EFogPage::Inventory||bCaptured))
    {Test(false,TEXT("live inventory must keep input isolated and simulation running"));return;}
    // Sample every tick during the transitions, not just the end poses.
    if(Stage==2||Stage==3)
    {
        const auto Gap=(PoseAt(TEXT("Foot_L"))-PoseAt(TEXT("Foot_R")))|Ch->GetActorForwardVector();
        KitMin=FMath::Min(KitMin,float(Gap));KitPeak=FMath::Max(KitPeak,float(Gap));
    }
    if(Stage==10)
    {
        KitPeak=FMath::Max(KitPeak,float(PoseAt(TEXT("Pelvis")).Z));
        KitMin=FMath::Min(KitMin,float(PoseAt(TEXT("Pelvis")).X));
    }
    if(Stage==52)
    {
        const float Lids=Mesh->GetMorphTarget(TEXT("Blink"));
        KitPeak=FMath::Max(KitPeak,Lids);
        if(KitPeak>.8f)KitMin=FMath::Min(KitMin,Lids);
    }
    if(Stage==850||Stage==851)
    {
        // Check during the blend, before the ordinary UI settling delay.
        const bool HasPrimary=Stage==851;
        bool SameHands=H->Stand!=nullptr;
        for(const TCHAR* Key:{TEXT("Grip_L"),TEXT("Cup_R"),TEXT("Wield_L"),TEXT("IndexOut_L")})
            SameHands=SameHands&&FMath::IsNearlyEqual(Mesh->GetMorphTarget(Key),H->Stand->GetMorphTarget(Key),.001f);
        // Super::PlayerTick applies the viewport drop before this check,
        // before the character and HUD have ticked. Verify the accepted
        // input against live gear and the last complete pose against its
        // own capture. From the very next draw both must use the new slot.
        const bool BeforeDraw=!bObserved&&H->StandCode!=Ch->WornCode;
        bObserved=true;
        const bool CapturedPrimary=BeforeDraw?!HasPrimary:HasPrimary;
        const bool SameGun=W.bEquipped==HasPrimary&&Ch->LinkProp&&Ch->LinkProp->IsVisible()==HasPrimary&&
            (CapturedPrimary?H->StandItem&&(BeforeDraw||H->StandItem->GetStaticMesh()==Ch->LinkProp->GetStaticMesh()):
                !H->StandItem&&!H->StandMagazine);
        const bool SameBody=H->StandFrame==Ch->PoseFrame&&(BeforeDraw?
            H->FitCode==H->StandCode&&MatchesSkeleton():MatchesField());
        if(!SameHands||!SameGun||!SameBody||Page!=EFogPage::Inventory||P.Prone<.99f)
        {
            UE_LOG(LogTemp,Warning,TEXT("KIT_TRANSITION stage=%d time=%.4f carry=%.3f body=%d hands=%d gun=%d actual=%d prop=%d copy=%d code=%d/%d/%d frame=%llu/%llu"),
                Stage,Elapsed,P.Carry,SameBody,SameHands,SameGun,W.bEquipped,int(Ch->LinkProp&&Ch->LinkProp->IsVisible()),
                int(H->StandItem!=nullptr),Ch->WornCode,H->StandCode,H->FitCode,Ch->PoseFrame,H->StandFrame);
            Require(false,TEXT("field arms, finger shapes and held gear agree throughout a prone slot change"));
        }
        else if(P.Carry>.05f&&P.Carry<.95f)
        {
            if(++SamplePatches==2)Shot(HasPrimary?TEXT("drawing"):TEXT("lowering"));
        }
        if(Elapsed<.48f)return;
        if(!Test(SamplePatches>=3&&FMath::IsNearlyEqual(P.Carry,HasPrimary?1.f:0.f,.001f),
            FString::Printf(TEXT("prone primary blend %d matched %d intermediate frames"),int(HasPrimary),SamplePatches)))return;
        if(!HasPrimary)
        {
            if(!Test(W.Layout.Contains(FFogTile(Kind(Primary,2),15))&&Drag(Cell(15),Point(EKeys::BackSpace,Primary)),
                TEXT("equip the same rifle from its backpack cell")))return;
            SamplePatches=0;Advance();return;
        }
        Require(Fails==0&&W.Worn.Rank[Primary]==2&&H->Board.At(15)<0&&Ch->Stance==ERidgeStance::Prone,
            TEXT("completed live primary slot changes"));
        EndBench();return;
    }
    if(Stage==40&&Page==EFogPage::Inventory&&(!MatchesField()||UGameplayStatics::IsGamePaused(this)))
    {
        Test(false,TEXT("preview diverged from actual movement under inventory"));
        return;
    }
    if(Stage==54)
    {
        KitPeak=FMath::Max(KitPeak,Ch->ActionDistance);
        if(Move->IsFalling())bObserved=true;
    }
    if(Stage==56)
    {
        const bool Vault=Ch->Transit.Kind==ERidgeAction::Vault;
        if(Ch->ActionDistance>1.f&&(!Vault||Ch->LastCam.Z>Ch->FieldEye().Z+4.||
            Ch->FieldEye().Z<=Ch->Transit.Lip.Z+18.))
        {
            Test(false,TEXT("vault lens active beyond legal action"));
            return;
        }
        if(Vault)
        {
            KitPeak=FMath::Max(KitPeak,Ch->ActionDistance);
            if(!bObserved&&Ch->ActionDistance>159.f&&!P.bFirst)
            {
                const auto R=Ch->LastHeading.UnrotateVector(Mesh->GetSocketLocation(TEXT("Chest"))-Ch->LastCam);
                if(!Test(R.X>0&&FMath::Abs(R.Y)>R.X*.24,TEXT("vault framing clears the central view")))return;
                bObserved=true;Shot(TEXT("vault"));
            }
            if(Ch->TransitAlpha()>.84f)KitMin=FMath::Max(KitMin,Ch->ActionDistance);
        }
    }
    if(Stage==58&&W.Charge==25&&Ch->FlameFrame&&GFrameCounter>=Ch->FlameFrame&&GFrameCounter-Ch->FlameFrame<5)
    {
        static const TCHAR* Frames[]={TEXT("firing"),TEXT("firing-one"),TEXT("firing-two"),TEXT("eject-three"),TEXT("eject-four")};
        Shot(Frames[GFrameCounter-Ch->FlameFrame]);
    }
    if(Elapsed<(Stage==39?.06f:.23f))return;
    const FVector HoldingOffset(0,0,20000);
    switch(Stage)
    {
    case 0:
        if(Elapsed<.72f)return;
        // Keep one runner out of the firefight until the visibility probe.
        // The other runners and the round clock continue normally.
        {
            if(!Test(S.bPractice&&S.Runners.Num()>1,TEXT("practice rivals present")))return;
            auto& Reserved=S.Runners.Last();
            auto* Peer=Reserved.Body.Get();
            if(!Test(Reserved.Pilot.IsValid()&&Peer&&Reserved.IsActive(),
                TEXT("isolate a live runner for the corner test")))return;
            Reserved.Pilot->StopRace();
            Reserved.Pilot->SetActorTickEnabled(false);
            Reserved.NextPlan=1.e5f;
            Peer->GetCharacterMovement()->DisableMovement();
            Peer->AddActorWorldOffset(HoldingOffset,false,nullptr,ETeleportType::TeleportPhysics);
        }
        if(!Test(!OverviewVisible()&&bCompass&&!DebugField(),TEXT("ordinary HUD starts with compass, no debug or region card")))return;
        if(!Test(H->OnscreenCount==30&&H->OnscreenTicks==30&&
            H->Samples.IsValidIndex(H->OnscreenModel)&&H->Samples[H->OnscreenModel]&&H->Samples[H->OnscreenModel]->GetStaticMesh()==Ch->LinkProp->GetStaticMesh()&&
            W.Condition.Beat>=70.f&&W.Condition.Beat<80.f&&W.Condition.Recorded>38&&W.Condition.Hold>99,
            TEXT("equipped identity, entry count, segment scale and healthy independent readouts")))return;
        if(!Test(ViewDegrees==80&&FMath::IsNearlyEqual(PlayerCameraManager->GetFOVAngle(),80.f,.05f),TEXT("untouched field camera uses 80 horizontal degrees")))return;
        if(!Test(FFogInjuryView::Local(Run).Edge(false)==0.f&&
            FMath::IsNearlyEqual(float(PlayerCameraManager->GetCameraCacheView().PostProcessSettings.ColorSaturation.W),.64f,.005f),
            TEXT("healthy field view retains the normal colour grade")))return;
        Shot(TEXT("quiet"));Advance(490);break;
    case 490:Tap(EKeys::O);Advance();break;
    case 491:
        if(!Test(!OverviewVisible(),TEXT("single O never opens region card")))return;
        Tap(EKeys::O);Advance();break;
    case 492:
        if(!Test(OverviewVisible()&&Page==EFogPage::Field&&!UGameplayStatics::IsGamePaused(this),
            TEXT("double O reveals exits and district without changing mode or pausing")))return;
        Shot(TEXT("district"));Advance();break;
    case 493:Tap(EKeys::P);Advance();break;
    case 494:
        if(!Test(Page==EFogPage::Pause&&!OverviewVisible(),TEXT("pause hides the temporary area card")))return;
        Tap(EKeys::O);Advance();break;
    case 495:
        if(!Test(!bCompass,TEXT("pause menu controls the compass")))return;
        bCompass=true;CompassSetting(false);
        if(!Test(!bCompass,TEXT("local display file reads compass selection back")))return;
        Shot(TEXT("settings"));Advance();break;
    case 496:
        SetViewDegrees(45);
        Hotkey(EKeys::Hyphen);
        if(!Test(ViewDegrees==70,TEXT("minimum field applies to input and out of range settings")))return;
        Hotkey(EKeys::Equals);
        if(!Test(ViewDegrees==75,TEXT("adjustment in pause")))return;
        SetViewDegrees(135);Hotkey(EKeys::Equals);
        if(!Test(ViewDegrees==110,TEXT("maximum angle clamped")))return;
        ViewDegrees=80;bCompass=true;CompassSetting(false);
        if(!Test(ViewDegrees==110&&!bCompass,TEXT("horizontal field and compass both survive ini readback")))return;
        Tap(EKeys::Enter);Advance(630);break;
    case 630:
        if(!Test(Page==EFogPage::Field&&FMath::IsNearlyEqual(PlayerCameraManager->GetFOVAngle(),110.f,.05f),TEXT("110 reaches equipped player's active lens")))return;
        Shot(TEXT("wide"));Tap(EKeys::P);Advance();break;
    case 631:
        SetViewDegrees(70);Tap(EKeys::Enter);Advance();break;
    case 632:
        if(!Test(Page==EFogPage::Field&&FMath::IsNearlyEqual(PlayerCameraManager->GetFOVAngle(),70.f,.05f),TEXT("70 reaches equipped player's active lens")))return;
        Shot(TEXT("narrow"));Tap(EKeys::P);Advance();break;
    case 633:
        SetViewDegrees(80);Tap(EKeys::Enter);Advance(497);break;
    case 497:
        if(!Test(Page==EFogPage::Field&&!bCompass&&!OverviewVisible(),TEXT("no overlay leak after resuming")))return;
        Shot(TEXT("bare"));Advance();break;
    case 498:Tap(EKeys::U);Advance();break;
    case 499:
        if(!Test(Page==EFogPage::FieldOrders&&!UGameplayStatics::IsGamePaused(this),
            TEXT("U opens task journal on its own tab")))return;
        Shot(TEXT("orders"));Advance();break;
    case 500:Tap(EKeys::B);Advance();break;
    case 501:
        if(!Test(Page==EFogPage::Health&&Regional(),TEXT("health from task tab projects nine separate selectable labels in standing frame")))return;
        Shot(TEXT("regions"));Advance(810);break;
    case 810:
    {
        const auto At=H->RegionPins[FFogBodyState::Head];
        if(!Test(Drag(At,At),TEXT("click on the model head without using a card")))return;
        Advance();break;
    }
    case 811:
    {
        if(!Test(CareSite==FFogBodyState::Head&&!bFitDrag&&Regional(),TEXT("head hotspot selects head and keeps helmet attached")))return;
        const auto At=H->RegionPins[FFogBodyState::ArmR];
        if(!Test(Drag(At,At+FVector2D(236,0)),TEXT("dragging from an arm orbits without picking it")))return;
        Advance();break;
    }
    case 812:
        if(!Test(CareSite==FFogBodyState::Head&&Regional()&&FMath::Abs(FitYaw-147.5f)<1.4f,
           TEXT("rear frame retains original choice and matching regional pins")))return;
        Shot(TEXT("regions-rear"));Tap(EKeys::Home);Advance();break;
    case 813:
    {
        const auto At=H->RegionPins[FFogBodyState::ArmR];
        if(!Test(Regional()&&Drag(At,At),TEXT("single press on the right arm after orbit and reset")))return;
        Advance();break;
    }
    case 814:
        if(!Test(CareSite==FFogBodyState::ArmR&&Regional(),TEXT("direct arm selection resolves character side")))return;
        Advance(830);break;
    case 830:
    {
        const auto Pick=Point(EKeys::F8,Helmet);
        if(!Test(Pick.X>0&&Drag(Pick,Pick),TEXT("click the helmet model at the head callout")))return;
        Advance();break;
    }
    case 831:
        if(!Test(Page==EFogPage::Service&&ServicePage==1&&ServiceReturn==EFogPage::Health,
            TEXT("head protection opens at that section and only that section")))return;
        Tap(EKeys::Escape);Advance();break;
    case 832:
    {
        if(!Test(Page==EFogPage::Health&&Regional()&&CareSite==FFogBodyState::Head,
            TEXT("return from inspecting head protection to the same body part")))return;
        const auto Pick=Point(EKeys::F8,Vest);
        if(!Test(Pick.X>0&&Drag(Pick,Pick),TEXT("click the vest miniature on the torso callout")))return;
        Advance();break;
    }
    case 833:
        if(!Test(Page==EFogPage::Service&&ServicePage==0&&ServiceReturn==EFogPage::Health,
            TEXT("vest links to its two layers without disturbing any supplies")))return;
        Tap(EKeys::Escape);Advance();break;
    case 834:
        if(!Test(Page==EFogPage::Health&&Regional()&&CareSite==FFogBodyState::Thorax,
            TEXT("from plate inspection back to chest without moving the pose")))return;
        FitYaw=-180;Advance(835);break;
    case 835:
    case 836:
        if(!Regional())
        {
            UE_LOG(LogTemp,Warning,TEXT("KIT_LABEL rotation %.1f stage %d"),FitYaw,Stage);
            Shot(TEXT("overlap"));
            Test(false,TEXT("regional markers overlap during continuous turn"));return;
        }
        if(FitYaw<165){FitYaw+=15;Elapsed=0;break;}
        if(!Test(Regional(),Stage==835?TEXT("24 standing views keep all labels separate from projected targets"):
             TEXT("24 prone views keep all labels separate from projected targets")))return;
        FitYaw=Stage==835?0:70.625f;
        Tap(EKeys::Tab);Advance(Stage==835?502:14);break;
    case 502:
        if(!Test(Page==EFogPage::Inventory,TEXT("health reaches backpack")))return;
        Tap(EKeys::O);Advance();break;
    case 503:
        if(!Test(Page==EFogPage::Inventory&&!bCompass&&OverviewFirst<0,TEXT("pack O is solely a sort action")))return;
        Tap(EKeys::U);Advance();break;
    case 504:
        if(!Test(Page==EFogPage::FieldOrders,TEXT("backpack reaches the task tab")))return;
        Tap(EKeys::U);Advance();break;
    case 505:
        if(!Test(Page==EFogPage::Field&&!UGameplayStatics::IsGamePaused(this),TEXT("second U resumes field play")))return;
        CompassSetting(true);Advance();break;
    case 506:
    {
        if(!Test(bCompass,TEXT("independent compass setting restored")))return;
        if(!Test(Ch->View==ERidgeCamera::Eye&&P.bFirst&&Ch->bActionView&&Ch->ActionDistance<.01f&&
            W.Worn.Wardrobe()==255&&W.bMagazine&&Bag->Pieces(ERidgeItem::Patch)==1,TEXT("eye view and complete skinned outfit at entry")))return;
        // An isolated raised pad avoids interruptions from the rival simulation.
        KitOrigin=FVector(0,0,1900);
        TestBlock(Run,KitOrigin-FVector(0,0,21),FVector(3200,2100,42));
        Move->StopMovementImmediately();
        Ch->SetActorLocation(KitOrigin+FVector(-960,0,95),false,nullptr,ETeleportType::TeleportPhysics);
        const float Heading=Run->Sun.IsValid()?Run->Sun->GetComponentRotation().Yaw:136.f;
        SetControlRotation(FRotator(-34,Heading-16,0));Ch->SetActorRotation(FRotator(0,Heading-16,0));
        Move->SetMovementMode(MOVE_Walking);
        Advance(841);break;
    }
    case 841:
    case 842:
    case 843:
    case 844:
    {
        if(Elapsed<(Stage==844?1.2f:.72f))return;
        const auto* Shade=Ch->ShadowBody.Get();
        if(!Test(Shade&&Shade->bHiddenInGame&&Shade->bCastHiddenShadow&&Shade->CastShadow&&!Mesh->CastShadow&&
            Shade->GetSkeletalMeshAsset()==Mesh->GetSkeletalMeshAsset()&&
            Shade->GetSocketTransform(TEXT("Head")).GetScale3D().X>.97&&
            Mesh->GetSocketTransform(TEXT("Head")).GetScale3D().X<.002&&
            FVector::Dist(Shade->GetSocketLocation(TEXT("Chest")),Mesh->GetSocketLocation(TEXT("Chest")))<1.,
            TEXT("single shadow tracks the actual pose with a full-size head and a clear local camera")))return;
        if(!Test(Ch->ShadowHeadgear.Num()==3&&((Stage==842)?!Ch->ShadowHeadgear[0]&&!Ch->ShadowHeadgear[1]&&!Ch->ShadowHeadgear[2]:
            Ch->ShadowHeadgear[0]&&Ch->ShadowHeadgear[0]->GetSkeletalMeshAsset()==Ch->Wearables[Helmet]->GetSkeletalMeshAsset()&&
            Ch->ShadowHeadgear[0]->LeaderPoseComponent.Get()==Shade&&!Ch->Wearables[Helmet]->CastShadow),
            TEXT("headgear shadow follows actual layers and disappears when removed")))return;
        Shot(Stage==841?TEXT("shadow"):Stage==842?TEXT("shadow-head"):Stage==843?TEXT("shadow-low"):TEXT("shadow-prone"));
        if(Stage==841)
        {
            auto Plain=W.Worn;
            for(int N=Helmet;N<=Mask;++N)Plain.Rank[N]=0;
            Ch->DressOutfit(Plain,false,W.OtherMagazine);
        }
        else if(Stage==842){Ch->DressOutfit(W.Worn,false,W.OtherMagazine);Tap(EKeys::LeftShift);}
        else if(Stage==843)Tap(EKeys::Z);
        else Tap(EKeys::Z);
        Advance();break;
    }
    case 845:
        if(Elapsed<1.2f)return;
        if(Ch->Stance==ERidgeStance::Low){Tap(EKeys::LeftShift);Elapsed=0;return;}
        if(!Test(Ch->Stance==ERidgeStance::Standing&&Bag->Occupied()==3&&
            Bag->Pieces(ERidgeItem::Scanner)==1&&FMath::IsNearlyEqual(Bag->Kg(),.73f,.0001f)&&Bag->Pieces(ERidgeItem::Patch)==1&&Bag->Pieces(ERidgeItem::Canteen)==1,
            TEXT("worn primary uses zero backpack cells and no duplicate weight")))return;
        SetControlRotation(FRotator::ZeroRotator);Ch->SetActorRotation(FRotator::ZeroRotator);
        Advance(1);break;
    case 1:
        if(!Test(Move->IsMovingOnGround()&&FMath::Abs(Ch->FootPoint().Z-KitOrigin.Z)<6,TEXT("standing on collision pad")))return;
        Inject(EKeys::LeftControl,true);Inject(EKeys::W,true);KitMin=KitPeak=0;Advance();break;
    case 2:
        if(Elapsed<1.76f)return;
        if(!Test(P.Stride>.45f&&!Ch->Sprinting()&&KitMin< -11&&KitPeak>11&&P.bFirst,
            FString::Printf(TEXT("both boots alternate while walking %.1f %.1f speed %.1f"),KitMin,KitPeak,Ch->GetVelocity().Size2D())))return;
        Inject(EKeys::LeftControl,false);Tap(EKeys::CapsLock);KitMin=KitPeak=0;Advance();break;
    case 3:
        if(Elapsed<1.27f)return;
        if(!Test(Ch->Sprinting()&&P.Run>.88f&&KitMin< -28&&KitPeak>28&&P.LinkRotation.Pitch< -10&&Ch->ActionDistance<.01f,
            FString::Printf(TEXT("held run stays first person, lower carry, both boots %.1f %.1f run %.2f"),KitMin,KitPeak,P.Run)))return;
        if(!Test(W.Condition.Beat>88.f&&W.Condition.Hold>99.f&&Ch->Vitals->Status.Stamina<96.f&&
            W.Condition.Recorded==FFogBodyState::Points,TEXT("sprint drives trace and movement reserve without draining idle arms")))return;
        Shot(TEXT("run"));Inject(EKeys::RightMouseButton,true);Advance();break;
    case 4:
        if(!Test(Ch->bClose&&!bSprintLock&&P.Focus>.04f&&!Ch->Sprinting(),TEXT("focus interrupts sprint")))return;
        Inject(EKeys::W,false);Inject(EKeys::RightMouseButton,false);Advance();break;
    case 5:
        if(Elapsed<.52f)return;
        Tap(EKeys::LeftShift);Advance();break;
    case 6:
        if(Elapsed<.49f)return;
        if(!Test(Ch->Stance==ERidgeStance::Low&&P.Crouch>.98f,TEXT("settled low ready for focus")))return;
        Inject(EKeys::RightMouseButton,true);Advance();break;
    case 7:
    {
        if(Elapsed<.45f)return;
        const auto Eye=Ch->FieldEye(),Tip=Ch->SignalPoint(),Anchor=Ch->FieldFocus();
        if(!Test(Ch->bClose&&P.Focus>.99f&&P.Single<.01f&&Ch->ActionDistance<.01f&&
            Ch->LinkProp->IsVisible()&&((Tip-Eye)|Ch->AimHeading().Vector())>20&&
            FMath::IsNearlyEqual(FVector::Dist(Anchor,Eye),3200.,.1),
            FString::Printf(TEXT("low focus uses fixed virtual plane, visible mesh %.2f %.2f %.2f"),Tip.X-Eye.X,Tip.Y-Eye.Y,Tip.Z-Eye.Z)))return;
        Shot(TEXT("low"));Run->Pulse(0);
        if(!Test(!S.Pulses.IsEmpty()&&S.Pulses.Last().Source==0&&S.Pulses.Last().At.Equals(Tip,.01)&&
            !S.Pulses.Last().At.Equals(Eye,10.)&&((Anchor-Tip).GetSafeNormal()|S.Pulses.Last().Travel.GetSafeNormal())>.99997,
            TEXT("fixed plane and animated prop origin agree in a low stance")))return;
        Tap(EKeys::H);Inject(EKeys::MiddleMouseButton,true);Advance();break;
    }
    case 8:
        if(Elapsed<.59f)return;
        if(!Test(Ch->bSingleAim&&Ch->bClose&&P.Single>.98f&&P.HandSide<0&&
            FVector::Dist(Mesh->GetSocketLocation(TEXT("Hand_R")),Ch->LinkProp->GetComponentLocation())>28&&
            FVector::Dist(Mesh->GetSocketLocation(TEXT("Hand_L")),Ch->LinkProp->GetComponentLocation())<9,
            TEXT("right then middle releases the off hand after H")))return;
        if(!Test(H->OnscreenCount==29&&W.Condition.Hold<97.f&&W.Charge==29,TEXT("single use decrements the HUD and steady hold spends a separate reserve")))return;
        Shot(TEXT("single"));Inject(EKeys::RightMouseButton,false);Advance();break;
    case 9:
        if(!Test(!Ch->bSingleAim&&Ch->bFreeLook&&!Ch->bClose,TEXT("releasing right restores free look")))return;
        Inject(EKeys::RightMouseButton,true);Advance(90);break;
    case 90:
        if(Elapsed<.42f)return;
        if(!Test(Ch->bSingleAim&&P.Single>.98f&&Ch->bClose&&!Ch->bFreeLook,TEXT("middle then right also enters one-handed pose")))return;
        Inject(EKeys::MiddleMouseButton,false);Inject(EKeys::RightMouseButton,false);Tap(EKeys::Z);
        KitPeak=0;KitMin=0;Advance(10);break;
    case 10:
        if(Elapsed<1.05f)return;
        if(!Test(P.Prone>.99f&&KitPeak<67&&KitMin> -45&&PoseAt(TEXT("Pelvis")).Z<30,
            FString::Printf(TEXT("low to prone pelvis follows the floor with no rise or seated detour %.2f %.2f"),KitPeak,KitMin)))return;
        V->CheckClock=S.Elapsed;V->Sample=Ch->GetActorLocation();
        Tap(EKeys::Tab);Advance();break;
    case 11:
        if(!Test(bObserved&&Page==EFogPage::Inventory&&!UGameplayStatics::IsGamePaused(this)&&PreviewInside()&&H->StandItem&&
            H->StandLayers.Num()==Slots+2&&!H->StandLayers[Slots]&&!H->StandLayers[Slots+1]&&
            H->StandLayers[Helmet]&&H->StandLayers[Mask]&&
            H->StandLayers[Helmet]->bUseAttachParentBound&&H->StandLayers[Mask]->bUseAttachParentBound&&
            H->Stand->GetSocketTransform(TEXT("Head")).GetScale3D().GetMin()>.5,
            TEXT("complete kit, all pins project inside and head visible only in preview")))return;
        if(!Test(P.Prone>.99f&&MatchesField()&&FMath::Abs(H->Stand->GetSocketLocation(TEXT("Head")).Z-
            H->Stand->GetSocketLocation(TEXT("Foot_L")).Z)<65.f,TEXT("prone preview matches field head, torso, hands and both feet")))return;
        if(!Test(Mesh->GetMorphTarget(TEXT("Grip_L"))>.97f&&Mesh->GetMorphTarget(TEXT("Cup_R"))>.96f&&
            H->Stand->GetMorphTarget(TEXT("Grip_L"))>.97f&&H->Stand->GetMorphTarget(TEXT("Cup_R"))>.96f,
            TEXT("left-handed field and prone preview use both glove shapes")))return;
        if(!Test(Mesh->GetMorphTarget(TEXT("Wield_L"))>.97f&&H->Stand->GetMorphTarget(TEXT("Wield_L"))>.97f&&
            Mesh->GetMorphTarget(TEXT("IndexOut_L"))>.97f&&H->Stand->GetMorphTarget(TEXT("IndexOut_L"))>.97f&&
            H->Stand->GetMorphTarget(TEXT("Wield_R"))<.01f,TEXT("prone kit copies the left thumb and relaxed index, keeping the support free")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSlotView")))
        {
            if(!Test(Drag(Point(EKeys::BackSpace,Primary),Cell(15)),TEXT("stow the only primary while prone")))return;
            SamplePatches=0;Advance(850);break;
        }
        RememberPose();
        Shot(TEXT("prone"));Advance();break;
    case 12:
    {
        const auto A=Point(EKeys::F12);
        if(Test(Drag(A,A+FVector2D(113,0)),TEXT("viewport drag orbits the prone preview")))Advance();
        break;
    }
    case 13:
        UE_LOG(LogTemp,Display,TEXT("KIT_TURN inside=%d dt=%.5f d=%.5f layers=%d %d"),int(PreviewInside()),S.Elapsed-V->CheckClock,
            (Ch->GetActorLocation()-V->Sample).Size(),int(!!H->StandLayers[Helmet]),int(!!H->StandLayers[Mask]));
        if(!Test(FMath::Abs(FitYaw-70.625f)<1.4f&&MatchesField()&&P.Prone>.99f&&
            S.Elapsed>V->CheckClock+.4f&&Ch->GetActorLocation().Equals(V->Sample,.01),
            FString::Printf(TEXT("rotating keeps live joints aligned while prone span %.1f yaw %.1f"),H->LiveSpan,FitYaw)))return;
        Shot(TEXT("profile"));Tap(EKeys::B);Advance(821);break;
    case 821:
    {
        if(!Test(Regional()&&MatchesField()&&P.Prone>.99f,TEXT("prone health view follows real pose and all joints after orbit")))return;
        const auto At=H->RegionPins[FFogBodyState::ShinL];
        if(!Test(Drag(At,At),TEXT("select prone left shin on body")))return;
        Shot(TEXT("regions-low"));Advance();break;
    }
    case 822:
        if(!Test(CareSite==FFogBodyState::ShinL&&Regional(),TEXT("left shin and right shin remain distinct while prone")))return;
        Tap(EKeys::Home);Advance();break;
    case 823:
    {
        if(!Regional())Shot(TEXT("overlap"));
        if(!Test(Regional()&&MatchesField()&&P.Prone>.99f,TEXT("wide prone subject remains inside the plate with nine labels")))return;
        const auto At=H->RegionPins[FFogBodyState::Head];
        if(!Test(Drag(At,At+FVector2D(113,0)),TEXT("dragging the helmet rotates a prone subject")))return;
        Shot(TEXT("regions-prone"));Advance();break;
    }
    case 824:
        if(!Test(Regional()&&CareSite==FFogBodyState::ShinL&&MatchesField()&&FMath::Abs(FitYaw-70.625f)<1.4f&&
           S.Elapsed>V->CheckClock+1.f,TEXT("orbit retains shin selection while clock and pose update")))return;
        FitYaw=-180;Advance(836);break;
    case 14:
        if(Test(Drag(Point(EKeys::BackSpace,Helmet),Cell(18)),TEXT("drag worn helmet to bag cell 18")))Advance();
        break;
    case 15:
        if(!Test(!W.Worn.Rank[Helmet]&&!H->StandLayers[Helmet]&&W.Layout.Contains(FFogTile(Kind(Helmet,2),18))&&
            H->Board.At(24)==H->Board.At(18)&&PreviewInside(),TEXT("helmet occupies four exact cells and leaves live head")))return;
        if(Test(Drag(Cell(24),Point(EKeys::BackSpace,Helmet)),TEXT("drag lower right cell onto head slot")))Advance();
        break;
    case 16:
        if(!Test(W.Worn.Rank[Helmet]==2&&H->StandLayers[Helmet]&&H->Board.At(18)<0&&PreviewInside(),
            TEXT("wearing removes the tile and restores the actual follower layer")))return;
        if(Test(Drag(Point(EKeys::BackSpace,Mask),H->DiscardAt+FVector2D(82,23)),TEXT("drag facewear into discard zone")))Advance();
        break;
    case 17:
    {
        const int Id=Run->Near(W);
        const int K=Kind(Mask,2);
        if(!Test(!W.Worn.Rank[Mask]&&Id>=Fog::FirstDrop&&S.Cache(Id)&&S.Cache(Id)->StockCount(K)==1&&
            !W.Spares.Contains(K)&&Run->CollectExtra(Id,K,true)&&W.Worn.Rank[Mask]==2&&!Run->CollectExtra(Id,K,true),
            TEXT("worn discard makes one recoverable copy and no second copy")))return;
        Advance();break;
    }
    case 18:
    {
        const auto I=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==FogStore::Water;});
        if(!Test(I>=0,TEXT("water supply has a real tile")))return;
        if(Test(Drag(Cell(W.Layout[I].Cell),H->DiscardAt+FVector2D(62,18)),TEXT("discard water through the viewport")))Advance();
        break;
    }
    case 19:
    {
        const int Id=Run->Near(W);
        if(!Test(Bag->Pieces(ERidgeItem::Canteen)==0&&Id>=Fog::FirstDrop&&S.Cache(Id)&&
            S.Cache(Id)->StockCount(Water)==1&&Run->CollectExtra(Id,Water,false)&&Bag->Pieces(ERidgeItem::Canteen)==1,
            TEXT("supply pickup restores a usable item, not a spare equipment entry")))return;
        Advance();break;
    }
    case 20:
        W.Cargo.Add(1);W.Cargo.Add(1);W.Cargo.Add(2);W.Spares.Add(Kind(Headset,1));Run->ApplyCargo(W);
        Advance(200);break;
    // Isolated cargo for the actual drag route. Use duplicate stamps, since
    // kind-only clicks could otherwise return the wrong tile without detection.
    case 200:
        if(!Test(H->SafeBoard.Width==2&&H->SafeBoard.Capacity==4&&
                 H->SafeSide>0&&W.Cargo.Num()==3&&H->SafeBoard.Used()==0&&H->Board.Capacity==25,
                 TEXT("three container grids have independent dimensions")))return;
        if(Test(Drag(FirstInBag(1),VaultPoint(3)),TEXT("choose the last vault cell by pointer")))Advance();
        break;
    case 201:
        if(!Test(W.Vault.Num()==1&&W.Vault[0]==FFogTile(1,3)&&H->SafeBoard.At(3)==0&&
            W.ProtectedCount(1)==1&&W.Count(1)==2,TEXT("one stamp at requested bottom right, one in bag")))return;
        if(Test(Drag(FirstInBag(1),VaultPoint(2)),TEXT("drop the matching stamp in bottom left")))Advance();
        break;
    case 202:
        if(!Test(W.Vault.Num()==2&&W.Vault[1]==FFogTile(1,2)&&W.ProtectedCount(1)==2&&
            H->SafeBoard.At(2)==1,TEXT("same kind has a different exact index")))return;
        if(Test(Drag(FirstInBag(2),VaultPoint(1)),TEXT("try inserting a tall cell over a stamp")))Advance();
        break;
    case 203:
        if(!Test(H->Board.Tiles==W.Layout&&W.Vault.Num()==2&&W.ProtectedCount(2)==0&&
            W.Count(2)==1&&FirstInBag(2).X>0&&H->SafeBoard.Used()==2,
            TEXT("occupied vault space leaves both stacks intact")))return;
        if(Test(Drag(VaultPoint(2),VaultPoint(2)),TEXT("click the second stamp, not the first")))Advance();
        break;
    case 204:
        if(!Test(W.Vault.Num()==2&&W.ProtectedCount(1)==2&&VaultPick==FFogTile(1,2)&&
            BagPick<0&&FirstInBag(1).X<0,TEXT("plain click selects the precise safe cell without moving either copy")))return;
        Hotkey(EKeys::Delete);
        if(!Test(W.Count(1)==2&&W.ProtectedCount(1)==2,TEXT("Delete cannot discard a protected copy or its twin")))return;
        Inject(EKeys::LeftControl,true);Advance(2901);break;
    case 2901:
        if(Test(Drag(VaultPoint(2),VaultPoint(2)),TEXT("Ctrl-click takes just the selected protected stamp")))Advance(2902);
        break;
    case 2902:
        Inject(EKeys::LeftControl,false);
        if(!Test(W.Vault.Num()==1&&W.Vault[0]==FFogTile(1,3)&&H->SafeBoard.At(2)<0&&
            W.ProtectedCount(1)==1&&FirstInBag(1).X>0,TEXT("the other stamp remains where it was")))return;
        if(Test(Drag(FirstInBag(2),VaultPoint(0)),TEXT("move the tall cell into the free column")))Advance(205);
        break;
    case 205:
        if(!Test(W.Vault.Num()==2&&W.Vault[1]==FFogTile(2,0)&&H->SafeBoard.At(0)==H->SafeBoard.At(2)&&
            H->SafeBoard.Used()==3&&W.Count(2)==1&&W.ProtectedCount(2)==1&&FirstInBag(2).X<0,
            TEXT("protected two-cell item consumes exactly two cells and stays in cargo")))return;
        Shot(TEXT("vault-grid"));Advance();break;
    case 206:
        if(Test(Drag(VaultPoint(2),VaultPoint(2)),TEXT("click the lower half of a protected item")))Advance();
        break;
    case 207:
        if(!Test(VaultPick==FFogTile(2,0)&&W.ProtectedCount(2)==1&&FirstInBag(2).X<0,
            TEXT("selecting bottom half identifies the tall item without removing it")))return;
        Shot(TEXT("vault-selected"));
        BenchTaps.Add(EKeys::Enter);Advance(2903);break;
    case 2903:
        if(!Test(W.ProtectedCount(2)==0&&FirstInBag(2).X>=0&&H->SafeBoard.Used()==1,
            TEXT("tall cell returned to the backpack once")))return;
        if(Test(Drag(VaultPoint(3),VaultPoint(3)),TEXT("select remaining stamp")))Advance(2904);
        break;
    case 2904:
        if(!Test(VaultPick==FFogTile(1,3)&&W.ProtectedCount(1)==1&&FirstInBag(1).X>=0,
            TEXT("bag and vault twins remain separately accessible")))return;
        Hotkey(EKeys::Delete);
        if(!Test(W.Count(1)==2&&W.ProtectedCount(1)==1,TEXT("Delete never spills over to a matching stamp in the backpack")))return;
        BenchTaps.Add(EKeys::Enter);Advance(208);
        break;
    case 208:
        if(!Test(W.SafeCount()==0&&W.Count(1)==2&&W.Count(2)==1&&W.Layout==H->Board.Tiles,
            TEXT("all injected physical items accounted for after drag and return")))return;
        W.Cargo.RemoveSingle(1);W.Cargo.RemoveSingle(2);Run->ApplyCargo(W);PickRow(0);
        Advance();break;
    case 209:
        if(Test(Drag(Point(EKeys::BackSpace,Rig),Cell(12)),TEXT("move the chest rig to free backpack space")))Advance();
        break;
    case 210:
        if(!Test(!W.Worn.Rank[Rig]&&W.Worn.Used()==3&&H->PocketSites.Num()==3&&H->PocketCellAt(H->QuickAt+FVector2D(16,55))==2&&H->QuickWidth>0&&W.Layout.Contains(FFogTile(Kind(Rig,2),12))&&
            !H->StandLayers[Rig]&&PreviewInside(),TEXT("only three clothing pockets remain when rig leaves body")))return;
        Shot(TEXT("pockets"));Advance();break;
    case 211:
        if(Test(Drag(Cell(18),Point(EKeys::BackSpace,Rig)),TEXT("drag the lower row of the rig back onto its plate")))Advance();
        break;
    case 212:
        if(!Test(W.Worn.Rank[Rig]==2&&W.Worn.Used()==3&&H->PocketSites.Num()==8&&H->PocketCellAt(H->QuickAt+FVector2D(16,55))==5&&H->QuickWidth>0&&H->StandLayers[Rig]&&
            !W.Spares.Contains(Kind(Rig,2))&&H->Board.At(12)==INDEX_NONE,TEXT("wearing rig restores eight quick cells without cloning")))return;
        if(Test(Drag(Point(EKeys::F7,0),Point(EKeys::F7,0)),TEXT("select actual chest contents with one press")))Advance();
        break;
    case 213:
        if(!Test(ReservePick==0&&WearPick<0&&BagPick<0&&H->LitEquipmentSlot==Rig,TEXT("only fast-access item is selected and rig line is active")))return;
        Shot(TEXT("chest"));Advance(780);break;
    case 780:
        if(!Test(W.Worn.PocketGrid().At(0)==0&&W.Worn.PocketGrid().At(5)==0&&
            W.Worn.PocketGrid().At(3)==1&&H->PocketCellAt(Pocket(4))==4,
            TEXT("three tall and two short pockets with separate top and bottom hits")))return;
        if(Test(Drag(Pocket(5),Pocket(4)),TEXT("attempt tall item in an empty short pocket")))Advance();
        break;
    case 781:
        if(!Test(W.Worn.PocketGrid().At(0)==0&&W.Worn.PocketGrid().At(4)==INDEX_NONE&&
            W.Worn.Pouches==TArray<int32>{RifleFull,Box}&&W.Worn.Used()==3,TEXT("short pocket rejects tall item even with five free cells")))return;
        if(Test(Drag(Pocket(5),Pocket(7)),TEXT("move from lower half into lower half of third long pocket")))Advance();
        break;
    case 782:
        if(!Test(W.Worn.PocketGrid().At(2)==0&&W.Worn.PocketGrid().At(7)==0&&
            W.Worn.PocketGrid().At(0)==INDEX_NONE&&W.Worn.PocketGrid().At(3)==1,
            TEXT("long pocket preserves deliberate gaps and the neighbour")))return;
        if(Test(Drag(Pocket(3),Pocket(0)),TEXT("single piece into upper half of empty pocket")))Advance();
        break;
    case 783:
        if(!Test(W.Worn.PocketGrid().At(0)==1&&W.Worn.PocketGrid().At(5)==INDEX_NONE,
            TEXT("one short item takes just one square")))return;
        if(Test(Drag(Pocket(2),Pocket(5)),TEXT("aim tall item at remaining half")))Advance();
        break;
    case 784:
        if(!Test(W.Worn.PocketGrid().At(0)==1&&W.Worn.PocketGrid().At(2)==0&&
            W.Worn.PocketGrid().At(5)==INDEX_NONE&&W.Worn.PocketGrid().At(7)==0&&W.Worn.Used()==3,
            TEXT("half-full pocket rejects long item without displacing the short item")))return;
        Shot(TEXT("chest-exact"));Advance();break;
    case 785:
        if(Test(Drag(Pocket(0),Pocket(3)),TEXT("return single piece to short pocket")))Advance(21);
        break;
    case 21:
        if(Test(Drag(Point(EKeys::BackSpace,Pack),H->DiscardAt+FVector2D(62,18)),TEXT("place backpack with contents on the ground")))Advance();
        break;
    case 22:
    {
        const int Id=Run->Near(W);
        const auto* C=S.Cache(Id);
        if(!Test(!W.bHasPack&&W.Spares.IsEmpty()&&W.Cargo.IsEmpty()&&W.Layout.IsEmpty()&&C&&C->Rank(Pack)==2&&
            C->StockCount(Water)==1&&C->StockCount(Patch)==1&&C->StockCount(1)==1&&C->StockCount(Kind(Headset,1))==1&&
            !Bag->Pieces(ERidgeItem::Patch)&&!Bag->Pieces(ERidgeItem::Canteen),TEXT("one bundle retains all physical contents")))return;
        if(!Test(H->Board.Capacity==0&&H->Board.Tiles.IsEmpty()&&H->QuickWidth>0&&H->SafeSide>0,
            TEXT("dropping the backpack removes just its cells")))return;
        Shot(TEXT("no-pack"));Advance(709);break;
    }
    case 709:
        Tap(EKeys::Tab);Advance();break;
    case 710:
        if(!Test(Page==EFogPage::Field,TEXT("approach own dropped pack with empty back")))return;
        Tap(EKeys::G);Advance();break;
    case 711:
    {
        const int Id=Run->Near(W);
        auto* C=S.Cache(Id);
        if(!Test(Page==EFogPage::Transfer&&H->SearchSerial==Id&&C&&H->SearchBoard.Capacity==42&&
            H->Board.Capacity==0&&H->SearchBoard.Tiles.Num()==5,TEXT("ground bundle opens as grid with no backpack")))return;
        if(!Test(Drag(InCache(Kind(Pack,2)),Point(EKeys::BackSpace,Pack)),TEXT("recover the pack directly from the ground grid")))return;
        Advance();break;
    }
    case 712:
        if(!Test(W.bHasPack&&Bag->Pieces(ERidgeItem::Patch)==0&&Bag->Pieces(ERidgeItem::Canteen)==0&&
            H->Board.Capacity==25&&H->SearchBoard.Tiles.Num()==4,TEXT("fresh backpack has no duplicate starter contents")))return;
        if(!Test(Drag(Point(EKeys::BackSpace,Pack),ShelfCell(25)),TEXT("place the pack into a chosen ground cell")))return;
        Advance();break;
    case 713:
    {
        auto* C=S.Cache(SearchId);
        if(!Test(C&&C->Rank(Pack)==2&&!W.bHasPack&&H->SearchBoard.Tiles.Contains(FFogTile(Kind(Pack,2),25))&&
            H->SearchBoard.Tiles.Num()==5,TEXT("ground grid retains the exact pack destination")))return;
        FFogSpec Custom;Custom.Mod=2;Custom.Sight=1;
        C->AddExtra(Kind(Primary,2),Custom);
        C->AddExtra(Kind(Primary,2),{});
        Advance();break;
    }
    case 714:
        if(!Test(W.Worn.Rank[Primary]==2&&!W.Worn.Rank[OtherPrimary]&&W.Worn.Used()==3&&
            W.Worn.Pouches.Contains(RifleFull)&&W.Charge==29,TEXT("two field objects share one grade and have different states")))return;
        if(Test(Drag(InCache(Kind(Primary,2),1),Point(EKeys::BackSpace,OtherPrimary)),
            TEXT("drag the fitted copy to the second mount without a pack")))Advance();
        break;
    case 715:
    {
        const auto* C=S.Cache(SearchId);
        if(!Test(C&&C->StockCount(Kind(Primary,2))==1&&C->HasExtra(Kind(Primary,2),{})&&
            W.Worn.Rank[OtherPrimary]==2&&W.Worn.Details[OtherPrimary].Sight==1&&W.Worn.Details[OtherPrimary].Mod==2&&
            W.Worn.Details[Primary].Plain()&&W.OtherMagazine==RifleFull&&W.Charge==29&&W.Worn.Used()==1&&
            !W.bHasPack&&Ch->Slung&&Ch->SlungMagazine&&Ch->SlungModel==OutfitModel(Primary,2,2,1),
            TEXT("matching label retains exact fittings and consumes only the one available magazine")))return;
        Shot(TEXT("dual-box"));Tap(EKeys::G);Advance();break;
    }
    case 716:
        Tap(EKeys::Tab);Advance();break;
    case 717:
    {
        if(!Test(Page==EFogPage::Inventory&&MatchesField()&&P.Prone>.99f&&H->StandSlung&&
           Ch->Slung&&Ch->Slung->GetAttachSocketName()==TEXT("Chest")&&H->StandSlung->GetAttachSocketName()==TEXT("Chest")&&
           H->StandSlung->GetRelativeTransform().Equals(Ch->Slung->GetRelativeTransform(),.01)&&
           H->StandSlung->GetStaticMesh()==Ch->Slung->GetStaticMesh()&&H->StandSlungMagazine&&MountedBands()&&
           Point(EKeys::BackSpace,Primary).X<Point(EKeys::BackSpace,OtherPrimary).X,
           TEXT("both equipped models follow prone body in separate large mounts")))return;
        Shot(TEXT("dual-prone"));Advance();break;
    }
    case 718:
    {
        for(const auto& B:H->Buttons)if(B.Key==EKeys::BackSpace&&B.Index==OtherPrimary&&!B.bPin)
        {
            const auto Second=B.P+B.Size*.5;
            if(Test(Drag(Second,Second),TEXT("one click selects the second mount")))Advance(1718);
            return;
        }
        Test(false,TEXT("second rifle card is visible"));
        break;
    }
    case 1718:
    {
        if(!Test(WearPick==OtherPrimary&&!W.Worn.bSecondActive&&W.Charge==29,
            *FString::Printf(TEXT("preview keeps both loads in place, selected=%d expected=%d active=%d rounds=%d page=%d"),
                WearPick,OtherPrimary,int(W.Worn.bSecondActive),W.Charge,int(Page))))return;
        if(Test(ClickSwap(),TEXT("one click on the switch label draws the second mount")))Advance(719);
        break;
    }
    case 719:
        if(!Test(W.Worn.bSecondActive&&W.Worn.RifleStyle()==2&&W.Worn.ViewStyle()==1&&
            W.Charge==30&&W.OtherMagazine==Rifle(0,29)&&H->StandItem&&Ch->LinkProp&&
            H->StandItem->GetStaticMesh()==Ch->LinkProp->GetStaticMesh()&&Ch->SlungModel==OutfitModel(Primary,2)&&
            Point(EKeys::BackSpace,Primary).X>Point(EKeys::BackSpace,OtherPrimary).X&&MatchesField(),
            TEXT("fittings and independent loads follow the active mount while cards stay put")))return;
        Tap(EKeys::Tab);Advance();break;
    case 720:
        if(!Test(H->OnscreenCount==30&&H->OnscreenModel==OutfitModel(Primary,2,2,1)&&H->Samples.IsValidIndex(H->OnscreenModel)&&H->Samples[H->OnscreenModel]&&H->Samples[H->OnscreenModel]->GetStaticMesh()==Ch->LinkProp->GetStaticMesh(),
           TEXT("HUD uses the other fitted body and its independent thirty")))return;
        Shot(TEXT("counter-2"));
        Tap(EKeys::Three);Advance();break;
    case 721:
        if(!Test(W.Activity==EFogActivity::SwitchPrimary&&P.DrawPhase>.25f&&P.DrawPhase<.5f&&
            P.DrawWeight()>.6f&&W.Worn.bSecondActive&&W.Charge==30,TEXT("switch gesture lowers the held item before transfer")))return;
        Tap(EKeys::R);Run->Pulse(0);Advance();break;
    case 722:
        if(!Test(W.Activity==EFogActivity::SwitchPrimary&&!W.Worn.bSecondActive&&
            W.Charge==29&&W.OtherMagazine==RifleFull&&W.Worn.Details[Primary].Plain()&&
            W.Worn.Details[OtherPrimary].Sight==1,TEXT("timed switch commits once and rejects overlapping actions")))return;
        Advance();break;
    case 723:
        if(!Test(W.Activity==EFogActivity::None&&P.DrawPhase<0.f&&P.Prone>.99f&&!W.Worn.bSecondActive&&
            W.Charge==29&&W.OtherMagazine==RifleFull,TEXT("field switch finishes with original posture and exact independent loads")))return;
        if(!Test(H->OnscreenCount==29&&H->OnscreenModel==OutfitModel(Primary,2)&&H->Samples.IsValidIndex(H->OnscreenModel)&&H->Samples[H->OnscreenModel]&&H->Samples[H->OnscreenModel]->GetStaticMesh()==Ch->LinkProp->GetStaticMesh(),
            TEXT("timed switch restores first model and twenty-nine")))return;
        Tap(EKeys::G);Advance();break;
    case 724:
        if(!Test(Page==EFogPage::Transfer&&H->SearchSerial==SearchId,TEXT("return to the original ground grid")))return;
        if(Test(Drag(Point(EKeys::BackSpace,OtherPrimary),ShelfCell(14)),TEXT("return the second object to a chosen grid tile")))Advance();
        break;
    case 725:
    {
        const auto* C=S.Cache(SearchId);
        if(!Test(C&&C->StockCount(Kind(Primary,2))==1&&C->StockCount(RifleFull)==0&&W.OtherMagazine==RifleFull&&
            W.Worn.Details[OtherPrimary].Sight==1&&H->SearchBoard.At(14)<0&&H->SearchBoard.At(16)>=0,
            TEXT("overlapping long tile rejected without losing attached items")))return;
        const auto A=Physical(Point(EKeys::BackSpace,OtherPrimary)),B=Physical(ShelfCell(14));
        if(!Test(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A),
            TEXT("hold second mount over free tall area")))return;
        Tap(EKeys::R);Advance(730);break;
    }
    case 730:
    {
        const auto A=Physical(Point(EKeys::BackSpace,OtherPrimary)),B=Physical(ShelfCell(14));
        if(!Test(H->DragWear==OtherPrimary&&H->bTurnTile&&H->GrabCell==FIntPoint(0,0)&&
           ProbePointer(GetWorld(),B,EProbe::Up,A),TEXT("rotate the mounted item directly before release")))return;
        Advance(731);break;
    }
    case 731:
    {
        const auto* C=S.Cache(SearchId);
        if(!Test(C&&C->StockCount(Kind(Primary,2))==2&&C->StockCount(RifleFull)==1&&W.Charge==29&&
            !W.Worn.Rank[OtherPrimary]&&!Ch->Slung&&!Ch->SlungMagazine&&Ch->CarryBands.IsEmpty()&&W.OtherMagazine<0&&
            H->SearchBoard.At(14)>=0&&H->SearchBoard.Tiles[H->SearchBoard.At(14)].bTurned&&
            H->SearchBoard.Tiles[H->SearchBoard.At(14)].State.Sight==1,
            TEXT("removed second object, specific parts and magazine returned exactly once")))return;
        if(Test(Drag(InCache(RifleFull),Pocket(4)),TEXT("try one short pocket from the searched grid")))Advance(786);
        break;
    }
    case 786:
        if(!Test(W.Worn.Pouches==TArray<int32>{Box}&&S.Cache(SearchId)->StockCount(RifleFull)==1&&
            W.bHasPack==false&&H->SearchBoard.Tiles.ContainsByPredicate([](const FFogTile& T){return T.Kind==FogStore::RifleFull;}),
            TEXT("rejected searched item remains in the world exactly once")))return;
        if(Test(Drag(InCache(RifleFull),Pocket(7)),TEXT("return the physical magazine to quick access")))Advance(726);
        break;
    case 726:
        if(!Test(W.Worn.PocketGrid().At(2)==1&&W.Worn.PocketGrid().At(7)==1&&W.Worn.Used()==3&&W.Worn.Pouches.Contains(RifleFull)&&W.Worn.Pouches.Contains(Box)&&
            S.Cache(SearchId)->StockCount(RifleFull)==0,TEXT("quick access regains only the returned magazine")))return;
        Tap(EKeys::G);Advance();break;
    case 727:
        Tap(EKeys::Tab);Advance(214);break;
    case 214:
    {
        const int Id=Run->Near(W);
        if(!Test(Run->EquipFound(Id,Fog::FieldPack)&&W.bHasPack&&!Bag->Pieces(ERidgeItem::Patch)&&
            !Bag->Pieces(ERidgeItem::Canteen)&&Run->CollectExtra(Id,Water,false)&&Run->CollectExtra(Id,Patch,false)&&
            Run->CollectExtra(Id,Kind(Headset,1),false)&&Run->TakeOne(W,1)&&
            Bag->Pieces(ERidgeItem::Patch)==1&&Bag->Pieces(ERidgeItem::Canteen)==1&&W.Count(1)==1&&
            W.CarrierLeft()==50,TEXT("pack re-equip grants no additional supplies or protection, recover contents once")))return;
        FFogSpec Fitted;Fitted.Sight=1;Fitted.Mod=2;
        const FFogTile Extra(Kind(Primary,2),14,true,Fitted);
        if(!Test(Run->ChangeWear(Extra.Kind,Id,false,INDEX_NONE,nullptr,false,&Extra)&&W.OtherMagazine==RifleFull,
            TEXT("recover the second copy now carrying a pack")))return;
        Tap(EKeys::Home);Advance(740);break;
    }
    case 740:
        if(!Test(W.bHasPack&&H->StandLayers[Pack]&&H->StandSlung&&H->StandSlungMagazine&&MountedBands()&&MatchesField()&&
            Ch->Slung&&Ch->Slung->GetAttachSocketName()==TEXT("Pack")&&H->StandSlung->GetAttachSocketName()==TEXT("Pack")&&
            H->StandSlung->GetRelativeTransform().Equals(Ch->Slung->GetRelativeTransform(),.01)&&
            H->StandItem&&P.Prone>.99f&&H->Board.Capacity==25&&FitYaw==0,
            TEXT("full pack and both mounts fit the prone preview")))return;
        if(!Test(DistinctLeaders(),TEXT("prone head, chest and both weapons have separate pins")))return;
        Shot(TEXT("pair-low"));Advance();break;
    case 741:
    {
        const auto A=Point(EKeys::F12);
        if(Test(Drag(A,A+FVector2D(172,0)),TEXT("orbit while fully equipped and prone")))Advance();
        break;
    }
    case 742:
        if(!Test(MatchesField()&&P.Prone>.99f&&FitYaw>105.f,TEXT("full kit orbit retains the floor pose")))return;
        if(!Test(DistinctLeaders(),TEXT("rear prone rotation keeps equipment hit regions separate")))return;
        Shot(TEXT("pair-low-back"));Advance();break;
    case 743:
        Tap(EKeys::Tab);Advance(23);break;
    case 23:
        if(!Test(Ch->Stance==ERidgeStance::Prone&&P.Prone>.99f,TEXT("closing the rotated preview preserves prone stance")))return;
        Tap(EKeys::Z);Advance();break;
    case 24:
        if(Elapsed<1.05f)return;
        if(!Test(Ch->Stance==ERidgeStance::Standing&&P.Prone<.01f,TEXT("stand after prone menu and re-equip")))return;
        Tap(EKeys::Tab);Advance(750);break;
    case 750:
        if(!Test(Page==EFogPage::Inventory&&MatchesField()&&FitYaw==0&&H->StandSlung&&
           H->StandLayers[Pack]&&H->Board.At(15)<0,TEXT("standing preview reopens with the full pair and pack")))return;
        Shot(TEXT("pair-front"));Advance(4710);break;
    case 4710:
    {
        const auto Pos=Point(EKeys::F9,Helmet);
        const auto Off=Point(EKeys::BackSpace,Mask);
        if(!Test(Pos.X>0&&Drag(Pos,Pos)&&ProbePointer(GetWorld(),Physical(Off),EProbe::Move,Physical(Pos)),
            TEXT("click a projected helmet, then move over a different garment")))return;
        Advance();break;
    }
    case 4711:
        if(!Test(!bFitDrag&&WearPick==Helmet&&Choice==Kind(Helmet,W.Worn.Rank[Helmet])&&MatchesField(),
            TEXT("the clicked helmet remains selected away from its pin and has not been removed")))return;
        if(!Test(H->LitEquipmentSlot==Helmet&&DistinctLeaders(),TEXT("helmet stays highlighted with distinct pinned-helmet links")))return;
        Shot(TEXT("pinned-helmet"));Advance(751);break;
    case 751:
    {
        const auto A=Point(EKeys::F12);
        if(Test(Drag(A,A+FVector2D(66,0)),TEXT("orbit the loaded pack to the side")))Advance();
        break;
    }
    case 752:
        if(!Test(MatchesField()&&FMath::Abs(FitYaw-41.25f)<1.4f,TEXT("side view keeps the standing field pose")))return;
        if(!Test(H->LitEquipmentSlot==Helmet&&DistinctLeaders(),TEXT("helmet stays highlighted with distinct pair-side links")))return;
        Shot(TEXT("pair-side"));Advance();break;
    case 753:
    {
        const auto A=Point(EKeys::F12);
        if(Test(Drag(A,A+FVector2D(145,0)),TEXT("orbit the loaded pack to the back")))Advance();
        break;
    }
    case 754:
        if(!Test(MatchesField()&&FMath::Abs(FitYaw-131.875f)<1.4f,TEXT("rear view keeps the standing field pose")))return;
        if(!Test(H->LitEquipmentSlot==Helmet&&DistinctLeaders(),TEXT("helmet stays highlighted with distinct pair-back links")))return;
        Shot(TEXT("pair-back"));Advance();break;
    case 755:
        if(Test(Drag(Point(EKeys::BackSpace,Primary),Cell(15)),TEXT("drag the held copy into the bag")))Advance();
        break;
    case 756:
        if(!Test(W.Worn.bSecondActive&&W.Worn.Rank[Primary]==2&&!W.Worn.Rank[OtherPrimary]&&
            W.Worn.Details[Primary].Sight==1&&W.Charge==30&&W.OtherMagazine<0&&!H->StandSlung&&
            W.Worn.Pouches.Contains(Rifle(0,29))&&W.Layout.Contains(FFogTile(Kind(Primary,2),15))&&
            Point(EKeys::BackSpace,OtherPrimary).X<Point(EKeys::BackSpace,Primary).X,
            TEXT("occupied right mount stays right after active copy is stowed")))return;
        Shot(TEXT("pair-right"));Advance();break;
    case 757:
        if(Test(Drag(Cell(15),Point(EKeys::BackSpace,OtherPrimary)),TEXT("drag stowed copy back into vacant left mount")))Advance();
        break;
    case 758:
    {
        if(!Test(W.Worn.bSecondActive&&W.Worn.Rank[OtherPrimary]==2&&W.OtherMagazine==Rifle(0,29)&&
            W.Charge==30&&H->Board.At(15)<0&&W.Worn.Used()==1&&W.Worn.Details[OtherPrimary].Plain()&&
            H->StandSlung&&MatchesField(),TEXT("bag to vacant mount retains charges and selected hand")))return;
        if(Test(ClickSwap(),TEXT("click the switch label of the restored left card")))Advance();
        break;
    }
    case 759:
        if(!Test(!W.Worn.bSecondActive&&W.Charge==29&&W.OtherMagazine==RifleFull&&
            W.Worn.Details[Primary].Plain()&&W.Worn.Details[OtherPrimary].Sight==1&&MatchesField(),
            TEXT("restored card swaps the correct physical copies once")))return;
        Tap(EKeys::Tab);Advance();break;
    case 760:
        if(!Test(Page==EFogPage::Field&&!UGameplayStatics::IsGamePaused(this),TEXT("resume from rear inspection")))return;
        SetControlRotation(FRotator(0,172,0));ProbeOrigin=Ch->GetActorForwardVector();Advance(25);break;
    case 25:
    {
        const double Turn=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(ProbeOrigin|Ch->GetActorForwardVector(),-1.,1.)));
        if(!Test(Turn>22&&Turn<91&&FMath::Abs(P.Turn)>.35f,FString::Printf(TEXT("body turn is bounded under a large view change %.1f"),Turn)))return;
        SetControlRotation(FRotator::ZeroRotator);Advance();break;
    }
    case 26:
        if(Elapsed<.88f)return;
        Inject(EKeys::E,true);Advance();break;
    case 27:
        if(Elapsed<.54f)return;
        if(!Test(Ch->ActionDistance<.01f&&P.Lean>.95f,TEXT("open ground lean keeps first person")))return;
        KitOrigin=Ch->FootPoint();
        KitWall=TestBlock(Run,KitOrigin+FVector(72,-91,112),FVector(23,192,224));
        Advance();break;
    case 28:
    {
        if(Elapsed<.58f)return;
        FVector Offset;
        const auto View=Ch->FieldEye()-KitOrigin;
        const bool ClearAction=Ch->CanFrameAction(Ch->FieldEye(),Offset);
        if(!Test(ClearAction&&Ch->ActionDistance>56&&Ch->ActionMix>.95f&&
            !P.bFirst&&Ch->LastCam.Z<=Ch->FieldEye().Z,
            FString::Printf(TEXT("exposed shoulder pulls back only after the physical eye clears cover eye %.1f %.1f %.1f offset %.1f dist %.1f"),
                View.X,View.Y,View.Z,Offset.Size(),Ch->ActionDistance)))return;
        auto& Witness=S.Runners.Last();
        auto* Other=Witness.Id>0&&Witness.IsActive()?Witness.Body.Get():nullptr;
        if(!Test(Other&&Other->GetMesh(),TEXT("live competing player available for visibility checks")))return;
        const auto Saved=Other->GetActorTransform();
        auto Obscured=[&](FVector Local)
        {
            Other->SetActorLocation(KitOrigin+Local,false,nullptr,ETeleportType::TeleportPhysics);
            TSet<FPrimitiveComponentId> Hide;
            UpdateHiddenComponents(Ch->LastCam,Hide);
            return Hide.Contains(Other->GetMesh()->GetPrimitiveSceneId());
        };
        const bool Hidden=Obscured({370,-170,95}),Peripheral=Obscured({105,248,95}),Clear=!Obscured({370,128,95});
        Other->SetActorLocationAndRotation(Saved.GetLocation()-HoldingOffset,Saved.GetRotation(),false,nullptr,ETeleportType::TeleportPhysics);
        Other->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        if(!Test(Witness.Pilot.IsValid(),TEXT("reserved runner rejoins the exercise")))return;
        Witness.Pilot->SetActorTickEnabled(true);
        Witness.NextPlan=S.Elapsed;
        if(!Test(Hidden&&Peripheral&&Clear,FString::Printf(TEXT("action lens respects occlusion and physical FOV %d %d %d"),
            int(Hidden),int(Peripheral),int(Clear))))return;
        Shot(TEXT("corner"));
        // Live inventory now spans part of the first weather cycle. Verify
        // the silence, then exercise the actual gesture in a clear interval.
        if(Fog::Quiet(S))
        {
            const float Last=Ch->LastCast;
            Run->Tool(0);
            if(!Test(Last==Ch->LastCast,TEXT("quiet period blocks scanning during exposure")))return;
            Advance(934);break;
        }
        Tap(EKeys::Y);Advance();break;
    }
    case 934:
        if(Fog::Quiet(S)&&Elapsed<21.f)return;
        if(!Test(!Fog::Quiet(S)&&Ch->ActionDistance>56,TEXT("weather clears and player remains exposed")))return;
        Tap(EKeys::Y);Advance(29);break;
    case 29:
        if(Elapsed<.34f)return;
        if(!Test(P.Cast>.6f&&Ch->ActionDistance>88,TEXT("short gesture accent while still exposed")))return;
        Shot(TEXT("cast"));Inject(EKeys::RightMouseButton,true);Advance();break;
    case 30:
        if(!Test(Ch->bClose&&Ch->ActionMix==0&&P.bFirst,TEXT("precision input always returns to eye")))return;
        Inject(EKeys::RightMouseButton,false);Advance();break;
    case 31:
        if(Elapsed<.65f)return;
        if(!Test(Ch->ActionDistance>56,TEXT("legal view resumes after focus")))return;
        KitBlock=TestBlock(Run,KitOrigin+FVector(-28,0,110),FVector(12,220,220));
        Advance();break;
    case 32:
        if(!Test(Ch->ActionDistance==0&&P.bFirst,TEXT("rear wall cancels camera even when the player can see ahead")))return;
        KitBlock->SetWorldLocation(KitOrigin+FVector(68,82,110));
        Advance();break;
    case 33:
        if(!Test(Ch->ActionDistance==0&&P.bFirst&&P.Crowded>.1f,
            FString::Printf(TEXT("full cover keeps the camera inside and retracts the carried mesh %.2f"),P.Crowded)))return;
        KitBlock->DestroyComponent();
        Inject(EKeys::E,false);Advance();break;
    case 34:
        if(Elapsed<.5f)return;
        if(!Test(Ch->ActionDistance==0&&P.bFirst,TEXT("return to cover without late scouting frames")))return;
        KitWall->SetWorldLocation(KitOrigin+FVector(72,91,112));
        Inject(EKeys::Q,true);Advance();break;
    case 35:
        if(Elapsed<.58f)return;
        if(!Test(Ch->ActionDistance>56&&!P.bFirst,TEXT("left side uses matching exposure test")))return;
        Tap(EKeys::N);Advance();break;
    case 36:
        if(!Test(Ch->ActionDistance==0&&P.bFirst&&!Ch->bActionView,TEXT("camera preference vetoes an otherwise eligible action")))return;
        Inject(EKeys::Q,false);Tap(EKeys::N);KitWall->DestroyComponent();Advance();break;
    case 37:
        if(!Test(Ch->ActionDistance==0&&P.bFirst&&Ch->bActionView&&S.bPractice&&V->Ledger.Revision==0,
            TEXT("camera restored and practice did not commit a player save")))return;
        Inject(EKeys::W,true);Tap(EKeys::CapsLock);Advance();break;
    case 38:
        if(Elapsed<.73f)return;
        if(!Test(Ch->Sprinting()&&P.Run>.8f,TEXT("running entry before inventory")))return;
        Tap(EKeys::Tab);Advance();break;
    case 39:
        if(!Test(Page==EFogPage::Inventory&&P.Run>.7f&&MatchesField()&&H->StandItem&&H->StandItem->IsVisible()&&!RetainsSnapshot(),
            FString::Printf(TEXT("running snapshot replaces prone pose, speed %.1f, mix %.2f"),Ch->GetVelocity().Size2D(),P.Run)))return;
        KitPeak=KitMin=0;V->Sample=Ch->GetActorLocation();V->CheckClock=S.Elapsed;
        RememberPose();Inject(EKeys::W,false);Shot(TEXT("stride"));Advance();break;
    case 40:
        if(Elapsed<1.1f)return;
        if(!Test(!RetainsSnapshot()&&MatchesField()&&P.Run<.1f&&Ch->GetVelocity().Size2D()<1.f&&
            S.Elapsed-V->CheckClock>1.f&&S.Elapsed-V->CheckClock<1.25f&&
            FVector::Dist2D(V->Sample,Ch->GetActorLocation())<130.,
            TEXT("runner brakes naturally while preview keeps pace and one second advances once")))return;
        Shot(TEXT("strideB"));Tap(EKeys::B);Advance();break;
    case 41:
        if(!Test(Page==EFogPage::Health&&MatchesField()&&P.Run<.1f&&Regional(),TEXT("health screen shows actual stopped runner")))return;
        Shot(TEXT("health"));Tap(EKeys::B);Advance();break;
    case 42:
        if(!Test(Page==EFogPage::Field&&!UGameplayStatics::IsGamePaused(this),TEXT("health returns to field")))return;
        // Fixed points on the west shelter and pump gallery. The authored map
        // supplies all collision here; there are no helper walls at ground level.
        KitOrigin=S.MapId?FVector(3770,-1960,0):FVector(-4640,2239,0);
        Move->StopMovementImmediately();
        Ch->SetActorLocation(KitOrigin+FVector(0,0,95),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(0,S.MapId?90.:0.,0));Ch->SetActorRotation(GetControlRotation());
        Move->SetMovementMode(MOVE_Walking);
        Advance();break;
    case 43:
    {
        if(Elapsed<.68f)return;
        const auto Eye=Ch->FieldEye();
        FHitResult Hit;
        const FCollisionQueryParams Q(SCENE_QUERY_STAT(KitFixtureMap),false,Ch);
        const bool Behind=GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Ch->GetActorForwardVector()*150,ECC_Visibility,Q);
        if(!Test(Behind&&P.bFirst&&Ch->ActionDistance==0&&Move->IsMovingOnGround()&&
            Hit.GetActor()!=Run,FString::Printf(TEXT("real map %d shelter at %s blocks first-person sight, distance %.1f"),
            S.MapId,*Eye.ToCompactString(),Hit.Distance)))return;
        Shot(TEXT("shelter"));Inject(EKeys::E,true);Advance();break;
    }
    case 44:
        if(Elapsed<.66f)return;
        if(!Test(!P.bFirst&&Ch->ActionDistance>60&&Ch->ActionMix>.96f&&Ch->LastCam.Z<=Ch->FieldEye().Z,
            FString::Printf(TEXT("real map corner opens over shoulder, eye %s distance %.1f"),
            *Ch->FieldEye().ToCompactString(),Ch->ActionDistance)))return;
        Shot(TEXT("lookout"));Inject(EKeys::E,false);Advance();break;
    case 45:
        if(Elapsed<.51f)return;
        if(!Test(P.bFirst&&Ch->ActionDistance<.01f&&V->Ledger.Revision==0,TEXT("physical cover restores eye, profile untouched")))return;
        if(!Test(Ch->BodyAsset&&Ch->BodyAsset->FindMorphTarget(TEXT("Blink")),
            TEXT("eyelids imported on the default 06 body")))return;
        Tap(EKeys::Tab);Advance();break;
    case 46:
        if(Test(Drag(Point(EKeys::BackSpace,Helmet),H->DiscardAt+FVector2D(75,20)),TEXT("remove helmet on actual map")))Advance();
        break;
    case 47:
        if(Test(!H->StandLayers[Helmet]&&Drag(Point(EKeys::BackSpace,Mask),H->DiscardAt+FVector2D(75,20)),
            TEXT("remove mask on actual map")))Advance();
        break;
    case 48:
        if(Test(!H->StandLayers[Mask]&&Drag(Point(EKeys::BackSpace,Headset),H->DiscardAt+FVector2D(75,20)),
            TEXT("remove headset on actual map")))Advance();
        break;
    case 49:
        if(!Test(!H->StandLayers[Headset]&&PreviewInside(),TEXT("no hidden headgear survivors")))return;
        KitPeak=0;KitMin=1;V->CheckClock=S.Elapsed;
        Shot(TEXT("uncovered"));Advance();break;
    case 50:
        if(Elapsed<.65f)return;
        if(!Test(H->Stand&&FMath::IsNearlyEqual(H->Stand->GetMorphTarget(TEXT("Blink")),Mesh->GetMorphTarget(TEXT("Blink")),.01f)&&S.Elapsed>V->CheckClock+.5f&&MatchesField(),
            TEXT("bald preview tracks the live face during simulation")))return;
        Tap(EKeys::Tab);Advance();break;
    case 51:
        if(!Test(Page==EFogPage::Field&&S.bPractice&&V->Ledger.Revision==0,TEXT("exit on live map with no player writes")))return;
        KitPeak=0;KitMin=1;Advance();break;
    case 52:
        if(Elapsed<6.25f&&(KitPeak<.81f||KitMin>.01f))return;
        if(!Test(KitPeak>.8f&&KitMin<.02f&&S.Elapsed>V->CheckClock,
            FString::Printf(TEXT("field actor continues blinking %.3f %.3f"),KitPeak,KitMin)))return;
        // Return to the empty pad and use the normal jump and vault inputs.
        KitOrigin=FVector(0,575,1900);
        Move->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(KitOrigin+FVector(0,0,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator::ZeroRotator);Move->SetMovementMode(MOVE_Walking);
        Move->bForceNextFloorCheck=true;Advance();break;
    case 53:
        if(Elapsed<.45f)return;
        KitMin=KitPeak=0;Inject(EKeys::SpaceBar,true);
        Advance();break;
    case 54:
        if(Elapsed>.11f&&!KitMin)
        {
            if(!Test(Ch->bHoldingSpace&&Ch->bConsumedSpace&&Move->IsFalling()&&Ch->GetVelocity().Z>0,TEXT("in-raid ascent precedes key release")))return;
            Inject(EKeys::SpaceBar,false);KitMin=1;
        }
        if(Elapsed<1.5f)return;
        if(!Test(Move->IsMovingOnGround()&&bObserved&&KitPeak==0&&P.bFirst,TEXT("plain jump stays in first person throughout")))return;
        {
            auto* Rail=GetWorld()->SpawnActor<ARidgeBarrier>(KitOrigin+FVector(78,0,28),FRotator::ZeroRotator);
            if(!Test(Rail!=nullptr,TEXT("isolated low rail spawned")))return;
            Rail->Shape->SetBoxExtent({16,140,28},true);
            Rail->Lane=7;Rail->Tags.AddUnique(TEXT("Obstacle"));
            auto* Visible=TestBlock(Run,Rail->GetActorLocation(),FVector(32,280,56));
            Visible->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        Advance();break;
    case 55:
    {
        FRidgeTransit Plan;
        if(!Test(Ch->ProbeLedge(Plan)==ERidgeApproach::Grip&&Plan.Kind==ERidgeAction::Vault,
            TEXT("physical narrow rail accepts a vault")))return;
        KitMin=KitPeak=0;Inject(EKeys::SpaceBar,true);Advance();break;
    }
    case 56:
        if(Elapsed<1.33f)return;
        Inject(EKeys::SpaceBar,false);
        if(!Test(bObserved&&KitPeak>159&&KitMin<5&&Ch->FootPoint().X>115&&Move->IsMovingOnGround()&&P.bFirst&&
            Ch->ActionDistance==0,FString::Printf(TEXT("vault camera releases before landing peak %.1f trailing %.1f moved %.1f"),
            KitPeak,KitMin,Ch->FootPoint().X)))return;
        Advance(57);break;
    case 57:
    {
        FFogCountView Trial;
        for(int I=0;I<15;++I){Trial.Fired(I*.18f);Trial.Stop();}
        if(!Test(!Trial.Unknown(2.6f,5),TEXT("isolated taps never accumulate a hidden streak")))return;
        for(int I=0;I<6;++I)Trial.Fired(3.f+I*.19f);
        if(!Test(!Trial.Unknown(4.f,6),TEXT("six consecutive uses keep the exact count")))return;
        Trial.Fired(4.14f);
        if(!Test(Trial.Unknown(4.15f,5)&&!Trial.Unknown(4.15f,0)&&!Trial.Unknown(6.15f,5),TEXT("seventh hides remaining count, empty and settled states stay legible")))return;
        if(!Test(W.bEquipped&&W.Charge==29&&H->OnscreenCount==29,TEXT("live hold starts from twenty-nine")))return;
        if(!Test(!W.bSemi,TEXT("primary defaults to automatic fire")))return;
        KitOrigin.X=S.Elapsed;KitOrigin.Y=Ch->Ejections;
        SetControlRotation(FRotator(4,0,0));Inject(EKeys::J,true);Advance();break;
    }
    case 58:
        if(W.Charge>22&&Elapsed<2.5f)return;
        Inject(EKeys::J,false);
        if(!Test(S.Elapsed-KitOrigin.X>.37&&S.Elapsed-KitOrigin.X<.81,
            FString::Printf(TEXT("six full-auto intervals %.3fs"),S.Elapsed-KitOrigin.X)))return;
        if(!Test(Ch->Ejections==uint32(KitOrigin.Y)+7,TEXT("seven accepted automatic shots, seven cases")))return;
        if(!Test(W.Charge==22&&W.CountView.Unknown(S.Elapsed,22),TEXT("continuous input hides the count after seven real accepted uses")))return;
        Advance();break;
    case 59:
        if(!Test(W.Charge==22&&H->OnscreenCount==-2&&H->OnscreenTicks==0,TEXT("hidden count leaves exact inventory intact")))return;
        Shot(TEXT("unknown"));Advance();break;
    case 60:
        if(Elapsed<2.13f)return;
        if(!Test(W.Charge==22&&H->OnscreenCount==22&&H->OnscreenTicks==30,TEXT("rest restores the true amount on the same mount")))return;
        Shot(TEXT("known"));Advance(570);break;
    case 570:
        Tap(EKeys::One);Advance(569);break;
    case 569:
        if(!Test(W.bSemi&&!bLiveTrigger&&W.Charge==22,TEXT("selector enters semi without a shot")))return;
        Inject(EKeys::J,true);Advance(571);break;
    case 571:
        if(Elapsed<.58f)return;
        if(!Test(W.Charge==21&&W.bSemi&&!bLiveTrigger,TEXT("held semi trigger consumes only one round")))return;
        Shot(TEXT("semi"));Advance();break;
    case 572:
        Tap(EKeys::One);Advance();break;
    case 573:
        if(!Test(W.Charge==21&&!W.bSemi&&!bLiveTrigger,TEXT("selector never starts a held trigger")))return;
        Inject(EKeys::J,false);Inject(EKeys::J,true);
        Tap(EKeys::Tab);Advance();break;
    case 574:
        if(!Test(Page==EFogPage::Inventory&&!bLiveTrigger&&W.Charge==20,TEXT("opening inventory cuts a held burst after first shot")))return;
        Tap(EKeys::Tab);Advance();break;
    case 575:
        if(!Test(Page==EFogPage::Field&&!bLiveTrigger&&W.Charge==20,TEXT("tab back never resumes a burst")))return;
        Inject(EKeys::J,false);Inject(EKeys::J,true);
        Advance();break;
    case 576:
        if((W.Charge||Elapsed<2.8f)&&Elapsed<4.f)return;
        if(!Test(!bLiveTrigger&&W.Charge==0&&W.Activity==EFogActivity::None&&W.bMagazine&&
            H->OnscreenCount==0,TEXT("running dry stops automatic fire without reloading or auto-packing")))return;
        Inject(EKeys::J,false);Advance(61);break;
    case 61:
        Run->Tag(0,1,EFogZone::Limb,0,1,0,FFogBodyState::ArmR);
        Run->Tag(0,1,EFogZone::Limb,0,1,0,FFogBodyState::ShinL);
        Advance();break;
    case 62:
        if(!bObserved)
        {
            const auto Effects=FFogInjuryView::Local(Run);
            if(!Test(W.Condition.Obscured()&&Effects.Impact>.1f&&Effects.Flow>0.f&&Effects.Strain>0.f&&
                Effects.Edge(false)>Effects.Edge(true)&&Effects.Edge(true)>0.f&&
                PlayerCameraManager->GetCameraCacheView().PostProcessSettings.ColorSaturation.W<.63,
                TEXT("visible injury response precedes precise readings with reduced overlay on menus")))return;
            Shot(TEXT("impact"));bObserved=true;
        }
        if(Elapsed<.72f)return;
        if(!Test(W.Condition.Injuries[FFogBodyState::ArmR].Harm>0&&W.Condition.Injuries[FFogBodyState::ShinL].Harm>0&&
            W.Condition.Injuries[FFogBodyState::ArmL].Harm==0&&W.Link<100,TEXT("two independent injuries survive separate contacts")))return;
        Shot(TEXT("injured"));Advance();break;
    case 63:
    {
        using B=FFogBodyState;
        {
            FFogRunner Probe;
            auto& Body=Probe.Condition;
            Body.Bind(*W.Condition.Sim.Rules,987,600,false,0.);
            {
                const auto Normal=FFogInjuryView::Read(Probe,0.f);
                auto& State=Body.Sim.S;
                State.HP=Probe.Link=65;
                const auto Mild=FFogInjuryView::Read(Probe,0.f);
                auto& Chest=State.Parts[B::Thorax];
                Chest.Health=Chest.Maximum*.25;
                const auto Poor=FFogInjuryView::Read(Probe,0.f);
                if(!Test(Normal.Edge(false)==0.f&&Mild.Edge(false)>0.f&&Poor.Edge(false)>Mild.Edge(false)+.012f&&
                    Poor.Flow==0.f&&Poor.Impact==0.f&&Poor.Edge(true)<Poor.Edge(false),
                    FString::Printf(TEXT("supply contrast hp=65 oxygen=%.2f normal=%.4f mild=%.4f poor=%.4f menu=%.4f"),
                        State.Oxygen(),Normal.Edge(false),Mild.Edge(false),Poor.Edge(false),Poor.Edge(true))))return;
                FFogInjuryView PulseTest;
                PulseTest.Flow=1.f;
                const float Steady=PulseTest.Edge(true),Rest=PulseTest.Edge(false);
                PulseTest.Pulse=1.f;
                if(!Test(PulseTest.Edge(true)==Steady&&PulseTest.Edge(false)>Rest,
                    TEXT("no pulse flicker over reading controls, peripheral field still beats")))return;
                PulseTest.Strain=1.f;PulseTest.Impact=1.f;
                if(!Test(PulseTest.Edge(true)<=.23f&&PulseTest.Edge(false)>.5f,
                    TEXT("severe injury stays visible with a separate reading cap")))return;
                State.Assisted=150.;
                for(int I=0;I<42;++I)Body.Sim.Run(4.);
                Probe.Link=State.HP;
                const auto Clear=FFogInjuryView::Read(Probe,float(State.Clock));
                if(!Test(State.HP>99.9&&State.Oxygen()>99.9&&Clear.Edge(true)==0.f&&Clear.Edge(false)==0.f,
                    FString::Printf(TEXT("recovery clears both views hp=%.2f oxygen=%.2f edge=%.4f"),
                        State.HP,State.Oxygen(),Clear.Edge(false))))return;
                {
                    TGuardValue<FClinicRecord> Recovered(W.Condition.Sim.S,State);
                    TGuardValue<float> RestoredLink(W.Link,Probe.Link),NoRecentHit(W.LastHit,-10.f);
                    FMinimalViewInfo CameraAfter;
                    Ch->CalcCamera(0.f,CameraAfter);
                    const auto& SettingsAfter=CameraAfter.PostProcessSettings;
                    if(!Test(FMath::Abs(SettingsAfter.ColorSaturation.W-.64)<.001&&
                        FMath::Abs(SettingsAfter.VignetteIntensity-.22f)<.001f,
                        TEXT("recovered runner restores camera saturation and vignette without reopening the menu")))return;
                }
                Body.Bind(*W.Condition.Sim.Rules,987,600,false,0.);
            }
            Body.Sim.Incoming(false);
            if(!Test(Body.Obscured()&&FFogInjuryView::Read(Probe,0.f).Edge(false)==0.f,
                TEXT("a near miss conceals the reading without inventing a wound or a hit flash")))return;
            Body.Sim.S.Water=0.;
            for(int I=0;I<4;++I)Body.Sim.Run(4.);
            Body.Project();
            Probe.Link=Body.Sim.S.HP;
            const auto& Arm=Body.Injuries[B::ArmL];
            if(!Test(Probe.Link<99.f&&Arm.Harm>0&&!Arm.Present()&&Arm.StateText()==TEXT("正常")&&
                FFogInjuryView::Read(Probe,16.f).Flow==0.f,
                TEXT("whole-body depletion affects the patient without a bleeding cue or phantom sites")))return;
            Body.Hit(B::ArmR,1,false);
            if(!Test(Body.Injuries[B::ArmR].Present()&&Body.Injuries[B::ArmR].LocalHarm>0&&!Arm.Present(),
                TEXT("even a small local impact remains distinct from general depletion")))return;
            Body.Sim.S.Water=100.;
            for(int I=0;I<18;++I)Body.Sim.Run(4.);
            Body.Project();
            if(!Test(!Body.Injuries[B::ArmR].Present()&&Body.Sim.S.Parts[B::ArmR].SystemicLoss==0.,
                TEXT("normal recovery clears both forms of depletion without a stale site")))return;
        }
        B TestBody;
        TestBody.Bind(*W.Condition.Sim.Rules,456,600,false,0.);
        auto& Sim=TestBody.Sim;
        auto& Patient=Sim.S;
        TestBody.Hit(B::ArmR,39,true);TestBody.Hit(B::ShinL,19,true);
        TestBody.Hit(B::ArmR,21,false);
        Sim.Run(1.);
        TestBody.Project();
        if(!Test(FMath::IsNearlyEqual(Patient.HP,21.-(152.6+24.)/60.,.00001)&&TestBody.Injuries[B::ArmR].Major==1&&TestBody.Injuries[B::ShinL].Small==1&&
            TestBody.Lost(B::ArmL,B::ArmR)==1&&TestBody.PainLevel()>60&&TestBody.StepCost()>1,
            TEXT("real regional wounds drain continuously and impaired limbs cost effort")))return;
        int Ticket=-1;
        auto Give=[&](int K,int Slot)
        {
            const int Use=TestBody.Treatment(K,Slot,Ticket);
            if(Use<0)return false;
            Patient.Job.Item=Use;Patient.Job.Region=Slot;Patient.Job.WoundId=Ticket;
            Sim.Complete(nullptr);TestBody.Project();return true;
        };
        if(!Test(!Give(CareGauze,B::ArmR)&&!Give(CareSeal,B::ShinL)&&!Give(CareBrace,B::ShinL)&&
            Give(CareGauze,B::ShinL)&&Give(CareBrace,B::ArmR),TEXT("severity and site restrict supplies")))return;
        if(!Test(TestBody.Injuries[B::ShinL].Bleed==0&&TestBody.Injuries[B::ArmR].Bleed>.2f&&
            !TestBody.Injuries[B::ArmR].Breaks&&TestBody.Lost(B::ArmL,B::ArmR)==1,TEXT("targeted recovery preserves loss of function and other wounds")))return;
        if(!Test(Give(CareRelief,B::ArmR)&&TestBody.PainLevel()<30&&Patient.Painkiller==120.&&!Give(CareRelief,B::Head),
            TEXT("analgesia masks pain once without replacing lost health")))return;
        if(!Test(Give(CareFlush,B::ArmR)&&!Give(CareFlush,B::ShinL)&&!Give(CareAntibiotic,B::ArmR)&&
            TestBody.Injuries[B::ArmR].Exposure==0&&TestBody.Injuries[B::ArmR].Major==1,
            TEXT("surface cleaning protects one wound but cannot stop the bleed")))return;
        if(!Test(Give(CareSeal,B::ArmR)&&Give(CareTonic,B::ShinL)&&!Give(CareTonic,B::ArmL)&&!Patient.Bleeding(),
            TEXT("bleeding ends without stacking recovery doses")))return;
        for(int J=0;J<76;++J)Sim.Run(4.);
        if(!Test(Patient.Booster==0.&&Patient.Painkiller==0.&&Patient.HP<19.&&Patient.Parts[B::ArmR].Swollen()==0,
            TEXT("timers expire without clearing the critical lock or bypassing protection")))return;
        // Supplemental stock in this isolated practice leg only. Keep the original contents.
        W.Spares.Append({CareGauze,CareGauze,CareBrace,CareRelief,CareSpirit,CareRation,CareSeal,CareFlush,CareTobacco,CareTonic,CareAntibiotic});
        Run->ApplyCargo(W);
        if(!Test(W.Layout.ContainsByPredicate([](const auto& T){return T.Kind==CareGauze;})&&W.AvailableCare(CareGauze)==2,
            TEXT("two independent single-cell supplies in the practice pack")))return;
        Inject(EKeys::Four,true);Advance(895);break;
    }
    case 895:
        if(Elapsed<.34f)return;
        if(!Test(RemedyOpen()&&W.Condition.Obscured()&&!UGameplayStatics::IsGamePaused(this),
            TEXT("wheel cannot inspect hidden wounds")))return;
        Shot(TEXT("wheel-unexamined"));Tap(EKeys::B);Inject(EKeys::Four,false);Advance(64);break;
    case 64:
    {
        const auto Leg=Point(EKeys::F9,FFogBodyState::ShinL);
        if(W.Condition.Obscured()&&!bObserved)
        {
            if(!Test(Leg.X<0&&FFogInjuryView::Local(Run).Edge(true)>0.f&&RemedyDown<0&&W.Activity==EFogActivity::None,
                TEXT("inspection shows peripheral distress but no hidden site controls")))return;
            Shot(TEXT("inspecting"));bObserved=true;
        }
        // The controller publishes the result before DrawHUD builds the next
        // set of hit boxes. Require both the reading and a rendered target.
        if((W.Condition.Obscured()||Leg.X<0)&&Elapsed<3.5f)return;
        if(!Test(!W.Condition.Obscured()&&W.Condition.Sim.S.Inspection>=.999,
            TEXT("one continuous real-time second reveals the examined patient")))return;
        Tap(EKeys::B);Advance(881);break;
    }
    case 881:
    {
        if(!Test(Page==EFogPage::Field&&!W.Condition.Obscured()&&W.Condition.Injuries[FFogBodyState::ArmR].Small>0&&
            W.Condition.Injuries[FFogBodyState::ShinL].Small>0,TEXT("known right arm and left shin injuries stay distinct after B closes")))return;
        int Sites=0;
        for(const auto& Site:W.Condition.Injuries)Sites+=Site.Present();
        if(!Test(Sites==2&&W.Condition.Injuries[FFogBodyState::ArmL].Harm>0,
            TEXT("exactly two wound badges survive systemic blood loss after inspection")))return;
        Shot(TEXT("known-wounds"));Advance();break;
    }
    case 882:
        Tap(EKeys::B);Advance();break;
    case 883:
    {
        const auto Leg=Point(EKeys::F9,FFogBodyState::ShinL);
        if(Leg.X<0&&Elapsed<1.f)return;
        if(!Test(Page==EFogPage::Health&&Regional()&&Leg.X>0&&Drag(Leg,Leg),TEXT("one actual pointer press selects a body region")))return;
        Advance(65);break;
    }
    case 65:
    {
        const auto Seal=Point(EKeys::F10,CareGauze);
        if(!Test(CareSite==FFogBodyState::ShinL&&Seal.X>0&&Drag(Seal,Seal),TEXT("choose a supply independently from the wound")))return;
        Advance();break;
    }
    case 66:
        if(!Test(CarePick==CareGauze&&W.CanUseCare(CarePick,CareSite)&&W.Activity==EFogActivity::None,
            TEXT("selecting a region and item spends nothing while inspecting")))return;
        if(!Test(FMath::IsNearlyEqual(W.Condition.Sim.S.Drain()/60.,.8,1.e-5),TEXT("two minor wounds cost 48 per minute or 0.80 per second")))return;
        Shot(TEXT("care"));Tap(EKeys::Enter);Advance();break;
    case 67:
        if(!Test(W.Activity==EFogActivity::Mend&&W.DressingItem==CareGauze&&W.DressingSite==FFogBodyState::ShinL&&
            W.AvailableCare(CareGauze)==2,TEXT("return to the field begins timed care without early consumption")))return;
        Run->Tag(0,1,EFogZone::Limb,0,1,0,FFogBodyState::ArmR);
        if(!Test(W.Activity==EFogActivity::None&&W.DressingItem<0&&W.AvailableCare(CareGauze)==2&&!Ch->Pose.Aid.bActive&&
            W.Condition.Injuries[FFogBodyState::ShinL].Small>0,TEXT("new contact cancels the active use and the supplies stay put")))return;
        if(!Test(Message.Contains(TEXT("本人"))&&Message.Contains(Label(CareGauze))&&Message.Contains(TEXT("已中断 · 未消耗")),
            TEXT("aborted self treatment identifies the item and is not billed")))return;
        TakeFrame(TEXT("kit09-aid-stopped"));Advance(1067);break;
    case 1067:
        Tap(EKeys::Tab);Advance(68);break;
    case 68:
    {
        const int Pick=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==CareGauze;});
        int Last=INDEX_NONE;
        for(int I=Pick+1;I<W.Layout.Num();++I)if(W.Layout[I].Kind==CareGauze)Last=I;
        if(!Test(Page==EFogPage::Inventory&&Pick>=0&&Last>Pick,TEXT("both physical supplies still visible in bag")))return;
        KitMin=W.Layout[Pick].Cell;KitPeak=W.Layout[Last].Cell;
        const auto P2=Cell(int(KitPeak));
        if(!Test(Drag(P2,P2),TEXT("click the second physical supply")))return;
        Advance();break;
    }
    case 69:
        if(!Test(W.Layout.IsValidIndex(BagPick)&&W.Layout[BagPick].Cell==int(KitPeak),TEXT("exact bag instance selected")))return;
        Tap(EKeys::Enter);Advance();break;
    case 70:
        if(!Test(W.DressingCell==int(KitPeak)&&W.AvailableCare(CareGauze)==2&&W.Activity==EFogActivity::Mend,
            TEXT("treatment binds the clicked cell on the live panel")))return;
        Shot(TEXT("treatment"));Advance();break;
    case 71:
        if(W.Activity!=EFogActivity::None&&Elapsed<5.5f)return;
        if(!Test(W.AvailableCare(CareGauze)==1&&W.Layout.Contains(FFogTile(CareGauze,int(KitMin)))&&
            !W.Layout.Contains(FFogTile(CareGauze,int(KitPeak)))&&W.Condition.Injuries[FFogBodyState::ArmR].Small==1&&
            W.Condition.Injuries[FFogBodyState::ShinL].Small==1,TEXT("only the selected copy and one mark were consumed")))return;
        if(!Test(Message.Contains(TEXT("本人"))&&Message.Contains(Label(CareGauze))&&Message.Contains(TEXT("−1"))&&Message.Contains(TEXT("已完成")),
            TEXT("completed treatment identifies the player and the correct spent dressing")))return;
        TakeFrame(TEXT("kit09-aid-done"));Advance(1071);break;
    case 1071:
        if(!Test(Run->MoveReserve(CareGauze,INDEX_NONE)&&W.Worn.Pouches.Contains(CareGauze),TEXT("physical care supply fits a free quick pouch")))return;
        Tap(EKeys::Tab);Advance(72);break;
    case 72:
    {
        const auto Quick=Point(EKeys::F7,W.Worn.Pouches.IndexOfByKey(CareGauze));
        if(!Test(Quick.X>0&&Drag(Quick,Quick),TEXT("select quick supply through the visible grid")))return;
        Advance();break;
    }
    case 73:
        if(!Test(W.Worn.Pouches.IsValidIndex(ReservePick)&&W.Worn.Pouches[ReservePick]==CareGauze,TEXT("quick selection retains its origin")))return;
        // A carrier change clears cached cell indices. The item under the
        // pointer still has the same resolved cell in the displayed grid.
        if(S.MapId==1)W.Worn.PocketCells.Reset();
        if(!Test(W.Worn.PocketGrid().Tiles.IsValidIndex(ReservePick),TEXT("quick supply survives carrier repack")))return;
        KitMin=W.Worn.PocketGrid().Tiles[ReservePick].Cell;
        Tap(EKeys::Enter);Advance();break;
    case 74:
        if(!Test(W.bFromPocket&&W.DressingCell==int(KitMin)&&W.Activity==EFogActivity::Mend&&W.ActivityTime<Product(CareGauze).Time,
            TEXT("using quick supplies saves time")))return;
        Advance();break;
    case 75:
        if(W.Activity!=EFogActivity::None&&Elapsed<5.5f)return;
        if(!Test(!W.AvailableCare(CareGauze)&&!W.Worn.Pouches.Contains(CareGauze)&&W.Worn.Pouches.Num()==W.Worn.PocketCells.Num()&&
            W.Condition.Injuries[FFogBodyState::ArmR].Small==0&&W.Condition.Injuries[FFogBodyState::ShinL].Small==1,
            TEXT("quick supply removed with its anchor and other injury left alone")))return;
        Tap(EKeys::Four);Advance();break;
    case 76:
        if(!Test(W.Activity==EFogActivity::Mend&&W.DressingSite==FFogBodyState::ShinL&&W.DressingItem==Patch,
            TEXT("emergency shortcut targets the remaining active bleeding")))return;
        Advance();break;
    case 77:
        if(W.Activity!=EFogActivity::None&&Elapsed<5.5f)return;
        if(!Test(W.Condition.Injuries[FFogBodyState::ShinL].Bleed==0&&W.Condition.Injuries[FFogBodyState::ArmR].Breaks==1&&
            W.Activity==EFogActivity::None,TEXT("ordinary kit leaves an unrelated injury for separate care")))return;
        if(!Test(FFogInjuryView::Local(Run).Flow==0.f&&FFogInjuryView::Local(Run).Strain>0.f,
            TEXT("stopping active loss leaves the unresolved injury visible")))return;
        Tap(EKeys::B);Advance();break;
    case 78:
        if(W.Condition.Obscured()&&Elapsed<3.5f)return;
        if(!Test(!W.Condition.Obscured()&&Page==EFogPage::Health&&W.Condition.Injuries[FFogBodyState::ArmR].Breaks==1,
            TEXT("post-treatment inspection confirms the remaining fracture")))return;
        Shot(TEXT("recovery"));Advance(884);break;
    case 884:
        Tap(EKeys::B);Advance();break;
    case 885:
        if(!Test(Page==EFogPage::Field&&!W.Condition.Obscured()&&!W.Condition.Sim.S.Bleeding(),
            TEXT("return to the field with known injuries and no active bleed")))return;
        Shot(TEXT("field-treated"));Advance(886);break;
    case 886:
        KitPeak=W.AvailableCare(CareBrace);KitMin=W.Charge;
        V->CheckClock=S.Elapsed;
        Inject(EKeys::Four,true);Advance();break;
    case 887:
        if(Elapsed<.36f)return;
        if(!Test(RemedyOpen()&&Page==EFogPage::Field&&!UGameplayStatics::IsGamePaused(this)&&
            S.Elapsed-V->CheckClock>.25f&&RemedyItem==INDEX_NONE&&KitPeak==1&&W.Activity==EFogActivity::None,
            TEXT("held first aid opens an unpaused chart without starting a treatment")))return;
        ProbeOrigin=GetControlRotation().Vector();
        InjectLook(85.f,0.f,3);Tap(EKeys::LeftMouseButton);Advance();break;
    case 888:
        if(Elapsed<.2f)return;
        if(!Test(RemedyOpen()&&RemedyItem==CareBrace&&W.QuickCareSite(RemedyItem)==FFogBodyState::ArmR&&
            W.Charge==int(KitMin)&&!bLiveTrigger&&FVector::Dist(GetControlRotation().Vector(),ProbeOrigin)<.002,
            TEXT("wheel points right to brace without shooting or yawing the camera")))return;
        Shot(TEXT("wheel-brace"));Tap(EKeys::MouseScrollDown);Advance();break;
    case 889:
        if(!Test(RemedyItem==CareFlush,TEXT("wheel scroll advances to the next carried item")))return;
        Tap(EKeys::RightMouseButton);Inject(EKeys::Four,false);Advance();break;
    case 890:
        if(!Test(RemedyDown<0&&W.Activity==EFogActivity::None&&W.AvailableCare(CareBrace)==int(KitPeak)&&
            !Ch->bClose&&Page==EFogPage::Field,TEXT("cancel and late release cost nothing and do not aim")))return;
        Inject(EKeys::Four,true);Advance();break;
    case 891:
        if(Elapsed<.35f)return;
        InjectLook(89.f,0.f,3);Advance();break;
    case 892:
        if(!Test(RemedyItem==CareBrace,TEXT("return to the same direction after cancel")))return;
        Inject(EKeys::Four,false);Advance();break;
    case 893:
        if(!Test(W.Activity==EFogActivity::Mend&&W.DressingItem==CareBrace&&W.DressingSite==FFogBodyState::ArmR&&
            W.AvailableCare(CareBrace)==int(KitPeak)&&RemedyDown<0.,TEXT("release uses the same site and reserves until the final frame")))return;
        Advance();break;
    case 894:
        if(!bObserved&&W.Activity==EFogActivity::Mend&&W.ActivityLeft<W.ActivityTime*.45f)
        {
            if(!Test(Ch->Pose.Aid.bActive&&Ch->AidProp&&Ch->AidProp->IsVisible()&&
                Ch->AidProp->GetAttachSocketName()==TEXT("Hand_L")&&Ch->Pose.Sling>.99f,
                TEXT("held rifle slings and left hand carries the actual brace for a right arm")))return;
            Shot(TEXT("field-aid-brace"));bObserved=true;
        }
        if(W.Activity!=EFogActivity::None&&Elapsed<8.f)return;
        if(!Test(bObserved&&!Ch->Pose.Aid.bActive&&W.Activity==EFogActivity::None&&W.AvailableCare(CareBrace)==int(KitPeak)-1&&
            W.Condition.Injuries[FFogBodyState::ArmR].Breaks==0,TEXT("selected brace consumed exactly once on the injured arm")))return;
        Inject(EKeys::Four,true);Advance(896);break;
    case 896:
        if(Elapsed<.35f)return;
        InjectLook(89.f,0.f,3);Advance();break;
    case 897:
        if(!Test(RemedyOpen()&&RemedyItem==CareBrace&&W.QuickCareSite(CareBrace)==INDEX_NONE,
            TEXT("last brace leaves its empty wheel sector and has no eligible target")))return;
        Inject(EKeys::Four,false);Advance();break;
    case 898:
        if(!Test(W.Activity==EFogActivity::None&&W.AvailableCare(CareBrace)==0&&RemedyDown<0,
            TEXT("release on empty dose cannot substitute a different item")))return;
        Advance(79);break;
    case 79:
        Tap(EKeys::Tab);Advance();break;
    case 80:
    {
        if(!Test(Page==EFogPage::Inventory&&!bCaptured&&!UGameplayStatics::IsGamePaused(this),
            TEXT("field bag is not a pause or an invulnerability window")))return;
        const int RemainingRounds=W.Charge,Sent=S.Sent;
        Run->Pulse(0);
        if(!Test(W.Charge==RemainingRounds&&Sent==S.Sent,TEXT("inventory cannot fire the player's gun")))return;
        const float Before=W.Link;
        Run->Tag(0,1,EFogZone::Limb,0,1,INDEX_NONE,FFogBodyState::ArmL);
        if(!Test(W.IsActive()&&W.Link<Before&&W.LastHit==S.Elapsed&&Page==EFogPage::Inventory,
            TEXT("an incoming strike while in Tab affects the actual player")))return;
        V->CheckClock=S.Elapsed;S.Limit=S.Elapsed+.65f;
        Advance();break;
    }
    case 81:
        if(!bObserved&&!S.bEnded)
        {
            const auto Effects=FFogInjuryView::Local(Run);
            if(!Test(Page==EFogPage::Inventory&&W.Condition.Obscured()&&Effects.Impact>.1f&&
                Effects.Edge(true)>.09f&&Effects.Edge(true)<=.31f,TEXT("the live bag shows a bounded new injury response")))return;
            Shot(TEXT("bag-impact"));bObserved=true;
        }
        if(!S.bEnded&&Elapsed<1.2f)return;
        if(!Test(FFogInjuryView::Local(Run).Edge(true)==0.f,TEXT("the report owns its own transition")))return;
        if(!Test(S.bEnded&&W.Outcome==EFogOutcome::Expired&&Page==EFogPage::Resolve&&
            S.Elapsed-V->CheckClock>=.649f&&S.Elapsed-V->CheckClock<.70f&&!H->Dragging()&&V->Ledger.Revision==0,
            TEXT("timeout closes the live bag and resolves the exercise once without a player write")))return;
        EndBench();break;
    }
}
#endif
