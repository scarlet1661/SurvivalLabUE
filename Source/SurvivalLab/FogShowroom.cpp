#include "RidgeController.h"
#include "FogGridLayers.h"
#include "FogWatch.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "Components/PoseableMeshComponent.h"
#include "FogBasin.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FogStyle.h"
#include "FogStockModels.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Math/OrthoMatrix.h"

namespace Dispatch
{
    // Keep catalog IDs and mount pivots stable. Present the complete
    // sidearm assembled from the same source as the hip and hand pieces.
    FString ExhibitPath(const TCHAR* Key)
    {
        if(!FCString::Strcmp(Key,TEXT("BellShort"))||!FCString::Strcmp(Key,TEXT("PierShort")))
            return FString::Printf(TEXT("/Game/Ridge/Holster32/SM_%s32.SM_%s32"),Key,Key);
        return FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key);
    }

    constexpr double Pitch=-21., Yaw=26., Cell=120.;
    const FVector RackCentre(0,0,41000);
    const FRotator RackView(Pitch,Yaw,0);
    static_assert(UE_ARRAY_COUNT(Names)<=Side*Side);

    AActor* Stage(UWorld* World)
    {
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags|=RF_Transient;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Host=World->SpawnActor<AActor>(Spawn);
        auto* Root=NewObject<USceneComponent>(Host);
        Host->SetRootComponent(Root);
        Root->SetMobility(EComponentMobility::Movable);
        Root->RegisterComponent();
        Host->SetActorEnableCollision(false);
        Host->SetActorTickEnabled(false);
        return Host;
    }
    UTextureRenderTarget2D* Screen(UObject* Outer,int W,int H,bool Shelf=false)
    {
        auto* Out=NewObject<UTextureRenderTarget2D>(Outer,NAME_None,RF_Transient);
        Out->ClearColor=FLinearColor::Black;
        Out->InitCustomFormat(W,H,Shelf?PF_FloatRGBA:PF_B8G8R8A8,true);
        if(!Shelf)Out->TargetGamma=1.f;
        Out->UpdateResourceImmediate(true);
        return Out;
    }
    UMaterialInstanceDynamic* Composite(UObject* Outer,UTextureRenderTarget2D* Target,float Exposure,bool Shadow=false)
    {
        auto* Template=LoadObject<UMaterial>(nullptr,Shadow?TEXT("/Game/Ridge/Dispatch/M_BenchShade.M_BenchShade"):
            TEXT("/Game/Ridge/Dispatch/M_Exhibit.M_Exhibit"));
        if(!ensure(Template))return nullptr;
        auto* Instance=UMaterialInstanceDynamic::Create(Template,Outer);
        Instance->SetTextureParameterValue(TEXT("Capture"),Target);
        if(!Shadow)Instance->SetScalarParameterValue(TEXT("Exposure"),Exposure);
        return Instance;
    }
    USceneCaptureComponent2D* Camera(AActor* Host,UTextureRenderTarget2D* Image,bool Shelf)
    {
        auto* View=NewObject<USceneCaptureComponent2D>(Host);
        View->SetupAttachment(Host->GetRootComponent());
        View->TextureTarget=Image;
        View->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        View->bCaptureEveryFrame=false;
        View->bCaptureOnMovement=false;
        View->CaptureSource=Shelf?ESceneCaptureSource::SCS_SceneColorHDR:ESceneCaptureSource::SCS_FinalColorLDR;
        View->ShowFlags.SetFog(false);
        View->ShowFlags.SetMotionBlur(false);
        View->ShowFlags.SetTemporalAA(false);
        View->ShowFlags.SetAtmosphere(false);
        View->ShowFlags.SetBloom(false);
        View->ShowFlags.SetLensFlares(false);
        View->ShowFlags.SetEyeAdaptation(false);
        View->ShowFlags.SetScreenSpaceReflections(false);
        auto& Grade=View->PostProcessSettings;
        Grade.bOverride_ColorSaturation=true;
        Grade.ColorSaturation=FVector4(1,1,.98,Shelf?.81:.58);
        Grade.bOverride_AutoExposureBias=true;
        Grade.bOverride_AutoExposureMethod=true;
        Grade.AutoExposureMethod=AEM_Manual;
        Grade.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Grade.AutoExposureApplyPhysicalCameraExposure=false;
        Grade.AutoExposureBias=Shelf?0.f:-.45f;
        Grade.bOverride_VignetteIntensity=true;
        Grade.VignetteIntensity=Shelf?0:.35f;
        if(Shelf)
        {
            View->ProjectionType=ECameraProjectionMode::Orthographic;
            View->OrthoWidth=Cell;
            View->bAutoCalculateOrthoPlanes=false;
            View->bUpdateOrthoPlanes=false;
        }
        View->RegisterComponent();
        return View;
    }
    // All pieces are independent of the player camera, AI, field interactions
    // and collision. The same native mesh and materials are used at every size.
    UStaticMeshComponent* Piece(AActor* Host,USceneCaptureComponent2D* View,const TCHAR* Name,
                                FVector At,FRotator Rotation=FRotator::ZeroRotator,bool Shelf=false)
    {
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*Dispatch::ExhibitPath(Name));
        if(!ensureMsgf(Asset,TEXT("Missing display mesh %s"),Name))return nullptr;
        auto* Part=NewObject<UStaticMeshComponent>(Host);
        Part->SetupAttachment(Host->GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Asset);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetVisibleInSceneCaptureOnly(true);
        Part->SetCastShadow(false);
        Part->SetAffectDistanceFieldLighting(false);
        if(Shelf)Part->SetLightingChannels(false,true,false);
        Part->SetWorldLocationAndRotation(At,Rotation);
        Part->RegisterComponent();
        View->ShowOnlyComponent(Part);
        return Part;
    }
    UPointLightComponent* Lamp(AActor* Host,FVector LightAt,float Power,FLinearColor Tint)
    {
        auto* Light=NewObject<UPointLightComponent>(Host);
        Light->SetupAttachment(Host->GetRootComponent());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetLightingChannels(false,true,false);
        Light->SetCastShadows(false);
        Light->SetUseInverseSquaredFalloff(false);
        Light->SetAttenuationRadius(2190);
        Light->SetLightFalloffExponent(2.f);
        Light->SetIntensity(Power);
        Light->SetLightColor(Tint);
        Light->SetWorldLocation(RackCentre+LightAt);
        Light->RegisterComponent();
        return Light;
    }
    FVector Position(int Index)
    {
        const auto Q=RackView.Quaternion();
        return RackCentre+Q.GetAxisY()*(Index%Side-(Side-1)*.5)*Cell+Q.GetAxisZ()*((Side-1)*.5-Index/Side)*Cell;
    }
    // The source ids also index world meshes. Extra cells belong only
    // to the private UI atlas, never to inventory or saved game data.
    int ShelfCell(int Base,int Load)
    {
        if(!FogStore::IsMag(Load))return Base;
        for(int N=0;N<UE_ARRAY_COUNT(PrimaryCells);++N)
            if(PrimaryCells[N]==Base)return SourceCells+N*2+int(FogStore::LongShell(Load));
        return Base;
    }
    bool IsPrimary(int I)
    {
        if(I>=SourceCells)return I<RackCells;
        for(int Base:PrimaryCells)if(I==Base)return true;
        return false;
    }
    void Frame(UStaticMeshComponent* Part,int I,int Degrees)
    {
        auto Bounds=Part->GetStaticMesh()->GetBounds();
        for(const USceneComponent* Child:Part->GetAttachChildren())
        {
            const auto* Item=Cast<UStaticMeshComponent>(Child);
            if(Item&&Item->GetStaticMesh())
                Bounds=Bounds+Item->GetStaticMesh()->GetBounds().TransformBy(Child->GetRelativeTransform());
        }
        const bool Magazine=I==22||I==58||I==60||(I>=91&&I<=93)||I==116;
        // Face the ribbed broad side towards the player. Keep all load
        // counts aligned even as short and extended magazines are mixed.
        const double Turn=Magazine?98.:(I==6||IsPrimary(I)||(I>=83&&I<=90)||I>=94?90.:0.);
        const FQuat Q=FRotator(0,Turn+Degrees,0).Quaternion();
        const auto Cam=RackView.Quaternion();
        auto Project=[&](FVector Axis)
        {
            return 2.*FVector::DotProduct(Bounds.BoxExtent,Q.UnrotateVector(Axis).GetAbs());
        };
        const double Span=FMath::Max(Project(Cam.GetAxisY()),Project(Cam.GetAxisZ()));
        const double Fit=Cell*(Degrees?.91:.95)/FMath::Max(Span,1.);
        Part->SetWorldTransform(FTransform(Q,Position(I)-Q.RotateVector(Bounds.Origin)*Fit,FVector(Fit)));
    }
}

// One orthographic exposure for both shells and all three views of each
// playable round. The HUD composites from this sheet, even while ammo changes
// every few frames. No scene capture per slot, mouse move or deposit.
namespace FogSection
{
    constexpr float Width=50.f, Height=30.f;
    constexpr float DetailZ(int I){return 4.f-I*4.5f;}
    constexpr float StackX(int I){return 7.f+I*3.f;}
    constexpr float StackZ=10.5f,DetailX=12.f,FeedX=-17.5f;
    constexpr float Midline(bool Long){return Long?-9.65f:6.45f;}
}

void ARidgeHUD::PrepareSections()
{
    using namespace Dispatch;
    const FVector Origin=RackCentre+FVector(0,0,-495);
    auto* Surface=Screen(this,1200,720,true);
    SectionSurface=Composite(this,Surface,1.12f);
    auto* Lens=Camera(Studio,Surface,true);
    Lens->OrthoWidth=FogSection::Width;
    Lens->SetWorldLocationAndRotation(Origin+FVector(0,160,0),FRotator(0,-90,0));
    auto Place=[&](const TCHAR* Key,float X,float Z,FRotator Angle,float Size=1.f)
    {
        auto* Item=Piece(Studio,Lens,Key,Origin+FVector(X,0,Z),Angle,true);
        if(Item&&Size!=1.f)Item->SetWorldScale3D(FVector(Size));
        return Item!=nullptr;
    };
    for(bool Long:{false,true})
        if(!Place(Long?TEXT("SectionLong"):TEXT("SectionClip"),FogSection::FeedX,
            FogSection::Midline(Long),FRotator(90,0,0)))return;
    for(int32 I=0;I<FogStore::Families;++I)
    {
        const auto* Prop=FogStore::RoundProps[I];
        if(!Place(Prop,FogSection::StackX(I),FogSection::StackZ,FRotator(74,90,0))||
            !Place(Prop,FogSection::DetailX,FogSection::DetailZ(I),FRotator(15,36,0)))return;
    }
    PendingDisplays.Add(Lens);
}

