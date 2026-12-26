#include "FogRun.h"
#include "FogDistrict.h"
#include "FogSun.h"
#include "RidgeController.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "RidgeRival.h"

namespace Fog
{
    static float Cycle(const FFogRound& S){return 94.f-9.f*S.Level;}
    static float Phase(const FFogRound& S){return FMath::Fmod(S.Elapsed+Cycle(S)-43.f+4*S.Level,Cycle(S));}
    static float Duration(const FFogRound& S){return 12.f+4.f*S.Level;}
    bool Quiet(const FFogRound& S){return Phase(S)<Duration(S);}
    float WeatherChange(const FFogRound& S){return (Quiet(S)?Duration(S):Cycle(S))-Phase(S);}
    float FogFront(const FFogRound& S)
    {
        const float P=Phase(S);
        if(P<Duration(S))return 1;
        return FMath::Max(1-FMath::SmoothStep(Duration(S),Duration(S)+7.f,P),FMath::SmoothStep(Cycle(S)-9.f,Cycle(S),P));
    }
}
void AFogRun::MountStations()
{
    // Boarding components follow the station, leaving the original perimeter intact.
    auto Mesh=[this](const TCHAR* Key,USceneComponent* Parent=nullptr)
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!ensure(Shape))return static_cast<UStaticMeshComponent*>(nullptr);
        auto* Part=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        if(Parent)Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Shape);
        Part->RegisterComponent();
        return Part;
    };
    PrepareNight([&](const TCHAR* Name){return Mesh(Name);});
    if(!R().City())
    {
        // Environmental repairs follow the source level's world origin and
        // deliberately add no collision, navigation, cover or searchable stock.
        Weathering=Mesh(R().MapId==1?TEXT("WearBasin"):TEXT("WearNorth"));
        if(Weathering)Weathering->SetCastShadow(false);
        if(R().MapId==1&&!FitBasinDrains())bMapFault=true;
    }
    // Mechanical parts use each real site's pivot. The mesh for the return
    // car sits over the existing boundary, beyond the player trigger.
    auto Mount=[&](const TCHAR* Name,int Id)
    {
        auto* Part=Mesh(Name);
        if(!Part)return Part;
        const int Yaw=Id==Fog::West?180:Id==Fog::North?-90:Id==Fog::Train?90:0;
        Part->SetWorldLocationAndRotation(Spot(Id),FRotator(0,Yaw,0));
        return Part;
    };
    auto Bumper=[this](USceneComponent* Root,FVector At,FVector Half)
    {
        if(!Root)return;
        auto* Box=NewObject<UBoxComponent>(this,NAME_None,RF_Transient);
        Box->SetupAttachment(Root);
        Box->SetRelativeLocation(At);
        Box->SetBoxExtent(Half);
        Box->SetCanEverAffectNavigation(false);
        Box->CanCharacterStepUpOn=ECB_No;
        Box->SetGenerateOverlapEvents(false);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->RegisterComponent();
    };
    // A single local wheel has +X as its axle. Mount the outside face out,
    // leaving the road surface, running radius and rail gauge independent.
    auto WheelsAt=[&](FFogVehicle& Stop,int Cars)
    {
        if(!Stop.Body.IsValid())return;
        const bool Rail=Stop.IsTrain(),Road=Stop.Kind==FFogVehicle::Coach;
        const double Radius=Rail?44.:Road?46.:30.;
        for(int Car=-Cars;Car<=Cars;++Car)for(int Side:{-1,1})for(int End:{-1,1})
            for(int Bogie=0;Bogie<(Rail?2:1);++Bogie)
            {
                auto* Rim=Mesh(TEXT("RideTyre"),Stop.Body.Get());
                if(!Rim)continue;
                const FVector Pos=Rail?FVector(Car*1560.+End*454.+(Bogie?74.:-74.),Side*133.,45.):
                    Road?FVector(350.+Side*83.,End*178.,47.):FVector(255.+Side*54.,End*280.,31.);
                Rim->SetRelativeLocationAndRotation(Pos,FRotator(0,Rail?Side*90.:Side<0?180.:0.,0));
                Rim->SetRelativeScale3D(FVector(Radius/46.));
                Stop.Wheels.Add(Rim);
            }
    };
    auto DoorsAt=[&](FFogVehicle& Stop)
    {
        for(auto& Leaf:Stop.Door)
            if(auto* Part=Mesh(TEXT("RideLeaf"),Stop.Body.Get()))
            {
                Leaf=Part;
                Part->SetVisibility(false);
            }
    };
    if(R().City())
    {
        auto Service=[&](const TCHAR* Bay,int Gate,bool Road)
        {
            auto* Stand=Mount(Bay,Gate);
            // First riser is outside the last admissible capsule. Nothing on
            // the through street or the adjacent service walk acquires a gate.
            const int Count=Road?3:6;
            for(int Step=0;Step<Count;++Step)
            {
                const double H=(Step+1)*(Road?21.5:104./6.);
                Bumper(Stand,{Road?90.+37*Step:85.+23*Step,0,H*.5},{Road?18.5:11.5,92,H*.5});
            }
            for(double D:{-1.,1.})Bumper(Stand,{138,D*97,53},{60,4,53});
            if(!Road)return;
            if(auto* Wheels=Mount(TEXT("YardLane"),Gate))
            {
                auto& Stop=Ride.Stops[Gate-Fog::West];
                Stop.Body=Wheels;Stop.Kind=FFogVehicle::Coach;

                DoorsAt(Stop);WheelsAt(Stop,0);
                Bumper(Wheels,{350,0,166},{120,317,167});
            }
        };
        if(R().MapId==Fog::Campus)
        {
            // Both vehicles stand along the inside of the wall, pointing
            // down the return lane to the outdoor link, never into the fence.
            Service(TEXT("SchoolPickup"),Fog::West,true);
            Service(TEXT("DockPickup"),Fog::East,true);
            return;
        }
        const bool Hall=R().MapId==Fog::Hall;
        if(!Hall&&R().MapId!=Fog::Tiger)return;
        // The two landings belong to the West Walk, even when viewed from
        // the adjoining bank. Neither adds a second gate or an interaction.
        if(GetNetMode()==NM_Standalone)for(double Y:{-2360.,8520.})
        {
            if(auto* Hull=Mesh(TEXT("BayFerry")))
            {
                Hull->SetWorldLocation(FVector(-6665,Y,0)-Fog::FStreet::QuayDelta(R().MapId));
                const FVector Shift=Fog::FStreet::QuayDelta(R().MapId);
                auto* Chain=Mesh(TEXT("RideChain"));
                auto* Bridge=Mesh(TEXT("RideBridge"));
                if(Chain)Chain->SetWorldLocation(FVector(-5100,Y,0)-Shift);
                if(Bridge)Bridge->SetWorldLocation(FVector(-6192,Y,0)-Shift);
                if(auto* Ramp=Mesh(TEXT("RideSill"),Hull))Ramp->SetRelativeLocation(FVector(0,0,-7.6));
                if(Hall==(Y>0.))
                {
                    auto& Stop=Ride.Stops[0];
                    Stop.Body=Hull;Stop.Kind=FFogVehicle::Ferry;
                    Stop.Chain=Chain;Stop.Bridge=Bridge;
                    DoorsAt(Stop);
                }
                if(auto* Saloon=Mesh(TEXT("ReturnCabin"),Hull))
                    Saloon->SetRelativeLocationAndRotation(FVector(218,0,-7.6),FRotator(0,180,0));
            }
        }
        auto* Pier=Mount(Hall?TEXT("HallDock"):TEXT("TigerDock"),Fog::West);
        const double End=Hall?510.:570.;
        for(double D:{-1.,1.})Bumper(Pier,{End*.5+25,D*156,56},{End*.5-98,5,56});
        Service(Hall?TEXT("HallCourt"):TEXT("TigerRail"),Fog::East,Hall);
        if(auto* Train=Hall?nullptr:Mesh(TEXT("SouthSingle")))
        {
            Train->SetWorldLocationAndRotation(Spot(Fog::East)+FVector(375,0,1),FRotator(0,-90,0));
            auto& Stop=Ride.Stops[1];
            Stop.Body=Train;Stop.Kind=FFogVehicle::Rail;
            DoorsAt(Stop);WheelsAt(Stop,0);
            Bumper(Train,{0,0,160},{742,167,161});
            for(double D:{-1.,1.})Bumper(Train,{D*777,0,180},{36,143,78});
        }
        return;
    }
    for(int Gate=Fog::West;Gate<=Fog::Air;++Gate)
    {
        Mount(TEXT("Checkpoint"),Gate);
        const bool Cabin=Gate<=Fog::East;
        Passes.Add(Mount(Cabin?TEXT("CabinPass"):TEXT("Pass"),Gate));
        Holds.Add(Mount(Cabin?TEXT("CabinHold"):TEXT("Hold"),Gate));
        Frames.Add(Mount(Gate==Fog::Air?TEXT("AirLift"):TEXT("ScanFrame"),Gate));
        if(Gate==Fog::Air)
        {
            AirSignals[0]=Mount(TEXT("AirCall"),Gate);
            AirSignals[1]=Mount(TEXT("AirReady"),Gate);
        }
        if(Gate==Fog::Train)
        {
            // The check line is on solid ground. Never arm boarding on the tracks.
            if(auto* Stop=Mesh(TEXT("SouthStop")))
            {
                Stop->SetWorldLocation(Spot(Gate));
                Bumper(Stop,{0,133,50},{113,15,50});
                Bumper(Stop,{0,224,51},{108,76,52});
                for(int Side:{-1,1})
                {
                    Bumper(Stop,{141.*Side,132,73},{34,20,74});
                    Bumper(Stop,{153.*Side,226,88},{8,79,88});
                }
            }
            if(auto* Carriage=Node(Fog::Shuttle))
            {
                auto& Stop=Ride.Stops[Gate-Fog::West];
                Stop.Body=Carriage->Frame;Stop.Kind=FFogVehicle::Rail;
                WheelsAt(Stop,1);
                for(auto& Leaf:TrainLeaves)Leaf=Mesh(TEXT("SouthLeaf"),Carriage->Frame);
                DoorsAt(Stop);
            }
        }
        if(Gate<=Fog::North)
        {
            const bool Relay=Gate==Fog::North&&!SharedRound;
            auto* Car=Mount(Cabin?TEXT("ReturnCabin"):Relay?TEXT("RelayWalk"):TEXT("ReturnCar"),Gate);
            if(Relay)
            {
                // A turning walkway within the yard rail. No change to the through
                // train line, harbour wall or the painted side of the boarding pad.
                Bumper(Car,{278,280,139},{9,500,143});
                Bumper(Car,{179,-216,139},{107,8,144});
                Bumper(Car,{110,478,139},{9,302,144});
                Bumper(Car,{191,762,140},{97,20,144});
                Bumper(Car,{193,280,293},{99,500,22});
                for(int Sign:{-1,1})Bumper(Car,{109,Sign*169.,135},{36,55,138});
                for(int State=0;State<2;++State)
                {
                    const TCHAR* Aspect=State?TEXT("RelayLive"):TEXT("RelayOff");
                    auto* Sign=Mount(Aspect,Gate);
                    RelaySigns[State]=Sign;
                    if(!Sign)continue;
                    Sign->SetWorldLocation(Spot(Gate)+FVector(0,-34,556));
                    // Repeat the actual gate signal at the power cabinet, even if
                    // a crane or spray hides the approach. The pad reports load.
                    for(double Face:{-32.,32.})if(auto* Copy=Mesh(Aspect,Sign))
                    {
                        Copy->SetWorldTransform(FTransform(FRotator::ZeroRotator,
                            Spot(Fog::Relay)+FVector(Face,0,257),FVector(.29)));
                    }
                    Sign->SetVisibility(State==int(R().RelayBy>=0),true);
                }
            }
            if(Cabin&&Car)
            {
                auto& Stop=Ride.Stops[Gate-Fog::West];
                Stop.Body=Car;Stop.Kind=FFogVehicle::Platform;
                Mesh(TEXT("RidePods"),Car);DoorsAt(Stop);WheelsAt(Stop,0);
            }
            if(Cabin&&!SharedRound)
            {
                // The rear remains inside even the easternmost 339 cm rail. Close
                // both sides and the aisle ends, leaving the E1/E2 bypasses alone.
                Bumper(Car,{321,0,154},{17,244,158});
                Bumper(Car,{242,0,318},{92,244,56});
                for(int Sign:{-1,1})
                {
                    Bumper(Car,{186,Sign*223.,145},{126,27,147});
                    Bumper(Car,{240,Sign*152.,133},{76,41,135});
                }
            }
            for(int Leaf=0;Leaf<2;++Leaf)
            {
                auto* Door=Mount(Cabin||Relay?TEXT("CabinLeaf"):TEXT("RailLeaf"),Gate);
                Leaves.Add(Door);
                if((Cabin&&!SharedRound)||Relay)Bumper(Door,{-79,0,133},{13,55.5,130});
            }
        }
    }
    for(int Id=Fog::Relay;Id<=Fog::Echo;++Id)
    {
        Mount(TEXT("ServiceShell"),Id);
        Meters.Add(Mount(TEXT("ServiceFill"),Id));
    }
    auto* Source=Node(Fog::LineNode(R()));
    if(Source)
    {
        Cradle=Mesh(TEXT("LineCradle"),Source->Frame);
        Clasp=Mesh(TEXT("LineClasp"),Source->Lid);
    }
    Waybill=Mesh(TEXT("PostPack"));
    Lift=Mesh(TEXT("Hauler"));
    Sling=Mesh(TEXT("Winch"));
    Hook=Mesh(TEXT("Spreader"));
    AirTaxi=Mesh(TEXT("Hauler"));
    TaxiLine=Mesh(TEXT("Winch"));
    TaxiHoist=Mesh(TEXT("Spreader"));
    auto Assemble=[&](UStaticMeshComponent* Frame,TArray<TObjectPtr<UStaticMeshComponent>>& Blades)
    {
        if(!Frame)return;
        for(int X:{-1,1})for(int Y:{-1,1})
        {
            if(auto* Fan=Mesh(TEXT("Impeller"),Frame))
            {
                Fan->SetRelativeLocation(FVector(X*98,Y*155,3));
                Blades.Add(Fan);
            }
        }
        Frame->SetVisibility(false,true);
    };
    Assemble(Lift,Fans);
    Assemble(AirTaxi,TaxiFans);
}

