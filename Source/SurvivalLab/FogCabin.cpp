#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "FogCareer.h"
#include "Camera/CameraTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

AFogCabin::AFogCabin()
{
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Cabin")));
}

bool AFogCabin::Open(ARidgeController* Controller)
{
    if(!Controller||GetNetMode()!=NM_Standalone||!Controller->Runner()||PC)return false;
    PC=Controller;
    auto* Ch=PC->Runner();
    Home=Ch->GetActorTransform();
    Look=PC->GetControlRotation();
    // The cabin and sliding leaf have the same FBX pivot. Only the leaf moves.
    auto Mesh=[&](const TCHAR* Label)
    {
        const auto Path=FString::Printf(TEXT("/Game/Ridge/Field/%s.%s"),Label,Label);
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Asset)
        {
            UE_LOG(LogTemp,Error,TEXT("CABIN_MISSING %s"),*Path);
            return static_cast<UStaticMeshComponent*>(nullptr);
        }
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetStaticMesh(Asset);
        Part->RegisterComponent();
        return Part;
    };
    Door=Mesh(TEXT("SM_CabinDoor06"));
    auto* WaterView=Mesh(TEXT("SM_CabinSea06"));
    if(!Door||!WaterView||!Mesh(TEXT("SM_Cabin06"))||!Mesh(TEXT("SM_LivedIn06")))return false;
    // The close-up and the set players approach are the same two meshes.
    auto* Receiver=Mesh(TEXT("SM_WatchSet"));
    RadioScale=Mesh(TEXT("SM_WatchIllum"));
    if(!Receiver||!RadioScale)return false;
    for(auto* Part:{Receiver,RadioScale.Get()})
        Part->SetRelativeLocationAndRotation(FVector(199,-183,89),FRotator(0,-90,0));
    RadioScale->SetCastShadow(false);
    RadioScale->SetVisibility(PC->Voyage()&&PC->Voyage()->Ledger.HasNote(FogWatch::Radio));
    const int WaterSlot=WaterView->GetMaterialIndex(TEXT("Water"));
    if(WaterSlot==INDEX_NONE)return false;
    SeaSurface=WaterView->CreateDynamicMaterialInstance(WaterSlot);
    if(!SeaSurface)return false;
    WaterView->SetCastShadow(false);
    auto AddBlock=[&](const Cabin06::FBlock& Box,USceneComponent* Parent)
    {
        auto* Part=NewObject<UBoxComponent>(this,FName(Box.Name));
        Part->SetupAttachment(Parent);
        Part->SetRelativeLocation(Box.At);
        Part->InitBoxExtent(Box.Half);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCollisionProfileName(TEXT("BlockAll"));
        Part->RegisterComponent();
        return Part;
    };
    for(const auto& Block:Cabin06::Blocks)AddBlock(Block,GetRootComponent());
    Latch=AddBlock(Cabin06::Door,Door);
    for(const auto& Lamp:Cabin06::Lights)
    {
        ULocalLightComponent* Light=nullptr;
        if(Lamp.Kind==Cabin06::ELight::Rect)
        {
            auto* Rect=NewObject<URectLightComponent>(this);
            Rect->SetSourceWidth(Lamp.Size.X);
            Rect->SetSourceHeight(Lamp.Size.Y);
            Light=Rect;
        }
        else if(Lamp.Kind==Cabin06::ELight::Spot)
        {
            auto* Spot=NewObject<USpotLightComponent>(this);
            Spot->SetOuterConeAngle(Lamp.Cone);
            Spot->SetInnerConeAngle(Lamp.Cone*.54f);
            Light=Spot;
        }
        else Light=NewObject<UPointLightComponent>(this);
        Light->SetupAttachment(GetRootComponent());
        Light->SetRelativeLocationAndRotation(Lamp.At,Lamp.Direction.Rotation());
        Light->SetCastShadows(Lamp.Lumens>=900.f);
        Light->SetAttenuationRadius(Lamp.Radius);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        // Match the fixed exposure of Fogline's outdoor lights (sun ~= 6).
        Light->SetIntensity(Lamp.Lumens*.005f);
        Light->SetLightColor(Lamp.Color);
        Light->RegisterComponent();
        if(Lamp.At.Y< -295.&&Lamp.Kind==Cabin06::ELight::Rect)PortLight=Light;
    }
    if(!OpenCrossing())return false;
    bReady=true;
    if(auto* V=PC->Voyage())V->bCabinFlow=true;
    Board(true);
    ResumePage();
    if(auto* V=PC->Voyage();V&&V->bWakeInBerth)
    {
        V->bWakeInBerth=false;
        BeginRest(true);
    }
    return true;
}

