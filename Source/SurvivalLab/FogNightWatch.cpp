#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

void AFogRun::PrepareNight(TFunctionRef<UStaticMeshComponent*(const TCHAR*)> Make)
{
    auto Lamp=[this](FVector At,FVector Aim,FLinearColor Colour)
    {
        auto* Part=NewObject<USpotLightComponent>(this,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetWorldLocationAndRotation(At,Aim.Rotation());
        Part->SetCastShadows(false);
        Part->SetSourceRadius(9.f);
        Part->SetOuterConeAngle(53.f);
        Part->SetInnerConeAngle(21.f);
        Part->SetAttenuationRadius(745.f);
        Part->SetIntensityUnits(ELightUnits::Candelas);
        Part->SetLightColor(Colour);
        Part->SetIntensity(0);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        YardLamps.Add(Part);
    };
    // The downward hood on each exit is 383 cm above the gate centre.
    for(int32 Gate=Fog::West;Gate<=Fog::Air;++Gate)
    {
        const FVector Back=Gate==Fog::West?FVector(1,0,0):Gate==Fog::North?FVector(0,1,0):
            Gate==Fog::Train?FVector(0,-1,0):FVector(-1,0,0);
        Lamp(Spot(Gate)+FVector(0,0,367)+Back*7.,Back*.42-FVector::UpVector,{.57f,.93f,1.f});
    }
    if(R().MapId!=1)return;
    // Positions correspond to the existing luminaires in Tools/basin.py.
    for(double Y:{-1330.,1340.})
        for(int Side:{-1,1})
            Lamp({3480.+194*Side,Y,483},{0.,0.,-1.},{1.f,.72f,.45f});
    for(int X:{-1,1})for(int Y:{-1,1})
        Lamp({820.*X,1010.*Y,408},{-.23*X,-.50*Y,-1.},{1.f,.68f,.37f});

    // The original shore faces the ship. The basin sees it from the west
    // across the eastern channel. Transform the entire site, including the
    // split tank and its plumes, as one assembly. Water is at -19 cm.
    // Keep the split tank in the open strip between the poplar crowns.
    constexpr double Scale=1.32;
    const FTransform Spit(FRotator(0,90,0),FVector(9940.-28492.*Scale,550.+3050.*Scale,1150.*Scale-19.),FVector(Scale));
    auto Set=[&](const TCHAR* Key,FVector At=FVector::ZeroVector,double Yaw=0.,double Size=1.)
    {
        auto* Part=Make(Key);
        if(!ensure(Part))return Part;
        Part->SetCastShadow(false);
        Part->SetWorldTransform(FTransform(FRotator(0,Yaw,0),At,FVector(Size))*Spit);
        ShoreParts.Add(Part);
        return Part;
    };
    if(auto* Shore=Set(TEXT("CabinCoast06"));Shore&&FarLand)Shore->SetMaterialByName(TEXT("Peak"),FarLand);
    Set(TEXT("CabinTank06"),{-4300,-28396.91,-871.38},180.);
    Set(TEXT("CabinTank06"),{-1950,-28522.41,-1100},153.,400./520.);
    for(const TCHAR* Key:{TEXT("CabinFire06"),TEXT("CabinSmoke06")})
        if(auto* Part=Set(Key))
        {
            if(ShoreEffects.IsEmpty())Part->SetTranslucentSortPriority(1);
            auto* Effect=Part->CreateDynamicMaterialInstance(0);
            if(ensure(Effect))ShoreEffects.Add(Effect);
        }
}

void AFogRun::LightWatch(float Day)
{
    const float Night=1.f-FMath::SmoothStep(.07f,.94f,Day);
    for(int32 Idx=0;Idx<YardLamps.Num();++Idx)
    {
        auto* Lamp=YardLamps[Idx].Get();
        const float Strength=Idx<=Fog::Air-Fog::West?96.f:36.f;
        Lamp->SetIntensity(Night*Strength);
        if(Lamp->IsVisible()!=(Night>.001f))Lamp->SetVisibility(Night>.001f);
    }
}

// Never reveal a rival or a teammate through cover. A free-look camera
// must not be able to identify someone the character cannot see.
bool AFogRun::CrewMarker(const FFogRunner& Observer,const FFogRunner& Subject,const FVector& Eye,FVector& Out)const
{
    if(!Observer.IsActive()||!Subject.IsActive()||!Observer.Together(Subject)||
       !Observer.Body.IsValid()||!Subject.Body.IsValid())return false;
    auto* Peer=Subject.Body.Get();
    const auto Head=Peer->FieldEye();
    const double Limit=1900.-850.*Fog::FogFront(R());
    if(FVector::DistSquared(Head,Eye)>Limit*Limit)return false;
    FHitResult Obstruction;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FogCrewLight),false,Observer.Body.Get());
    if(GetWorld()->LineTraceSingleByChannel(Obstruction,Eye,Head,ECC_Visibility,Query)&&
       Obstruction.GetActor()!=Peer)return false;
    Out=Head+FVector(0,0,30);
    return true;
}
