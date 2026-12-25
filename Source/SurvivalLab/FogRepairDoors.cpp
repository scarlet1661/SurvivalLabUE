#include "FogRun.h"
#include "FogDoorway.h"
#include "FogRoom.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

FTransform AFogRun::FShopLeaf::Pose(double Fraction) const
{
    const double Angle=90.*Fraction*Fraction*(3.-2.*Fraction);
    return FTransform(FRotator(0,-Hand*Angle,0))*Pin;
}

void AFogRun::BuildShopDoors(int Map)
{
    const auto Base=FogRoom::MapFrame(Map);
    for(int I=0;I<2;++I)
    {
        const auto Frame=FTransform(FRotator(0,I?90:0,0),I?FVector(388.8,135,0):FVector(-205,-293.8,0))*Base;
        FitShopDoor(*this,Frame,I,Map,I!=0);
    }
}

void AFogRun::FitShopDoor(AActor& DoorHost,const FTransform& Frame,int Slot,int Map,bool Single)
{
    auto Mesh=[&](const TCHAR* Name,const FTransform& Pose,USceneComponent* Parent=nullptr)
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(
            TEXT("/Game/Ridge/Field/SM_Shop%s.SM_Shop%s"),Name,Name));
        if(!Shape)bMapFault=true;
        auto* Part=NewObject<UStaticMeshComponent>(&DoorHost,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Shape);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        if(Parent)Part->SetupAttachment(Parent);
        Part->SetRelativeTransform(Pose);
        Part->RegisterComponent();
        return Part;
    };
    auto Block=[&](USceneComponent* Parent,FVector At,FVector Half)
    {
        auto* Box=NewObject<UBoxComponent>(&DoorHost,NAME_None,RF_Transient);
        Box->SetupAttachment(Parent);
        Box->SetMobility(EComponentMobility::Movable);
        Box->SetRelativeLocation(At);
        Box->SetBoxExtent(Half,false);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetGenerateOverlapEvents(false);
        Box->SetCanEverAffectNavigation(false);
        Box->RegisterComponent();
        return Box;
    };
    auto& Bay=ShopDoors[Slot];
    Bay=FShopDoor{};
    Bay.Fraction=R().Districts.FindOrAdd(Map).ShopTravel[Slot==SchoolDoor?2:Slot%4];
    Bay.Opening=Bay.Fraction<.5;
    if(Single)
    {
        auto* Jamb=Mesh(TEXT("Jamb"),Frame);
        for(double D:{-1.,1.})Block(Jamb,{79*D,0,125},{16,11,125});
    }
    for(int Side=0;Side<(Single?1:2);++Side)
    {
        auto& Leaf=Bay.Leaves.AddDefaulted_GetRef();
        const double D=Leaf.Hand=Side?-1.:1.;
        const double Span=Single?122.:92.;
        Leaf.Pin=FTransform(FVector(-D*(Single?61.:92.),-14.,0))*Frame;
        Leaf.Face=Mesh(Single?TEXT("Single"):(Side?TEXT("Right"):TEXT("Left")),Leaf.Pose(Bay.Fraction));
        Leaf.Lever=Mesh(TEXT("Latch"),FTransform(FRotator(0,Side?180:0,0),
            FVector(D*(Span-11),2.8,107)),Leaf.Face.Get());
        Leaf.Panel=Block(Leaf.Face.Get(),{D*Span*.5,2.8,125},{Span*.5,3.6,124});
        Leaf.Grip=Block(Leaf.Face.Get(),{D*(Span-18),2.8,105},{9,10.6,6});
        Leaf.Panel->ComponentTags.Add(FogDoorway::Panel);
        Leaf.Grip->ComponentTags.Add(FogDoorway::Panel);
    }
}

int AFogRun::FacingShopDoor() const
{
    if(SharedRound)return INDEX_NONE;
    const auto* Ch=Player().Body.Get();
    if(!Ch)return INDEX_NONE;
    const FVector Eye=Ch->FieldEye();
    for(int I=0;I<UE_ARRAY_COUNT(ShopDoors);++I)
    {
        const auto& Panels=ShopDoors[I].Leaves;
        if(Panels.IsEmpty()||FVector::DistSquared(Eye,Panels[0].Pin.GetLocation())>FMath::Square(430.))continue;
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Ch->AimHeading().Vector()*180.,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(ShopAim),false,Ch)))return INDEX_NONE;
        for(const auto& Leaf:Panels)
            if(Hit.GetComponent()==Leaf.Panel.Get()||Hit.GetComponent()==Leaf.Grip.Get())return I;
    }
    return INDEX_NONE;
}

