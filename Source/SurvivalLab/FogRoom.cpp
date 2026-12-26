#include "FogRoom.h"
#include "FogWorkshop.h"
#include "FogCabinLayout.h"
#include "Components/RectLightComponent.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogStockModels.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace FogRoom
{
    enum class EPlace : uint8 {Counter,Lower,Rail,Long,Base,Upper,Seat,Under,Passage,Market,Office,Cabinet,Drawer,TableGun,Hardware,Timepiece,PumpOffice,PumpBench};
    struct FRoomMap
    {
        FVector Origin;
        int Yaw;
        FTransform Frame()const{return FTransform(FRotator(0,Yaw,0),Origin);}
    };
    struct FRoomMesh {const TCHAR* Name;FVector At;int Yaw;bool bField=false;};
    struct FRoomBox {FVector At,Half;int Fixture;};
    struct FRoomSlot
    {
        EPlace Area;
        int Fixture;
        FVector At,Angles,Min,Max,Stand;
    };
    extern const FRoomMap Places[];
    FRoomSlot StreetTable(EPlace Site,int X,int Y,int Front)
    {
        const FVector P=Places[0].Frame().InverseTransformPosition(FVector(X,Y,91));
        return {Site,10+int(Site),P,FVector(0,Front*90,0),
            P-FVector(37,27,0),P+FVector(37,27,58),P+FVector(0,Front*79,-91)};
    }
    #include "FogRoomLayout.inl"
    #include "FogPumpWalk.inl"
    #include "FogYardLayout.inl"
    #include "FogFreight.inl"
    #include "FogLockup.inl"
    constexpr int FirstNorth=UE_ARRAY_COUNT(Slots);
    constexpr int FirstBasin=FirstNorth+UE_ARRAY_COUNT(YardNorthSlots);
    constexpr int FirstFreight=FirstBasin+UE_ARRAY_COUNT(YardBasinSlots);
    constexpr int FirstArm=FirstFreight+UE_ARRAY_COUNT(FreightSlots);
    // Append only. Older saves retain the original yard, container and weapon indices.
    constexpr int FirstMarket=FirstArm+UE_ARRAY_COUNT(ArmsSlots);
    static FRoomSlot ShopShelf(EPlace Site,bool Rear)
    {
        const FVector P=Rear?FVector(-133,-248,105):FVector(-263,310,94);
        return {Site,-1,P,FVector(0,Rear?90.:-90.,0),P-FVector(37,27,0),P+FVector(37,27,51),
            P+FVector(0,Rear?72.:-80.,-P.Z)};
    }
    const FRoomSlot ShopShelves[]={
        ShopShelf(EPlace::Hardware,false),ShopShelf(EPlace::Hardware,true),
        ShopShelf(EPlace::Timepiece,false),ShopShelf(EPlace::Timepiece,true)};
    constexpr int FirstPump=FirstMarket+UE_ARRAY_COUNT(ShopShelves);
    const FRoomSlot PumpShelves[]={
        {EPlace::PumpOffice,118,{-96,81,314},{0,-90,0},{-133,54,314},{-59,108,369},{-96,5,224}},
        {EPlace::PumpBench,119,{52,-78,314},{0,90,0},{15,-105,314},{89,-51,368},{52,-2,224}}};
    constexpr int EndSlots=FirstPump+UE_ARRAY_COUNT(PumpShelves);
    FTransform PumpHall(int Index)
    {
        return FTransform(FVector(3480.,Index?1340.:-1330.,0.));
    }
    const FRoomSlot& SlotAt(int Index)
    {
        if(Index>=FirstPump)return PumpShelves[Index-FirstPump];
        if(Index>=FirstMarket)return ShopShelves[Index-FirstMarket];
        if(Index>=FirstArm)return ArmsSlots[Index-FirstArm];
        if(Index>=FirstFreight)return FreightSlots[Index-FirstFreight];
        if(Index<FirstNorth)return Slots[Index];
        return Index<FirstBasin?YardNorthSlots[Index-FirstNorth]:YardBasinSlots[Index-FirstBasin];
    }
    FTransform SlotFrame(int Map,int Slot)
    {
        if(Slot>=FirstPump)return PumpHall(Slot-FirstPump);
        if(Slot>=FirstMarket)return FTransform(FVector(SlotAt(Slot).Area==EPlace::Hardware?8520.:9430.,-2600.,0.));
        if(Slot>=FirstArm)return LockupFrame(Map);
        if(Slot>=FirstFreight)return FreightFrame(Map);
        return Slot<FirstNorth?Places[Map].Frame():FTransform::Identity;
    }

    // The rack has a single 4x2 footprint. Each small display surface takes
    // one article, not a hidden forty-two-cell container below the model.
    bool RifleMount(EPlace Area)
    {
        return Area==EPlace::Long||Area==EPlace::Cabinet||Area==EPlace::TableGun;
    }
    int Width(int Slot){return RifleMount(SlotAt(Slot).Area)?4:2;}
    const TCHAR* Source(int Slot)
    {
        if(Slot>=FirstPump)return Slot==FirstPump?TEXT("泵房值班台"):TEXT("检修备件柜");
        if(Slot>=FirstMarket)return SlotAt(Slot).Area==EPlace::Hardware?TEXT("东街五金"):TEXT("钟表修理");
        if(Slot>=FirstArm)
        {
            const auto Area=SlotAt(Slot).Area;
            return Area==EPlace::Drawer?TEXT("武器库抽屉"):Area==EPlace::Cabinet?TEXT("武器库枪柜"):TEXT("武器库整备台");
        }
        if(Slot>=FirstFreight)return TEXT("货箱工作台");
        if(Slot>=FirstNorth)return SlotAt(Slot).Area==EPlace::Seat?TEXT("候车区"):TEXT("库区工作台");
        switch(SlotAt(Slot).Area)
        {
        case EPlace::Long:case EPlace::Base:case EPlace::Upper:return TEXT("武器架");
        case EPlace::Seat:case EPlace::Under:return TEXT("休息区");
        case EPlace::Passage:return TEXT("东门");
        case EPlace::Market:return TEXT("市场");
        case EPlace::Office:return TEXT("货场");
        default:return TEXT("工作台");
        }
    }

    bool Fit(int Slot,int Kind,const FFogSpec& State,UStaticMeshComponent* Part)
    {
        if(Slot<0||Slot>=EndSlots||Kind<0||Kind>=FogStore::Owned)return false;
        const auto& Site=SlotAt(Slot);
        const bool Long=RifleMount(Site.Area);
        if(Site.Area==EPlace::Drawer&&!FogStore::IsSidearm(Kind))return false;
        if(Long!=(FogStore::IsGear(Kind)&&FogStore::SlotOf(Kind)==FogStore::Primary))return false;
        const auto Tile=FogStore::Shape(Kind);
        if(!Long&&(Tile.X>2||Tile.Y>2))return false;
        const int Id=FogService::CurrentModel(Kind,State);
        if(Id<0||Id>=int(UE_ARRAY_COUNT(Dispatch::Names)))return false;
        const auto* Name=Dispatch::Names[Id];
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Dispatch::ExhibitPath(Name));
        if(!Mesh)return false;
        FRotator Facing(Site.Angles.X,Site.Angles.Y,Site.Angles.Z);
        // Use the actual mesh origin and dimensions. Do not shrink supplies
        // to fit inside a support; turn them on the shelf or reject them.
        for(int Turn=0;Turn<(Long||Site.Area==EPlace::Drawer?1:2);++Turn,Facing.Yaw+=90.)
        {
            const auto Box=Mesh->GetBoundingBox().TransformBy(FTransform(Facing));
            FVector Offset=FVector::ZeroVector;
            if(Long&&Site.Area!=EPlace::TableGun)
            {
                // The cup supports the butt below the lip; its front is open.
                Offset.Z=Site.Min.Z-Box.Min.Z-Site.At.Z;
                if(Box.GetSize().Y>Site.Max.Y-Site.Min.Y||Box.GetSize().Z>Site.Max.Z-Site.Min.Z||
                   Box.Min.X+Site.At.X<Site.Min.X||Box.Max.X+Site.At.X>Site.Max.X)continue;
            }
            else
            {
                const FVector Size=Box.GetSize(),Space=Site.Max-Site.Min;
                if(Size.X>Space.X||Size.Y>Space.Y||Size.Z>Space.Z)continue;
                Offset=(Site.Max+Site.Min)*.5-Box.GetCenter()-Site.At;
                Offset.Z=Site.Min.Z-Site.At.Z-Box.Min.Z;
            }
            if(Part)
            {
                Part->SetStaticMesh(Mesh);
                Part->SetRelativeTransform(FTransform(Facing,Offset));
            }
            return true;
        }
        return false;
    }

    FName SupportTag(int Index){return FName(TEXT("RepairStand"),Index);}

    bool Target(const FFogRunner& Who,const AFogPoint& Point,const FFogCache& Cache,
                const FVector& Feet,const FRotator& View,bool Looking,double& Score)
    {
        const auto& Slot=SlotAt(Cache.RoomSlot);
        const auto Frame=Point.GetActorTransform();
        if(FVector::Dist2D(Feet,Cache.Position)>123.||FMath::Abs(Feet.Z-Cache.Position.Z)>156.)return false;
        // A rival's route can brush past a seat before reaching its stop.
        // Wait for the slowdown rather than looting it in mid-stride.
        if(Who.Id>0&&(Who.Body->GetVelocity().SizeSquared2D()>FMath::Square(45.)||
            FVector::Dist2D(Feet,Cache.Position)>FVector::Dist2D(Slot.Stand,Slot.At)+9.))return false;
        const auto LocalFeet=Frame.InverseTransformPosition(Feet);
        // The back of the rack and the outside of the workshop are not handles.
        const FVector Front=(Slot.Stand-Slot.At).GetSafeNormal2D();
        if(LocalFeet.Dot(Front)<18.)return false;
        const auto* Mesh=Point.Inserts.Num()?Point.Inserts[0].Get():nullptr;
        // Preserve the selected support point while the last item is in the
        // player's pack. The base pivot of a shelf can be below its raised lip.
        const FVector Centre=Mesh&&Mesh->GetStaticMesh()?Mesh->Bounds.Origin:Cache.Position+FVector(0,0,9.);
        const FVector Eye=Who.Body->FieldEye(),Ray=Centre-Eye;
        const double Align=Looking?View.Vector().Dot(Ray.GetSafeNormal()):1.;
        if(Align<.67)return false;

        // Sight to an item's exposed edge, with a separate low reach for
        // shelves. Only this item's own support can qualify for reaching under.
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RepairPickup),false,Who.Body.Get());
        const auto* World=Point.GetWorld();
        FHitResult Hit;
        if(World->LineTraceSingleByChannel(Hit,Eye,Centre,ECC_Visibility,Query))
        {
            if(Slot.Fixture<0)return false;
            const FName Support=SupportTag(Slot.Fixture);
            if(!Hit.GetActor()||!Hit.GetActor()->ActorHasTag(Support))return false;
            if(Looking)
            {
                // A bright top shelf must not offer the hidden item below.
                // Allow an exposed edge when a retaining lip hides its centre.
                if(!Mesh||!Mesh->IsVisible())return false;
                const FVector TowardEye=Mesh->Bounds.GetBox().GetClosestPointTo(Eye);
                const FVector Edge=FMath::Lerp(Centre,TowardEye,.80);
                if(World->LineTraceTestByChannel(Eye,Edge,ECC_Visibility,Query))return false;
            }
            const double Lift=Slot.Area==EPlace::Lower?FMath::Max(Centre.Z,Cache.Position.Z+9.):Centre.Z;
            const FVector Hand(Feet.X,Feet.Y,FMath::Clamp(Lift,Feet.Z+26.,Feet.Z+135.));
            if(World->LineTraceTestByChannel(Hand,FVector(Centre.X,Centre.Y,Lift),ECC_Visibility,Query))return false;
        }
        Score=FVector::Dist2D(Centre,Feet)*.38+490.*(1.-Align);
        return true;
    }
}

