#include "FogRun.h"
#include "RidgeSession.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace FogSchool
{
    struct FPart{FVector Center,Half;};
    #include "FogSchoolFit.inl"
}

// Mount in the chunk that owns the school, regardless of the chosen start.
// Swapping only an apron on the levee and court links must not add a second wing.
bool AFogRun::FitSchool(ULevel& Chunk,FVector Origin)
{
    for(auto& Entry:Chunk.Actors)
        if(Entry&&Entry->ActorHasTag(TEXT("SchoolWing")))return true;
    auto* Wing=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_SchoolWing.SM_SchoolWing"));
    if(!Wing)return false;
    FActorSpawnParameters Params;
    Params.OverrideLevel=&Chunk;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Host=GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FTransform(Origin),Params);
    if(!Host)return false;
    auto* M=Host->GetStaticMeshComponent();
    M->SetMobility(EComponentMobility::Movable);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(!M->SetStaticMesh(Wing))return false;
    Params.bDeferConstruction=true;
    for(const auto& Part:FogSchool::Parts)
    {
        const FTransform Pose(Origin+Part.Center);
        auto* Wall=GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,Params);
        if(!Wall)return false;
        Wall->HalfSize=Part.Half;
        Wall->Lane=INDEX_NONE;
        Wall->FinishSpawning(Pose);
    }
    for(const auto& P:FogSchool::Lamps)
    {
        auto* Light=NewObject<UPointLightComponent>(Host,NAME_None,RF_Transient);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetLightColor(P.Z<430?FLinearColor(.84f,.96f,1.f):FLinearColor(1.f,.939f,.813f));
        Light->SetIntensity(4840.f);
        Light->SetAttenuationRadius(738.f);
        Light->SetSourceRadius(24.f);
        Light->SetWorldLocation(Origin+P);
        Light->RegisterComponent();
    }
    FitShopDoor(*Host,FTransform(Origin+FVector(2650,-1600,432)),SchoolDoor,Fog::Campus,true);
    if(bMapFault)return false;
    Host->Tags.Add(TEXT("SchoolWing"));
    UE_LOG(LogTemp,Display,TEXT("SCHOOL_WING at %s"),*Origin.ToString());
    return true;
}
