#include "FogHallDeck.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"

namespace FogHall
{
    struct FPart{FVector Center,Half;};
    #include "FogHallFit.inl"

    // The chunk holding the ten old upper rows persists while the shell below
    // swaps between the west, school and B1 openings. Mount on that chunk only.
    bool Fit(ULevel& Level,FVector Offset)
    {
        TArray<AStaticMeshActor*,TInlineAllocator<10>> Rows;
        for(auto& Entry:Level.Actors)
        {
            auto* A=Cast<AStaticMeshActor>(Entry.Get());
            if(!IsValid(A))continue;
            if(A->ActorHasTag(TEXT("DispatchUpper")))return true;
            const FVector P=A->GetActorLocation()-Offset;
            if(FMath::Abs(P.Z-428.)>.5||FMath::Abs(FMath::Abs(P.Y)-1180.)>.5||P.X<509.||P.X>4183.)continue;
            const UStaticMesh* M=A->GetStaticMeshComponent()->GetStaticMesh();
            if(M&&M->GetFName()==TEXT("SM_StreetRow"))Rows.Add(A);
        }
        if(Rows.Num()!=10)
        {
            UE_LOG(LogTemp,Error,TEXT("HALL_DECK expected ten rows, got %d at %s"),Rows.Num(),*Offset.ToString());
            return false;
        }
        auto* Top=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_HallUpper.SM_HallUpper"));
        if(!Top)return false;
        auto* Host=Rows.Pop();
        auto* M=Host->GetStaticMeshComponent();
        M->SetMobility(EComponentMobility::Movable);
        Host->SetActorTransform(FTransform(Offset));
        if(!M->SetStaticMesh(Top))return false;
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FActorSpawnParameters Params;
        Params.OverrideLevel=&Level;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.bDeferConstruction=true;
        for(const auto& Part:Parts)
        {
            const FTransform Pose(Offset+Part.Center);
            auto* B=Level.GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,Params);
            if(!B)return false;
            B->HalfSize=Part.Half;B->Lane=INDEX_NONE;
            B->FinishSpawning(Pose);
        }
        for(const FVector& P:Lamps)
        {
            auto* L=NewObject<UPointLightComponent>(Host,NAME_None,RF_Transient);
            L->SetMobility(EComponentMobility::Movable);
            L->SetCastShadows(false);
            L->SetLightColor(FLinearColor(.93f,.96f,.88f));
            L->SetIntensity(P.X< -400?1250.f:2590.f);
            L->SetAttenuationRadius(P.X< -400?458.f:704.f);
            L->SetSourceRadius(16.f);
            L->SetWorldLocation(Offset+P);
            L->RegisterComponent();
        }
        for(auto* A:Rows)
        {
            A->SetActorEnableCollision(false);
            A->SetActorHiddenInGame(true);
            A->GetStaticMeshComponent()->UnregisterComponent();
        }
        Host->Tags.Add(TEXT("DispatchUpper"));
        UE_LOG(LogTemp,Display,TEXT("HALL_DECK located %s"),*Offset.ToString());
        return true;
    }
}
