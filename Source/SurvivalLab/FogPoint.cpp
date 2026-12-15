#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
AFogPoint::AFogPoint()
{
    PrimaryActorTick.bCanEverTick=false;
    Frame=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Frame);
    Lid=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hinged cover"));
    Lid->SetupAttachment(Frame);
    Lid->SetRelativeLocation(FVector(32,0,58));
    for(auto* Part:{Frame.Get(),Lid.Get()})
    {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCanEverAffectNavigation(false);
    }
}
void AFogPoint::CopyCase(const AFogPoint& Other)
{
    Frame->SetStaticMesh(Other.Frame->GetStaticMesh());
    Lid->SetStaticMesh(Other.Lid->GetStaticMesh());
    BundleAsset=Other.BundleAsset;
}
void AFogPoint::ShowStock(int32 Count,bool Loose)
{
    // Three physical bays. An overfilled bay represents more than one item.
    // Only opened, occupied bays need meshes. A loose drop has no rigid case.
    Frame->SetVisibility(!Loose);
    Lid->SetVisibility(!Loose);
    const int Filled=FMath::Clamp(Count,0,3);
    if(!BundleAsset)return;
    while(Inserts.Num()<Filled)
    {
        UStaticMeshComponent* Insert=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Insert->SetupAttachment(Frame);
        Insert->SetMobility(EComponentMobility::Movable);
        Insert->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Insert->SetGenerateOverlapEvents(false);
        Insert->SetCanEverAffectNavigation(false);
        Insert->SetStaticMesh(BundleAsset);
        Insert->RegisterComponent();
        Inserts.Add(Insert);
    }
    for(int32 I=0;I<Inserts.Num();++I)
    {
        auto* Piece=Inserts[I].Get();
        Piece->SetVisibility(I<Filled);
        Piece->SetRelativeLocation(Loose?FVector(0,0,I*6.35f):FVector(0,(I-1)*24,51.25f));
        if(Loose)Piece->SetRelativeRotation(FRotator(0,13*I-8,0));
    }
}
void AFogPoint::SetOpening(float Fraction)
{
    const float T=FMath::Clamp(Fraction,0.f,1.f);
    Lid->SetRelativeRotation(FRotator(-104*T*T*(3-2*T),0,0));
}
