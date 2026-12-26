#include "FogPoint.h"
#include "FogRoom.h"
#include "RidgeTypes.h"
#include "FogService.h"
#include "FogRecord.h"
#include "FogStockModels.h"
#include "FogStockSites.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogLabStock.h"
#include "FogDistrict.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"

bool AFogPoint::DisplayLab(FFogCache& C,const FVector& Floor,bool Fresh)
{
    const auto* Bay=DisplayShelf;
    if(Fresh&&!Bay)return true;
    if(!Bay||C.bSupply||C.FallenId>=0||C.bRelocated||!FindCaseWall(C))return false;
    const FQuat Facing=FRotator(0,Bay->Yaw,0).Quaternion();
    const FVector Base=Floor+FVector(Bay->X,Bay->Y,0);
    const FVector Anchor=Base+Facing.GetForwardVector()*Bay->Setback();
    if(!Fresh&&(!C.bLabDisplay||!C.Position.Equals(Anchor,1)))return false;
    if(Bay->Surface!=LabStock::Floor)
    {
        // District fixtures have a single solid hull even over empty shelf
        // space. Only this exact authored hull can be ignored for sight tests.
        const FVector Half=Bay->Surface==LabStock::Seat?FVector(25.5,94.5,41):
            Bay->Surface==LabStock::Counter?FVector(40,98,48):FVector(24.5,60.5,94);
        for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
        {
            const auto& Bounds=It->Shape->Bounds;
            if(Bounds.Origin.Equals(Base+FVector(0,0,Half.Z),1.1)&&
                Bounds.BoxExtent.Equals(Facing.RotateVector(Half).GetAbs(),1.1))
            {LabFixture=*It;break;}
        }
        if(!LabFixture.IsValid())
        {
            UE_LOG(LogTemp,Error,TEXT("Stock display %d missing support at %s"),C.Serial,*Base.ToString());
            return false;
        }
    }
    CaseWall->SetActorEnableCollision(false);
    SetActorLocationAndRotation(Anchor,Facing,false,nullptr,ETeleportType::TeleportPhysics);
    if(!GetActorLocation().Equals(Anchor,.1))return false;
    C.Position=Anchor;C.CaseRotation=Facing;
    C.bLabDisplay=C.bSearched=true;
    C.Opening=1.f;
    ShowStock(C,true);
    return ExposedItems.Num()==C.StockPieces(false).Num();
}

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
namespace
{
    UStaticMesh* StockShell(const TCHAR* Part)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Part,Part));
    }
    // An arrival case is beside the waiting bench, clear of the through road.
    // The bench belongs to the district, not the case (the latter can be towed).
    bool ArrivalBench(AFogPoint& Point,const FVector& Seat)
    {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/RepairRoom/SM_WaitingBench.SM_WaitingBench"));
        if(!Mesh)return false;
        const FTransform Pose(FRotator(0,-90,0),Seat+FVector(0,0,41));
        auto* Stand=Point.GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),
            Pose,&Point,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Stand)return false;
        Stand->HalfSize=FVector(25.5,94.5,41);
        Stand->FinishSpawning(Pose);
        auto* Bench=NewObject<UStaticMeshComponent>(Stand,NAME_None,RF_Transient);
        Bench->SetupAttachment(Stand->Shape);
        Bench->SetRelativeLocation(FVector(0,0,-41));
        Bench->SetStaticMesh(Mesh);
        Bench->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bench->SetCanEverAffectNavigation(false);
        Bench->RegisterComponent();
        return Bench->IsRegistered();
    }
}
const TCHAR* AFogPoint::FixtureName()const
{
    switch(Fixture)
    {
        case EFogFixture::Clinic:return TEXT("急救柜");
        case EFogFixture::Archive:return TEXT("档案抽屉");
        case EFogFixture::Luggage:return TEXT("行李包");
        case EFogFixture::Workshop:return TEXT("工具柜");
        default:return TEXT("周转箱");
    }
}
FVector AFogPoint::ShellHalf()const
{
    switch(Fixture)
    {
        case EFogFixture::Clinic:return FVector(24,29.5,54);
        case EFogFixture::Archive:return FVector(28.5,27,38);
        case EFogFixture::Luggage:return FVector(19,26,32);
        case EFogFixture::Workshop:return FVector(29.5,44.2,44);
        default:return CaseHalf();
    }
}
bool AFogPoint::FitHousing(FFogCache& C,int Map,int Delivery,const FVector& Base)
{
    if(C.bSupply||C.RoomSlot>=0||C.FallenId>=0||C.Serial>=Fog::Relay)return true;
    static_assert(UE_ARRAY_COUNT(FogStock::Sites[0])==Fog::Relay);
    if(C.Serial<0||Map<0||Map>=Fog::FieldCount)return false;
    DisplayShelf=LabStock::Find(C.Serial,Map);
    if(DisplayShelf)return DisplayLab(C,Base,!C.bLabDisplay);
    if(C.bLabDisplay||!FindCaseWall(C))return false;
    const auto& Site=FogStock::Sites[Map][C.Serial];
    const auto Style=C.Serial==Delivery?EFogFixture::Freight:Site.Kind;
    const FVector At(Base.X+Site.X,Base.Y+Site.Y,GetActorLocation().Z);
    if(C.Serial==0&&!ArrivalBench(*this,At+FVector(156,0,0)))return false;
    // This is the numbered housing of site 18, not another collectible.
    // It follows the case when towed. The contents remain the sole reward.
    if(Map==Fog::Lab&&C.Serial==Fog::CoreCase&&Style==EFogFixture::Freight)
    {
        auto* Housing=StockShell(TEXT("LabRecorder"));
        auto* Cover=StockShell(TEXT("LabRecorderLid"));
        if(!Housing||!Cover)return false;
        Frame->SetStaticMesh(Housing);
        Lid->SetStaticMesh(Cover);
    }
    if(Style!=Fixture)
    {
        if(Fixture!=EFogFixture::Freight)return false;
        UStaticMesh* Shell=nullptr;
        UStaticMesh* Leaf=nullptr;
        UStaticMesh* Second=nullptr;
        switch(Style)
        {
            case EFogFixture::Clinic:
                Shell=StockShell(TEXT("AidStand"));Leaf=StockShell(TEXT("AidLeft"));Second=StockShell(TEXT("AidRight"));break;
            case EFogFixture::Archive:
                Shell=StockShell(TEXT("FileStand"));Leaf=StockShell(TEXT("FileTray"));break;
            case EFogFixture::Luggage:
                Shell=StockShell(TEXT("FieldSatchel"));Leaf=StockShell(TEXT("SatchelCap"));break;
            case EFogFixture::Workshop:
                Shell=StockShell(TEXT("SpareBench"));Leaf=StockShell(TEXT("BenchPull"));Second=StockShell(TEXT("RollSlat"));break;
            default:return false;
        }
        if(!Shell||!Leaf||(!Second&&(Style==EFogFixture::Clinic||Style==EFogFixture::Workshop)))return false;
        Fixture=Style;
        if(!C.ShelfLimit)C.ShelfLimit=(Style==EFogFixture::Workshop?4:Style==EFogFixture::Clinic?3:2)*7;
        Frame->SetStaticMesh(Shell);
        Lid->SetStaticMesh(Leaf);
        if(Second)
        {
            const int Count=Style==EFogFixture::Clinic?1:8;
            for(int I=0;I<Count;++I)
            {
                auto* Panel=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
                Panel->SetupAttachment(Frame);
                Panel->SetMobility(EComponentMobility::Movable);
                Panel->SetStaticMesh(Second);
                Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Panel->SetGenerateOverlapEvents(false);Panel->SetCanEverAffectNavigation(false);
                Panel->RegisterComponent();
                Panels.Add(Panel);
            }
        }
    }
    // Bind the original wall before moving either actor. Use the same rigid
    // transform as towing, but a first placement is not a player relocation.
    auto* Wall=CaseWall.Get();
    Wall->HalfSize=ShellHalf();
    Wall->Shape->SetBoxExtent(Wall->HalfSize);
    if(!C.bRelocated)
    {
        if(!MoveCase(C,At,FRotator(0,Site.Yaw,0).Quaternion()))return false;
        C.bRelocated=false;
    }
    SetOpening(C.Opening);
    return true;
}