void AFogRun::SetUpScene()
{
    for(TActorIterator<AExponentialHeightFog> It(GetWorld());It;++It)Valley=It->FindComponentByClass<UExponentialHeightFogComponent>();
    for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It)
    {
        auto* Light=It->FindComponentByClass<UDirectionalLightComponent>();
        if(!Light)continue;
        if(Light->CastShadows)Sun=Light;
        else Fill=Light;
    }
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)Horizon=It->FindComponentByClass<USkyLightComponent>();
    // Swap only the local world's instances. The practice range keeps its authored sky.
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* Part=It->GetStaticMeshComponent();
        if(!Part||!Part->GetStaticMesh())continue;
        if(Part->GetStaticMesh()->GetFName()==TEXT("SM_AlpineSky"))
        {
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_CoastSky.M_CoastSky"));
            if(ensure(Mat)){Dome=Part;FieldSky=Part->CreateDynamicMaterialInstance(0,Mat);}
        }
        // One instance per world covers only backed architectural glass.
        // Instrument covers and real sight lenses keep their own materials.
        const int32 Window=Part->GetMaterialIndex(TEXT("Glass"));
        if(Window!=INDEX_NONE)
        {
            auto* Sheet=Part->GetMaterial(Window);
            if(Sheet&&Sheet->GetFName()==TEXT("M_SaltGlass"))
            {
                if(!FieldGlazing)FieldGlazing=UMaterialInstanceDynamic::Create(Sheet,this);
                Part->SetMaterial(Window,FieldGlazing);
            }
        }
        const int32 Rock=Part->GetMaterialIndex(TEXT("Peak"));
        if(Rock==INDEX_NONE)continue;
        if(!FarLand)
        {
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_SolarPeak.M_SolarPeak"));
            if(ensure(Mat))FarLand=UMaterialInstanceDynamic::Create(Mat,this);
        }
        if(FarLand)Part->SetMaterial(Rock,FarLand);
    }
