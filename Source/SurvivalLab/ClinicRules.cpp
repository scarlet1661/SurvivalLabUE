#include "ClinicRules.h"
#include "ClinicShell.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "FogBasin.h"
#include "FogStorage.h"
#include "Misc/CommandLine.h"

namespace Clinic
{
    int Face(int Region,bool Back)
    {
        if(Region==Head)return Helmet;
        if(Region==Chest)return Back?Rear:Front;
        if(Region==Belly)return Back?AbdRear:AbdFront;
        return Skin;
    }
    bool Covers(int Region,int Surface)
    {
        if(Region<0||Region>=RegionCount)return false;
        if(Surface==Skin)return true;
        if(Surface==Helmet)return Region==Head;
        if(Surface>=Front&&Surface<=Rear3)return Region==Chest;
        if(Surface==AbdFront||Surface==AbdRear)return Region==Belly;
        if(Surface==Side)return Region==Chest||Region==Belly;
        if(Surface==Shoulder)return Region==LeftArm||Region==RightArm;
        if(Surface==Foot)return Region==LeftCalf||Region==RightCalf;
        return Surface==Leg&&Region>=LeftThigh;
    }
    FString Time(double Seconds)
    {
        const int32 T=FMath::Max(0,FMath::FloorToInt(Seconds));
        return FString::Printf(TEXT("%02d:%02d"),T/60,T%60);
    }
}

namespace
{
    bool Usable(const FClinicRemedy& R)
    {
        return R.Cost>=0&&R.Cost<=100000&&R.Duration>0.&&R.Duration<=600.&&R.Grams>0&&R.Grams<=10000&&
            R.CellsX>=1&&R.CellsX<=4&&R.CellsY>=1&&R.CellsY<=4;
    }
    bool Usable(const FClinicZoneRow& R){return R.Maximum>0&&R.Maximum<=200;}
    bool Usable(const FClinicArmorRow& R){return R.Maximum>0&&R.Maximum<=200&&R.Tier>=1&&R.Tier<=4&&R.Mass>=0.&&R.Mass<=100.;}
    bool Usable(const FClinicProfile& R)
    {
        return R.Pen>=0&&R.Pen<=50&&R.Damage>=1&&R.Damage<=80&&R.Capacity>=1&&R.Capacity<=100;
    }

    template<class T>
    bool LoadSheet(UClinicRules& Owner,const TCHAR* Sheet,TObjectPtr<UDataTable>& Table,TArray<T>& Data,int Expected)
    {
        const FString Path=FPaths::ProjectContentDir()/TEXT("ClinicTables")/(FString(Sheet)+TEXT(".csv"));
        FString CSV;
        if(!FFileHelper::LoadFileToString(CSV,*Path))
        {
            UE_LOG(LogTemp,Error,TEXT("Missing clinic data table %s"),*Path);return false;
        }
        Table=NewObject<UDataTable>(&Owner,FName(Sheet));
        Table->RowStruct=T::StaticStruct();
        const auto Errors=Table->CreateTableFromCSVString(CSV);
        if(!Errors.IsEmpty()||Table->GetRowNames().Num()!=Expected)
        {
            UE_LOG(LogTemp,Error,TEXT("Malformed clinic data table %s (%d rows) %s"),*Path,Table->GetRowNames().Num(),*FString::Join(Errors,TEXT(", ")));
            return false;
        }
        for(int I=0;I<Expected;++I)
        {
            auto* Row=Table->FindRow<T>(FName(*FString::Printf(TEXT("Index%d"),I)),Sheet,false);
            if(!Row||Row->Label.IsEmpty()||!Usable(*Row))
            {
                UE_LOG(LogTemp,Error,TEXT("Invalid clinic row %d in %s"),I,*Path);return false;
            }
            Data.Add(*Row);
        }
        return true;
    }
}

bool UClinicRules::ShouldCreateSubsystem(UObject* Outer)const
{
    const auto* World=Cast<UWorld>(Outer);
    return Super::ShouldCreateSubsystem(Outer)&&World&&World->IsGameWorld();
}

void UClinicRules::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(!LoadSheet(*this,TEXT("Remedies"),Remedies,Data.Remedies,11))return;
    if(!LoadSheet(*this,TEXT("Armor"),Armor,Data.Armor,13))return;
    if(!LoadSheet(*this,TEXT("Profiles"),Profiles,Data.Profiles,3))return;
    if(!LoadSheet(*this,TEXT("Regions"),Regions,Data.Regions,9))return;
    if(!FogStore::ConfigureRemedies(Data))
    {
        UE_LOG(LogTemp,Fatal,TEXT("Field remedy definitions and clinical inventory disagree"));return;
    }
    bTraining=Fog::FieldId(GetWorld()->GetMapName())==INDEX_NONE;
    // Field runners use the shared tables and their own rig. They never get a supply shelf.
    if(!bTraining){bReady=true;return;}
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBakeDummy")))return;
#endif
    Shell=MakeShared<FClinicShell>();
    if(!Shell->Load())
    {
        UE_LOG(LogTemp,Error,TEXT("Training shell missing or invalid. Rebuild ClinicTables/Dummy.skin from the editor."));
        return;
    }
    bReady=true;
}
