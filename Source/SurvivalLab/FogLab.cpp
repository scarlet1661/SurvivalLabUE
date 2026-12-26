#include "FogRun.h"
#include "FogDoorway.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"

namespace LabFit
{
    struct FPart{FVector At,Half;};
    #include "FogLabFit.inl"
}


// Each leaf shares its actor with the blocking volume. The 06 pivot is 304 cm
// behind the face in the original cabin authoring frame. Opening never sweeps
// towards a player and the 28 cm pockets in District/lab.py are closed.
void AFogRun::BuildLab()
{
    const FVector Origin=FFogCircuit::Origin(Fog::Lab)-FFogCircuit::Origin(R().EntryMap());
    auto* Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_CabinDoor06.SM_CabinDoor06"));
    if(!Asset){bMapFault=true;return;}
    for(int I=0;I<2;++I)
    {
        const FTransform Pose(Origin+Fog::FStreet::Leaf(I,R().LabTravel));
        auto* Door=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,
            nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Door){bMapFault=true;return;}
        Door->HalfSize=FVector(8,62,107);
        Door->Shape->SetMobility(EComponentMobility::Movable);
        Door->Shape->ComponentTags.Add(FogDoorway::Panel);
        Door->FinishSpawning(Pose);
        auto* Panel=NewObject<UStaticMeshComponent>(Door,NAME_None,RF_Transient);
        Panel->SetupAttachment(Door->Shape);
        Panel->SetMobility(EComponentMobility::Movable);
        Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panel->SetGenerateOverlapEvents(false);
        Panel->SetStaticMesh(Asset);
        Panel->SetRelativeLocation(FVector(-304,0,-107));
        Panel->RegisterComponent();
        LabDoors[I]=Door;
    }
    // The same laboratory shell can be at the level origin or streamed under
    // the hall. Resolve the laboratory datum even when the hall owns Points.
    // Offset from the persistent map also when approached from either coast.
    // Same datum for direct deployment and walking through the hall link.
    for(const TCHAR* Mesh:{TEXT("LabRooms"),TEXT("LabAdmission"),TEXT("LabStation"),TEXT("LabDock")})
    {
        auto* Dressing=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Mesh,Mesh));
        if(!Dressing){bMapFault=true;return;}
        auto* Rooms=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Rooms->SetMobility(EComponentMobility::Movable);
        Rooms->SetStaticMesh(Dressing);
        Rooms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Rooms->SetCanEverAffectNavigation(false);
        Rooms->SetWorldLocation(Origin);
        Rooms->ComponentTags.Add(TEXT("LabInterior"));
        Rooms->RegisterComponent();
    }
    for(const auto& Part:LabFit::Parts)
    {
        const FTransform Pose(Origin+Part.At);
        auto* Wall=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,nullptr,nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Wall){bMapFault=true;return;}
        Wall->HalfSize=Part.Half;Wall->Lane=INDEX_NONE;
        Wall->Tags.Add(TEXT("LabDivider"));
        Wall->FinishSpawning(Pose);
    }
    // Practical fill beside work surfaces. Keep the sealed rooms separate
    // and the centre run in shadow between existing ceiling fixtures.
    const FVector WorkLights[]={
        {-4370,342,222},{-3900,-350,232},{-407,486,147},{-193,486,147},
        {1940,1120,238},{2480,-1190,222},{3930,1090,232},{4640,1130,229},
        {6100,300,226},{6950,-2380,224},{7840,1040,238},{8410,-417,253},{8410,417,253},
        {8810,2340,236},{940,-2350,234},{-1180,-2350,237},{-1290,2360,229},
        {-4660,-2370,240},{-4660,2360,240}
    };
    for(const FVector& P:WorkLights)
    {
        auto* TaskLamp=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
        TaskLamp->SetMobility(EComponentMobility::Movable);
        TaskLamp->SetWorldLocation(Origin+P);
        TaskLamp->SetLightColor(FLinearColor(.92f,.97f,1.f));
        const bool Reader=P.Y==486.;
        TaskLamp->SetIntensity(Reader?380.f:2880.f);
        TaskLamp->SetSourceRadius(Reader?9.f:25.f);
        TaskLamp->SetSpecularScale(Reader?.11f:.68f);
        TaskLamp->SetAttenuationRadius(Reader?163.f:413.f);
        TaskLamp->SetCastShadows(false);
        TaskLamp->SetMaxDrawDistance(2200.f);
        TaskLamp->RegisterComponent();
    }
    for(const FVector& P:LabFit::Lamps)
    {
        auto* Lamp=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation(Origin+P);
        Lamp->SetLightColor(FLinearColor(.81f,.94f,1.f));
        Lamp->SetSourceRadius(18.f);
        Lamp->SetIntensity(P.X>6200&&P.X<7300?2450.f:5310.f);
        Lamp->SetAttenuationRadius(640.f);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    auto Fixture=[&](const TCHAR* Key,bool Freight,USceneComponent* Parent=nullptr)
    {
        auto* AssetPart=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!AssetPart){bMapFault=true;return static_cast<UStaticMeshComponent*>(nullptr);}
        auto* Part=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);Part->SetGenerateOverlapEvents(false);
        Part->SetStaticMesh(AssetPart);
        if(Parent)Part->SetupAttachment(Parent);
        else Part->SetWorldLocationAndRotation(Origin+(Freight?FVector(8770,2020,0):FVector(-4590,-2080,0)),
            FRotator(0,Freight?0:180,0));
        Part->RegisterComponent();return Part;
    };
    // The stairs and lift are beyond the waiting line. Keep the through road,
    // the adjacent B1 walk and the original arrival capsule unobstructed.
    auto Barrier=[&](USceneComponent* Parent,FVector At,FVector Size)
    {
        auto* Box=NewObject<UBoxComponent>(this,NAME_None,RF_Transient);
        if(Parent)Box->SetupAttachment(Parent);
        Box->SetRelativeLocation(At);Box->SetBoxExtent(Size);
        Box->SetCanEverAffectNavigation(false);Box->SetGenerateOverlapEvents(false);
        Box->CanCharacterStepUpOn=ECB_No;Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        if(Parent&&(Parent==ShaftDoors[0].Get()||Parent==ShaftDoors[1].Get()))Box->ComponentTags.Add(FogDoorway::Panel);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Box->RegisterComponent();
    };
    // Keep the reader/storage counters solid without bridging the gap in
    // front of the searchable 06 chest. The top brace clears the open lid.
    for(double X:{-407.,-193.})Barrier(nullptr,Origin+FVector(X,510,47),{51,38,47});
    auto* Stair=Fixture(TEXT("LabCorridor"),false);
    auto* Cab=Fixture(TEXT("LabCage"),true);
    if(!Stair||!Cab)return;
    for(double D:{-1.,1.})
    {
        Barrier(Stair,{230,153*D,175},{171,9,175});
        Barrier(Cab,{345,179*D,148},{267,10,148});
    }
    for(int I=0;I<8;++I)Barrier(Stair,{98.+I*37.,0,8.*(I+1)},{18.5,140,8.*(I+1)});
    Barrier(Stair,{392,0,229},{11,145,116});
    Barrier(Cab,{365,0,10},{232,167,11});
    Barrier(Cab,{592,0,155},{9,177,146});
    ShaftDoors[0]=Fixture(TEXT("CageLower"),true,Cab);
    ShaftDoors[1]=Fixture(TEXT("CageUpper"),true,Cab);
    if(!ShaftDoors[0]||!ShaftDoors[1])return;
    for(int I=0;I<2;++I)Barrier(ShaftDoors[I],{119,0,66.+I*103.},{9,153,51.5});
    const TCHAR* Keys[]={TEXT("CageLock"),TEXT("CageBag"),TEXT("CageReady"),TEXT("CageLast")};
    for(int I=0;I<4;++I)
        if(auto* Panel=Fixture(Keys[I],true,Cab))
        {
            ShaftSignals[I]=Panel;
            Panel->SetVisibility(I==0);Panel->SetCastShadow(false);
        }
}

