#include "FogEdge.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

// Use measured ground-floor backings, never a skyline proxy. The open shops
// keep their original disabled backing as a datum for the upper floors.
bool FogEdge::Fit(ULevel& Chunk)
{
    TArray<FVector,TInlineAllocator<24>> Rows;
    for(const auto& Entry:Chunk.Actors)
    {
        auto* B=Cast<ARidgeBarrier>(Entry.Get());
        if(!IsValid(B))continue;
        if(B->ActorHasTag(TEXT("WallJoint")))return true;
        if(B->HalfSize.Equals(FVector(396,440.5,560),.5)&&FMath::Abs(B->GetActorForwardVector().Y)>.999)
            Rows.Add(B->GetActorLocation());
    }
    FActorSpawnParameters Params;
    Params.OverrideLevel=&Chunk;
    Params.bDeferConstruction=true;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    UStaticMesh* Cover=nullptr;
    for(const FVector& P:Rows)for(const FVector& Q:Rows)
    {
        // 910 cm in the market and 918 cm in the outer districts. No
        // extension across yards, cross-streets or wider alleys.
        const FVector D=Q-P;
        if(FMath::Abs(D.Y)>.5||FMath::Abs(D.Z)>.5||
           (FMath::Abs(D.X-910.)>.5&&FMath::Abs(D.X-918.)>.5))continue;
        if(!Cover)Cover=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_BlockSeal.SM_BlockSeal"));
        if(!Cover)return false;
        const FTransform Pose((P+Q)*.5);
        auto* Joint=Chunk.GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,Params);
        if(!Joint)return false;
        Joint->HalfSize=FVector((D.X-881.)*.5+1.,396,560);
        Joint->Tags.Add(TEXT("WallJoint"));
        Joint->FinishSpawning(Pose);
        auto* Skin=NewObject<UStaticMeshComponent>(Joint);
        Skin->SetupAttachment(Joint->Shape);
        Skin->SetMobility(EComponentMobility::Static);
        Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Skin->SetRelativeLocation(FVector(0,0,-560));
        if(!Skin->SetStaticMesh(Cover))return false;
        Skin->RegisterComponent();
        if(!Skin->IsRegistered())return false;
    }
    return true;
}
