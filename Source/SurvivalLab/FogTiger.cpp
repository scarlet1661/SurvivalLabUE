#include "FogRun.h"
#include "FogPoint.h"
#include "FogStockSites.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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
    // One group per material set on this level's street. Authored local
    // poses follow the level offset on arrival from either connecting road.
    auto Group=[&](const TCHAR* Name)
    {
        auto* Shape=Asset(Name);
        if(!Shape)return static_cast<UInstancedStaticMeshComponent*>(nullptr);
        auto* Parts=NewObject<UInstancedStaticMeshComponent>(Office,NAME_None,RF_Transient);
        Parts->SetMobility(EComponentMobility::Movable);
        Parts->SetStaticMesh(Shape);
        Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Parts->SetGenerateOverlapEvents(false);
        Parts->SetCanEverAffectNavigation(false);
        Parts->ComponentTags.Add(TEXT("TigerStreetFittings"));
        Parts->SetWorldLocation(Offset);
        return Parts;
    };
    auto* Lantern=Group(TEXT("Lantern"));
    auto* Bond=Group(TEXT("CustomLines"));
    auto* Reader=Group(TEXT("FreightArch"));
    auto* Fan=Group(TEXT("ShopAir"));
    UInstancedStaticMeshComponent* Sail[]={Group(TEXT("SailRed")),Group(TEXT("SailPine")),
        Group(TEXT("SailBlue")),Group(TEXT("SailClay"))};
    if(!Lantern||!Bond||!Reader||!Fan||!Sail[0]||!Sail[1]||!Sail[2]||!Sail[3])return false;
    const FVector Tower(-2720,-1180,0);
    Lantern->AddInstance(FTransform(Tower));
    Bond->AddInstance(FTransform::Identity);
    Reader->AddInstance(FTransform(FVector(5380,0,0)));
    // -1 leaves the rolled shade visible. Each bay still owns its old shutter.
    struct FShop { int X,Style;bool Service; };
    constexpr FShop North[]={{-3910,2,true},{-2992,-1,false},{-2074,0,false},{-1156,1,true},
        {-238,-1,true},{680,3,false},{1598,0,true},{6450,-1,false},{7368,1,true},{8286,3,false}};
    constexpr FShop South[]={{-3090,3,true},{-2172,1,false},{1540,-1,true},{2458,2,false},
        {3376,0,true},{6270,1,false},{7188,-1,false},{8106,2,true}};
    auto Shops=[&](const auto& Row,bool FacingSouth)
    {
        for(const auto& Bay:Row)
        {
            const FTransform Pose(FRotator(0,FacingSouth?0:180,0),FVector(Bay.X,FacingSouth?-3210:3220,0));
            if(Bay.Style>=0)Sail[Bay.Style]->AddInstance(Pose);
            if(Bay.Service)Fan->AddInstance(Pose);
        }
    };
    Shops(North,true);Shops(South,false);
    for(auto* Part:{Lantern,Bond,Reader,Fan,Sail[0],Sail[1],Sail[2],Sail[3]})
    {
        Part->RegisterComponent();
        if(!Part->IsRegistered()||Part->GetInstanceCount()<1||Part->IsCollisionEnabled())return false;
    }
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
    for(const FVector& Axis:{FVector::ForwardVector,FVector::RightVector,-FVector::ForwardVector,-FVector::RightVector})
        Lamp(*Office,Offset+Tower+Axis*491+FVector(0,0,1380));
    Lamp(*Depot,Offset+FVector(5380,0,413));
    for(int X:{1260,3420})Lamp(*Office,Offset+FVector(X,-551,407));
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