void AFogPoint::CopyCase(const AFogPoint& Other)
{
    Frame->SetStaticMesh(Other.Frame->GetStaticMesh());
    Lid->SetStaticMesh(Other.Lid->GetStaticMesh());
    BundleAsset=Other.BundleAsset;
}
// This child belongs to the displayed gun. It must never occupy a separate
// loot index or respond to pickup traces, even when the parent is reused.
UStaticMeshComponent* AFogPoint::ShowSeated(UStaticMeshComponent* Parent,int32 Shell)
{
    static const FName Tag(TEXT("SeatedDisplay"));
    UStaticMeshComponent* Unit=nullptr;
    for(USceneComponent* Child:Parent->GetAttachChildren())
        if(Child&&Child->ComponentHasTag(Tag)){Unit=Cast<UStaticMeshComponent>(Child);break;}
    if(!FogStore::IsMag(Shell))
    {
        if(Unit)Unit->DestroyComponent();
        return nullptr;
    }
    const auto* Name=Dispatch::Names[FogStore::Model(Shell)];
    auto* Asset=LoadObject<UStaticMesh>(nullptr,*Dispatch::ExhibitPath(Name));
    if(!ensure(Asset))return nullptr;
    if(!Unit)
    {
        Unit=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Unit->SetupAttachment(Parent);
        Unit->SetMobility(EComponentMobility::Movable);
        Unit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Unit->SetGenerateOverlapEvents(false);Unit->SetCanEverAffectNavigation(false);
        Unit->SetRelativeLocation(FRidgePose::MagazineHome());
        Unit->ComponentTags.Add(Tag);
        Unit->RegisterComponent();
    }
    Unit->SetStaticMesh(Asset);
    Unit->SetVisibility(true);
    return Unit;
}