void AFogRun::BuildRepairRoom(int Map)
{
    const auto Base=FogRoom::Places[Map].Frame();
    auto Build=[&](const FTransform& Frame,const auto& Meshes,const auto& Boxes)
    {
        for(const auto& Part:Meshes)
        {
            auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/%s/%s.%s"),
                Part.bField?TEXT("Field"):TEXT("RepairRoom"),Part.Name,Part.Name));
            if(!Shape){bMapFault=true;return;}
            auto* Mesh=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
            Mesh->SetStaticMesh(Shape);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetMobility(EComponentMobility::Static);
            Mesh->SetWorldTransform(FTransform(FRotator(0,Part.Yaw,0),Part.At)*Frame);
            Mesh->RegisterComponent();
        }
        for(const auto& Box:Boxes)
        {
            const FTransform Place(Frame.TransformPosition(Box.At));
            auto* Block=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),
                Place,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if(!Block){bMapFault=true;return;}
            Block->HalfSize=Box.Half;
            Block->Lane=INDEX_NONE;
            Block->Tags.Add(FogRoom::SupportTag(Box.Fixture));
            if(Box.Fixture==100||Box.Fixture==110||Box.Fixture==111)Block->Tags.Add(TEXT("TreadPlate"));
            if(Box.Fixture==101||Box.Fixture==102)Block->Tags.Add(TEXT("TreadPlank"));
            Block->FinishSpawning(Place);
        }
    };
    Build(Base,FogRoom::Models,FogRoom::Solids);
    if(bMapFault)return;
    if(Map==0)Build(FTransform::Identity,FogRoom::YardNorthModels,FogRoom::YardNorthSolids);
    else Build(FTransform::Identity,FogRoom::YardBasinModels,FogRoom::YardBasinSolids);
    if(!bMapFault)Build(FogRoom::FreightFrame(Map),FogRoom::FreightModels,FogRoom::FreightSolids());
    if(Map==1&&!bMapFault)
    {
        const auto Install=[&](FTransform Origin,const TCHAR* Name,const auto& Walls)
        {
            const FogRoom::FRoomMesh Parts[]={{Name,FVector::ZeroVector,0,true}};
            if(!bMapFault)Build(Origin,Parts,Walls);
        };
        Install(FTransform::Identity,TEXT("SM_BasinMains"),FogRoom::BasinMainsWalls);
        for(int I=0;I<2;++I)
            Install(FogRoom::PumpHall(I),TEXT("SM_BasinService"),FogRoom::BasinServiceWalls);
        Install(FogRoom::PumpHall(0),TEXT("SM_BasinOffice"),FogRoom::BasinOfficeWalls);
        Install(FogRoom::PumpHall(1),TEXT("SM_BasinToolDesk"),FogRoom::BasinToolDeskWalls);
    }
    const auto Lockup=FogRoom::LockupFrame(Map);
    if(!bMapFault)Build(Lockup,FogRoom::LockupModels,FogRoom::LockupSolids());
    if(!bMapFault)FogRoom::LightLockers(*this,Lockup);
}

