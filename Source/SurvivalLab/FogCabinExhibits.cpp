#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "FogCabinStores.h"
#include "FogService.h"
#include "FogStockModels.h"
#include "RidgeController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Objects on the shelves are views of the save, never independent pickups.
void AFogCabin::RefreshContents()
{
    auto* V=PC?PC->Voyage():nullptr;
    if(!V||!bReady)return;
    const auto& C=V->Ledger.Cabin;
    ExhibitRevision=V->Ledger.Revision;
    for(int I=Exhibits.Num()-1;I>=0;--I)
        if(IsValid(Exhibits[I]))Exhibits[I]->DestroyComponent();
    Exhibits.Reset();
    auto Place=[&](const FFogTile& T,const Cabin06::FSite& SiteData,FVector Limit=FVector::ZeroVector,double Base=-1.)
    {
        const int Style=FogService::CurrentModel(T.Kind,T.State);
        if(Style<0||Style>=int(UE_ARRAY_COUNT(Dispatch::Names)))return;
        const auto* Id=Dispatch::Names[Style];
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Id,Id));
        if(!Asset){UE_LOG(LogTemp,Error,TEXT("Missing shelf model %s"),Id);return;}
        auto* Piece=NewObject<UStaticMeshComponent>(this);
        Piece->SetupAttachment(GetRootComponent());
        Piece->SetStaticMesh(Asset);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        auto Pivot=SiteData.At;
        if(Limit.X>0.)
        {
            const FBox Bounds=Asset->GetBoundingBox().TransformBy(FTransform(SiteData.Rotation));
            const FVector Size=Bounds.GetSize().ComponentMax(FVector(1.));
            const double Ratio=FMath::Min(1.,(Limit/Size).GetMin());
            Piece->SetRelativeScale3D(FVector(Ratio));
            Pivot-=Bounds.GetCenter()*Ratio;
            if(Base>=0.)Pivot.Z=Base-Bounds.Min.Z*Ratio;
        }
        Piece->SetRelativeLocationAndRotation(Pivot,SiteData.Rotation);
        Piece->RegisterComponent();
        Exhibits.Add(Piece);
        if(T.State.ExtraCode())
        {
            TArray<TObjectPtr<UStaticMeshComponent>> Layers;
            Dispatch::StyleLayers(Piece,T.State.ExtraCode(),Layers,false);
            for(auto& ExtraPart:Layers)if(ExtraPart)Exhibits.Add(ExtraPart);
        }
    };
    for(const auto& T:C.Racks)Place(T,Cabin06::WeaponLong[T.Cell]);
    for(int I=0;I<2;++I)
    {
        int Used=0;
        const int A=I?CabinStock::RackB:CabinStock::RackA;
        for(int Pass=0;Pass<3&&Used<3;++Pass)
            for(int K=FogStore::Sidearms;K<FogStore::Sidearms+2&&Used<3;++K)
                if(CabinStock::ShortCount(C,A,K)>Pass)
                    Place({K,0},Cabin06::WeaponShort[I*3+Used++]);
    }
    for(const auto& T:C.Showcase)
    {
        auto Point=Cabin06::Display[T.Cell*2];
        Point.At.X+=11.3;
        if(FogStore::IsGear(T.Kind)&&FogStore::SlotOf(T.Kind)==FogStore::Primary)Point.Rotation=FRotator(0,0,0);
        Place(T,Point,FVector(42.,23.,35.),Point.At.Z);
    }
    int Ear=0,HelmetCount=0;
    bool Mask=false,Armour=false,Pack=false;
    auto Sorted=C.Wardrobe;
    Sorted.Sort([](const FFogTile& A,const FFogTile& B){return A.Cell<B.Cell;});
    for(const auto& T:Sorted)
    {
        const auto* Shelf=Cabin06::GearShelf;
        const int Kind=FogStore::SlotOf(T.Kind);
        if(Kind==FogStore::Headset&&Ear<2)Place(T,Shelf[Ear++],FVector(24,18,34),31.9);
        else if(Kind==FogStore::Mask&&!Mask){Mask=true;Place(T,Shelf[2],FVector(20,20,14),69.9);}
        else if(Kind==FogStore::Helmet&&HelmetCount<2)Place(T,Shelf[3+HelmetCount++],FVector(26,31,30));
        else if(Kind==FogStore::Pack&&!Pack){Pack=true;Place(T,Shelf[5],FVector(44,42,54),32.);}
        else if((Kind==FogStore::Vest||Kind==FogStore::Rig)&&!Armour)
        {Armour=true;Place(T,Cabin06::GearHang[5],FVector(45,47,46));}
    }
}
