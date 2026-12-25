#include "FogRun.h"
#include "FogDoorway.h"
#include "FogRoom.h"
#include "RidgeCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

void AFogRun::BuildFreightDoors(int Map)
{
    if(!MakeFreightDoors(*this,FogRoom::FreightFrame(Map),Map,0))bMapFault=true;
}

void AFogRun::SaveFreightDoors(int Map,int Base)
{
    if(!FreightDoors[Base].Leaf.IsValid())return;
    auto& Visit=R().Districts.FindOrAdd(Map);
    for(int i=0;i<2;++i)
    {
        const auto& Door=FreightDoors[Base+i];
        Visit.Wings[i]={Door.Angle,Door.Fold,Door.Moving};
    }
}

bool AFogRun::MakeFreightDoors(AActor& Host,const FTransform& Frame,int Map,int Base)
{
    const auto& Visit=R().Districts.FindOrAdd(Map);
    auto Asset=[](const TCHAR* Name)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(
            TEXT("/Game/Ridge/Field/SM_Freight%s.SM_Freight%s"),Name,Name));
    };
    UStaticMesh* Wings[]={Asset(TEXT("Left")),Asset(TEXT("Right"))};
    auto* Rod=Asset(TEXT("Rod"));
    auto* Guide=Asset(TEXT("Guide"));
    if(!Wings[0]||!Wings[1]||!Rod||!Guide)return false;
    for(int i=0;i<2;++i)
    {
        auto& Door=FreightDoors[Base+i];
        Door=FFreightDoor{};
        Door.Angle=Visit.Wings[i].Angle;
        Door.Fold=Visit.Wings[i].Fold;
        Door.Moving=Visit.Wings[i].Moving;
        Door.Side=i?1.:-1.;
        Door.Hinge=FTransform(FVector(-309,117*Door.Side,0))*Frame;
        auto Mesh=[&](UStaticMesh* Part,const FTransform& Pose,USceneComponent* Parent)
        {
            auto* Face=NewObject<UStaticMeshComponent>(&Host,NAME_None,RF_Transient);
            Face->SetMobility(EComponentMobility::Movable);
            Face->SetStaticMesh(Part);
            Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Face->SetGenerateOverlapEvents(false);
            Face->SetCanEverAffectNavigation(false);
            if(Parent)Face->SetupAttachment(Parent);
            Face->SetRelativeTransform(Pose);
            Face->RegisterComponent();
            return Face;
        };
        const auto Pose=FTransform(FRotator(0,Door.Side*Door.Angle,0))*Door.Hinge;
        Door.Leaf=Mesh(Wings[i],Pose,nullptr);
        auto Block=[&](FVector Center,FVector Half)
        {
            auto* Box=NewObject<UBoxComponent>(&Host,NAME_None,RF_Transient);
            Box->SetupAttachment(Door.Leaf.Get());
            Box->SetMobility(EComponentMobility::Movable);
            Box->SetRelativeLocation(Center);
            Box->SetBoxExtent(Half,false);
            Box->SetCanEverAffectNavigation(false);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->ComponentTags.Add(FogDoorway::Panel);
            Box->RegisterComponent();
            Door.Panels.Add(Box);
        };
        const auto Bound=Wings[i]->GetBoundingBox();
        Block(Bound.GetCenter(),Bound.GetExtent());
        for(double Offset:{28.,84.})
        {
            const FVector P(7,Door.Side*Offset,0);
            Mesh(Guide,FTransform(P),Door.Leaf.Get());
            Mesh(Rod,FTransform(FRotator(0,i?180:0,0),P),Door.Leaf.Get());
            Block(P+FVector(0,0,129.5),{2.21,2.21,119.3});
            Block(P+FVector(-Door.Side*1.6,Door.Side*11,119.),{1.3,10.24,1.5});
        }
    }
    return true;
}

int AFogRun::FacingFreightDoor() const
{
    auto* Ch=Player().Body.Get();
    if(!Ch||SharedRound)return INDEX_NONE;
    const FVector Eye=Ch->FieldEye();
    if(!FreightDoors[0].Leaf.IsValid()||
        (FVector::DistSquared(Eye,FreightDoors[0].Hinge.GetLocation())>FMath::Square(580.)&&
        (!FreightDoors[2].Leaf.IsValid()||FVector::DistSquared(Eye,FreightDoors[2].Hinge.GetLocation())>FMath::Square(580.))))
        return INDEX_NONE;
    FHitResult Hit;
    if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Ch->AimHeading().Vector()*180.,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FreightAim),false,Ch)))
        for(int i=0;i<int(UE_ARRAY_COUNT(FreightDoors));++i)if(FreightDoors[i].Panels.ContainsByPredicate(
            [&](const auto& Panel){return Panel.Get()==Hit.GetComponent();}))return i;
    return INDEX_NONE;
}

void AFogRun::TickFreightDoors(float Dt)
{
    // Two detents, both preserving the centre lane. Stop at the last safe
    // pose if anyone walks into the swing. An obstructed door can reverse.
    for(auto& Door:FreightDoors)
    {
        if(!Door.Moving||!Door.Leaf.IsValid())continue;
        const double End=Door.Fold?90.:0.;
        double Travel=FMath::Min(FMath::Abs(End-Door.Angle),double(Dt)*108.);
        while(Travel>0.)
        {
            const double Step=FMath::Min(1.,Travel);
            const double Next=Door.Angle+(Door.Fold?Step:-Step);
            const auto Pose=FTransform(FRotator(0,Door.Side*Next,0))*Door.Hinge;
            for(auto& Weak:Door.Panels)
            {
                auto* Panel=Weak.Get();
                if(!Panel||GetWorld()->OverlapAnyTestByObjectType(
                    Pose.TransformPosition(Panel->GetRelativeLocation()),Pose.GetRotation(),
                    FCollisionObjectQueryParams(ECC_Pawn),
                    FCollisionShape::MakeBox(Panel->GetUnscaledBoxExtent()+FVector(.8,.8,0))))
                {
                    Door.Moving=false;
                    Notify(0,TEXT("门被挡住了"));
                    break;
                }
            }
            if(!Door.Moving)break;
            Door.Leaf->SetWorldTransform(Pose);
            Door.Angle=Next;
            Travel-=Step;
        }
        if(FMath::IsNearlyEqual(Door.Angle,End))Door.Moving=false;
    }
}