bool FogRoom::ArrangeCases(AFogRun& Run,bool Restore)
{
    auto& S=Run.R();
    if(!Restore)
    {
        // Roll the original manifests first so a fixed raid seed keeps all
        // other cargo and pilot rolls. Preserve the three random special stops.
        TArray<int,TInlineAllocator<UE_ARRAY_COUNT(FogWorks::Overflow)>> Choices;
        for(int Id:FogWorks::Overflow)
        {
            const auto* C=S.Cache(Id);
            if(!C||Id==S.Line.CacheId||FogService::Manifest(Id,S.Line.CacheId)!=FogService::EManifest::None||
                FogService::LooseFitting(S,Id)!=INDEX_NONE)return false;
            if(!C->Extras.ContainsByPredicate([](int K){return FogStore::IsSidearm(K)||FogStore::IsCast(K);}))
                Choices.Add(Id);
        }
        if(Choices.Num()<VacantCases)return false;
        FRandomStream Draw(int32(uint32(S.Seed)^0x74317ca1u^(uint32(S.MapId)<<20)));
        for(int I=0;I<VacantCases;++I)Choices.Swap(I,Draw.RandRange(I,Choices.Num()-1));
        Choices.SetNum(VacantCases);
        if(S.Caches.RemoveAll([&](const FFogCache& C){return Choices.Contains(C.Serial);})!=VacantCases)return false;
    }
    // The round itself is the authority after F6. A looted or hauled case
    // still has its record even when empty. Never re-roll from the new inventory.
    for(int Id:FogWorks::Overflow)
    {
        if(S.Cache(Id))continue;
        auto* P=Run.Node(Id);
        FFogCache At;
        At.Serial=Id;
        if(!P||!P->FindCaseWall(At)||!P->CaseWall.IsValid())return false;
        P->SetActorHiddenInGame(true);
        P->SetActorEnableCollision(false);
        P->CaseWall->SetActorEnableCollision(false);
    }
    return true;
}