void ARidgeHUD::RotateRound(FVector2D At)
{
    if(!bRoundGrab||RoundSize.X<=0)return;
    const auto Delta=(At-RoundGrab)/RoundSize.X;
    RoundAngle.X=FMath::UnwindDegrees(RoundStart.X+Delta.X*240.);
    RoundAngle.Y=FMath::Clamp(RoundStart.Y-Delta.Y*110.,-70.,70.);
}

// A single, rotatable copy of the actual hand prop. The static strip and
// small context menus keep using the atlas. No capture on idle HUD frames.
void ARidgeHUD::InspectRound(int32 Family,float X,float Y,float W,float H)
{
    using namespace Dispatch;
    if(!Studio||!PendingDisplays.IsEmpty()||Family<0||Family>=FogStore::Families||W<=0||H<=0)return;
    const FVector Origin=RackCentre+FVector(0,0,-495);
    if(!RoundLens)
    {
        auto* Image=Screen(this,448,224,true);
        RoundSurface=Composite(this,Image,1.12f);
        RoundLens=Camera(Studio,Image,true);
        RoundLens->SetWorldLocationAndRotation(Origin+FVector(0,160,0),FRotator(0,-90,0));
        RoundProp=Piece(Studio,RoundLens,FogStore::RoundProps[Family],Origin,FRotator::ZeroRotator,true);
    }
    if(!RoundLens||!RoundSurface||!RoundProp)return;
    const bool Changed=RoundKind!=Family;
    if(Changed)
    {
        auto* Key=FogStore::RoundProps[Family];
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!Mesh)return;
        RoundProp->SetStaticMesh(Mesh);
        RoundKind=Family;
        if(!bRoundGrab)RoundAngle=FVector2D(25,13);
    }
    RoundAt=FVector2D(X,Y);RoundSize=FVector2D(W,H);
    if(bRoundGrab&&CursorPos.X>=0&&CursorPos.Y>=0)RotateRound(CursorPos);
    if(Changed||!CapturedAngle.Equals(RoundAngle,.15))
    {
        const auto Bounds=RoundProp->GetStaticMesh()->GetBounds();
        const FQuat Q=FRotator(RoundAngle.Y,RoundAngle.X,0).Quaternion();
        const double Vertical=2.*FVector::DotProduct(Bounds.BoxExtent,Q.UnrotateVector(FVector::UpVector).GetAbs());
        RoundLens->OrthoWidth=FMath::Max(2.45*Bounds.SphereRadius,2.20*Vertical);
        RoundProp->SetWorldTransform(FTransform(Q,Origin-Q.RotateVector(Bounds.Origin)));
        RoundLens->CaptureScene();
        CapturedAngle=RoundAngle;
    }
    const float Span=FMath::Min(W,H*2.f);
    DrawMaterial(RoundSurface,Left+(X+(W-Span)*.5f)*Scale,Top+(Y+(H-Span*.5f)*.5f)*Scale,
        Span*Scale,Span*.5f*Scale,0,0,1,1);
}

void ARidgeHUD::RoundDetail(int32 Family,float X,float Y,float W,float H)
{
    if(Family<0||Family>=FogStore::Families||!SectionSurface||PendingDisplays.Num()||W<=0||H<=0)return;
    const float U=FogSection::DetailX,V=FogSection::DetailZ(Family);
    constexpr float Size=6.4f,Tall=3.55f;
    const float Unit=FMath::Min(W/Size,H/Tall);
    DrawMaterial(SectionSurface,Left+(X+(W-Size*Unit)*.5f)*Scale,Top+(Y+(H-Tall*Unit)*.5f)*Scale,
        Size*Unit*Scale,Tall*Unit*Scale,.5f+(U-Size*.5f)/FogSection::Width,.5f-(V+Tall*.5f)/FogSection::Height,
        Size/FogSection::Width,Tall/FogSection::Height);
}

// The armourer displays a sample only. Actual inventories read their own
// ordered stack in AmmoTrack. Stagger the hidden row behind the visible one.
void ARidgeHUD::MagazineSample(int32 Family,float X,float Y,float W,float H)
{
    if(!SectionSurface||PendingDisplays.Num()||Family<0||Family>=FogStore::Families||W<=20||H<=12)return;
    constexpr float Span=28.5f,Tall=12.35f;
    const float Unit=FMath::Min(W/Span,H/Tall);
    const float X0=X+(W-Span*Unit)*.5f,Y0=Y+(H-Tall*Unit)*.5f;
    const float Mid=FogSection::Midline(true),MaxZ=Mid+8.41f;
    const float MinX=FogSection::FeedX-6.32f;
    auto Stamp=[&](float U,float V,float A,float B,float D,float E,float Tilt)
    {
        DrawMaterial(SectionSurface,Left+A*Scale,Top+B*Scale,D*Unit*Scale,E*Unit*Scale,
            .5f+U/FogSection::Width,.5f-V/FogSection::Height,D/FogSection::Width,E/FogSection::Height,
            1.f,false,Tilt,FVector2D(.5f,.5f));
    };
    Stamp(MinX,MaxZ,X0,Y0,Span,Tall,0.f);
    for(int Bank=1;Bank>=0;--Bank)for(int I=Bank;I<FogStore::RifleSize;I+=2)
    {
        const float T=(I+1.05f)/(FogStore::RifleSize+1);
        const float Z=5.86f-19.92f*T+.43f*T*T;
        const float Shift=FMath::Max(0.f,1.f-Z);
        const float Lateral=.08f*T+1.91f*T*T+.011f*Shift*Shift;
        const float A=X0+(FogSection::FeedX-MinX-Z+.38f*Shift)*Unit;
        const float B=Y0+(MaxZ-Mid-Lateral+(Bank?-.27f:.15f))*Unit;
        Stamp(FogSection::StackX(Family)-.76f,FogSection::StackZ+3.36f,A-.76f*Unit,B-3.36f*Unit,
              1.52f,6.72f,FMath::RadiansToDegrees(-.20f*T));
    }
}

void ARidgeHUD::BuildDisplays()
{
    using namespace Dispatch;
    BenchStockMask=StockMask();
    // One projection for all small cells. No per-frame capture is enabled.
    Studio=Stage(GetWorld());
    Rack=Screen(this,Side*260,Side*260,true);
    RackSurface=Composite(this,Rack,.84f);
    auto* Group=Camera(Studio,Rack,true);
    Group->OrthoWidth=Cell*Side;
    Group->SetWorldLocationAndRotation(RackCentre-RackView.Vector()*700,RackView);
    // Give every gun three static portraits with the same view and lighting.
    // The two extra states use the existing one-shot capture and the same
    // materials. No live scene capture per inventory slot.
    // Confine them to the channel-1 rig below the night cabin.
    auto Softbox=[this](const FVector& From,float Power,FLinearColor Color)
    {
        auto* Key=Dispatch::Lamp(Studio,From,Power,Color);
        Key->SetAttenuationRadius(7080.f);
        Key->SetSourceRadius(460.f);
        Key->SetSoftSourceRadius(720.f);
        Key->SetSpecularScale(.61f);
        Key->SetAffectReflection(false);
        Key->SetAffectGlobalIllumination(false);
    };
    Softbox({-2230,-1920,2180},10.3f,{1.f,.92f,.79f});
    Softbox({-2280,2030,460},4.5f,{.74f,.87f,1.f});
    Softbox({1860,1550,2320},10.8f,{.86f,.93f,1.f});
    Softbox({-1290,-930,-2750},1.8f,{.70f,.83f,.91f});
    for(int I=0;I<RackCells;++I)
    {
        const int Base=I<SourceCells?I:PrimaryCells[(I-SourceCells)/2];
        auto* Part=Piece(Studio,Group,Names[Base],Position(I),FRotator::ZeroRotator,true);
        if(!Part)return;
        if(I>=SourceCells)
        {
            const TCHAR* Key=Base>=113&&Base<=115?TEXT("GaleCase"):(I-SourceCells)%2?TEXT("LongCase"):TEXT("Magazine");
            auto* Extra=Piece(Studio,Group,Key,Position(I),FRotator::ZeroRotator,true);
            if(!Extra)return;
            Extra->AttachToComponent(Part,FAttachmentTransformRules::SnapToTargetIncludingScale);
            Extra->SetRelativeLocation(FRidgePose::MagazineHome());
        }
        Samples.Add(Part);
    }
    Closeup=Screen(this,384,384,true);
    CloseSurface=Composite(this,Closeup,.84f);
    DetailLens=Camera(Studio,Closeup,true);
    PendingDisplays.Add(Group);
    PrepareSections();

    // Only the base needs destination windows. Reuse both maps' actual
    // world-space mesh chunks and set down the shuttle and the courier rig.
    // The temporary camera sets disappear after the four exposures.
    if(Fog::FieldId(GetWorld()->GetMapName())==INDEX_NONE)
    {
        for(int I=0;I<4;++I)Views.Add(Screen(this,1056,594));
        for(int Site=0;Site<2;++Site)
        {
            auto* Set=Stage(GetWorld());
            const FVector Origin(0,0,18000);
            auto* Lens=Camera(Set,Views[Site],false);
            auto Put=[&](const TCHAR* Name,FVector At=FVector::ZeroVector,FRotator Turn=FRotator::ZeroRotator)
            {
                return Piece(Set,Lens,Name,Origin+At,Turn);
            };
            auto Take=[&](int Id,FVector Eye,FVector Centre,float FOV)
            {
                auto* Shot=Id==Site?Lens:Camera(Set,Views[Id],false);
                if(Shot!=Lens)Shot->ShowOnlyComponents=Lens->ShowOnlyComponents;
                Shot->FOVAngle=FOV;
                Shot->SetWorldLocationAndRotation(Origin+Eye,(Centre-Eye).Rotation());
                PendingDisplays.Add(Shot);
            };
            Put(TEXT("AlpineSky"));
            if(!Site)
            {
                for(auto* Key:{TEXT("TransferGround"),TEXT("ExchangeHalls"),TEXT("NorthFreight"),TEXT("NorthTransit"),TEXT("NorthRail")})Put(Key);
                Put(TEXT("NorthShuttle"),FVector(0,4330,0));
                Take(0,FVector(3150,3290,610),FVector(1373,4260,209),67);
                // Ground-side recovery, with the actual lid, carrier and frame.
                const FVector BoxAt(-4090,0,0);
                Put(TEXT("NorthCase"),BoxAt);
                Put(TEXT("NorthLid"),BoxAt+FVector(32,0,58),FRotator(-85,0,0));
                Put(TEXT("StockCarrier"),BoxAt+FVector(0,0,43));
                Put(TEXT("PostPack"),BoxAt+FVector(-1,0,45));
                Put(TEXT("LineCradle"),BoxAt+FVector(-40,0,0));
                Take(3,BoxAt+FVector(-151,-133,113),BoxAt+FVector(5,0,46),52);
            }
            else
            {
                for(auto* Key:{TEXT("BasinQuay"),TEXT("BasinPumps"),TEXT("BasinControl"),TEXT("BasinWorks"),TEXT("BasinCargo")})Put(Key);
                for(double XPos:{-1800.,1800.})Put(TEXT("BasinSheet"),FVector(XPos,0,8));
                Take(1,FVector(-2980,-502,1080),FVector(-634,-2550,583),59);
                FVector Centre(2250,800,718);
                Put(TEXT("Hauler"),Centre);
                for(int XDir:{-1,1})for(int YDir:{-1,1})
                    Put(TEXT("Impeller"),Centre+FVector(98*XDir,155*YDir,3));
                Take(2,Centre+FVector(530,-421,178),Centre-FVector(0,0,19),53);
            }
        }
    }
}

