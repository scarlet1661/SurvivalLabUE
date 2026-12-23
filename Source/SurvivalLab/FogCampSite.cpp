#include "FogReach.h"
#include "FogCamp.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

void FFogCampScene::Clear()
{
    for(auto& P:Parts)if(P.IsValid())P->DestroyComponent();
    Parts.Reset();Lids.Reset();Display.Reset();Indicator.Reset();Open=0;bLit=false;
}

bool FFogCampScene::Build(AActor& Anchor,FVector At,uint8 Built)
{
    using namespace FogCamp;
    if(Active())return false;
    auto Put=[&](USceneComponent* C,FVector P,FRotator R)
    {
        C->SetupAttachment(Anchor.GetRootComponent());
        C->SetMobility(C->IsA<UBoxComponent>()?Anchor.GetRootComponent()->Mobility.GetValue():EComponentMobility::Movable);
        C->SetRelativeLocationAndRotation(At+P,R);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
        Parts.Add(C);
    };
    bool Ready=true;
    auto Add=[&](const TCHAR* Key,FVector P,double Yaw=0,const TCHAR* Dir=TEXT("Field"))->UStaticMeshComponent*
    {
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/%s/SM_%s.SM_%s"),Dir,Key,Key));
        if(!Asset){Ready=false;return nullptr;}
        auto* C=NewObject<UStaticMeshComponent>(&Anchor);
        C->SetStaticMesh(Asset);
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Put(C,P,FRotator(0,Yaw,0));
        return C;
    };
    auto Wall=[&](FVector P,FVector Half,double Roll=0)
    {
        const bool Shared=Anchor.GetNetMode()!=NM_Standalone;
        auto* C=NewObject<UBoxComponent>(&Anchor,Shared?FName(TEXT("CampWall"),Parts.Num()+1):NAME_None);
        if(Shared)C->SetNetAddressable();
        C->InitBoxExtent(Half);
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetGenerateOverlapEvents(false);
        Put(C,P,FRotator(0,0,Roll));
    };
    auto Light=[&](FVector P,float Radius,float Strength,FLinearColor Tint)
    {
        auto* C=NewObject<UPointLightComponent>(&Anchor);
        C->SetCastShadows(false);
        C->SetAttenuationRadius(Radius);
        C->SetIntensityUnits(ELightUnits::Lumens);
        C->SetIntensity(.005f*Strength);
        C->SetLightColor(Tint);
        Put(C,P,FRotator::ZeroRotator);
        return C;
    };
    for(const auto* K:{TEXT("CampCanvas"),TEXT("CampGround"),TEXT("CampFly")})Add(K,{0,0,0});
    // Straps stay buckled and the fabric pivot stays at the header.
    Add(TEXT("CampFlap"),{-191,0,231});
    Wall({0,0,0},{188,167,1});
    Wall({189,0,110},{4,169,110});
    Wall({-189,0,218},{5,89,10});
    for(double D:{-1.,1.})
    {
        Wall({0,D*168,99},{189,4,99});
        Wall({-189,D*128,110},{4,41,110});
        Wall({0,D*85,262},{189,113,5},D*39.5);
    }
    // Simulate light filtered through the fly with the same exposure as the cabin.
    Light({-25,0,224},328,560,{1.f,.90f,.72f});
    for(int I=0;I<((Built&Rack)?2:1);++I)
    {
        const FVector Base(106,I?58:-58,1);
        Add(TEXT("NorthCase"),Base);
        Lids.Add(Add(TEXT("NorthLid"),Base+FVector(32,0,58)));
        Wall(Base+FVector(0,0,35),{36,48,35});
    }
    if(Built&Lookout)
    {
        Add(TEXT("WatchRack"),{-234,-139,0});
        Add(TEXT("NorthRecorder"),{-235,-139,68.4});
        Wall({-234,-139,45},{18,34,45});
    }
    for(int D:{-1,1})
    {
        if(!(Built&(D>0?Tools:Mast)))continue;
        Add(TEXT("RepairBench"),{0,D*246.,0},D*90,TEXT("RepairRoom"));
        Wall({0,D*246.,45},{90,38,45});
        Wall({0,D*211.,113},{90,4,23});
        if(D<0)
        {
            Add(TEXT("WatchSet"),{-10,-250,90},90);
            Display=Add(TEXT("WatchIllum"),{-10,-250,90},90);
            Indicator=Light({-9,-266,111},53,39,{.35f,1.f,.82f});
            Indicator->SetVisibility(false);
            if(Display.IsValid())Display->SetVisibility(false);
        }
    }
    if(!Ready)Clear();
    return Ready;
}

void FFogCampScene::Step(float Delta,bool LidOpen,bool RelayLit)
{
    const float Next=FMath::FInterpConstantTo(Open,LidOpen?1.f:0.f,Delta,2.f);
    if(Next!=Open)
    {
        Open=Next;
        for(auto& Part:Lids)if(Part.IsValid())
            Part->SetRelativeRotation(FRotator(-104*Open*Open*(3-2*Open),0,0));
    }
    if(Display.IsValid()&&Indicator.IsValid()&&RelayLit!=bLit)
    {
        bLit=RelayLit;
        Display->SetVisibility(RelayLit);
        Indicator->SetVisibility(RelayLit);
    }
}