void AFogCabin::Board(bool On)
{
    auto* Ch=PC?PC->Runner():nullptr;
    if(!Ch||!bReady||bAboard==On)return;
    if(!On)ClearPage();
    if(Resting())LeaveBerth();
    PC->ResetHeld();
    PC->SetMenu(false);
    if(PC->Page!=EFogPage::Field)PC->ViewPage(EFogPage::Field);
    Ch->SetPosture(ERidgeStance::Standing,false);
    auto* Move=Ch->GetCharacterMovement();
    Move->StopMovementImmediately();
    const FVector Start=GetActorLocation()+Cabin06::Spawn+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2);
    Ch->SetActorLocationAndRotation(On?Start:Home.GetLocation(),On?FRotator::ZeroRotator:Home.Rotator(),false,nullptr,ETeleportType::TeleportPhysics);
    Move->SetMovementMode(MOVE_Walking);
    PC->SetControlRotation(On?FRotator(-4,0,0):Look);
    Ch->bClose=false;
    Ch->Dress(-1);
    Ch->View=On?ERidgeCamera::Eye:PC->TrainingView;
    Ch->ResetCamera();
    PC->MessageEnd=0;
    CancelCarry();
    bAboard=On;
    PassTime=HallFocus=CounterFocus=0;
    CrossingStep(0);
    BoardSound(On);
    CloseLook=0;
    Panel=ECabinPage::Room;
    bEntering=bOpening=false;
    Aperture=0;
    Door->SetRelativeLocation(FVector::ZeroVector);
    SetActorHiddenInGame(!On);
    SetActorEnableCollision(On);
    PC->SetCapture(On);
    Hint.Reset();
}

void AFogCabin::Tell(const FString& Text)
{
    Hint=Text;
    MessageUntil=GetWorld()->GetTimeSeconds()+3.f;
}

int32 AFogCabin::Target()const
{
    if(!PC||!PC->Runner()||!bAboard)return INDEX_NONE;
    const FVector Feet=PC->Runner()->FootPoint()-GetActorLocation();
    const FVector Eye=Feet+FVector(0,0,157);
    const FVector Face=PC->GetControlRotation().Vector();
    double Best=.71;
    int32 Id=INDEX_NONE;
    auto Evaluate=[&](int32 Index,FVector At,double Distance)
    {
        if(FVector::DistSquared2D(Feet,At)>Distance*Distance)return;
        const double Score=FVector::DotProduct(Face,(At-Eye).GetSafeNormal())-FVector::Dist2D(Feet,At)*.00046;
        if(Score>Best){Id=Index;Best=Score;}
    };
    for(int I=0;I<UE_ARRAY_COUNT(Cabin06::Interact);++I)
    {
        const auto At=Cabin06::Interact[I].At;
        Evaluate(I,At,I==1?152.:138.);
        if(I==1)Evaluate(I,FVector(At.X,At.Y,101.),142.);
    }
    Evaluate(0,FVector(298,0,150),164);
    Evaluate(9,Cabin06::Inspect[0].At,157);
    Evaluate(10,Cabin06::Sound[0].At,140);
    return Id;
}

const TCHAR* AFogCabin::Title(int32 Index)const
{
    static const TCHAR* Names[]={TEXT("打开舱门"),TEXT("下铺休息"),TEXT("展示柜"),TEXT("工作台"),TEXT("电台"),
        TEXT("武器柜  A"),TEXT("武器柜  B"),TEXT("装备柜"),TEXT("储物柜"),TEXT("舷窗"),TEXT("内线")};
    if(Index==0&&bOpening)return TEXT("公共区");
    return Index>=0&&Index<UE_ARRAY_COUNT(Names)?Names[Index]:TEXT("");
}