void AFogRun::StockRepairRoom()
{
    using namespace FogStore;
    using FogRoom::EPlace;
    auto& Round=R();
    FRandomStream Rng(int32(uint32(Round.Seed)^0x4e7230e1u^(uint32(Round.MapId)<<25)));
    FRandomStream Outside(int32(uint32(Round.Seed)^0x2078ab3du^(uint32(Round.MapId)<<24)));
    using FPool=std::initializer_list<int>;
    // A separate random stream keeps the contract stop, rival loadouts and
    // ordinary cache contents identical for an existing raid seed.
    auto Put=[&](int Index,FPool Options,FRandomStream& Stream)
    {
        const auto Base=FogRoom::SlotFrame(Round.MapId,Index);
        const int Start=Stream.RandRange(0,int(Options.size())-1);
        for(int N=0;N<int(Options.size());++N)
        {
            const int K=Options.begin()[(Start+N)%Options.size()];
            if(!FogRoom::Fit(Index,K,{}))continue;
            auto& Cache=Round.Caches.AddDefaulted_GetRef();
            Cache.Serial=Round.NextSerial;
            Cache.RoomSlot=Index;
            Cache.CaseRotation=Base.GetRotation();
            Cache.Position=Base.TransformPosition(FogRoom::SlotAt(Index).At);
            Cache.bSearched=true;Cache.Opening=1.f;
            if(K<Fog::Slots)Cache.Contents.Add(K);
            else Cache.AddExtra(K,{});
            if(!PlaceDrop(Cache))
            {
                UE_LOG(LogTemp,Error,TEXT("Failed spawning display actor slot=%d kind=%d"),Index,K);
                Round.Caches.Pop();return false;
            }
            ++Round.NextSerial;
            return true;
        }
        UE_LOG(LogTemp,Error,TEXT("No matching stock for slot=%d area=%d"),Index,int(FogRoom::SlotAt(Index).Area));
        return false;
    };
    auto Stock=[&](EPlace Site,FPool Options)
    {
        TArray<int,TInlineAllocator<6>> Available;
        for(int I=0;I<FogRoom::FirstNorth;++I)
            if(FogRoom::Slots[I].Area==Site)Available.Add(I);
        return !Available.IsEmpty()&&Put(Available[Rng.RandRange(0,Available.Num()-1)],Options,Rng);
    };
    auto Yard=[&]()
    {
        const int First=Round.MapId?FogRoom::FirstBasin:FogRoom::FirstNorth;
        auto Pick=[&](int Index,int Count,FPool Options)
        {
            return Put(First+Index+Outside.RandRange(0,Count-1),Options,Outside);
        };
        // Top and lower shelf face the walkable side. Reserve separate benches
        // so a single station stop never concentrates both valuable articles.
        if(!Pick(0,3,{0,1,2,Cloth,Regulator,FogStore::Water,CareSpirit})||
           !Pick(3,2,{CareRation,CareTobacco,Clasps,1,Cloth}))return false;
        if(Round.MapId==0)
            return Pick(7,4,{4,5,Optics,6})&&Pick(11,4,{1,2,4,5,7});
        return Pick(7,3,{4,5,Optics,6})&&Pick(12,3,{1,2,4,5,7});
    };
    // Append to the original serials with a separate stream. Restoring
    // an old round therefore never recasts a previous find as a new gun.
    auto Armory=[&]()
    {
        FRandomStream Arms(int32(uint32(Round.Seed)^0x69de84a3u^(uint32(Round.MapId)<<21)));
        const int Barrel=Arms.RandRange(0,5);
        const int Drawer=Arms.RandRange(6,8);
        const int Table=Arms.RandRange(9,10);
        const int Stored=Arms.RandRange(0,5)<Round.Level+1?2:1;
        const int Loose=Arms.RandRange(0,4)==0?2:1;
        return Put(FogRoom::FirstArm+Barrel,{Kind(Primary,Stored)},Arms)&&
            Put(FogRoom::FirstArm+Drawer,{ShoreSidearm(Round.MapId)},Arms)&&
            Put(FogRoom::FirstArm+Table,{Kind(Primary,Loose)},Arms);
    };
    auto Worksites=[&]()
    {
        if(Round.MapId==1)
        {
            FRandomStream Pump(int32(uint32(Round.Seed)^0x664510b1u));
            return Put(FogRoom::FirstPump,{Lenses,Cloth},Pump)&&
                Put(FogRoom::FirstPump+1,{Regulator,Clasps},Pump);
        }
        if(Round.MapId!=0)return true;
        FRandomStream Retail(int32(uint32(Round.Seed)^0x241bb431u));
        return Put(FogRoom::FirstMarket,{Clasps,Regulator},Retail)&&
            Put(FogRoom::FirstMarket+1,{Regulator,Cloth},Retail)&&
            Put(FogRoom::FirstMarket+2,{Lenses,Optics},Retail)&&
            Put(FogRoom::FirstMarket+3,{Optics,Lenses,Cloth},Retail);
    };
    const int Grade=Rng.RandRange(0,5)<Round.Level+1?2:1;
    const bool Ready=Stock(EPlace::Counter,{Clasps,Regulator,Optics,Cloth})&&
        Stock(EPlace::Lower,{0,2,3,CareGauze,Cloth})&&
        Stock(EPlace::Long,{Kind(Primary,Grade),Kind(Primary,1),Kind(Primary,2)})&&
        Stock(Rng.RandRange(0,1)?EPlace::Base:EPlace::Upper,{RifleFull,Box,Lenses,PlateKind(1)})&&
        Stock(EPlace::Seat,{4,6,7,Optics})&&
        Stock(EPlace::Under,{CareRelief,CareGauze,CareSeal,Patch})&&
        (Round.MapId!=0||(Stock(EPlace::Passage,{Cloth,2,3})&&
            Stock(EPlace::Market,{CareGauze,CareRelief,CareSeal})&&
            Stock(EPlace::Office,{Clasps,Regulator,Lenses})))&&Yard()&&
        Put(FogRoom::FirstFreight+Outside.RandRange(0,int(UE_ARRAY_COUNT(FogRoom::FreightSlots))-1),
            {0,1,2,Cloth,Clasps,Regulator},Outside)&&Armory()&&Worksites();
    if(!Ready)
    {
        bMapFault=true;
        UE_LOG(LogTemp,Error,TEXT("Unable to place repair room stock (%d)."),Round.MapId);
    }
}

