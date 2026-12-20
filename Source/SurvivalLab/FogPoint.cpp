#include "FogPoint.h"
#include "FogRoom.h"
#include "FogService.h"
#include "FogRecord.h"
#include "FogStockModels.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
    auto Fit=[&](int K,double X,double Y,double SX,double SY,FRotator Rot=FRotator::ZeroRotator)
    {
        const bool Primary=FogStore::IsGear(K)&&FogStore::SlotOf(K)==FogStore::Primary;
        const auto State=Primary&&!SeenPrimary&&C.Rank(FogStore::Primary)==FogStore::GradeOf(K)?
            C.Rating.Details[FogStore::Primary]:C.PeekExtra(K);
        SeenPrimary|=Primary;
        const int Id=FogService::CurrentModel(K,State);if(Id<0||Id>=int(UE_ARRAY_COUNT(Dispatch::Names)))return;
        const auto* Name=Dispatch::Names[Id];
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
        if(!ensure(Mesh))return;
        auto* Part=Next();Part->SetStaticMesh(Mesh);
        const auto Bounds=Mesh->GetBounds().TransformBy(FTransform(Rot));
        auto Extent=Bounds.BoxExtent.ComponentMax(FVector(.1));
        double Scale=FMath::Min(1.0,FMath::Min(SX/(2*Extent.X),SY/(2*Extent.Y)));
        Scale=FMath::Min(Scale,(Loose?35.:22.)/(2*Extent.Z));
        Part->SetRelativeTransform(FTransform(Rot,FVector(X,Y,Extent.Z*Scale+.35)-Bounds.Origin*Scale,FVector(Scale)));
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
        }
    }
    else if(Loose)
    {
        // A training deck has no freight case or bundle template.
        if(!BundleAsset)Gear.Append(C.Contents);
        // Keep the waybill mount over its low central pile. Salvage sits beside it.
        for(int I=0;BundleAsset&&I<FMath::Min(C.Contents.Num(),3);++I)
        {
            auto* Part=Next();Part->SetStaticMesh(BundleAsset);
            Part->SetRelativeTransform(FTransform(FRotator(0,13*I-8,0),FVector(0,0,I*6.35)));
        }
        for(int I=0;I<Gear.Num()&&I<12;++I)
        {
            int K=Gear[I];bool Flat=FogStore::IsGear(K)&&(FogStore::SlotOf(K)==1||FogStore::SlotOf(K)==2);
            if(!BundleAsset&&Gear.Num()==1)
                Fit(K,0.,0.,88.,62.,Flat?FRotator(-90,0,0):FRotator::ZeroRotator);
            else Fit(K,(I%2?1:-1)*(38.+(I/6)*33),((I/2)%3-1)*34.,31,31,Flat?FRotator(-90,0,0):FRotator::ZeroRotator);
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
