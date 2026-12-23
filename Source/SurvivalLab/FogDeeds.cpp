#include "FogReach.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "HAL/CriticalSection.h"
#include "Kismet/GameplayStatics.h"

namespace FogReach
{
    FGuid Member(const ARidgeController& PC)
    {
        const auto* Story=PC.PersonalStory.Get();
        return Story&&Story->Signed()?Story->Identity:FGuid{};
    }

    FVector Center(int Id)
    {
        check(Id>=0&&Id<Plots);
        return {2000.+Side*(Id%3)+9600.*(Id/9),1300.+Side*(Id%9/3),0};
    }

    int Locate(FVector Feet)
    {
        if(Feet.ContainsNaN()||Feet.Z< -25.||Feet.Z>165.)return INDEX_NONE;
        // West and north edges inclusive. A shared edge belongs to exactly one lot.
        for(int I=0;I<Plots;++I)
        {
            const auto D=Feet-Center(I);
            if(D.X>=-Side/2&&D.X<Side/2&&D.Y>=-Side/2&&D.Y<Side/2)return I;
        }
        return INDEX_NONE;
    }

    bool Adjoins(int A,int B)
    {
        if(A<0||A>=Plots||B<0||B>=Plots)return false;
        const auto D=Center(A)-Center(B);
        return FMath::Abs(D.X)<=Side&&FMath::Abs(D.Y)<=Side;
    }

    FString Name(int Id)
    {
        if(Id<0||Id>=Plots)return TEXT("界外");
        return FString::Printf(TEXT("%s%d"),Id<9?TEXT("A"):TEXT("B"),1+Id%9);
    }

    FString Area(const UFogVoyage& V)
    {
        FString Key=V.SlotName(0);
#if !UE_BUILD_SHIPPING
        // Two isolated local profiles can visit the same stretch of land in a test.
        if(Key.StartsWith(TEXT("Test_Fog_Cabin_"))&&(Key.EndsWith(TEXT("_East_A"))||Key.EndsWith(TEXT("_West_A"))))
            Key.LeftChopInline(7);
#endif
        return Key+TEXT("_Flats");
    }

    int FBook::Mine(FGuid Owner)const
    {
        if(Owner.IsValid())
            for(int I=0;I<Plots;++I)if(Owners[I]==Owner)return I;
        return INDEX_NONE;
    }

    bool FBook::Free(int Id)const
    {
        if(Id<0||Id>=Plots)return false;
        for(int I=0;I<Plots;++I)
            if(Owners[I].IsValid()&&Adjoins(Id,I))return false;
        return true;
    }

    bool FBook::ReadLocked(const FString& Base)
    {
        FBook Snapshot;
        for(int I=0;I<Plots;++I)
        {
            const auto Key=Base+Name(I);
            if(!UGameplayStatics::DoesSaveGameExist(Key,0))continue;
            const auto* File=Cast<UFogLandTitle>(UGameplayStatics::LoadGameFromSlot(Key,0));
            if(!File||File->Lot!=I||!File->Owner.IsValid()||!Snapshot.Free(I)||Snapshot.Mine(File->Owner)!=INDEX_NONE)
                return false;
            Snapshot.Owners[I]=File->Owner;
        }
        *this=Snapshot;
        return true;
    }

    bool FBook::Read(const FString& Base)
    {
        FSystemWideCriticalSection Lock(TEXT("SurvivalLab_")+Base,FTimespan::FromMilliseconds(80));
        return Lock.IsValid()&&ReadLocked(Base);
    }

    bool FBook::Reserve(const FString& Base,int Id,FGuid Owner)
    {
        if(!Owner.IsValid()||Id<0||Id>=Plots)return false;
        FSystemWideCriticalSection Lock(TEXT("SurvivalLab_")+Base,FTimespan::FromMilliseconds(350));
        if(!Lock.IsValid()||!ReadLocked(Base))return false;
        if(Mine(Owner)!=INDEX_NONE)return Mine(Owner)==Id;
        if(!Free(Id))return false;
        auto* File=NewObject<UFogLandTitle>();
        File->Lot=Id;File->Owner=Owner;
        const auto Key=Base+Name(Id);
        if(UGameplayStatics::DoesSaveGameExist(Key,0)||!UGameplayStatics::SaveGameToSlot(File,Key,0))return false;
        return ReadLocked(Base)&&Mine(Owner)==Id;
    }
}
