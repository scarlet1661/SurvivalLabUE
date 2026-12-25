#include "FogPoint.h"
#include "FogRoom.h"
#include "FogService.h"
#include "FogRecord.h"
#include "FogStockModels.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogLabStock.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"

bool AFogPoint::DisplayLab(FFogCache& C,const FVector& Floor,bool Fresh)
{
    const auto* Bay=LabStock::Find(C.Serial);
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
            UE_LOG(LogTemp,Error,TEXT("B1 display %d missing support at %s"),C.Serial,*Base.ToString());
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
void AFogPoint::CopyCase(const AFogPoint& Other)
{
    Frame->SetStaticMesh(Other.Frame->GetStaticMesh());
    Lid->SetStaticMesh(Other.Lid->GetStaticMesh());
    BundleAsset=Other.BundleAsset;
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
    if(!Loose&&!Tray)
    {
        Tray=Make(Frame);
        Tray->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_StockCarrier.SM_StockCarrier")));
        SetOpening(LidOpen);
    }
    int Drawn=0;
    auto Next=[&]()
    {
        if(Drawn==Inserts.Num())Inserts.Add(Make(Loose?Frame.Get():Tray.Get()));
        auto* Part=Inserts[Drawn++].Get();
        Part->SetVisibility(true);return Part;
    };
    bool SeenPrimary=false;
    auto Fit=[&](int K,double X,double Y,double SX,double SY,FRotator Rot=FRotator::ZeroRotator,const FFogTile* Display=nullptr,double BaseZ=0.)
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
        const auto Bounds=Mesh->GetBounds().TransformBy(FTransform(Rot));
        auto Extent=Bounds.BoxExtent.ComponentMax(FVector(.1));
        double Scale=FMath::Min(1.0,FMath::Min(SX/(2*Extent.X),SY/(2*Extent.Y)));
        Scale=FMath::Min(Scale,(Loose?35.:22.)/(2*Extent.Z));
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
            else ExposedItems.Emplace(K,INDEX_NONE,false,Spec);
        }
    }
    else if(C.bLabDisplay)
    {
        const auto& Bay=*LabStock::Find(C.Serial);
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
            Fit(K,Pos.X,Pos.Y,Pos.Depth,Pos.Width,FRotator(Flat?-90.:0.,T.Cell==LabStock::LongSlot?90.:(T.Cell%3-1)*4.,0.),&T,Pos.Z);
        }
    }
    else if(Loose)
    {
        const auto Stock=C.StockPieces(false);
        for(int I=0;I<Stock.Num()&&I<12;++I)
        {
            const int K=Stock[I].Kind;
            const bool Flat=FogStore::IsGear(K)&&(FogStore::SlotOf(K)==1||FogStore::SlotOf(K)==2);
            const auto Rot=Flat?FRotator(-90,0,0):FRotator::ZeroRotator;
            if(Stock.Num()==1)Fit(K,0.,0.,88.,62.,Rot,&Stock[I]);
            else Fit(K,(I%2?1:-1)*(38.+(I/6)*33),((I/2)%3-1)*34.,31,31,Rot,&Stock[I]);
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
    for(int I=Drawn;I<Inserts.Num();++I)Inserts[I]->SetVisibility(false);
}
void AFogPoint::SetOpening(float Fraction)
{
    const float T=FMath::Clamp(Fraction,0.f,1.f);
    LidOpen=T;
    Lid->SetRelativeRotation(FRotator(-104*T*T*(3-2*T),0,0));
    if(Tray)Tray->SetRelativeLocation(FVector(0,0,FMath::Lerp(16.f,43.f,FMath::SmoothStep(.47f,1.f,T))));
}
