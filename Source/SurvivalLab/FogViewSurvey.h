// Editor test only. A screen render signal is a candidate, not proof of recognition.
// Scene captures can include previews. Keep the frame for human comparison.
#pragma once
#if WITH_EDITOR
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"

namespace FogViewSurvey
{
inline void Record(APlayerController& PC, const FString& Frame)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("RidgeAssetView"))) return;
    FString Slot;
    if (!FParse::Value(FCommandLine::Get(), TEXT("RidgeSlot="), Slot) ||
        !(Slot.StartsWith(TEXT("ArtSurvey")) || Slot.StartsWith(TEXT("Cabin_ArtSurvey")) ||
          Slot.StartsWith(TEXT("LineWalk_ArtSurvey")) || Slot.StartsWith(TEXT("CallWalk_ArtSurvey")) ||
          Slot.StartsWith(TEXT("CallEast_ArtSurvey")))) return;
    UWorld* World = PC.GetWorld();
    const auto* Camera = PC.PlayerCameraManager.Get();
    if (!World || !Camera) return;

    const FVector Eye = Camera->GetCameraLocation();
    const FRotator Look = Camera->GetCameraRotation();
    UE_LOG(LogTemp, Display, TEXT("ART_CAMERA %s %.1f %.1f %.1f %.1f %.1f %.1f %.1f"),
        *Frame, Eye.X, Eye.Y, Eye.Z, Look.Pitch, Look.Yaw, Look.Roll, Camera->GetFOVAngle());

    struct FViewStat { int32 Count = 0; double Near = 1.e12; };
    TMap<FString, FViewStat> Recent;
    const double Time = World->GetTimeSeconds();
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->IsHidden()) continue;
        TInlineComponentArray<UPrimitiveComponent*> Parts;
        It->GetComponents(Parts);
        for (const auto* Part : Parts)
        {
            if (!Part || !Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame) continue;
            const double Seen = Part->GetLastRenderTimeOnScreen();
            if (Seen <= 0. || Seen < Time - .16) continue;
            const UObject* Mesh = nullptr;
            if (const auto* SM = Cast<UStaticMeshComponent>(Part)) Mesh = SM->GetStaticMesh();
            if (const auto* SK = Cast<USkeletalMeshComponent>(Part)) Mesh = SK->GetSkeletalMeshAsset();
            const FString Name = Mesh ? Mesh->GetOutermost()->GetName() : Part->GetClass()->GetName();
            if (Mesh && !Name.StartsWith(TEXT("/Game/Ridge/"))) continue;
            auto& Stat = Recent.FindOrAdd(Name);
            ++Stat.Count;
            Stat.Near = FMath::Min(Stat.Near, FMath::Sqrt(Part->Bounds.GetBox().ComputeSquaredDistanceToPoint(Eye)));
        }
    }
    Recent.KeySort([](const FString& A, const FString& B){return A < B;});
    for (const auto& Entry : Recent)
        UE_LOG(LogTemp, Display, TEXT("ART_RECENT %s %s %d %.1f"),
            *Frame, *Entry.Key, Entry.Value.Count, Entry.Value.Near);
}
}
#endif