// A half-loaded capture would bake the default grey checker into the
// display. Inspect only the parts that will actually be photographed.
static bool CanExpose(const USceneCaptureComponent2D& Lens)
{
#if WITH_EDITOR
    TSet<const UMaterialInterface*> Seen;
    TArray<UTexture*> Maps;
#endif
    for(const auto& Ref:Lens.ShowOnlyComponents)
    {
        auto* Part=Ref.Get();
        if(!Part||!Part->GetSceneProxy()||Part->IsRenderStateDirty()||
           Part->GetPSOPrecacheComponentData().UsePSOPrecacheFallbackMaterial())return false;
#if WITH_EDITOR
        if(auto* Mesh=Cast<UMeshComponent>(Part))
            for(int Index=0;Index<Mesh->GetNumMaterials();++Index)
            {
                const auto* Material=Mesh->GetMaterial(Index);
                if(!Material||Seen.Contains(Material))continue;
                Seen.Add(Material);
                if(Material->IsCompiling())return false;
                // At cold start even a complete shader can still bind
                // the transient 32 px swatch from an async texture build.
                // Defer this one-shot exposure without blocking the game.
                Maps.Reset();
                Material->GetUsedTextures(Maps);
                for(const UTexture* Map:Maps)
                    if(Map&&Map->IsDefaultTexture())return false;
            }
#endif
    }
    return true;
}

void ARidgeHUD::FinishDisplays()
{
    for(const auto& Lens:PendingDisplays)if(!CanExpose(*Lens))return;
    if(!bRackFramed)
    {
        // The first HUD tick after travel can precede the scene update for
        // registered lights and final transforms. Give it a render boundary.
        for(int I=0;I<Samples.Num();++I)Dispatch::Frame(Samples[I],I,0);
        // A one-shot, distant capture does not look like a player camera
        // to texture streaming. Request a 1K sheet for the 280px cells,
        // not a permanent load of the entire collection of 4K originals.
        TSet<const UMaterialInterface*> Seen;
        TSet<UTexture2D*> Sheets;
        TArray<UTexture*> Textures;
        for(const auto& Sample:Samples)if(Sample)
            for(int Slot=0;Slot<Sample->GetNumMaterials();++Slot)
            {
                const auto* Surface=Sample->GetMaterial(Slot);
                if(!Surface||Seen.Contains(Surface))continue;
                Seen.Add(Surface);
                Textures.Reset();
                Surface->GetUsedTextures(Textures);
                for(UTexture* Tex:Textures)
                    if(auto* Map=Cast<UTexture2D>(Tex);Map&&Map->RenderResourceSupportsStreaming())
                        Sheets.Add(Map);
            }
        for(UTexture2D* Map:Sheets)
        {
            const int Goal=FMath::Min<int>(11,Map->GetStreamableResourceState().MaxNumLODs);
            if(Map->GetNumResidentMips()<Goal&&(Map->HasPendingInitOrStreaming()||Map->StreamIn(Goal,true)))
                RackRequests.Add(Map);
        }
        bRackFramed=true;
        return;
    }
    for(const auto& Ref:RackRequests)
        if(const UTexture2D* Map=Ref.Get();Map&&Map->HasPendingInitOrStreaming())return;
    RackRequests.Reset();
    for(auto& Lens:PendingDisplays)Lens->CaptureScene();
    for(auto& Lens:PendingDisplays)
        if(auto* CaptureHost=Lens->GetOwner();IsValid(CaptureHost)&&CaptureHost!=Studio)CaptureHost->Destroy();
    PendingDisplays.Reset();
    UE_LOG(LogTemp,Display,TEXT("DISPATCH_3D models=%d district_views=%d"),Dispatch::SourceCells,Views.Num());
}

// A small, isolated still life. Re-render only when a returned slip, the
// personal tuner or the actual playback state changes. No extra player pawn.
// The depot uses a closed set. A purchase is never required to compare views.
// Capture only on changes and restrict the scene to this one static exhibit.
// The compact atlas stays immutable. A separate capture frames the complete
// dressed prop together with the actual parts, and updates only when changed.
void ARidgeHUD::DeskModel(int32 Id,const FFogSpec& Spec,int Load,float X,float Y,float W,float H)
{
    using namespace Dispatch;
    const bool Armor=Id==FogStore::OutfitModel(FogStore::Vest,1)||Id==FogStore::OutfitModel(FogStore::Vest,2)||
        Id==FogStore::OutfitModel(FogStore::Vest,3);
    // The full rack also waits for map scenery. A single prop has a
    // dedicated capture and should respond even on a cold first visit.
    if(!Studio||!Samples.IsValidIndex(Id)||!Samples[Id]||(!Armor&&!IsPrimary(Id))||W<=0||H<=0)return;
    const FVector Origin=RackCentre+FVector(0,0,-295);
    if(!BenchLens)
    {
        auto* Image=Screen(this,1120,600,true);
        BenchSurface=Composite(this,Image,1.32f);
        BenchShade=Composite(this,Image,0.f,true);
        BenchLens=Camera(Studio,Image,true);
        BenchProp=Piece(Studio,BenchLens,Names[Id],Origin,FRotator::ZeroRotator,true);
        BenchMag=Piece(Studio,BenchLens,TEXT("Magazine"),Origin,FRotator::ZeroRotator,true);
        if(!BenchProp||!BenchMag)return;
        BenchMag->AttachToComponent(BenchProp,FAttachmentTransformRules::SnapToTargetIncludingScale);
        BenchMag->SetRelativeLocation(FRidgePose::MagazineHome());
        BenchLens->SetWorldLocationAndRotation(Origin-RackView.Vector()*390,RackView);
    }
    if(!BenchLens||!BenchSurface||!BenchProp||!BenchMag)return;
    const int Code=Armor?0:Spec.LayerCode();
    const auto* OperatorPC=Cast<ARidgeController>(PlayerOwner);
    const bool Pinned=!Armor&&OperatorPC&&OperatorPC->GunOpen();
    // patrol06 exports the carrier facing the display camera at yaw 0.
    // Limit hover to the selected face.
    int Turn=Armor?((OperatorPC&&OperatorPC->bRearPlate?180:0)+
        (Over(X,Y,W,H)?FMath::RoundToInt(((CursorPos.X-X)/W-.5f)*64.f):0)):
        Pinned?FMath::RoundToInt(OperatorPC->GunYaw):
        Over(X,Y,W,H)?FMath::RoundToInt(((CursorPos.X-X)/W-.5f)*360.f):0;
    // Direct manipulation on the parts bench stays 1:1. Only the free hover
    // preview eases to its next view, then settles exactly to stop captures.
    if(!Armor&&!Pinned&&!bDeskPinned&&DeskId==Id&&Turn!=DeskYaw)
    {
        const float Ease=1.f-FMath::Exp(-19.f*GetWorld()->GetDeltaSeconds());
        const int Delta=Turn-DeskYaw;
        Turn=DeskYaw+FMath::Sign(Delta)*FMath::CeilToInt(FMath::Abs(Delta)*Ease);
    }
    const int PitchStep=Pinned?FMath::RoundToInt(OperatorPC->GunTilt):0;
    const int Extra=!Armor&&FogStore::IsMag(Load)?FogStore::Model(Load):INDEX_NONE;
    if(DeskId!=Id||DeskYaw!=Turn||DeskTilt!=PitchStep||bDeskPinned!=Pinned||DeskCode!=Code||DeskLoad!=Extra)
    {
        if(!Samples[Id]->GetStaticMesh()||(Extra>=0&&(!Samples.IsValidIndex(Extra)||!Samples[Extra]||!Samples[Extra]->GetStaticMesh())))return;
        DeskId=Id;DeskYaw=Turn;DeskTilt=PitchStep;bDeskPinned=Pinned;DeskCode=Code;DeskLoad=Extra;
        BenchProp->SetStaticMesh(Samples[Id]->GetStaticMesh());
        BenchMag->SetVisibility(Extra>=0);
        if(Extra>=0)BenchMag->SetStaticMesh(Samples[Extra]->GetStaticMesh());
        if(BenchProp->GetStaticMesh()==nullptr)return;
        StyleLayers(BenchProp,Code,BenchLayers,true);
        BenchLens->ClearShowOnlyComponents();
        BenchLens->ShowOnlyComponent(BenchProp);
        auto Bounds=BenchProp->GetStaticMesh()->GetBounds();
        for(USceneComponent* Child:BenchProp->GetAttachChildren())
            if(auto* PieceShown=Cast<UStaticMeshComponent>(Child);PieceShown&&PieceShown->IsVisible()&&PieceShown->GetStaticMesh())
            {
                Bounds=Bounds+PieceShown->GetStaticMesh()->GetBounds().TransformBy(PieceShown->GetRelativeTransform());
                BenchLens->ShowOnlyComponent(PieceShown);
            }
        const auto LensAxis=RackView.Quaternion();
        const FQuat Q=Pinned?LensAxis*FRotator(0.,90.+Turn,PitchStep).Quaternion():
            Armor?FRotator(0.,Turn,0.).Quaternion():LensAxis*FRotator(4.,79.+Turn,-10.).Quaternion();
        auto Span=[&](FVector Axis){return 2.*FVector::DotProduct(Bounds.BoxExtent,Q.UnrotateVector(Axis).GetAbs());};
        // Reserve the two socket rows and the space for their short leaders.
        // Fit the actual visible attachments, including extended magazines.
        const double Required=Armor?FMath::Max(Span(LensAxis.GetAxisY()),Span(LensAxis.GetAxisZ()))*1120./600.:
            FMath::Max(Span(LensAxis.GetAxisY()),Span(LensAxis.GetAxisZ())*1120./(Pinned?386.:600.));
        const float Zoom=94.f/FMath::Max(Armor?1.:80.,Required);
        BenchProp->SetWorldTransform(FTransform(Q,Origin-Q.RotateVector(Bounds.Origin)*Zoom,FVector(Zoom)));
        BenchLens->OrthoWidth=100.f;
        bDeskCapturePending=true;
    }
    if(bDeskCapturePending)
    {
        if(!CanExpose(*BenchLens))
        {
            Type(TEXT("载入中"),X,Y+H*.5f,W,15,FLinearColor(.78f,.73f,.56f),EFogFace::Text,.5f);
            return;
        }
        BenchLens->CaptureScene();
        bDeskCapturePending=false;
    }
    auto Layer=[&](UMaterialInstanceDynamic* Material)
    {
        if(Material)DrawMaterial(Material,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,
                                 Armor?260.f/1120.f:0,0,Armor?600.f/1120.f:1,1);
    };
    Layer(BenchShade);
    Layer(BenchSurface);
}