void AFogRun::ProgressShelf(FFogRunner& Who,float Dt)
{
    auto* Ch=Who.Body.Get();
    auto* AI=Who.Pilot.Get();
    const int Index=Who.ActivityNode;
    if(!Ch||!AI||Ch->Transit.IsBusy()){Abort(Who);return;}
    auto& P=Ch->Pose;
    Who.ActivityLeft=FMath::Max(0.f,Who.ActivityLeft-Dt);
    const float T=1.f-Who.ActivityLeft/Who.ActivityTime;
    P.bShelfReach=true;
    P.DeskReach=FMath::SmoothStep(.19f,.56f,T)*(1.f-FMath::SmoothStep(.67f,.96f,T));
    if(Index>=0)
    {
        const auto* Point=Node(Index);
        if(Who.Target!=Index||Near(Who)!=Index||!Point||Point->Inserts.IsEmpty()||
            !Point->Inserts[0]->IsVisible()){Abort(Who);return;}
        const FBox Box=Point->Inserts[0]->Bounds.GetBox();
        const FVector Feet=Ch->FootPoint(),Centre=Box.GetCenter();
        const bool Low=Centre.Z-Feet.Z<79.;
        if(Low&&!Ch->SetPosture(ERidgeStance::Low,false)){Abort(Who);return;}
        AI->Face(*Ch,Centre-Ch->FieldEye(),Dt);
        const FVector Edge=Box.GetClosestPointTo(FVector(Feet.X,Feet.Y,Box.Max.Z));
        const FVector Target=FMath::Lerp(Edge,Centre,.24)+FVector(0,0,2.5);
        P.DeskPalm=Ch->GetActorQuat().UnrotateVector(Target-Feet);
        P.DeskTurn=FMath::Lerp(-15.f,13.f,P.DeskReach);
        if(T>=.63f)
        {
            // Gather revalidates the actual item, pack capacity and sight line.
            // A second runner can win the race during the reach.
            Who.Activity=EFogActivity::None;
            GatherAtCase(Who,Index);
            Who.Activity=EFogActivity::PickShelf;Who.ActivityNode=INDEX_NONE;
        }
    }
    if(Who.ActivityLeft<=0.f)
    {
        // A seat and its under-seat parcel can share the same reaching area.
        // Finish the rise before planning another pickup from the same spot.
        // Interruptions still use Abort immediately; no item is reserved here.
        const bool Rising=Ch->Stance==ERidgeStance::Low;
        Abort(Who);
        if(Rising)Who.NextPlan=R().Elapsed+FRidgePose::CrouchSeconds;
    }
}

