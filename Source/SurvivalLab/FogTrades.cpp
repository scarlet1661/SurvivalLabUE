#include "FogRun.h"
#include "FogDoorway.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Level.h"
#include "Engine/World.h"

bool AFogRun::OpenStreetShops(ULevel& Chunk,double Shift)
{
    auto Load=[](const TCHAR* Name)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
    };
    auto* Top=Load(TEXT("EastUpper"));
    auto* Shell=Load(TEXT("EastTrades"));
    auto* Panel=Load(TEXT("ShopSingle"));
    auto* Handle=Load(TEXT("ShopLatch"));
    if(!Top||!Shell||!Panel||!Handle)return false;
    for(int I=0;I<2;++I)
    {
        const FVector Centre(8520.+I*910.+Shift,-2600.,0.);
        AStaticMeshActor* Row=nullptr;
        ARidgeBarrier* OldBlock=nullptr;
        for(const auto& Entry:Chunk.Actors)
        {
            auto* Actor=Entry.Get();
            if(!Actor)continue;
            if(Actor->GetActorLocation().Equals(Centre,1.))
            {
                auto* A=Cast<AStaticMeshActor>(Actor);
                UStaticMesh* Skin=A?A->GetStaticMeshComponent()->GetStaticMesh():nullptr;
                if(Skin&&(Skin->GetFName()==TEXT("SM_StreetRow")||Skin==Top))Row=A;
            }
            if(Actor->GetActorLocation().Equals(Centre+FVector(0,-22,560),1.))
                if(auto* B=Cast<ARidgeBarrier>(Actor);B&&B->HalfSize.Equals({396,440.5,560},1.))OldBlock=B;
        }
        auto* Stock=Load(I?TEXT("EastTime"):TEXT("EastIron"));
        if(!Row||!OldBlock||!Stock)
        {
            UE_LOG(LogTemp,Error,TEXT("Missing measured storefront row=%d shell=%d block=%d assets=%d"),I,!!Row,!!OldBlock,!!Stock);
            return false;
        }
        auto& Bay=ShopDoors[2+I];
        if(Bay.Leaves.Num()&&Bay.Leaves[0].Face.IsValid()&&Bay.Leaves[0].Face->GetOwner()==Row)continue;
        // Keep the top floors, surveyed door numbers, awning and remaining
        // four shops. Only the two measured ground-floor volumes change.
        auto* Old=Row->GetStaticMeshComponent();
        Old->SetMobility(EComponentMobility::Movable);
        if(Old->GetStaticMesh()!=Top&&!Old->SetStaticMesh(Top))return false;
        Row->SetActorEnableCollision(true);
        Old->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        OldBlock->SetActorEnableCollision(false);
        auto Part=[&](UStaticMesh* Shape,FTransform World,USceneComponent* Parent=nullptr)
        {
            auto* C=NewObject<UStaticMeshComponent>(Row,NAME_None,RF_Transient);
            C->SetMobility(EComponentMobility::Movable);
            C->SetStaticMesh(Shape);
            C->SetGenerateOverlapEvents(false);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);
            if(Parent)C->SetupAttachment(Parent);
            C->SetRelativeTransform(World);C->RegisterComponent();
            return C;
        };
        auto Box=[&](FVector P,FVector Half,USceneComponent* Parent=nullptr)
        {
            auto* C=NewObject<UBoxComponent>(Row,NAME_None,RF_Transient);
            C->SetMobility(EComponentMobility::Movable);
            C->SetGenerateOverlapEvents(false);
            C->SetBoxExtent(Half,false);
            C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            C->SetCanEverAffectNavigation(false);
            if(Parent){C->SetupAttachment(Parent);C->ComponentTags.Add(FogDoorway::Panel);}
            C->SetRelativeLocation(Parent?P:Centre+P);
            C->RegisterComponent();return C;
        };
        Part(Shell,FTransform(Centre));
        Part(Stock,FTransform(Centre));
        Box({0,-22,689},{438,396,431});
        for(double D:{-1.,1.})Box({418*D,-7,131},{14,404,131});
        Box({0,-285,130},{422,6,130});
        // Keep a real street barrier for the fixed frontage. The streamed
        // westbound copy must leave with its level and never block a later trip.
        FActorSpawnParameters Params;
        Params.OverrideLevel=&Chunk;
        Params.bDeferConstruction=true;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FTransform Pane(Centre+FVector(-110,371,129));
        auto* Glass=GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pane,Params);
        if(!Glass)return false;
        Glass->HalfSize=FVector(316,16.5,129);
        Glass->FinishSpawning(Pane);
        Box({377,371,129},{43.5,16.5,129});
        Box({270,372,255},{64,16,5});
        Box({-127,-102,129},{276,9,129});
        Box({385,-102,129},{19,8,129});
        Box({259,-102,244},{112.5,8,16});
        for(double X:{-373.,-212.,-52.,108.})
            for(double Y:{-279.,-218.})Box({X,Y,107},{2,2,107});
        for(double Z:{12.,58.,103.,172.,212.})Box({-132,-248,Z},{245,33,2});
        Box({-95,310,47},{243,36,47});
        Box({-114,117,48},{201,36,48});
        Box({-153,-50,52},{213,36,52});
        for(FVector Pos:{FVector(-85,120,217),FVector(235,85,218),FVector(-72,-176,218),FVector(220,-193,218)})
        {
            auto* Light=NewObject<UPointLightComponent>(Row,NAME_None,RF_Transient);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);Light->SetIntensity(1050.f);
            Light->SetLightColor(I?FLinearColor(1.f,.81f,.59f):FLinearColor(.86f,.96f,1.f));
            Light->SetAttenuationRadius(318.f);Light->SetSourceRadius(12.f);
            Light->SetWorldLocation(Centre+Pos);
            Light->RegisterComponent();
        }
        Bay=FShopDoor{};
        Bay.Fraction=R().Districts.FindOrAdd(0).ShopTravel[2+I];
        Bay.Opening=Bay.Fraction<.5;
        auto& Leaf=Bay.Leaves.AddDefaulted_GetRef();
        Leaf.Pin=FTransform(Centre+FVector(209,350,0));
        Leaf.Face=Part(Panel,Leaf.Pose(Bay.Fraction));
        Leaf.Lever=Part(Handle,FTransform(FVector(111,2.8,107)),Leaf.Face.Get());
        Leaf.Panel=Box({61,2.8,125},{61,3.6,124},Leaf.Face.Get());
        Leaf.Grip=Box({104,2.8,105},{9,10.6,6},Leaf.Face.Get());
    }
    return true;
}