void ARidgeHUD::TryView(int32 SampleId,int32 VariantId,float X,float Y,float W,float H)
{
    using namespace Dispatch;
    if(!Studio||!Samples.IsValidIndex(SampleId)||!Samples[SampleId]||W<=0||H<=0)return;
    const FVector Origin(0,0,18000);
    const FVector Eye=Origin+FVector(-4809,0,159.15);
    if(!TryLens)
    {
        TryLens=Camera(Studio,Screen(this,1152,648),false);
        TryLens->SetWorldLocationAndRotation(Eye,FRotator::ZeroRotator);
        for(const auto* PartName:{TEXT("AlpineSky"),TEXT("TransferGround"),TEXT("ExchangeHalls"),
            TEXT("NorthFreight"),TEXT("NorthTransit"),TEXT("NorthRail")})
            Piece(Studio,TryLens,PartName,Origin);
        const FVector BoxAt=Origin+FVector(-4090,0,0);
        Piece(Studio,TryLens,TEXT("NorthCase"),BoxAt);
        Piece(Studio,TryLens,TEXT("NorthLid"),BoxAt+FVector(32,0,58));
        TryObject=Piece(Studio,TryLens,Names[SampleId],Eye+FVector(FRidgePose::ViewReach+FRidgePose::HandLead,0,-FRidgePose::DisplayHeight));
    }
    if(!TryObject||!TryLens->TextureTarget)return;
    if(TrySample!=SampleId)
    {
        TryObject->SetStaticMesh(Samples[SampleId]->GetStaticMesh());
        // LocalPlayer maintains vertical coverage from a 4:3 base view.
        // SceneCapture instead takes a horizontal angle at the output ratio.
        const float HalfView=FMath::DegreesToRadians(VariantId==2?18.f:33.f);
        const auto* Target=TryLens->TextureTarget.Get();
        const float Aspect=float(Target->SizeX)/Target->SizeY;
        TryLens->FOVAngle=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(HalfView)*Aspect/FMinimalViewInfo().AspectRatio));
        TryLens->CaptureScene();
        TrySample=SampleId;
    }
    DrawTexture(TryLens->TextureTarget,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,0,0,1,1,FLinearColor::White,BLEND_Opaque);
}
void ARidgeHUD::NightScene(int32 Bits,float X,float Y,float W,float H)
{
    using namespace Dispatch;
    if(!Studio||!PendingDisplays.IsEmpty())return;
    const FVector Offset(0,0,9700);
    const FVector Origin=RackCentre+Offset;
    if(!BerthLens)
    {
        auto* Image=Screen(this,1536,864,true);
        BerthSurface=Composite(this,Image,.74f);
        BerthLens=Camera(Studio,Image,true);
        BerthLens->ProjectionType=ECameraProjectionMode::Perspective;
        BerthLens->FOVAngle=62.f;
        const FVector Eye(-114,-25,50),Look(0,0,21);
        BerthLens->SetWorldLocationAndRotation(Origin+Eye,(Look-Eye).Rotation());
        for(const TCHAR* Name:{TEXT("WatchCabin"),TEXT("WatchMemo"),TEXT("WatchTicket"),TEXT("WatchIllum"),TEXT("WatchSet")})
        {
            auto* Mesh=Piece(Studio,BerthLens,Name,Origin,FRotator::ZeroRotator,true);
            if(!Mesh)return;
            BerthObjects.Add(Mesh);
        }
        // Illuminate the inset dial. Limit the fill to the radio, away
        // from the pale pages and the reflective background.
        auto* Fill=Lamp(Studio,Offset+FVector(-52,-15,38),17.f,FLinearColor(1.f,.89f,.74f));
        Fill->SetAttenuationRadius(82.f);
        TunerLight=Lamp(Studio,Offset+FVector(-14,-3,20),5.8f,FLinearColor(1.f,.49f,.12f));
        TunerLight->SetAttenuationRadius(28.f);
        TunerLight->SetVisibility(false);
        Lamp(Studio,Offset+FVector(-38,53,54),4.6f,FLinearColor(1,.68f,.39f));
        Lamp(Studio,Offset+FVector(-64,-63,41),2.3f,FLinearColor(.57f,.79f,1.f));
        Lamp(Studio,Offset+FVector(55,12,103),4.4f,FLinearColor(.54f,.77f,1.f));
        return;
    }
    if(!BerthSurface||BerthObjects.Num()!=5)return;
    for(auto& Part:BerthObjects)if(!Part->GetSceneProxy())return;
    if(BerthState!=Bits)
    {
        const bool OnAir=(Bits&16)!=0;
        TunerLight->SetVisibility((Bits&FogWatch::Radio)!=0);
        BerthLens->ClearShowOnlyComponents();
        BerthLens->ShowOnlyComponent(BerthObjects[0]);
        BerthLens->ShowOnlyComponent(BerthObjects[4]);
        for(int I=1;I<=3;++I)
        {
            if(!(Bits&(1<<(I-1))))continue;
            auto* PieceRef=BerthObjects[I].Get();
            if(I<3)
            {
                const double Sign=I==1?-1.:1.;
                // Rotate about the covered top edge, keeping both pages under their clips.
                const double Roll=Sign*(OnAir?4.5:.92);
                const double Angle=FMath::DegreesToRadians(Roll);
                const FVector At(OnAir?7.08:7.34,42+Sign*10.7-11.9*FMath::Sin(Angle),27.41-11.9*FMath::Cos(Angle));
                PieceRef->SetWorldLocationAndRotation(Origin+At,FRotator(0.,0.,Roll));
            }
            BerthLens->ShowOnlyComponent(PieceRef);
        }
        BerthState=Bits;
        BerthLens->CaptureScene();
    }
    DrawMaterial(BerthSurface,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,0,0,1,1);
}

void ARidgeHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    for(auto& Lens:PendingDisplays)
        if(auto* CaptureHost=Lens->GetOwner();IsValid(CaptureHost)&&CaptureHost!=Studio)CaptureHost->Destroy();
    PendingDisplays.Reset();
    if(IsValid(Studio))Studio->Destroy();
    Super::EndPlay(Reason);
}
// Sample only the centre band of the square, in-engine model atlas.
// The UV and destination aspect agree, including when a grid item is turned.
void ARidgeHUD::TileModel(int32 I,float X,float Y,float W,float H,bool Turned,bool MuzzleUp,int32 Load)
{
    I=Dispatch::ShelfCell(I,Load);
    if(!PendingDisplays.IsEmpty()||!RackSurface||!Samples.IsValidIndex(I)||W<=0||H<=0)return;
    FogSheet::FScope Image(Canvas,FogSheet::Icon);
    const float A=Turned?H:W,B=Turned?W:H;
    const float Aspect=Dispatch::IsPrimary(I)?1.85f:I==22||I==58||I==60?.70f:(I>=91&&I<=93)||I==116?.55f:1.f;
    const float Span=FMath::Min(A,B*Aspect);
    const float Tall=Span/Aspect;
    constexpr float Tile=1.f/Dispatch::Side;
    const float UV=Tile-.002f;
    const float U=UV*FMath::Min(1.f,Aspect),V=UV*FMath::Min(1.f,1.f/Aspect);
    DrawMaterial(RackSurface,Left+(X+(W-Span)*.5f)*Scale,Top+(Y+(H-Tall)*.5f)*Scale,Span*Scale,Tall*Scale,
        (I%Dispatch::Side+.5f)*Tile-U*.5f,(I/Dispatch::Side+.5f)*Tile-V*.5f,U,V,
        1.f,false,Turned?(MuzzleUp?-90.f:90.f):0.f,FVector2D(.5f,.5f));
}