#if !UE_BUILD_SHIPPING
    // Camera comparison fixtures share one sun angle. Normal travel and F6
    // resume tests use the live world clock on both sides of the transition.
    if(Local&&Local->bTesting)
    {
        const TCHAR* Args=FCommandLine::Get();
        const bool Kit=FParse::Param(Args,TEXT("RidgeKit"));
        if(Kit)PreviewHour=9.f;
        int32 Hour=-1;
        if((Kit||FParse::Param(Args,TEXT("RidgeVisor"))||FParse::Param(Args,TEXT("RidgeFieldFit"))||FParse::Param(Args,TEXT("RidgeStreet")))&&
            FParse::Param(Args,TEXT("RenderOffscreen"))&&FParse::Value(Args,TEXT("RidgeLightHour="),Hour)&&Hour>=0&&Hour<24)
        {
            PreviewHour=float(Hour);
            UE_LOG(LogTemp,Display,TEXT("FOG_LIGHT_MATCH map=%d hour=%d"),R().MapId,Hour);
        }
    }
#endif
    MountStations();
    LoadFieldSounds();
    UE_LOG(LogTemp,Display,TEXT("FOG_LINE field=%d leg=%d station=%d fans=%d cues=%d lights=%d%d%d fog=%d"),
        R().MapId,R().Line.Leg,R().Line.CacheId,Fans.Num(),FieldSounds.Num(),
        Sun.IsValid(),Fill.IsValid(),Horizon.IsValid(),Valley.IsValid());
}
void AFogRun::SignalCue(const FFogRunner& Source,FName Key,float Volume,float Pitch)const
{
    if(!Source.Id){FieldCue(Key,Volume,Pitch);return;}
    if(!Source.Body.IsValid()||!Player().Body.IsValid())return;
    const auto At=Source.Body->GetActorLocation();
    const float Distance=FVector::Dist(At,Player().Body->GetActorLocation());
    if(Distance>2400)return;
    if(auto* Wave=FieldSounds.FindRef(Key).Get())
    {
        const float Gain=.63f*FMath::Square(1.f-Distance/2400.f);
        UGameplayStatics::PlaySoundAtLocation(this,Wave,At,Volume*Gain,Pitch);
    }
}
void AFogRun::FieldCue(FName Sound,float Volume,float Pitch)const
{
    if(const auto* Ptr=FieldSounds.Find(Sound);Ptr&&Ptr->Get())UGameplayStatics::PlaySound2D(this,Ptr->Get(),Volume,Pitch);
}
void AFogRun::ShowSeal()
{
    if(!Waybill)return;
    const auto& S=R();const auto& L=S.Line;
    const int Id=S.MailCarrier();
    const int Mount=L.bGone?-1:Id>=0?(-20-Id):L.CacheId;
    if(SealMount==Mount)return;
    Waybill->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    Waybill->SetVisibility(false);
    if(Cradle)Cradle->SetVisibility(Mount==Fog::LineNode(S));
    if(Clasp)Clasp->SetVisibility(Mount==Fog::LineNode(S));
    if(L.bGone){SealMount=Mount;return;}
    if(Id>=0)
    {
        if(!S.Runners[Id].Body.IsValid())return;
        const auto* Ch=S.Runners[Id].Body.Get();
        auto* Skel=Ch->GetMesh();
        if(!Skel||!Skel->GetSkeletalMeshAsset())return;
        const FName Bone(TEXT("Pack"));
        const auto& Ref=Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
        int Index=Ref.FindBoneIndex(Bone);
        if(Index<0)return;
        FTransform Rest=FTransform::Identity;
        while(Index!=INDEX_NONE)
        {
            Rest=Rest*Ref.GetRefBonePose()[Index];
            Index=Ref.GetParentIndex(Index);
        }
        const FTransform Seat(FRotator(-4,0,0),Ch->IsSilver()?FVector(-33,0,117):FVector(-36,0,114));
        Waybill->AttachToComponent(Skel,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Bone);
        Waybill->SetRelativeTransform(Seat.GetRelativeTransform(Rest));
    }
    else
    {
        const auto* Stop=Node(L.CacheId);
        if(!Stop)return;
        if(L.CacheId>=Fog::FirstDrop)
            Waybill->SetWorldLocationAndRotation(Stop->GetActorLocation()+FVector(0,0,10.3f+6.35f*FMath::Min(3,S.Cache(L.CacheId)->Contents.Num())),FRotator(0,5,0));
        else
        {
            Waybill->AttachToComponent(Stop->Frame,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
            Waybill->SetRelativeLocationAndRotation(FVector(-40,0,30.9f),FRotator::ZeroRotator);
        }
    }
    Waybill->SetVisibility(true);
    SealMount=Mount;
}
void AFogRun::SkyTravel(float Dt)
{
    if(!Lift||!Sling||!Hook)return;
    const auto& S=R();
    const float T=S.Elapsed;
    const float Arrival=S.SupplyWave==0?-100.f:S.SupplyWave==1?80.f:S.SupplyWave==2?172.f:282.f;
    const bool Depart=T>=Arrival&&T<Arrival+11.f;
    const float Remaining=S.SupplyAt-T;
    const bool Approach=S.SupplyWave<3&&Remaining>0&&Remaining<=13;
    const float Offset=T-S.AirAt;
    const bool Called=S.AirAt>=0;
    const bool Pickup=Called&&Offset>=-11.f&&Offset<47.f;
    const bool InPosition=Called&&Offset>=0.f&&Offset<38.f;
    if(AirSignals[0])AirSignals[0]->SetVisibility(Called&&Offset<0.f);
    if(AirSignals[1])AirSignals[1]->SetVisibility(InPosition);
    if(TaxiLine)TaxiLine->SetVisibility(Pickup);
    if(TaxiHoist)TaxiHoist->SetVisibility(Pickup);
    const bool Fly=Approach||Depart||T<12;
    if(!AirTaxi)return;
    if(AirTaxi->IsVisible()!=Pickup)AirTaxi->SetVisibility(Pickup,true);
    if(Lift->IsVisible()!=Fly)Lift->SetVisibility(Fly,true);
    Sling->SetVisibility(Approach||Depart);
    Hook->SetVisibility(Approach||Depart);
    if(!Fly&&!Pickup)
    {
        if(IsValid(RotorSound)){RotorSound->Stop();RotorSound=nullptr;}
        return;
    }
    FVector P=Lift->GetComponentLocation();
    float Bank=0,Pitch=0;
    if(Pickup)
    {
        // Arrival windows are independent. Never move a pickup away to serve a drop.
        const auto Dock=Spot(Fog::Air);
        // Come to a stop before paying out. Cross the beam only after reeling in.
        const float In=FMath::SmoothStep(3.f,11.f,-Offset),Out=FMath::SmoothStep(40.6f,47.f,Offset);
        const FVector Taxi=Dock+FVector(7100*In-4600*Out,5510*(Out+In),760+1510*(Out+In)+6*FMath::Sin(T*1.73f));
        AirTaxi->SetWorldLocationAndRotation(Taxi,FRotator(0,180,8*FMath::Sin(PI*In)));
        if(TaxiLine&&TaxiHoist)
        {
            // The forward lug is over the open apron, clear of the scanner at X=-69.
            const FVector Lug=AirTaxi->GetComponentTransform().TransformPosition(FVector(108,0,-47));
            const float Feed=FMath::SmoothStep(-3.f,0.f,Offset)*(1.f-FMath::SmoothStep(38.f,40.6f,Offset));
            const FVector Rest=Dock+FVector(-123,2.2*FMath::Sin(T*1.25f),246+1.4*FMath::Sin(T*1.73f));
            const FVector Hoist=FMath::Lerp(Lug-FVector(0,0,55),Rest,Feed);
            const FVector Cable=Lug-Hoist-FVector(0,0,24);
            TaxiHoist->SetWorldLocationAndRotation(Hoist,FRotator(0,180,0));
            TaxiLine->SetWorldLocationAndRotation(Lug,FRotationMatrix::MakeFromZ(Cable).ToQuat());
            TaxiLine->SetWorldScale3D(FVector(1,1,Cable.Size()/100.));
        }
    }
    float Heading=0;
    if(Approach||Depart)
    {
        const float Out=T-Arrival;
        const float Raise=FMath::SmoothStep(0.f,3.9f,Out);
        const float Accelerate=FMath::SmoothStep(4.f,12.f,Out);
        const float Final=FMath::SmoothStep(6.f,13.f,Remaining);
        const auto* Former=Depart?S.Cache(S.NextFocus):nullptr;
        const FVector Load=Approach&&Parcel?Parcel->GetActorLocation():Former?Former->Position:SupplyLocation();
        P=Approach?SupplyLocation()+FVector(-7300*Final,0,1380+740*Final):
            Load+FVector(9280*Accelerate,0,1380+735*Accelerate);
        // Exit between the fairlead rollers. The four shoes sit 32.5 cm
        // below the spreader pivot and the case rim is 71.6 cm above ground.
        const FVector A=P-FVector(0,0,70.9);
        const FVector Seated=Load+FVector(0,0,71.6+32.5);
        const FVector B=Approach?Seated:FMath::Lerp(Seated,A-FVector(0,0,61),double(Raise));
        Hook->SetWorldLocation(B);
        const auto Axis=A-(B+FVector(0,0,24)); // rope socket, below its top lip
        Sling->SetWorldLocationAndRotation(A,FRotationMatrix::MakeFromZ(Axis.GetSafeNormal()).ToQuat());
        Sling->SetWorldScale3D(FVector(1,1,FMath::Max(.005,Axis.Size()/100.)));
    }
    else if(Fly)
    {
        const float U=FMath::Clamp(T/12.f,0.f,1.f);
        P=FVector(-2050+12200*U,810-1860*FMath::Sin(PI*U),1060+1070*U);
        Heading=-24*FMath::Cos(PI*U);Bank=-12*FMath::Sin(PI*U);Pitch=-5;
    }
    if(Fly)Lift->SetWorldLocationAndRotation(P,FRotator(Pitch,Heading,Bank));
    BladeAngle=FMath::Fmod(BladeAngle+Dt*(850+55*FMath::Sin(T*3)),360.f);
    if(Fly)for(int I=0;I<Fans.Num();++I)
        Fans[I]->SetRelativeRotation(FRotator(0,(I==0||I==3?1:-1)*BladeAngle+I*17,0));
    if(Pickup)for(int I=0;I<TaxiFans.Num();++I)
        TaxiFans[I]->SetRelativeRotation(FRotator(0,(I==0||I==3?1:-1)*BladeAngle+I*23,0));
    const auto Ear=Player().Body->GetActorLocation();
    const float NearFly=Fly?float(FVector::Dist(P,Ear)):6500.f;
    const float NearTaxi=Pickup?float(FVector::Dist(AirTaxi->GetComponentLocation(),Ear)):6500.f;
    const float Proximity=FMath::Clamp(1.f-FMath::Min(NearFly,NearTaxi)/6500.f,0.f,1.f);
    if(Proximity>0&&!IsValid(RotorSound))
        if(auto* Wave=FieldSounds.FindRef(TEXT("lift")).Get())
            RotorSound=UGameplayStatics::SpawnSound2D(this,Wave,.001f,.92f,0.f,nullptr,false,true);
    if(IsValid(RotorSound))
    {
        RotorSound->SetVolumeMultiplier(.205f*Proximity*Proximity);
        RotorSound->SetPitchMultiplier(.84f+.23f*Proximity);
    }
}
void AFogRun::UpdateStations(float Dt)
{
    const auto& S=R();
    const auto& W=Player();
    const auto& Line=S.Line;
    for(int I=0;I<Passes.Num();++I)
    {
        const int Gate=Fog::West+I;
        if(Ride.Index==I)continue;
        const bool Pass=GateReady(Gate,W);
        const bool Waiting=W.Exit==Gate&&Pass;
        const float Fraction=Waiting?FMath::Clamp(W.Waiting/GateTime(Gate),0.f,1.f):0.f;
        if(auto* Part=Passes[I].Get();Part&&Part->IsVisible()!=Pass)Part->SetVisibility(Pass);
        if(auto* Part=Holds[I].Get();Part&&Part->IsVisible()==Pass)Part->SetVisibility(!Pass);
        if(auto* Part=Frames[I].Get())
        {
            if(Part->IsVisible()!=Waiting)Part->SetVisibility(Waiting);
            if(Waiting)Part->SetWorldLocation(Spot(Gate)+Part->GetForwardVector()*FMath::Lerp(-132.f,Gate==Fog::Air?96.f:182.f,Fraction));
        }
        if(Gate>Fog::North)continue;
        const bool Cabin=Gate<=Fog::East;
        const bool Relay=Gate==Fog::North&&!SharedRound;
        // The relay powers the gate for everyone. Cargo and consent govern
        // only the individual departure ring and never close the passage.
        if(Relay)for(int State=0;State<2;++State)
        {
            auto* Sign=RelaySigns[State].Get();
            const bool Live=State==int(S.RelayBy>=0);
            if(Sign&&Sign->IsVisible()!=Live)Sign->SetVisibility(Live,true);
        }
        float Gap=Relay?(S.RelayBy>=0?85.f:0.f):
            (Cabin?FMath::SmoothStep(.12f,.36f,Fraction):FMath::SmoothStep(.58f,.978f,Fraction))*85.f;
        const float Previous=DoorGap[I];
        if(Cabin&&Gap<Previous)
        {
            // Interlock only after opening. A cancelled trip stops instantly,
            // but passengers can walk out without a shutter clipping them.
            for(const auto& Rider:S.Runners)if(Rider.Body.IsValid()&&Rider.IsActive())
            {
                const FVector P=Rider.Body->FootPoint()-Spot(Gate);
                const double X=Gate==Fog::West?-P.X:P.X;
                if(X>118.&&X<311.&&FMath::Abs(P.Y)<110.&&FMath::Abs(P.Z)<247.)
                {
                    Gap=Previous;
                    break;
                }
            }
        }
        DoorGap[I]=Previous<0.f?Gap:FMath::FInterpConstantTo(Previous,Gap,Dt,132.f);
        if(Previous>=0&&Previous==DoorGap[I])continue;
        if(Previous<=0&&Gap>0)FieldCue(TEXT("door"),.39f);
        for(int Index=0;Index<2;++Index)if(auto* Part=Leaves[2*I+Index].Get())
        {
            const float Side=(Index==0?-1.f:1.f)*(55.8f+DoorGap[I]);
            Part->SetWorldLocation(Spot(Gate)+Part->GetForwardVector()*(Relay?213.f:260.f)+Part->GetRightVector()*Side);
        }
    }
    for(int I=0;I<Meters.Num();++I)if(auto* Meter=Meters[I].Get())
    {
        const int Id=I+Fog::Relay;
        float FillRatio=Id==Fog::Relay?float(S.RelayBy>=0):Id==Fog::Dispatch?float(W.Order>=1):
            Id==Fog::Receipt?float(W.Order==2):S.Decode/12.f;
        if(Id==Fog::LineJob(Line.Leg).Desk&&Line.bCheckIn&&(Id!=Fog::Echo||S.Decode>=12.f))
            FillRatio=Line.Charge/4.f;
        const bool Live=FillRatio>.005f;
        if(Meter->IsVisible()!=Live)Meter->SetVisibility(Live);
        if(Live&&FMath::Abs(Meter->GetComponentScale().Y-FillRatio)>.001)
            Meter->SetWorldScale3D(FVector(1,FillRatio,1));
    }
}
void AFogRun::AnimateScene(float Dt)
{
    const auto& S=R();
    if(!S.City()){ShowSeal();SkyTravel(Dt);UpdateStations(Dt);}
    if(!bArrivalSound&&S.TrainAt>0&&S.Elapsed>=S.TrainAt-7.1f)
    {
        bArrivalSound=true;
        if(S.Elapsed<S.TrainAt)FieldCue(TEXT("rail"),.25f);
    }
    const float Blend=Fog::FogFront(S);
    float Hour=Voyage->CoastHour();
#if !UE_BUILD_SHIPPING
    if(PreviewHour>=0.f)Hour=PreviewHour;
#endif
    const FFogSun Tide(Hour);
    // Darkness and incoming fog affect acquisition and firing by the same measure.
    for(const auto& Entry:S.Runners)
        if(auto* AI=Entry.Pilot.Get();AI&&Entry.IsActive())
            AI->SightRadius=(2200+AI->SkillRank*260)*(1.f-.46f*Blend)*FMath::Lerp(.72f,1.f,Tide.Day);
    if(!ShoreEffects.IsEmpty())
    {
        const FLinearColor CoastState(S.Elapsed,Tide.Day,Blend);
        for(const auto& Effect:ShoreEffects)Effect->SetVectorParameterValue(TEXT("CoastState"),CoastState);
    }
    if(Hour==SolarHour&&FMath::Abs(SceneBlend-Blend)<.022f)return;
    SolarHour=Hour;
    LightWatch(Tide.Day);
    SceneBlend=Blend;
    const bool Wet=S.MapId==1;
    const float Grey=FMath::Min(.98f,(Wet?.29f:0.f)+.28f*S.Level+.89f*Blend);
    if(FieldSky)
    {
        FieldSky->SetVectorParameterValue(TEXT("SolarVector"),Tide.Direction());
        FieldSky->SetScalarParameterValue(TEXT("CoastCloud"),Grey);
        FieldSky->SetVectorParameterValue(TEXT("CoastalLight"),Tide.SkyColor()*(1.f-.42f*Grey));
    }
    if(Wet)
    {
        for(const auto& Channel:WaterSkin)if(auto* Surface=Channel.Get())
        {
            Surface->SetVectorParameterValue(TEXT("SolarVector"),Tide.Direction());
            Surface->SetScalarParameterValue(TEXT("CoastCloud"),Grey);
        }
    }
    if(FieldGlazing)
    {
        FieldGlazing->SetVectorParameterValue(TEXT("SolarVector"),Tide.Direction());
        FieldGlazing->SetScalarParameterValue(TEXT("CoastCloud"),Grey);
    }
    if(FarLand)
    {
        FarLand->SetVectorParameterValue(TEXT("CoastalLight"),Tide.LandColor());
        FarLand->SetVectorParameterValue(TEXT("SolarVector"),Tide.Direction());
        FarLand->SetScalarParameterValue(TEXT("CoastCloud"),Grey);
    }
    // The non-shadowing sky fill represents open air. Attenuate that bounce
    // inside the roof perimeter, with a continuous falloff through the lobby.
    // Leave sunlight entering through the actual door and AI sight unchanged.
    float Shelter=S.MapId==Fog::Lab?1.f:0.f;
    if(S.MapId==Fog::Hall&&Player().Body.IsValid())
    {
        const FVector Eye=Player().Body->GetActorLocation()-S.StreetBase();
        const double Depth=FMath::Min3(Eye.X+370.,5260.-Eye.X,1800.-FMath::Abs(Eye.Y));
        Shelter=FMath::SmoothStep(-92.,795.,Depth);
        if(Eye.Z<-60.&&Eye.X>2500.&&Eye.X<5200.&&FMath::Abs(Eye.Y)<250.)Shelter=1.f;
    }
    if(Player().Body.IsValid()&&S.BetweenWards(Player().Body->FootPoint()))Shelter=1.f;
    const float Bounce=1.f-Shelter*FMath::Lerp(.37f,.83f,Tide.Day);
    if(auto* Key=Sun.Get())
    {
        Key->SetWorldRotation(Tide.LightRotation());
        const auto SunTint=FMath::Lerp(FLinearColor(1,.865f,.69f),FLinearColor(.69f,.84f,.96f),Grey);
        Key->SetLightColor(Tide.KeyColor(SunTint));
        Key->SetIntensity((5.21f-3.98f*Grey)*Tide.Direct);
    }
    if(auto* Light=Fill.Get())
    {
        Light->SetIntensity(Bounce*(.95f-.44f*Grey)*FMath::Lerp(S.City()?.36f:Wet?.32f:.281f,1.f,Tide.Day));
        const auto Ambient=FMath::Lerp(FLinearColor(.41f,.67f,.90f),FLinearColor(.42f,.72f,.78f),Grey);
        Light->SetLightColor(FMath::Lerp(Ambient,Tide.Twilight({.41f,.58f,.76f},{.49f,.43f,.61f}),Tide.Dusk));
    }
    if(auto* Sky=Horizon.Get())Sky->SetIntensity(Bounce*(.64f+.16f*Grey)*FMath::Lerp(S.City()?.46f:Wet?.395f:.36f,1.f,Tide.Day));
    if(auto* Air=Valley.Get())
    {
        Air->SetFogDensity(.021f+Grey*.017f+Blend*.224f);
        Air->SetFogInscatteringColor(Tide.MistColor()*FMath::Lerp(FLinearColor(.417f,.524f,.58f),FLinearColor(.192f,.31f,.345f),Grey));
        Air->SetStartDistance(1230.f-875.f*Blend);
        Air->SetFogMaxOpacity(.92f);
        Air->SetDirectionalInscatteringExponent(12.f);
        Air->SetDirectionalInscatteringColor(Tide.MistColor()*FMath::Lerp(FLinearColor(.29f,.165f,.10f),FLinearColor(.027f,.06f,.068f),Grey));
    }
    if(IsValid(AirSound))AirSound->SetVolumeMultiplier(.044f+Grey*.07f+Blend*.052f);
}