void AFogRun::ShowLabLift(float Dt)
{
    if(!ShaftDoors[0]||!ShaftDoors[1]||bMapFault)return;
    const auto& Me=Player();
    const int Desired=LabGateBlocker()?0:!Open(Fog::East,Me)?1:GateReady(Fog::East,Me)?2:3;
    if(Desired!=ShaftSignal)
    {
        ShaftSignal=Desired;
        for(int I=0;I<4;++I)ShaftSignals[I]->SetVisibility(I==Desired);
    }
    const float Next=FMath::FInterpConstantTo(ShaftGap,Desired==2?1.f:0.f,Dt,1.32f);
    if(Next==ShaftGap)return;
    ShaftGap=Next;
    const double Travel=110.*FMath::SmoothStep(0.f,1.f,ShaftGap);
    for(int I=0;I<2;++I)ShaftDoors[I]->SetRelativeLocation(FVector(0,0,I?Travel:-Travel));
}
const TCHAR* AFogRun::LabGateBlocker()const
{
    if(!R().bLabAdmit)return TEXT("先搜索 06 门禁台");
    return R().LabTravel<1.f?TEXT("06 号门开启中"):nullptr;
}

void AFogRun::ReadAccess(int Id,int Serial)
{
    auto& S=R();
    if(S.MapId!=Fog::Lab||Id!=0||S.bLabAdmit||Serial!=Fog::AccessDesk)return;
    const auto* C=S.Cache(Serial);
    if(!C||!C->bSearched||Near(Player())!=Serial)return;
    S.bLabAdmit=true;
    S.News(TEXT("06 门禁已核验"));
    if(auto* Body=Player().Body.Get())Body->Cue(TEXT("box"),.38f,.68f);
}
void AFogRun::TickLab(float Dt)
{
    auto& S=R();
    ShowLabLift(Dt);
    if(!S.bLabAdmit||S.LabTravel>=1.f)return;
    S.LabTravel=FMath::Min(1.f,S.LabTravel+Dt/1.65f);
    for(int I=0;I<2;++I)LabDoors[I]->SetActorLocation(S.StreetBase(Fog::Lab)+Fog::FStreet::Leaf(I,S.LabTravel));
    if(S.LabTravel>=1.f)
    {
        Notify(0,TEXT("06 号门已开 · 沿档案走廊向东"));
        Path.Gather(GetWorld(),false);
        if(S.MarkNode==Fog::AccessDesk&&!S.bRouteMuted)Track(0,S.BeyondLabGate>=0?S.BeyondLabGate:Fog::RecordsCase,true);
        else RefreshRoute();
    }
}