void ARidgeHUD::Model(int32 I,float X,float Y,float D,int32 Load)
{
    I=Dispatch::ShelfCell(I,Load);
    if(PendingDisplays.Num()||!RackSurface||!CloseSurface||!Samples.IsValidIndex(I)||D<=0)return;
    FogSheet::FScope Image(Canvas,FogSheet::Icon);
    if(DetailLens&&D>=75.f&&Over(X,Y,D,D))
    {
        // Move the pointer across an inspection window to orbit in place.
        // The lens renders only on an actual change. The small rack never changes.
        int Turn=FMath::RoundToInt(((CursorPos.X-X)/D-.5)*90)*4;
        if(LastTurn!=Turn||LastSample!=I)
        {
            DetailLens->ClearShowOnlyComponents();
            DetailLens->ShowOnlyComponent(Samples[I]);
            for(USceneComponent* Child:Samples[I]->GetAttachChildren())
                if(auto* Item=Cast<UStaticMeshComponent>(Child))DetailLens->ShowOnlyComponent(Item);
            Dispatch::Frame(Samples[I],I,Turn);
            DetailLens->SetWorldLocationAndRotation(Dispatch::Position(I)-Dispatch::RackView.Vector()*390,Dispatch::RackView);
            DetailLens->CaptureScene();
            LastTurn=Turn;LastSample=I;
        }
        DrawMaterial(CloseSurface,Left+X*Scale,Top+Y*Scale,D*Scale,D*Scale,0,0,1,1);
        Panel(X,Y+D-2,D,2,FogStyle::Brass);
        return;
    }
    constexpr float Tile=1.f/Dispatch::Side;
    DrawMaterial(RackSurface,Left+X*Scale,Top+Y*Scale,D*Scale,D*Scale,
        (I%Dispatch::Side)*Tile+.001f,(I/Dispatch::Side)*Tile+.001f,Tile-.002f,Tile-.002f);
}

// Capture the live character and only its attached equipment. One refresh per
// view or outfit change. Anchors and pixels use the same orthographic basis.
// Field equipment is inspectable even from a prone or first-person view.
// Use the actual equipped assets and our normal pose solver on the existing
// item stage. There is no second pawn, gameplay inventory or animation clock.
bool ARidgeHUD::PrepareStand(ARidgeCharacter* Ch)
{
    if(!Studio||Ch->WornCode<0||Ch->WornMask<0)return false;
    const auto Magazine=Ch->Pose.ReloadPhase>=.5f?Ch->IncomingMagazine:Ch->WornMagazine;
    const int SideMark=Ch->Pose.Pistol*2+int(Ch->bSideMag);
    if(Stand&&StandShort==SideMark&&StandStamp==Ch->LayerStamp&&StandFrame==Ch->PoseFrame&&StandOther==Ch->SlungModel&&StandOtherLoad==Ch->SlungLoad&&
        StandCode==Ch->WornCode&&StandMagazineCode==Magazine&&Stand->GetSkeletalMeshAsset()==Ch->BodyAsset)return true;
    auto Prepare=[](UPrimitiveComponent* Part)
    {
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetLightingChannels(false,true,false);
        Part->SetVisibleInSceneCaptureOnly(true);
    };
    if(!Stand)
    {
        Stand=NewObject<USkeletalMeshComponent>(Studio);
        Stand->SetupAttachment(Studio->GetRootComponent());
        Prepare(Stand);
        Stand->SetWorldLocationAndRotation(Dispatch::RackCentre-FVector(0,0,90),FRotator(0,180,0));
        Stand->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Stand->SetSkeletalMesh(Ch->BodyAsset);
        Stand->SetAnimInstanceClass(USilverMotion::StaticClass());
        Stand->RegisterComponent();
        Stand->SetComponentTickEnabled(false);
    }
    if(Stand->GetSkeletalMeshAsset()!=Ch->BodyAsset)Stand->SetSkeletalMesh(Ch->BodyAsset);
    auto* Motion=Cast<USilverMotion>(Stand->GetAnimInstance());
    if(!ensure(Motion))return false;
    Motion->bDisplay06=!Ch->IsSilver();
    // Use the same solver inputs that the field proxy evaluated. The local
    // camera hides the player's head, which must remain visible in this view.
    auto& Pose=Motion->DisplayPose;
    Pose=Ch->Pose;
    Ch->ComputeLedgePose(Pose);
    Pose.bFirst=false;
    // Equipment moves immediately, but the hands and shoulders are still
    // blending. Only the prop list below follows the slot mask.
    if(Motion->bDisplay06)
    {
        Pose.PoseGloves(Stand);
        for(const TCHAR* Key:{TEXT("Blink"),TEXT("Glance"),TEXT("Strain")})
            Stand->SetMorphTarget(Key,Ch->GetMesh()->GetMorphTarget(Key));
    }
    Stand->TickAnimation(0.f,false);Stand->RefreshBoneTransforms();
    StandLayers.SetNum(Ch->Wearables.Num()+2);
    for(int I=0;I<StandLayers.Num();++I)
    {
        auto& Layer=StandLayers[I];
        const bool Shell=I==Ch->Wearables.Num()+1;
        const auto* Source=Ch->Wearables.IsValidIndex(I)?Ch->Wearables[I].Get():
            !Ch->Pose.Pistol?nullptr:Shell?Ch->HipShell.Get():Ch->HipBelt.Get();
        if(!Source)
        {
            if(Layer){Layer->DestroyComponent();Layer=nullptr;}
            continue;
        }
        if(!Layer)
        {
            Layer=NewObject<USkeletalMeshComponent>(Studio);
            Layer->SetupAttachment(Stand,Shell?FName(TEXT("Pelvis")):NAME_None);
            // A small follower's bind box remains at standing height in prone.
            // Cull it with the posed parent, as in the field.
            Layer->bUseAttachParentBound=true;
            Prepare(Layer);
            Layer->SetSkeletalMesh(Source->GetSkeletalMeshAsset());
            if(Shell)Layer->SetRelativeTransform(Source->GetRelativeTransform());
            else Layer->SetLeaderPoseComponent(Stand);
            Layer->RegisterComponent();
            Layer->SetComponentTickEnabled(false);
        }
        else
        {
            if(Layer->GetSkeletalMeshAsset()!=Source->GetSkeletalMeshAsset())
            {
                Layer->SetSkeletalMesh(Source->GetSkeletalMeshAsset());
                if(!Shell)Layer->SetLeaderPoseComponent(Stand,true);
            }
        }
    }
    if((Ch->WornMask&1)&&Ch->LinkProp&&!Ch->Transit.IsClimb())
    {
        if(!StandItem)
        {
            StandItem=NewObject<UStaticMeshComponent>(Studio);
            StandItem->SetupAttachment(Studio->GetRootComponent());
            Prepare(StandItem);StandItem->RegisterComponent();
        }
        StandItem->SetStaticMesh(Ch->LinkProp->GetStaticMesh());
        StandItem->SetWorldTransform(Pose.AccessoryTransform(Stand,Stand->GetComponentQuat()));
        if(Ch->MagazineModels.IsValidIndex(Magazine))
        {
            if(!StandMagazine)
            {
                StandMagazine=NewObject<UStaticMeshComponent>(Studio);
                StandMagazine->SetupAttachment(StandItem);
                Prepare(StandMagazine);
                StandMagazine->SetRelativeLocation(FRidgePose::MagazineHome());
                StandMagazine->RegisterComponent();
            }
            StandMagazine->SetStaticMesh(Ch->MagazineModels[Magazine]);
            StandMagazine->SetWorldTransform(Pose.MagazineTransform(Stand,StandItem->GetComponentTransform()));
        }
        else if(StandMagazine){StandMagazine->DestroyComponent();StandMagazine=nullptr;}
    }
    else if(StandItem)
    {
        Dispatch::StyleLayers(nullptr,0,StandFrontPieces,true);
        if(StandMagazine){StandMagazine->DestroyComponent();StandMagazine=nullptr;}
        StandItem->DestroyComponent();StandItem=nullptr;
    }
    auto Mirror=[&](TObjectPtr<UStaticMeshComponent>& Out,UStaticMeshComponent* Source,USceneComponent* Parent,FName Socket)
    {
        if(!Source||!Parent)
        {
            if(Out){Out->DestroyComponent();Out=nullptr;}
            return;
        }
        if(!Out)
        {
            Out=NewObject<UStaticMeshComponent>(Studio);
            Out->SetupAttachment(Parent,Socket);
            Prepare(Out);
            Out->RegisterComponent();
        }
        if(Out->GetAttachSocketName()!=Socket||Out->GetAttachParent()!=Parent)
            Out->AttachToComponent(Parent,FAttachmentTransformRules::KeepRelativeTransform,Socket);
        Out->SetStaticMesh(Source->GetStaticMesh());
        Out->SetRelativeTransform(Source->GetRelativeTransform());
    };
    if(!Ch->Slung)Dispatch::StyleLayers(nullptr,0,StandRearPieces,true);
    while(StandBands.Num()>Ch->CarryBands.Num())
    {
        auto* Old=StandBands.Pop().Get();
        if(IsValid(Old))Old->DestroyComponent();
    }
    Mirror(StandSlung,Ch->Slung,Stand,Ch->Slung?Ch->Slung->GetAttachSocketName():NAME_None);
    auto* Blade=Ch->KnifeProp&&Ch->KnifeProp->IsVisible()?Ch->KnifeProp.Get():nullptr;
    Mirror(StandKnife,Blade,Stand,Blade?Blade->GetAttachSocketName():NAME_None);
    auto* Short=Ch->Pose.Pistol?Ch->SideFrame.Get():nullptr;
    Mirror(StandSide,Short,Stand,Short?Short->GetAttachSocketName():NAME_None);
    Mirror(StandSlide,Short?Ch->SideSlide.Get():nullptr,StandSide,NAME_None);
    Mirror(StandBase,Short&&Ch->SideBase&&Ch->SideBase->IsVisible()?Ch->SideBase.Get():nullptr,StandSide,NAME_None);
    StandShort=SideMark;
    Mirror(StandSlungMagazine,Ch->SlungMagazine,StandSlung,NAME_None);
    StandBands.SetNum(Ch->CarryBands.Num());
    for(int I=0;I<StandBands.Num();++I)
        Mirror(StandBands[I],Ch->CarryBands[I],StandSlung,NAME_None);
    // Preserve hand-local contact when converting the first person pose for the inventory camera.
    if(Ch->HandMagazine||StandPacking.Num())
    {
        StandPacking.SetNum(2+Ch->PalmUnits.Num());
        for(int I=0;I<StandPacking.Num();++I)
        {
            auto* Source=I==0?Ch->HandMagazine.Get():I==1?Ch->LooseUnit.Get():Ch->PalmUnits[I-2].Get();
            auto& Part=StandPacking[I];
            if(!Source||!Source->IsVisible()||Pose.PackStyle<0)
            {
                if(Part)Part->SetVisibility(false);
                continue;
            }
            const FName Joint=(I==0)==(Pose.HandSide>0)?TEXT("Hand_L"):TEXT("Hand_R");
            Mirror(Part,Source,Stand,Joint);
            Part->SetRelativeTransform(Source->GetComponentTransform().GetRelativeTransform(Ch->GetMesh()->GetSocketTransform(Joint)));
            Part->SetVisibility(true);
        }
    }
    StandStamp=Ch->LayerStamp;
    Dispatch::StyleLayers(StandItem,StandStamp&255,StandFrontPieces,true);
    Dispatch::StyleLayers(StandSlung,StandStamp>>8,StandRearPieces,true);
    StandOther=Ch->SlungModel;StandOtherLoad=Ch->SlungLoad;
    StandFrame=Ch->PoseFrame;
    StandMagazineCode=Magazine;
    FitDetail=INDEX_NONE-1;
    StandCode=Ch->WornCode;
    // A live pose changes on every frame, even without a mesh swap. The
    // caller checks each scene proxy before capturing a newly registered part.
    return true;
}

