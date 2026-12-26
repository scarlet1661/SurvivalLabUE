#include "FogHallDeck.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "Components/SpotLightComponent.h"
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
        // Only the persistent hall host owns the trim. The street, quay, court
        // and laboratory can all stream it at a different world offset.
        for(const TCHAR* Asset:{TEXT("/Game/Ridge/Field/SM_HallRegister.SM_HallRegister"),
                               TEXT("/Game/Ridge/Field/SM_HallSump.SM_HallSump"),
                               TEXT("/Game/Ridge/Field/SM_HallGallery.SM_HallGallery")})
        {
            auto* Detail=LoadObject<UStaticMesh>(nullptr,Asset);
            if(!Detail){UE_LOG(LogTemp,Warning,TEXT("HALL_FINISH missing %s"),Asset);continue;}
            auto* Part=NewObject<UStaticMeshComponent>(Host,NAME_None,RF_Transient);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetupAttachment(M);
            Part->SetStaticMesh(Detail);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->ComponentTags.Add(TEXT("HallLining"));
            Part->RegisterComponent();
        }
        for(const FVector& P:Lamps)
        {
            const bool Stair=P.X< -400;
            const bool Wall=Stair&&P.Y< -880&&P.Y> -1350;
            auto* L=NewObject<USpotLightComponent>(Host,NAME_None,RF_Transient);
            L->SetMobility(EComponentMobility::Movable);
            // Short, downward pools. West stair sconces stop at their own
            // flight, upper tubes stop short of the room below.
            L->SetCastShadows(Stair&&!Wall);
            L->SetLightColor(Stair?FLinearColor(.89f,.96f,1.f):FLinearColor(1.f,.87f,.68f));
            L->SetIntensityUnits(ELightUnits::Candelas);
            L->SetIntensity(Wall?(P.X > -612. ? 24.f : 13.f):Stair?68.f:185.f);
            L->SetAttenuationRadius(Wall?187.f:Stair?414.f:372.f);
            L->SetInnerConeAngle(Wall?34.f:Stair?35.f:48.f);
            L->SetOuterConeAngle(Wall?63.f:Stair?62.f:70.f);
            L->SetSourceRadius(8.f);
            L->SetSourceLength(Wall?24.f:74.f);
            L->SetSpecularScale(.33f);
            const FVector Direction(Wall?(P.X> -612.? .34:-.34):0.,0.,-1.);
            L->SetWorldLocationAndRotation(Offset+P,Direction.Rotation());
            L->ComponentTags.Add(TEXT("DispatchTube"));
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