TArray<FVector> FogRoom::Route(const AFogRun& Run,const FVector& Start,int Id,bool CanClimb)
{
    if(const auto* Bin=Id>=Fog::FirstDrop?Run.R().Cache(Id):nullptr;Bin&&Bin->RoomSlot>=0)
    {
        // A nearest point in a circle could be on the opposite side of
        // a partition. Approach the aisle in front of the actual support.
        const auto& Site=SlotAt(Bin->RoomSlot);
        const auto Frame=SlotFrame(Run.R().MapId,Bin->RoomSlot);
        const auto Front=(Site.Stand-Site.At).GetSafeNormal2D();
        const auto Goal=Frame.TransformPosition(Site.Stand+Front*29.);
        // Finish perpendicular to the furniture, not at the nearest path-grid
        // sample. The controller brakes one stop radius before this waypoint.
        auto Path=Run.Path.To(Start,Goal,false,CanClimb);
        if(!Path.IsEmpty())Path.Add(Frame.TransformPosition(Site.Stand-Front*20.));
        return Path;
    }
    return Run.Path.To(Start,Run.Spot(Id),Id<Fog::West||Id>=Fog::FirstDrop,CanClimb);
}

// Verify the authored caches separately from the floor displays. This also
// catches a missing mesh or a second item pushed into the same slot.
FTransform FogRoom::MapFrame(int Map){return Places[Map].Frame();}
#if !UE_BUILD_SHIPPING
FVector FogRoom::StandAt(int Map,int Slot){return SlotFrame(Map,Slot).TransformPosition(SlotAt(Slot).Stand);}
bool FogRoom::CheckMap(AFogRun& Run)
{
    const auto& S=Run.R();
    const int Expected=Stocked(S.MapId);
    if(S.Caches.Num()!=Fog::Relay-VacantCases+Expected||Run.Points.Num()!=45+Expected)return false;
    TSet<int> Used;
    int Cases=0;
    for(const auto& C:S.Caches)
    {
        const auto* P=Run.Node(C.Serial);
        if(!P)return false;
        if(C.RoomSlot<0)
        {
            if(C.Serial<0||C.Serial>=35)return false;
            ++Cases;
            continue;
        }
        if(C.RoomSlot>=EndSlots||(C.RoomSlot>=FirstMarket&&int(C.RoomSlot>=FirstPump)!=S.MapId)||(C.RoomSlot>=FirstNorth&&C.RoomSlot<FirstFreight&&int(C.RoomSlot>=FirstBasin)!=S.MapId)||
            Used.Contains(C.RoomSlot)||
            C.Serial<Fog::FirstDrop||C.Contents.Num()+C.Extras.Num()!=1||C.Equipment||
            P->Inserts.Num()!=1||!P->Inserts[0]->IsVisible()||!P->Inserts[0]->GetStaticMesh()||
            P->Frame->IsVisible()||P->Lid->IsVisible())return false;
        Used.Add(C.RoomSlot);
        const auto& Slot=SlotAt(C.RoomSlot);
        const auto Pos=SlotFrame(S.MapId,C.RoomSlot).InverseTransformPosition(P->GetActorLocation());
        const auto Box=P->Inserts[0]->Bounds.GetBox();
        const double Floor=Slot.Min.Z;
        if(!Pos.Equals(Slot.At,.05)||FMath::Abs(Box.Min.Z-Floor)>.12)return false;
    }
    return Cases==Fog::Relay-VacantCases&&Used.Num()==Expected;
}
#endif