void ARidgeHUD::OutfitSubject(ARidgeController* PC,float CX,float CY,float D,FVector2D* Anchor)
{
    auto* Ch=PC->Runner();
    if(!Ch||!Ch->GetMesh()||!Ch->GetMesh()->GetSceneProxy())return;
    if(!Studio)Studio=Dispatch::Stage(GetWorld());
    const bool Field=PC->InFog();
    const bool Live=Field&&PC->LiveKit();
    const bool Vital=Live&&PC->Page==EFogPage::Health;
    auto DrawFrame=[&]()
    {
        const float Visible=Vital?550.f:D;
        // Crop the portrait target vertically for a landscape composition.
        // Leave the scale of the model and the projected points identical.
        DrawMaterial(FitSurface,Left+(CX-D*.36f)*Scale,Top+(CY-Visible*.5f)*Scale,D*.72f*Scale,Visible*Scale,
            0,(D-Visible)*.5f/D,1,Visible/D);
    };
    auto KeepLastFrame=[&]()
    {
        if(!Live||!FitSurface||FitCode<0||LiveSpan<=0||LivePins.Num()!=FogStore::Slots)return;
        for(int I=0;I<FogStore::Slots;++I)Anchor[I]=LivePins[I];
        DrawFrame();
    };
    // A newly registered layer publishes its proxy on the next render frame.
    // Keep the previous exposure and projected pins until the new set is ready.
    // The depot skeleton breathes on the real-time UI clock while gameplay is paused.
    // Throttle idle captures alone. A rotation or equipment change updates immediately.
    const double Now=GetWorld()->GetRealTimeSeconds();
    const bool PoseChanged=Field?StandFrame!=Ch->PoseFrame:Now-LastFitDraw>=1./30.;
    if(Field&&!PrepareStand(Ch)){KeepLastFrame();return;}
    auto* Body=Field?Stand.Get():Ch->GetMesh();
    auto* Prop=Field?StandItem.Get():Ch->LinkProp.Get();
    auto* Extra=Field?StandMagazine.Get():Ch->MagazineProp.Get();
    auto* Other=Field?StandSlung.Get():Ch->Slung.Get();
    auto* OtherLoad=Field?StandSlungMagazine.Get():Ch->SlungMagazine.Get();
    auto* Short=Field?StandSide.Get():Ch->SideFrame.Get();
    TArray<UStaticMeshComponent*,TInlineAllocator<20>> ExhibitParts={Prop,Extra,Other,OtherLoad};
    if(Short&&Short->IsVisible())
    {
        ExhibitParts.Add(Short);
        ExhibitParts.Add(Field?StandSlide.Get():Ch->SideSlide.Get());
        ExhibitParts.Add(Field?StandBase.Get():Ch->SideBase.Get());
    }
    if(Field)
    {
        if(StandKnife)ExhibitParts.Add(StandKnife);
        for(auto& P:StandPacking)if(P&&P->IsVisible())ExhibitParts.Add(P);
    }
    else if(Ch->HandMagazine&&Ch->HandMagazine->IsVisible())
    {
        ExhibitParts.Add(Ch->HandMagazine);
        if(Ch->LooseUnit)ExhibitParts.Add(Ch->LooseUnit);
        for(auto& P:Ch->PalmUnits)if(P)ExhibitParts.Add(P);
    }
    for(auto& P:Field?StandFrontPieces:Ch->HeldLayers)if(P)ExhibitParts.Add(P);
    for(auto& P:Field?StandRearPieces:Ch->OtherLayers)if(P)ExhibitParts.Add(P);
    for(auto& P:Field?StandBands:Ch->CarryBands)if(P)ExhibitParts.Add(P);
    for(auto* Part:ExhibitParts)
        if(Part&&Part->IsVisible()&&!Part->GetSceneProxy()){KeepLastFrame();return;}
    if(!Body->GetSceneProxy()||(Prop&&Prop->IsVisible()&&!Prop->GetSceneProxy())){KeepLastFrame();return;}
    if(Live)for(const auto& Layer:StandLayers)
        if(Layer&&!Layer->GetSceneProxy()){KeepLastFrame();return;}
    const bool Refresh=Field&&Live!=bool(LiveSpan>0);
    if(!Live)LiveSpan=0;
    if(!FitLens)
    {
        auto* RT=Dispatch::Screen(this,Field?720:1080,Field?1000:1500,true);
        FitLens=Dispatch::Camera(Studio,RT,true);
        FitSurface=Dispatch::Composite(this,RT,Field?1.04f:2.46f);
        FitLens->LODDistanceFactor=.12f;
    }
    const auto BodyCenter=Field?Stand->GetComponentLocation()+FVector(0,0,2):Ch->FootPoint();
    const auto Z=FVector::UpVector;
    const auto Front=Field?Stand->GetForwardVector():Ch->GetActorForwardVector();
    const auto Right=Field?Stand->GetRightVector():Ch->GetActorRightVector();
    // Project on the visible skeleton after the first-person head override has been cleared.
    auto Bone=[&](const TCHAR* Name,float X,float Y,float HeightBias)
    {
        if(Field)
        {
            const auto& Ref=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
            const int Index=Ref.FindBoneIndex(Name);
            if(Index!=INDEX_NONE)
            {
                FQuat Rest=FQuat::Identity;
                for(int I=Index;I>=0;I=Ref.GetParentIndex(I))Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
                const auto Socket=Body->GetSocketTransform(Name);
                return Socket.GetLocation()+Socket.GetRotation().RotateVector(Rest.UnrotateVector(FVector(X,Y,HeightBias)));
            }
        }
        return Body->GetSocketLocation(Name)+Front*X+Right*Y+Z*HeightBias;
    };
    const float LowView=Field?FMath::SmoothStep(.12f,.96f,Ch->Pose.Prone):0.f;
    // See the tool broadside from the hand holding it. Keep the orbit
    // offset independent so dragging stays continuous and Home still works.
    const bool BladeView=Live&&PC->Page==EFogPage::Inventory&&StandKnife;
    const float Facing=BladeView?FMath::Lerp(62.f,64.f,LowView)*Ch->Pose.HandSide:
        Live?FMath::Lerp(Vital?24.f:49.f,Vital?77.f:64.f,LowView):19.f;
    const float Azimuth=FRotator::NormalizeAxis(PC->FitYaw+Facing);
    const bool Rear=FMath::Abs(Azimuth)>90;
    // Blend anchors across each profile so a close-up never jumps from chest
    // to back as the pointer passes the side of the character.
    const float Back=FMath::SmoothStep(55.f,125.f,FMath::Abs(Azimuth));
    const FVector Points[]={
        Prop&&Prop->IsVisible()?Prop->GetComponentTransform().TransformPosition(FVector(10,0,7)):Bone(TEXT("Chest"),20,-16,-20),
        FMath::Lerp(Bone(TEXT("Chest"),7,-18,13),Bone(TEXT("Pack"),-13,9,-6),
            Live?FMath::SmoothStep(20.f,80.f,FMath::Abs(Azimuth)):Back),
        Bone(TEXT("Chest"),13,10.f-21.f*Back,5),Bone(TEXT("Chest"),17,7.f-13.f*Back,-11),
        Bone(TEXT("Head"),1,4,16),Bone(TEXT("Head"),-1,Live?10.f-20.f*Back:20.f*Back-10.f,6),Bone(TEXT("Head"),12,0,-2),
        FMath::Lerp(Bone(TEXT("Pelvis"),7,-13,-5),Bone(TEXT("Pelvis"),-15,0,-8),Back)
    };
    static_assert(UE_ARRAY_COUNT(Points)==FogStore::Slots);
    const int Current=FMath::Clamp(PC->Choice,0,7);
    const bool Inspect=!PC->PersonalVitals&&PC->bInspectFit&&PC->HasFitDetail();
    const float Elevation=BladeView?FMath::Lerp(17.f,27.f,LowView):(Live?5.f:Inspect?4.5f:2.3f)+LowView*22.f;
    const auto Normal=Front.RotateAngleAxis(PC->Page==EFogPage::Depot?Facing:Azimuth,Z)*FMath::Cos(FMath::DegreesToRadians(Elevation))
        +Z*FMath::Sin(FMath::DegreesToRadians(Elevation));
    const FQuat CameraBasis=(-Normal).Rotation().Quaternion();
    float Span=Inspect?(Current>=4&&Current<7?57.f:Current==7?68.f:102.f):194.f;
    FVector Centre=Inspect?Points[Current]+Z*(Current==4?-8:Current==6?6:Current==0?0:2):BodyCenter+Z*89.f;
    if(Field&&!Inspect)
    {
        // Keep the entire outfit in frame at every inspection angle.
        FBox2D Extent(ForceInit);
        auto Include=[&](const FVector& Position,double Pad)
        {
            const auto P=CameraBasis.UnrotateVector(Position-BodyCenter);
            Extent+=FVector2D(P.Y-Pad,P.Z-Pad);
            Extent+=FVector2D(P.Y+Pad,P.Z+Pad);
        };
        for(int I=1;I<Body->GetNumBones();++I)
        {
            const FName Name=Body->GetBoneName(I);
            if(Name==TEXT("Pack")&&!(Ch->WornMask&2))continue;
            Include(Body->GetBoneLocation(Name),Name==TEXT("Head")?16.:Name==TEXT("Chest")?21.:12.);
        }
        for(int I=0;I<FogStore::Slots;++I)if(Ch->WornMask&(1<<I))Include(Points[I],10.);
        for(auto* Object:ExhibitParts)
        {
            if(!Object||!Object->IsVisible()||!Object->GetStaticMesh())continue;
            const FBox Bounds=Object->GetStaticMesh()->GetBoundingBox();
            for(int I=0;I<8;++I)Include(Object->GetComponentTransform().TransformPosition(FVector(
                I&1?Bounds.Max.X:Bounds.Min.X,I&2?Bounds.Max.Y:Bounds.Min.Y,I&4?Bounds.Max.Z:Bounds.Min.Z)),2.);
        }
        const auto Mid=Extent.GetCenter();
        // Fit the entire subject, including the boots and slung equipment, between
        // the two banks of labels. Decide layout and scale from the same bounds.
        const FVector2D Dimensions=Extent.GetSize();
        bRegionsHorizontal=Vital&&Dimensions.X>1.54*Dimensions.Y;
        const double Vertical=PC->Page==EFogPage::Inventory?D/371.:Vital?D/(bRegionsHorizontal?252.:528.):1.;
        const double Aspect=Vital&&!bRegionsHorizontal?393./D:.72;
        const float Needed=FMath::Max(Dimensions.Y*Vertical,Dimensions.X/Aspect)*(Vital?1.025:1.065);
        Centre=BodyCenter+CameraBasis.RotateVector(FVector(0,Mid.X,Mid.Y));
        Span=Needed;
        if(Live)LiveSpan=Needed;
    }
    for(int I=0;I<FogStore::Slots;++I)
    {
        const auto P=CameraBasis.UnrotateVector(Points[I]-Centre);
        Anchor[I]=FVector2D(CX+P.Y*D/Span,CY-P.Z*D/Span);
        // The forward hand is hidden by the torso in a rear view. End its dashed leader
        // at the outer contour instead of drawing it across both load-bearing layers.
    }
    if(Other)
    {
        const FVector Point=CameraBasis.UnrotateVector(Other->GetComponentTransform().TransformPosition(FVector(6,0,5))-Centre);
        OtherPin=FVector2D(CX+Point.Y*D/Span,CY-Point.Z*D/Span);
    }
    else OtherPin=Anchor[FogStore::Pack];
    SidePin=FVector2D::ZeroVector;
    if(Short&&Short->IsVisible())
    {
        const FVector LocalPoint=CameraBasis.UnrotateVector(Short->GetComponentLocation()-Centre);
        SidePin=FVector2D(CX+LocalPoint.Y*D/Span,CY-LocalPoint.Z*D/Span);
    }
    if(Live)
    {
        // Derive hit and label points from exactly the pose shown in the capture.
        // Keep the arm/elbow and knee/ankle segments for direct selection as well.
        auto Project=[&](FVector V)
        {
            const FVector Projected=CameraBasis.UnrotateVector(V-Centre);
            return FVector2D(CX+Projected.Y*D/Span,CY-Projected.Z*D/Span);
        };
        using B=FFogBodyState;
        RegionPins.SetNum(B::Count);
        RegionPins[B::Head]=Project(Bone(TEXT("Head"),3,0,7));
        RegionPins[B::Thorax]=Project(Bone(TEXT("Chest"),3,0,1));
        RegionPins[B::Abdomen]=Project(FMath::Lerp(Body->GetSocketLocation(TEXT("Pelvis")),Body->GetSocketLocation(TEXT("Chest")),.34));
        RegionJoints.Reset(12);
        for(int Side=0;Side<2;++Side)
        {
            const auto Shoulder=Body->GetSocketLocation(Side?TEXT("Arm_R"):TEXT("Arm_L"));
            const auto Elbow=Body->GetSocketLocation(Side?TEXT("Forearm_R"):TEXT("Forearm_L"));
            const auto Wrist=Body->GetSocketLocation(Side?TEXT("Hand_R"):TEXT("Hand_L"));
            const auto Hip=Body->GetSocketLocation(Side?TEXT("Thigh_R"):TEXT("Thigh_L"));
            const auto Knee=Body->GetSocketLocation(Side?TEXT("Shin_R"):TEXT("Shin_L"));
            const auto Ankle=Body->GetSocketLocation(Side?TEXT("Foot_R"):TEXT("Foot_L"));
            RegionPins[B::ArmL+Side]=Project(FMath::Lerp(Shoulder,Elbow,.62));
            RegionPins[B::ThighL+Side]=Project(FMath::Lerp(Hip,Knee,.54));
            RegionPins[B::ShinL+Side]=Project(FMath::Lerp(Knee,Ankle,.50));
            for(const auto& Joint:{Shoulder,Elbow,Wrist,Hip,Knee,Ankle})RegionJoints.Add(Project(Joint));
        }
    }
    if(Rear&&!Inspect&&!Live)
    {
        auto& Hidden=Anchor[FogStore::Primary];
        Hidden.X=FMath::Max(Hidden.X,double(CX+18.f*D/Span));
        Hidden.Y=FMath::Max(Hidden.Y,Anchor[FogStore::Pack].Y+31.);
    }
    if(!Inspect&&!Live)
    {
        // Two distinct body sockets can project to the same pixel in profile.
        // Separate only overlapping leader tips, keeping each within its garment.
        for(int Pass=0;Pass<6;++Pass)
        {
            bool Apart=true;
            for(int I=1;I<FogStore::Slots;++I)for(int J=0;J<I;++J)
            {
                const auto Diff=Anchor[I]-Anchor[J];
                const double Gap=Diff.Size();
                if(Gap>=21.)continue;
                const auto Offset=(Gap>.001?Diff/Gap:FVector2D(0,1))*((21.-Gap)*.5);
                Anchor[I]+=Offset;Anchor[J]-=Offset;Apart=false;
            }
            if(Apart)break;
        }
    }
    if(!FitSurface)return;
    const int SideMark=Ch->Pose.Pistol*2+int(Ch->bSideMag);
    if(PoseChanged||Refresh||FitShort!=SideMark||FitStamp!=Ch->LayerStamp||FitOther!=Ch->SlungModel||FitOtherLoad!=Ch->SlungLoad||FitMagazineCode!=Ch->WornMagazine||FitCode!=Ch->WornCode||FitAzimuth!=Azimuth||FitDetail!=(Inspect?Current:-1)||FitBody.Get()!=Ch->BodyAsset||
       FitOrigin!=Centre||!FMath::IsNearlyEqual(FitLens->OrthoWidth,Span*.72f))
    {
        FitLens->ClearShowOnlyComponents();
        FitLens->ShowOnlyComponent(Body);
        const auto& Clothing=Field?StandLayers:Ch->Wearables;
        if(!Field&&Ch->Pose.Pistol)
            for(auto* Part:{Ch->HipShell.Get(),Ch->HipBelt.Get()})if(Part)FitLens->ShowOnlyComponent(Part);
        FitShort=SideMark;
        for(const auto& Layer:Clothing)
        {
            if(!Layer)continue;
            if(!Layer->GetSceneProxy())return;
            FitLens->ShowOnlyComponent(Layer);
        }
        for(auto* Item:ExhibitParts)
            if(Item&&Item->IsVisible()&&(Item!=Extra||(Prop&&Prop->IsVisible())))FitLens->ShowOnlyComponent(Item);
        FitStamp=Ch->LayerStamp;
        FitOther=Ch->SlungModel;FitOtherLoad=Ch->SlungLoad;
        FitMagazineCode=Ch->WornMagazine;
        FitLens->OrthoWidth=Span*.72f;
        FitLens->SetWorldLocationAndRotation(Centre+Normal*380,CameraBasis);
        FitLens->CaptureScene();
        FitCode=Ch->WornCode;FitAzimuth=Azimuth;FitDetail=Inspect?Current:-1;FitBody=Ch->BodyAsset;
        FitOrigin=Centre;LastFitDraw=Now;
    }
    if(Live){LivePins.Reset(FogStore::Slots);LivePins.Append(Anchor,FogStore::Slots);}
    DrawFrame();
}

