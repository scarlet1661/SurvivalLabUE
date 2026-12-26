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
#if WITH_EDITOR
#include "Materials/MaterialInterface.h"
#include "TextureCompiler.h"
#include "Engine/Texture.h"
#endif

AFogCabin::AFogCabin()
{
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Cabin")));
}

#if WITH_EDITOR
// Switching to the flats or an outside deck doesn't load a new level.
// In an uncooked editor, the two ground materials may still have the
// fallback checker at that point. Never flush the whole material queue.
void AFogCabin::FinishEntrySurface(UStaticMesh* Mesh,FName SurfaceSlot)
{
    if(!FApp::CanEverRender())return;
    const int32 Index=Mesh->GetMaterialIndex(SurfaceSlot);
    if(!ensure(Index!=INDEX_NONE))return;
    auto* Surface=Mesh->GetMaterial(Index);
    if(!ensure(Surface))return;
    const double Start=FPlatformTime::Seconds();
    TArray<UTexture*> Maps;
    Surface->GetUsedTextures(Maps);
    Maps.RemoveAll([](const UTexture* Map){return !Map||!Map->IsDefaultTexture();});
    if(!Maps.IsEmpty())FTextureCompilingManager::Get().FinishCompilation(Maps);
    // IsCompiling() also returns false for jobs that have not yet been submitted.
    const bool NeedsShader=!Surface->IsComplete();
    if(NeedsShader)Surface->EnsureIsComplete();
    UE_LOG(LogTemp,Display,TEXT("FOG_ENTRY surface=%s shaders=%d textures=%d wait=%.3fs"),
        *Mesh->GetName(),int32(NeedsShader),Maps.Num(),FPlatformTime::Seconds()-Start);
}
#endif