void AFogPoint::ShowStock(const FFogCache& C,bool Loose,bool Reveal)
{
    Loose|=C.bLabDisplay;
    TArray<FFogTile> Previous;
    if(C.bLabDisplay)Swap(Previous,ExposedItems);
    ExposedItems.Reset();
    if(C.FallenId>=0){ShowRemains(C);return;}
    Frame->SetVisibility(!Loose);
    Lid->SetVisibility(!Loose);
    if(!Reveal)return;
    auto Make=[this](USceneComponent* Parent)
    {
        auto* Part=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);Part->SetCanEverAffectNavigation(false);
        Part->RegisterComponent();
        return Part;
    };
    if(!Loose&&!Tray&&Fixture==EFogFixture::Freight)
    {
        Tray=Make(Frame);
        Tray->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_StockCarrier.SM_StockCarrier")));
        SetOpening(LidOpen);
    }
    int Drawn=0;
    auto Next=[&]()
    {
        if(Drawn==Inserts.Num())
        {
            auto* Parent=Fixture==EFogFixture::Archive?Lid.Get():!Loose&&Tray?Tray.Get():Frame.Get();
            Inserts.Add(Make(Parent));
        }
        auto* Part=Inserts[Drawn++].Get();
        Part->SetVisibility(true);return Part;
    };
    bool SeenPrimary=false;
    auto Fit=[&](int K,double X,double Y,double SX,double SY,FRotator Rot=FRotator::ZeroRotator,const FFogTile* Display=nullptr,double BaseZ=0.,double Height=22.)
    {
        const bool Primary=FogStore::IsGear(K)&&FogStore::SlotOf(K)==FogStore::Primary;
        const auto State=Display?Display->State:Primary&&!SeenPrimary&&C.Rank(FogStore::Primary)==FogStore::GradeOf(K)?
            C.Rating.Details[FogStore::Primary]:C.PeekExtra(K);
        SeenPrimary|=Primary;
        const int Id=FogService::CurrentModel(K,State);if(Id<0||Id>=int(UE_ARRAY_COUNT(Dispatch::Names)))return;
        const auto* Name=Dispatch::Names[Id];
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Dispatch::ExhibitPath(Name));
        if(!ensure(Mesh))return;
        auto* Part=Next();Part->SetStaticMesh(Mesh);
        if(Display)ExposedItems.Add(*Display);
        auto Footprint=Mesh->GetBounds();
        if(const auto* Shell=ShowSeated(Part,Primary?State.Seated:INDEX_NONE))
            Footprint=Footprint+Shell->GetStaticMesh()->GetBounds().TransformBy(Shell->GetRelativeTransform());
        const auto Bounds=Footprint.TransformBy(FTransform(Rot));
        auto Extent=Bounds.BoxExtent.ComponentMax(FVector(.1));
        double Scale=FMath::Min(1.0,FMath::Min(SX/(2*Extent.X),SY/(2*Extent.Y)));
        Scale=FMath::Min(Scale,(Loose?35.:Height)/(2*Extent.Z));
        Part->SetRelativeTransform(FTransform(Rot,FVector(X,Y,BaseZ+Extent.Z*Scale+.35)-Bounds.Origin*Scale,FVector(Scale)));
    };
    TArray<int32,TInlineAllocator<20>> Gear;
    for(int I:{1,0,2,3,4,5,6,7})if(C.Rank(I))Gear.Add(FogStore::Kind(I,C.Rank(I)));
    for(int K:C.Extras)Gear.Add(K);
    if(C.RoomSlot>=0)
    {
        Gear.Append(C.Contents);
        if(ensure(Gear.Num()<=1)&&Gear.Num()==1)
        {
            const int K=Gear[0];
            const auto Spec=FogStore::IsGear(K)&&C.Rank(FogStore::SlotOf(K))?
                C.Rating.Details[FogStore::SlotOf(K)]:C.PeekExtra(K);
            auto* Part=Next();
            if(!ensure(FogRoom::Fit(C.RoomSlot,K,Spec,Part)))Part->SetVisibility(false);
            else
            {
                ShowSeated(Part,FogStore::RifleGun(K)?Spec.Seated:INDEX_NONE);
                ExposedItems.Emplace(K,INDEX_NONE,false,Spec);
            }
        }
    }
    else if(C.bLabDisplay)
    {
        const auto& Bay=*DisplayShelf;
        auto Stock=C.StockPieces(false);
        // Keep each surviving object in its slot, including identical stacks.
        // A look-alike must not jump into the slot just cleared by F.
        uint32 Taken=0;
        const auto Footprint=[](int Slot){return Slot==LabStock::LongSlot?((7u<<3)|(1u<<LabStock::LongSlot)):1u<<Slot;};
        for(const auto& Old:Previous)
        {
            if(Old.Cell==PickingCell&&Previous.Num()>Stock.Num())continue;
            const int At=Stock.IndexOfByPredicate([&](const FFogTile& Item)
                {return Item.Cell<0&&Item.Kind==Old.Kind&&Item.State==Old.State;});
            if(At<0||Old.Cell<0)continue;
            Stock[At].Cell=Old.Cell;Taken|=Footprint(Old.Cell);
        }
        for(auto& T:Stock)
        {
            const int K=T.Kind;
            if(T.Cell<0)
            {
                const bool FloorOnly=Bay.Surface==LabStock::Floor||
                    (FogStore::IsGear(K)&&FogStore::SlotOf(K)!=FogStore::Pack);
                if(FogStore::RifleGun(K)&&!(Taken&Footprint(LabStock::LongSlot)))
                {T.Cell=LabStock::LongSlot;Taken|=Footprint(LabStock::LongSlot);}
                for(int J=FloorOnly?3:0;T.Cell<0&&J<LabStock::Limit;++J)
                {
                    if(Taken&(1u<<J))continue;
                    if(J<3&&Bay.Surface==LabStock::Counter&&J<2&&FogStore::Area(K)>1)continue;
                    T.Cell=J;Taken|=1u<<J;break;
                }
            }
            if(!ensure(T.Cell>=0))continue;
            const auto Pos=LabStock::Place(Bay,T.Cell);
            const bool Flat=FogStore::IsGear(K)&&(FogStore::SlotOf(K)==1||FogStore::SlotOf(K)==2);
            Fit(K,Pos.X,Pos.Y,Pos.Depth,Pos.Width,FRotator(Flat?-90.:0.,T.Cell==LabStock::LongSlot?90.:(T.Cell%3-1)*4.,FogStore::RifleGun(K)?90.:0.),&T,Pos.Z);
        }
    }
    else if(Loose)
    {
        const auto Stock=C.StockPieces(false);
        // A long weapon lies on its side. Separate lanes outside the
        // small-loot grid preserve full scale without masking nearby items.
        int LongCount=0,SmallCount=0;
        for(int I=0;I<Stock.Num()&&I<12;++I)
        {
            const int K=Stock[I].Kind;
            if(FogStore::RifleGun(K))
            {
                Fit(K,0.,LongCount++*42.,116.,41.,FRotator(0,0,90),&Stock[I]);
                continue;
            }
            const bool Flat=FogStore::IsGear(K)&&(FogStore::SlotOf(K)==1||FogStore::SlotOf(K)==2);
            const auto Rot=Flat?FRotator(-90,0,0):FogStore::IsMag(K)?FRotator(0,0,90):FRotator::ZeroRotator;
            if(Stock.Num()==1)Fit(K,0.,0.,88.,62.,Rot,&Stock[I]);
            else
            {
                const int J=SmallCount++;
                const bool WithLong=Stock.ContainsByPredicate([](const auto& Piece){return FogStore::RifleGun(Piece.Kind);});
                Fit(K,(J%2?1:-1)*(38.+(J/6)*33),((J/2)%3-1)*34.-(WithLong?75.:0.),31,31,Rot,&Stock[I]);
            }
        }
    }
    else if(Fixture!=EFogFixture::Freight)
    {
        Gear.Append(C.Contents);
        // Each object sits on a real shelf in the model. The archive contents
        // move with the drawer. The satchel has a sewn lining and a narrow opening.
        const bool Aid=Fixture==EFogFixture::Clinic;
        const bool File=Fixture==EFogFixture::Archive;
        const bool Soft=Fixture==EFogFixture::Luggage;
        const int Count=Gear.Num();
        for(int I=0;I<Count;++I)
        {
            const int Level=Aid?I%2:0;
            const int N=Aid?(Count+1-Level)/2:Count;
            const int J=Aid?I/2:I;
            const double D=Soft?18.:File?32.:Aid?25.:37.;
            const double Width=Soft?34.:File?43.:Aid?51.:75.;
            const int Cols=FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(N*Width/D)),1,N);
            const int Rows=(N+Cols-1)/Cols;
            const double DX=D/Rows,DY=Width/Cols;
            const double Bottom=Soft?48.:File?45.1:Aid?(Level?72.9:40.9):26.7;
            const double Center=Soft?-1.:File?-7.:Aid?.5:-2.;
            Fit(Gear[I],Center-D*.5+(J/Cols+.5)*DX,(-Cols*.5+J%Cols+.5)*DY,
                DX-.6,DY-.6,FRotator(0,90,0),nullptr,Bottom,Soft?10.:File?16.:22.);
        }
    }
    else
    {
        double Edge=-35.;
        if(C.Equipment&Fog::FieldPack)
        {
            Fit(Gear[0],0,Edge+14.5,44.,27.,FRotator(-90,0,0));Edge+=29.;Gear.RemoveAt(0);
        }
        if(C.Equipment&Fog::LinkUnit)
        {
            Fit(Gear[0],0,Edge+5,44.,9.);Edge+=10.;Gear.RemoveAt(0);
        }
        for(int K:C.Contents)Gear.Add(K);
        const int N=FMath::Min(Gear.Num(),9);
        const int Columns=N<2?1:N<=4?2:3;
        const double SX=44./Columns,SY=(35.-Edge)/FMath::Max(1,(N+Columns-1)/Columns);
        for(int I=0;I<N;++I)
            Fit(Gear[I],-22.+(I%Columns+.5)*SX,Edge+(I/Columns+.5)*SY,SX-1.,SY-1.);
    }
    for(int I=Drawn;I<Inserts.Num();++I)Inserts[I]->SetVisibility(false,true);
}
void AFogPoint::SetOpening(float Fraction)
{
    const float T=FMath::Clamp(Fraction,0.f,1.f);
    LidOpen=T;
    const double Open=T*T*(3-2*T);
    switch(Fixture)
    {
        case EFogFixture::Clinic:
            Lid->SetRelativeLocationAndRotation(FVector(-19.75,26.35,0),FRotator(0,-109*Open,0));
            Panels[0]->SetRelativeLocationAndRotation(FVector(-19.75,-26.35,0),FRotator(0,109*Open,0));
            break;
        case EFogFixture::Archive:
            Lid->SetRelativeLocationAndRotation(FVector(-34*Open,0,0),FRotator::ZeroRotator);
            break;
        case EFogFixture::Luggage:
            Lid->SetRelativeLocationAndRotation(FVector(12.616,0,57.766),FRotator(-115*Open,0,0));
            break;
        case EFogFixture::Workshop:
        {
            const double Rail=26.7+38.2*Open;
            Lid->SetRelativeLocationAndRotation(FVector(-26.1,0,Rail),FRotator::ZeroRotator);
            for(int I=0;I<Panels.Num();++I)
            {
                const double Z=Rail+5.8+5.*I;
                Panels[I]->SetVisibility(Z<71.5);
                if(Z<71.5)Panels[I]->SetRelativeTransform(FTransform(FRotator(0,-90,0),FVector(-26.1,0,Z),FVector(79.4/179.,.42,5.04/12.)));
            }
            break;
        }
        default:
            Lid->SetRelativeRotation(FRotator(-104*Open,0,0));
            if(Tray)Tray->SetRelativeLocation(FVector(0,0,FMath::Lerp(16.f,43.f,FMath::SmoothStep(.47f,1.f,T))));
            break;
    }
}