void ARidgeHUD::HealthModel(ARidgeCharacter* Body,float X,float Y,float H)
{
    if(!Body||!Body->GetMesh()||!Body->GetMesh()->GetSceneProxy())return;
    if(!Studio)Studio=Dispatch::Stage(GetWorld());
    if(!HealthLens)
    {
        auto* View=Dispatch::Screen(this,384,576,true);
        HealthLens=Dispatch::Camera(Studio,View,true);
        HealthSurface=Dispatch::Composite(this,View,1.18f);
    }
    if(!HealthSurface)return;
    // Use the selected live actor, including both of the dummy's status materials.
    const auto& Zones=Body->Vitals->Status.Zones;
    int Condition=0;
    for(int I=0;I<Zones.Num()&&I<7;++I)if(Zones[I]<80)Condition|=1<<I;
    if(LastSubject.Get()!=Body||LastCondition!=Condition)
    {
        HealthLens->ClearShowOnlyComponents();
        HealthLens->ShowOnlyComponent(Body->GetMesh());
        const bool Low=Body->Stance==ERidgeStance::Prone;
        const auto Centre=Body->FootPoint()+FVector(0,0,Low?28:Body->Stance==ERidgeStance::Low?68:88);
        const FVector Eye=Centre+(Low?Body->GetActorRightVector():Body->GetActorForwardVector())*352+FVector(0,0,11);
        HealthLens->OrthoWidth=Low?252.f:135.f;
        HealthLens->SetWorldLocationAndRotation(Eye,(Centre-Eye).Rotation());
        HealthLens->CaptureScene();
        LastSubject=Body;LastCondition=Condition;
    }
    DrawMaterial(HealthSurface,Left+X*Scale,Top+Y*Scale,H*Scale*(2.f/3.f),H*Scale,0,0,1,1);
}
void ARidgeHUD::StockArt(int32 Id,float X,float Y,float D){Model(Id,X,Y,D);}
void ARidgeHUD::GearArt(int32 Id,float X,float Y,float D){Model(8+Id,X,Y,D);}
void ARidgeHUD::Scenic(int32 Id,float X,float Y,float W,float H,float Bias)
{
    if(!Views.IsValidIndex(Id)||W<=0||H<=0)return;
    const float U=FMath::Min(1.f,W/H*9.f/16.f),V=FMath::Min(1.f,H/W*16.f/9.f);
    DrawTexture(Views[Id],Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,
        .5f-.5f*U,(1.f-V)*FMath::Clamp(Bias,0.f,1.f),U,V,FLinearColor::White,BLEND_Opaque);
}

