#pragma once
#include "CoreMinimal.h"
#include "ClinicSim.h"

class ARidgeCharacter;
class USkeletalMeshComponent;
class USkeletalMesh;

// Indexed triangles of the *rendered* rigid shells, grouped by bone for
// dedicated servers (the cook may strip CPU vertices from skeletal meshes).
struct FClinicShell
{
    struct FSection
    {
        FName Bone;
        int Region=-1;
        FBox Bounds=FBox(ForceInit);
        TArray<FVector3f> Points;
        TArray<uint32> Tri;
    };
    TArray<FSection> Sections;
    struct FAttachment { FName Bone; FVector Rest=FVector::ZeroVector; };
    FAttachment Remaining[Clinic::RegionCount];
    static int Part(FName Bone);
    static int Surface(int Region,FName Bone,const FVector& Rest,const FVector& Travel);
    static FTransform Reference(const USkeletalMesh* Mesh,FName Bone);
    static FTransform Anchor(const USkeletalMeshComponent& Body,FName Bone);
    bool Load();
#if WITH_EDITOR
    static bool Save(const USkeletalMesh* Mesh,const FString& File);
#endif
    bool Touch(const USkeletalMeshComponent& Body,const FVector& Start,const FVector& End,
        const FClinicRecord& Record,FClinicContact& Contact,int OnlyPart=-1)const;
    bool At(const USkeletalMeshComponent& Body,const FClinicRecord& Record,int Region,int Face,FClinicContact& Out)const;
};