void AFogRun::TouchShopDoor(int Index)
{
    auto& Bay=ShopDoors[Index];
    if(Bay.Moving)Bay.Opening=!Bay.Opening;
    Bay.Moving=true;
    Bay.Holding=false;
    Bay.Age=0.;
    Player().Body->Cue(TEXT("button"),.18f);
}

void AFogRun::TickShopDoors(float Dt)
{
    for(int I=0;I<UE_ARRAY_COUNT(ShopDoors);++I)
    {
        auto& Bay=ShopDoors[I];
        if(!Bay.Moving)continue;
        if(Bay.Leaves.IsEmpty()||!Bay.Leaves[0].Panel.IsValid()||!Bay.Leaves[0].Panel->IsRegistered())
        {Bay.Moving=false;continue;}
        Bay.Age+=Dt;
        const auto* Ch=Player().Body.Get();
        const bool Held=Local&&Local->Held.Contains(EKeys::F);
        Bay.Holding|=Held&&Bay.Age>=.22;
        auto Stop=[&](const TCHAR* Notice)
        {
            Bay.Moving=false;
            for(const auto& Leaf:Bay.Leaves)
                Leaf.Lever->SetRelativeRotation(FRotator(0,Leaf.Hand<0?180:0,0));
            if(Notice)Notify(0,Notice);
        };
        if(!Ch||!Player().IsActive()||(Bay.Holding&&!Held)||
           !Bay.Leaves.ContainsByPredicate([&](const auto& Leaf)
            {
                // Distance to the fixed threshold / full sweep lips, never to a
                // moving centre that can drift away from a stationary user.
                const auto Here=Ch->GetActorLocation();
                const auto Pin=Leaf.Pin.GetLocation();
                const auto Edge=FVector(Leaf.Hand*Leaf.Panel->GetUnscaledBoxExtent().X*2.,0,0);
                for(double StopAt:{0.,1.})
                    if(FVector::Dist2D(Here,FMath::ClosestPointOnSegment(Here,Pin,
                        Leaf.Pose(StopAt).TransformPosition(Edge)))<=215.)return true;
                return false;
            }))
        {
            Stop(TEXT("门已停住"));
            continue;
        }
        const double Press=FMath::Clamp(1.-FMath::Abs(Bay.Age-.11)/.11,0.,1.);
        for(const auto& Leaf:Bay.Leaves)
            Leaf.Lever->SetRelativeRotation(FRotator(26.*Press,Leaf.Hand<0?180:0,0));
        // The pair travels as one. Check the entire arc of both grip and leaf
        // before changing a transform. Never use a physics impulse on a pawn.
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ShopTravel),false);
        for(const auto& Leaf:Bay.Leaves)
        {
            Query.AddIgnoredComponent(Leaf.Panel.Get());
            Query.AddIgnoredComponent(Leaf.Grip.Get());
        }
        const double Goal=Bay.Opening?1.:0.;
        const double Travel=FMath::Clamp(Bay.Age-.09,0.,double(Dt))/.86;
        const double End=Bay.Fraction+FMath::Clamp(Goal-Bay.Fraction,-Travel,Travel);
        while(!FMath::IsNearlyEqual(Bay.Fraction,End,1.e-8))
        {
            const double Next=Bay.Fraction+FMath::Clamp(End-Bay.Fraction,-.004,.004);
            for(const auto& Leaf:Bay.Leaves)
            {
                const auto Pose=Leaf.Pose(Next);
                for(auto* Box:{Leaf.Panel.Get(),Leaf.Grip.Get()})
                {
                    if(!GetWorld()->OverlapBlockingTestByChannel(Pose.TransformPosition(Box->GetRelativeLocation()),
                        Pose.GetRotation(),ECC_Pawn,FCollisionShape::MakeBox(Box->GetUnscaledBoxExtent()+FVector(.7,.7,0)),Query))continue;
                    if(Bay.Fraction>0.&&Bay.Fraction<1.)Bay.Opening=!Bay.Opening;
                    Stop(TEXT("门被挡住了"));
                    break;
                }
                if(!Bay.Moving)break;
            }
            if(!Bay.Moving)break;
            Bay.Fraction=Next;
        }
        for(const auto& Leaf:Bay.Leaves)Leaf.Face->SetWorldTransform(Leaf.Pose(Bay.Fraction));
        const int Area=I==SchoolDoor?Fog::Campus:I>=4?Fog::Tiger:(I>=2?0:R().EntryMap());
        R().Districts.FindChecked(Area).ShopTravel[I==SchoolDoor?2:I%4]=Bay.Fraction;
        if(Bay.Moving&&FMath::IsNearlyEqual(Bay.Fraction,Goal,1.e-8))
        {
            Bay.Opening=!Bay.Opening;
            Stop(nullptr);
            if(!Bay.Opening)continue;
            Player().Body->Cue(TEXT("box"),.21f);
        }
    }
}