// This view reads the very same skinned components that are on the ground.
// Only its framing is normalized. It neither reposes the skeleton nor creates
// a second set of inventory models.
bool ARidgeHUD::FallenSubject(AFogPoint* Point,float X,float Y,float FrameW,float FrameH,FVector2D* Pins)
{
    if(!Point)return false;
    USkinnedMeshComponent* Mesh=Point->Rest?static_cast<USkinnedMeshComponent*>(Point->Rest.Get()):Point->Falling.Get();
    if(!Mesh||!Mesh->GetSkinnedAsset())return false;
    if(!Studio)Studio=Dispatch::Stage(GetWorld());
    if(!FallenLens)
    {
        auto* RT=Dispatch::Screen(this,1359,600,true);
        FallenLens=Dispatch::Camera(Studio,RT,true);
        FallenSurface=Dispatch::Composite(this,RT,1.43f);
        FallenLens->LODDistanceFactor=.12f;
        // A separate, softer pass keeps the scene contact shadows under the
        // opaque subject and lets the surface feather into the dark panel.
        auto* Ground=Dispatch::Screen(this,906,400,true);
        GroundLens=Dispatch::Camera(Studio,Ground,true);
        GroundLens->LODDistanceFactor=.18f;
        GroundLens->bUseCustomProjectionMatrix=true;
        GroundLens->bAutoCalculateOrthoPlanes=false;
        GroundSurface=Dispatch::Composite(this,Ground,.56f);
    }
    auto Joint=[&](const TCHAR* Name){return Mesh->GetSocketLocation(Name);};
    const auto Origin=Joint(TEXT("Pelvis"));
    const auto Head=Joint(TEXT("Head"));
    const auto Heels=(Joint(TEXT("Foot_L"))+Joint(TEXT("Foot_R")))*.5;
    auto Right=(Heels-Head).GetSafeNormal2D();
    if(Right.IsNearlyZero())Right=(Origin-Head).GetSafeNormal2D();
    if(Right.IsNearlyZero())Right=FVector::RightVector;
    const FVector Normal=(FVector::UpVector+FVector::CrossProduct(FVector::UpVector,Right)*.28).GetSafeNormal();
    const auto Basis=FRotationMatrix::MakeFromXY(-Normal,Right).ToQuat();
    auto Project=[&](FVector V)
    {
        const auto Local=Basis.UnrotateVector(V-Origin);
        return FVector2D(Local.Y,-Local.Z);
    };
    FBox2D Bounds(ForceInit);
    auto Include=[&](FVector V,float Radius)
    {
        const FVector2D Pad(Radius,Radius);
        Bounds+=Project(V)-Pad;
        Bounds+=Project(V)+Pad;
    };
    Include(Origin,19);
    Include(Head,23);
    Include(Joint(TEXT("Chest")),22);
    Include(Joint(TEXT("Pack")),16);
    for(const auto* JointName:{TEXT("Arm_L"),TEXT("Arm_R"),TEXT("Forearm_L"),TEXT("Forearm_R"),
        TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Thigh_L"),TEXT("Thigh_R"),TEXT("Shin_L"),TEXT("Shin_R"),
        TEXT("Foot_L"),TEXT("Foot_R")})Include(Joint(JointName),14);
    auto* Item=Point->FallenProp.Get();
    if(Item&&Item->GetStaticMesh())
    {
        const auto Box=Item->GetStaticMesh()->GetBoundingBox();
        for(int I=0;I<8;++I)
            Include(Item->GetComponentTransform().TransformPosition(FVector(I&1?Box.Min.X:Box.Max.X,
                I&2?Box.Min.Y:Box.Max.Y,I&4?Box.Min.Z:Box.Max.Z)),3);
    }
    const auto Mid=Bounds.GetCenter();
    const auto Extent=Bounds.GetSize();
    const float Span=FMath::Max(Extent.X,Extent.Y*FrameW/FrameH);
    const FVector Center=Origin+Basis.RotateVector(FVector(0,Mid.X,-Mid.Y));
    auto Pin=[&](FVector V){return FVector2D(X+FrameW*.5,Y+FrameH*.5)+(Project(V)-Mid)*(FrameW/Span);};
    const auto& Ref=Mesh->GetSkinnedAsset()->GetRefSkeleton();
    auto Offset=[&](FName Name,FVector Local)
    {
        FQuat Rest=FQuat::Identity;
        for(int I=Ref.FindBoneIndex(Name);I>=0;I=Ref.GetParentIndex(I))Rest=Ref.GetRefBonePose()[I].GetRotation()*Rest;
        auto Socket=Mesh->GetSocketTransform(Name);
        return Socket.GetLocation()+Socket.GetRotation().RotateVector(Rest.UnrotateVector(Local));
    };
    Pins[FogStore::Helmet]=Pin(Offset(TEXT("Head"),{0,0,16}));
    Pins[FogStore::Headset]=Pin(Offset(TEXT("Head"),{-2,10,6}));
    Pins[FogStore::Mask]=Pin(Offset(TEXT("Head"),{11,-2,-2}));
    Pins[FogStore::Vest]=Pin(Offset(TEXT("Chest"),{10,-9,6}));
    Pins[FogStore::Rig]=Pin(Offset(TEXT("Chest"),{13,8,-12}));
    Pins[FogStore::Pack]=Pin(Offset(TEXT("Pack"),{-10,0,-7}));
    Pins[FogStore::Primary]=Pin(Item?Item->Bounds.Origin:Joint(TEXT("Hand_R")));
    // Chips, stains and scuffs live on the run, outside the static level
    // actor list. Only show the surface layer belonging to this match.
    const auto* PC=Cast<ARidgeController>(PlayerOwner);
    auto* Run=PC?PC->Fog():nullptr;
    auto* Wear=Run?Run->Weathering.Get():nullptr;
    if(Wear&&(!Wear->IsVisible()||!Wear->GetStaticMesh()))Wear=nullptr;
    uint32 Outfit=PointerHash(Item?Item->GetStaticMesh():nullptr);
    Outfit=HashCombine(Outfit,PointerHash(Wear));
    Outfit=HashCombine(Outfit,GetTypeHash(Span));
    for(auto& Layer:Point->WornLayers)Outfit=HashCombine(Outfit,PointerHash(Layer?Layer->GetSkeletalMeshAsset():nullptr));
    Outfit=HashCombine(Outfit,GetTypeHash(Center));
    Outfit=HashCombine(Outfit,GetTypeHash(Right));
    if(!CapturedBody.IsValid()||CapturedBody.Get()!=Mesh||CapturedOutfit!=Outfit||Point->Falling)
    {
        FallenLens->ClearShowOnlyComponents();
        FallenLens->ShowOnlyComponent(Mesh);
        for(auto& Layer:Point->WornLayers)if(Layer)FallenLens->ShowOnlyComponent(Layer);
        if(Item)FallenLens->ShowOnlyComponent(Item);
        FallenLens->OrthoWidth=Span;
        FallenLens->SetWorldLocationAndRotation(Center+Normal*380,Basis);
        FallenLens->CaptureScene();

        // Art meshes contain roofs as well as floors. Only project the slab at
        // the landing height. Explicitly include the victim for its shadows,
        // never any live pawn, object marker or neighbouring unopened case.
        GroundLens->ClearShowOnlyComponents();
        GroundLens->ShowOnlyComponent(Mesh);
        for(auto& Layer:Point->WornLayers)if(Layer)GroundLens->ShowOnlyComponent(Layer);
        if(Item)GroundLens->ShowOnlyComponent(Item);
        const FBox Area=FBox::BuildAABB(Center,FVector(Span*.61,Span*.61,105.));
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
        {
            auto* Component=It->GetStaticMeshComponent();
            if(!Component||!Component->GetStaticMesh()||!Component->IsVisible()||
                !Component->Bounds.GetBox().Intersect(Area))continue;
            const auto& Name=Component->GetStaticMesh()->GetName();
            if(Name.StartsWith(TEXT("SM_"))&&Name!=TEXT("SM_AlpineSky")&&Name!=TEXT("SM_Forest")&&Name!=TEXT("SM_EastForest"))
                GroundLens->ShowOnlyComponent(Component);
        }
        if(Wear&&Wear->Bounds.GetBox().Intersect(Area))GroundLens->ShowOnlyComponent(Wear);
        // Match the fall solver's object query. A passing pawn or the live
        // player's capsule must not replace the support under the pelvis.
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FallenFloor),false,Point);
        if(GetWorld()->LineTraceSingleByObjectType(Hit,Origin+FVector(0,0,7),Origin-FVector(0,0,253),
            FCollisionObjectQueryParams(ECC_WorldStatic),Query))
            if(auto* Surface=Cast<UStaticMeshComponent>(Hit.GetComponent()))
                GroundLens->ShowOnlyComponent(Surface);
        constexpr double Distance=380.,Front=78.,Back=120.;
        GroundLens->OrthoWidth=Span;
        GroundLens->CustomProjectionMatrix=FReversedZOrthoMatrix(Span*.5,Span*.5*FrameH/FrameW,
            1./(Front+Back),Front-Distance);
        GroundLens->SetWorldLocationAndRotation(Center+Normal*Distance,Basis);
        GroundLens->CaptureScene();
        CapturedBody=Mesh;
        CapturedOutfit=Outfit;
    }
    if(!FallenSurface||!GroundSurface)return false;
    using namespace FogStyle;
    DrawMaterial(GroundSurface,Left+X*Scale,Top+Y*Scale,FrameW*Scale,FrameH*Scale,0,0,1,1);
    Panel(X,Y,FrameW,FrameH,Opacity(Carbon,.31f));
    const auto Edge=Opacity(Shade,.98f),None=Opacity(Shade,0);
    const float Border=FrameW*.21f,Fade=FrameH*.22f;
    Wash(X,Y,Border,FrameH,Edge,None);
    Wash(X+FrameW-Border,Y,Border,FrameH,None,Edge);
    Wash(X,Y,FrameW,Fade,Edge,None,true);
    Wash(X,Y+FrameH-Fade,FrameW,Fade,None,Edge,true);
    DrawMaterial(FallenSurface,Left+X*Scale,Top+Y*Scale,FrameW*Scale,FrameH*Scale,0,0,1,1);
    return true;
}
