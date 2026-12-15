#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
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
void AFogPoint::SetOpening(float Fraction)
{
    const float T=FMath::Clamp(Fraction,0.f,1.f);
    Lid->SetRelativeRotation(FRotator(-104*T*T*(3-2*T),0,0));
}