bool AFogCabin::Open(ARidgeController* Controller)
{
    if(!Controller||GetNetMode()!=NM_Standalone||!Controller->Runner()||PC)return false;
    PC=Controller;
    auto* Ch=PC->Runner();
    Home=Ch->GetActorTransform();
    Look=PC->GetControlRotation();
#if WITH_EDITOR
    // Request just these two surfaces while the cabin and player are built.
    // A cooked game ships their compiled shaders and needs neither step.
    if(FApp::CanEverRender())
    {
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_DeckCoat.M_DeckCoat"));
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_FlatsSilt.M_FlatsSilt"));
    }
#endif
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
    if(!Mesh(TEXT("SM_WatchPassage06"))||!Mesh(TEXT("SM_WatchLockers06")))return false;
    // The close-up and the set players approach are the same two meshes.
    auto* Receiver=Mesh(TEXT("SM_WatchSet"));
    RadioScale=Mesh(TEXT("SM_WatchIllum"));
    if(!Receiver||!RadioScale)return false;
    for(auto* Part:{Receiver,RadioScale.Get()})
        Part->SetRelativeLocationAndRotation(FVector(199,-183,89),FRotator(0,-90,0));
    RadioScale->SetCastShadow(false);
    RadioScale->SetVisibility(PC->Voyage()&&PC->Voyage()->Ledger.HasNote(FogWatch::Radio));
    if(!OpenCoast(WaterView,Mesh))return false;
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
        const bool Port=Lamp.At.Y< -295.&&Lamp.Kind==Cabin06::ELight::Rect;
        const bool Ceiling=Lamp.Lumens>=900.f;
        const bool Aft=Lamp.At.X< -245.&&Lamp.Kind==Cabin06::ELight::Point;
        const bool Reading=Lamp.Kind==Cabin06::ELight::Spot;
        Light->SetCastShadows(Ceiling||Port);
        if(auto* Point=Cast<UPointLightComponent>(Light))
        {
            Point->SetSourceRadius(Reading?2.2f:5.6f);
            Point->SetSoftSourceRadius(Reading?4.f:10.f);
        }
        if(Ceiling||Port)
        {
            Light->ContactShadowLength=.038f;
            Light->ContactShadowCastingIntensity=.72f;
        }
        Light->SetSpecularScale(Ceiling?.72f:Port?.95f:.48f);
        Light->SetAttenuationRadius(Lamp.Radius);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        // Practical lights calibrated for the fixed exposure. Keep the
        // amber cage separate from the cool bench and shelf lights.
        const bool Counter=Lamp.Kind==Cabin06::ELight::Rect&&Lamp.At.X>850.;
        const float Gain=Aft?.041f:Reading?.008f:Ceiling?.0057f:
            Counter?.0052f:Lamp.At.X>310.?.012f:.0075f;
        Light->SetIntensity(Lamp.Lumens*Gain);
        FLinearColor Tint=Lamp.Color;
        if(Aft)Tint={1.f,.393f,.115f};
        else if(Reading)Tint={1.f,.59f,.252f};
        else if(Port)Tint={.59f,.815f,1.f};
        else if(Ceiling)Tint=Lamp.At.X<0?FLinearColor(1.f,.697f,.381f):
            Lamp.At.X<100?FLinearColor(1.f,.878f,.719f):FLinearColor(.692f,.86f,1.f);
        Light->SetLightColor(Tint);
        Light->RegisterComponent();
        if(Port)PortLight=Light;
    }
    // Broad reflected light from the port ledge and starboard locker
    // lamps. A fixed pair in cabin space, including during a turntable
    // inspection. Keep their falloff inside the 06 bulkheads.
    auto Bounce=[this](const TCHAR* Name,FVector At,FVector Toward,FLinearColor Tint,float Flux,float ReachCm,FVector2D EmittingSize=FVector2D(105,86))
    {
        auto* PanelLight=NewObject<URectLightComponent>(this,Name);
        PanelLight->SetupAttachment(GetRootComponent());
        PanelLight->SetRelativeLocationAndRotation(At,(Toward-At).Rotation());
        PanelLight->SetSourceWidth(EmittingSize.X);
        PanelLight->SetSourceHeight(EmittingSize.Y);
        PanelLight->SetAttenuationRadius(ReachCm);
        PanelLight->SetIntensityUnits(ELightUnits::Candelas);
        PanelLight->SetIntensity(Flux);
        PanelLight->SetLightColor(Tint);
        PanelLight->SetCastShadows(false);
        PanelLight->SetSpecularScale(.39f);
        PanelLight->RegisterComponent();
    };
    Bounce(TEXT("PortReturn"),{10,-135,175},{-105,-16,131},{1.f,.823f,.662f},3.45f,303.f);
    Bounce(TEXT("LockerReturn"),{-161,122,195},{-95,0,126},{.43f,.706f,1.f},2.49f,249.f);
    // Hoods cast down on the board and the locker handles. Both are fixed
    // to the hull; they cannot follow the fitted figure or the sliding leaf.
    Bounce(TEXT("LogShade"),{276,-145,175},{256,-145,94},{1.f,.62f,.28f},3.2f,138.f,{63,4});
    Bounce(TEXT("LockerBar"),{-127,136,219},{-127,148,124},{.6f,.86f,1.f},5.4f,169.f,{119,4});
    // The warm passage return falls off before it reaches the armourer's face.
    Bounce(TEXT("GateReturn"),{559,12,158},{732,-5,126},{1.f,.83f,.59f},4.2f,274.f);
    if(!OpenCrossing())return false;
    bReady=true;
    if(auto* V=PC->Voyage())V->bCabinFlow=true;
    Board(true);
    if(!PC->Voyage()||PC->Voyage()->Round.Receipt.Destination==EFogPage::Field)ResumePage();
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
    Shore={};
    if(Reach.Active())Reach.Clear();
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
    BoardCoast(On);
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
    if(Reach.Active()){Reach.Step(*this);return;}
    if(Shore.Active()){Shore.Tick(*PC,Delta);return;}
    if(Resting()){RestStep(Delta);return;}
    if(auto* V=PC->Voyage();V&&V->Round.Receipt.Destination!=EFogPage::Field)
    {
        // Apply only after the normal infirmary wake. Consume once so Esc
        // actually returns the player to the cabin.
        auto& Book=V->Round.Receipt;
        const auto Destination=Book.Destination;
        Book.Destination=EFogPage::Field;
        if(V->Round.bEnded&&V->Round.bSaved&&V->CanEditWatch())
        {
            V->Report.Reset();
            Show(ECabinPage::Room);
            PC->ViewPage(Destination);
            if(Destination==EFogPage::Warehouse&&V->Ledger.Waiting())
            {
                PC->Choice=V->Ledger.Shelves.Num();
                PC->ShelfMark={};
            }
            if(Destination==EFogPage::Contracts)PC->Choice=V->Contract<0?Fog::Guilds:V->Contract;
            return;
        }
    }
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
    UpdateCoast();
}

void AFogCabin::Porthole(FMinimalViewInfo& Out)const
{
    if(Reach.Active())return;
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