void AFogCabin::DoorStep(float Dt)
{
    const FVector Feet=PC->Runner()->FootPoint()-GetActorLocation();
    // The leaf travels laterally. Keep the whole aperture clear of the
    // capsule, including its near edge when the hatch is only partly open.
    if(Aperture>0.f&&Feet.X>=244.&&FMath::Abs(Feet.Y)<116.)bOpening=true;
    if(Feet.X<88.){bOpening=false;bEntering=false;}
    const float Next=FMath::Clamp(Aperture+(bOpening?Dt:-Dt)/Cabin06::Duration,0.f,1.f);
    if(!bOpening&&Next<Aperture&&Feet.X>230.)return;
    if(Next!=Aperture)
    {
        if(Aperture==0.f||Aperture==1.f)PlayFitting(TEXT("hatch"),.163f,bOpening?.885f:.807f);
        Aperture=Next;
        Door->SetRelativeLocation(Cabin06::Slide*FMath::SmoothStep(0.f,1.f,Aperture));
    }
    if((bEntering||Feet.X>=321.)&&Aperture>=.97f&&Panel==ECabinPage::Room)
    {
        bEntering=false;
        if(Feet.X>=321.)
        {
            // Re-enter only after walking back across the sill.
            if(PassTime>0.f)return;
            PC->Runner()->GetCharacterMovement()->StopMovementImmediately();
            PassTime=1.f;
        }
        Show(ECabinPage::Passage);
    }
    if(Feet.X<285.)PassTime=0;
}

void AFogCabin::Step(float Delta)
{
    if(!bAboard||!PC||!PC->Runner()||PC->Page!=EFogPage::Field)return;
    Coast(Delta);
    SoundStep(Delta);
    if(Resting()){RestStep(Delta);return;}
    if(DeckShift>=0)DeckStep(Delta);
    else DoorStep(Delta);
    CrossingStep(Delta);
    if(const auto* V=PC->Voyage();V&&ExhibitRevision!=V->Ledger.Revision)RefreshContents();
    if(GetWorld()->GetTimeSeconds()>MessageUntil)Hint.Reset();
}

void AFogCabin::Coast(float Delta)
{
    const auto* V=PC->Voyage();
    if(!V)return;
    // Suspended travel keeps its own clock. Only air and ocean currents advance here.
    const float Risk=float(V->Suspended()?V->Round.Level:V->Level);
    const float Front=V->Suspended()?Fog::FogFront(V->Round):0.f;
    Swell=FMath::FInterpTo(Swell,.28f*Risk+.44f*Front,Delta,1.5f);
    CloseLook=FMath::FInterpConstantTo(CloseLook,Panel==ECabinPage::Window?1.f:0.f,Delta,2.3f);
    SeaTime+=Delta*(.56f+1.75f*Swell);
    if(SeaSurface)SeaSurface->SetVectorParameterValue(TEXT("Canal"),FLinearColor(.42f+.47f*Swell,SeaTime,1.f));
    if(PortLight)PortLight->SetIntensity((3.f-1.15f*Swell)*(1.f+.045f*FMath::Sin(SeaTime*.7f)));
}

void AFogCabin::Porthole(FMinimalViewInfo& Out)const
{
    if(Resting()){BerthCamera(Out);return;}
    if(bAboard&&DeckShift<0&&HallFocus>0){CrossingCamera(Out);return;}
    if(CloseLook<=0.f||!bAboard||DeckShift>=0)return;
    const double T=FMath::SmoothStep(0.f,1.f,CloseLook);
    const float Lift=.16f+.52f*Swell;
    const FVector At=GetActorLocation()+FVector(240,-186,156.9+Lift*FMath::Sin(SeaTime*.93f));
    const FRotator R(-7.f+Lift*FMath::Cos(SeaTime*.8f),-90.,Lift*FMath::Sin(SeaTime*.72f));
    Out.Location=FMath::Lerp(Out.Location,At,T);
    Out.Rotation=FQuat::Slerp(Out.Rotation.Quaternion(),R.Quaternion(),T).Rotator();
    Out.FOV=FMath::Lerp(Out.FOV,71.f,float(T));
}
