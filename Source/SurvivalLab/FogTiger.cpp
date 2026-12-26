#include "FogRun.h"
#include "FogPoint.h"
#include "FogStockSites.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Level.h"
#include "Engine/World.h"

namespace TigerFit
{
    struct FBoxPart{FVector At,Half;int Fixture;};
    #include "FogTigerFit.inl"
}

// Dress the exact same sheds whether entering directly or across a streamed link.
// Each loaded chunk owns its fixtures. Only the active street owns supplies.
bool AFogRun::FitTiger(ULevel& Chunk,FVector Offset)
{
    using namespace TigerFit;
    const FVector Receiving=FVector(-1060,1315,0)+Offset,Sorting=FVector(5860,1510,0)+Offset;
    AStaticMeshActor* Office=nullptr;
    AStaticMeshActor* Depot=nullptr;
    ARidgeBarrier* Blind=nullptr;
    TArray<AStaticMeshActor*> Skyline;
    for(auto& Ref:Chunk.Actors)
    {
        auto* A=Ref.Get();
        if(!IsValid(A))continue;
        const auto At=A->GetActorLocation();
        const FVector LocalAt=At-Offset;
        if(FMath::Abs(LocalAt.Y+1285.)<1.&&LocalAt.X>900.&&LocalAt.X<3800.)
        {
            if(auto* Row=Cast<AStaticMeshActor>(A))
            {
                const UStaticMesh* Skin=Row->GetStaticMeshComponent()->GetStaticMesh();
                if(Skin&&Skin->GetFName()==TEXT("SM_StreetRow"))Skyline.Add(Row);
            }
        }
        if(At.Equals(Receiving,1.)||At.Equals(Sorting,1.))
        {
            auto* M=Cast<AStaticMeshActor>(A);
            UStaticMesh* Shape=M?M->GetStaticMeshComponent()->GetStaticMesh():nullptr;
            if(!Shape||(Shape->GetFName()!=TEXT("SM_RepairShed")&&Shape->GetFName()!=TEXT("SM_TigerStation")))continue;
            (At.Equals(Receiving,1.)?Office:Depot)=M;
        }
        if(At.Equals(Receiving+FVector(250,-293.8,112.5),.4))
            if(auto* B=Cast<ARidgeBarrier>(A);B&&B->HalfSize.Equals(FVector(65,13.8,112.5),.4))Blind=B;
    }
    if(!Office||!Depot||!Blind)
    {
        UE_LOG(LogTemp,Error,TEXT("TIGER_FIT missing site %d %d %d at %s"),!!Office,!!Depot,!!Blind,*Offset.ToString());
        return false;
    }
    if(Office->ActorHasTag(TEXT("TigerFitted")))return true;
    // Four 9 m facade sections used to occupy a 29.4 m bonded yard. With
    // no collision on that scenery you could walk inside its brick wall.
    // Re-centre three full-width sections, preserving all four street wickets.
    if(Skyline.Num()!=4)return false;
    Skyline.Sort([](const AStaticMeshActor& A,const AStaticMeshActor& B)
    {return A.GetActorLocation().X<B.GetActorLocation().X;});
    for(int I=0;I<3;++I)
    {
        auto* Row=Skyline[I];
        Row->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
        Row->SetActorLocation(Offset+FVector(1440.+I*910.,-1285.,0.));
        const FBox B=Row->GetComponentsBoundingBox(true).ShiftBy(-Offset);
        if(!B.IsValid||B.Min.X<880||B.Max.X>3820||B.Min.Y< -1810||B.Max.Y> -760)
        {
            UE_LOG(LogTemp,Error,TEXT("TIGER_FIT facade %d outside bonding wall %s"),I,*B.ToString());
            return false;
        }
    }
    Skyline.Last()->SetActorHiddenInGame(true);
    Skyline.Last()->GetStaticMeshComponent()->UnregisterComponent();
    auto Asset=[](const TCHAR* Name)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_Tiger%s.SM_Tiger%s"),Name,Name));
    };
    auto* Window=Asset(TEXT("Station"));
    auto* In=Asset(TEXT("Receiving"));
    auto* Out=Asset(TEXT("Sorting"));
    auto* Customs=Asset(TEXT("Inspection"));
    if(!Window||!In||!Out||!Customs)return false;
    auto* Roof=Office->GetStaticMeshComponent();
    Roof->SetMobility(EComponentMobility::Movable);
    if(Roof->GetStaticMesh()!=Window&&!Roof->SetStaticMesh(Window))return false;
    Blind->SetActorEnableCollision(false);

    auto Install=[&](AStaticMeshActor& Host,UStaticMesh* Skin,FVector Base,const auto& Boxes)
    {
        Host.SetActorEnableCollision(true);
        Host.GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        auto* Part=NewObject<UStaticMeshComponent>(&Host,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetWorldLocation(Base);
        Part->SetStaticMesh(Skin);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->RegisterComponent();
        FActorSpawnParameters Params;
        Params.OverrideLevel=&Chunk;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.bDeferConstruction=true;
        for(const auto& Box:Boxes)
        {
            const FTransform Pose(Base+Box.At);
            auto* B=GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,Params);
            if(!B)return false;
            B->HalfSize=Box.Half;B->Lane=INDEX_NONE;
            B->FinishSpawning(Pose);
        }
        return true;
    };
    if(!Install(*Office,In,Receiving,TigerReceivingWalls)||!Install(*Depot,Out,Sorting,TigerSortingWalls)||
        !Install(*Office,Customs,Offset,TigerInspectionWalls))return false;
    auto Lamp=[](AActor& Host,FVector Pos)
    {
        auto* Source=NewObject<UPointLightComponent>(&Host,NAME_None,RF_Transient);
        Source->SetMobility(EComponentMobility::Movable);
        Source->SetCastShadows(false);
        Source->SetIntensity(1780.f);
        Source->SetLightColor(FLinearColor(.91f,.96f,.92f));
        Source->SetAttenuationRadius(450.f);
        Source->SetSourceRadius(18.f);
        Source->SetWorldLocation(Pos);Source->RegisterComponent();
    };
    Lamp(*Office,Receiving+FVector(-200,-71,282));
    Lamp(*Office,Receiving+FVector(170,65,280));
    Lamp(*Depot,Sorting+FVector(64,-51,301));
    Lamp(*Depot,Sorting+FVector(-202,120,315));
    // Both rows of fluorescent fixtures are built into TigerInspection.
    for(double Y:{-980.,-1481.})
        for(double X:{151.,598.})Lamp(*Office,Offset+FVector(X,Y,282));

    FitShopDoor(*Office,FTransform(Receiving+FVector(-205,-293.8,0)),4,Fog::Tiger,false);
    FitShopDoor(*Depot,FTransform(Sorting+FVector(-205,-293.8,0)),5,Fog::Tiger,false);
    FitShopDoor(*Depot,FTransform(FRotator(0,90,0),Sorting+FVector(388.8,135,0)),6,Fog::Tiger,true);
    FitShopDoor(*Office,FTransform(FRotator(0,180,0),Offset+FVector(52,-740,0)),7,Fog::Tiger,false);
    if(bMapFault)return false;
    if(&Chunk==GetWorld()->PersistentLevel)
    {
        // Bind the original blocker before play. FitHousing and route previews
        // read the same local pose. Saved player moves still win in Prepare.
        for(int Id:{2,17,28})
        {
            const auto& Site=FogStock::Sites[Fog::Tiger][Id];
            auto* P=Node(Id);
            FFogCache Initial;Initial.Serial=Id;
            if(!P||!P->MoveCase(Initial,Offset+FVector(Site.X,Site.Y,0),FRotator(0,Site.Yaw,0).Quaternion()))return false;
        }
    }
    Office->Tags.Add(TEXT("TigerFitted"));
    UE_LOG(LogTemp,Display,TEXT("TIGER_FIT street=%d at %s"),&Chunk==GetWorld()->PersistentLevel,*Offset.ToString());
    return true;
}
