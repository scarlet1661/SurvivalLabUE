#pragma once
#include "CoreMinimal.h"
#include "ClinicSim.h"

class UProceduralMeshComponent;

struct FClinicForm
{
    TArray<FVector> Positions;
    TArray<FVector> Normals;
    TArray<int32> Faces;
    TArray<FLinearColor> Tones;
    int32 MarkStart=INDEX_NONE;
    void Skin(UProceduralMeshComponent& Part)const;
    void Quad(FVector A,FVector B,FVector C,FVector D,float Tone);
    void Lathe(TConstArrayView<FVector2D> Rings,float Tone,int Slices=32);
    void Plate(int Level,double Maximum);
    void Cartridge(int Damage,int Pen);
    void Helmet(int Level,double Maximum);
    static float ToneAt(int Tier);
    static double Depth(double Maximum);
};
