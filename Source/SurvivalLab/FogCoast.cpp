#include "FogCabin.h"
#include "FogSun.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

bool AFogCabin::OpenCoast(UStaticMeshComponent* Sea,TFunctionRef<UStaticMeshComponent*(const TCHAR*)> Mesh)
{
    auto* Beach=Mesh(TEXT("SM_CabinCoast06"));
    auto* Flame=Mesh(TEXT("SM_CabinFire06"));
    auto* Smoke=Mesh(TEXT("SM_CabinSmoke06"));
    auto* West=Mesh(TEXT("SM_CabinTank06"));
    auto* East=Mesh(TEXT("SM_CabinTank06"));
    Escort=Mesh(TEXT("SM_CabinEscort06"));
    if(!Beach||!Flame||!Smoke||!West||!East||!Escort)return false;
    for(auto* Part:{Sea,Beach,Flame,Smoke,West,East,Escort.Get()})Part->SetCastShadow(false);
    // Heights match the two plinths in Tools/Cabin/coast.py. The split tank
    // between them belongs to the wreckage and carries the largest fire.
    West->SetRelativeLocationAndRotation({-4300,-28396.91,-871.38},FRotator(0,180,0));
    East->SetRelativeLocationAndRotation({-1950,-28522.41,-1100},FRotator(0,153,0));
    East->SetRelativeScale3D(FVector(400./520.));
    Escort->SetRelativeLocationAndRotation({8500,-28900,-1150},FRotator(0,-12,0));
    const int32 BridgeSlot=Escort->GetMaterialIndex(TEXT("CoastBridge"));
    const int32 LampSlot=Escort->GetMaterialIndex(TEXT("CoastLens"));
    if(BridgeSlot==INDEX_NONE||LampSlot==INDEX_NONE)return false;
    BridgeGlass=Escort->CreateDynamicMaterialInstance(BridgeSlot);
    MastLamps=Escort->CreateDynamicMaterialInstance(LampSlot);
    if(!BridgeGlass||!MastLamps)return false;
    CoastFire=Flame->CreateDynamicMaterialInstance(0);
    CoastSmoke=Smoke->CreateDynamicMaterialInstance(0);
    Flame->SetTranslucentSortPriority(1); // flame is in front of its smoke
    auto Light=[this](const TCHAR* Key)->UMaterialInstanceDynamic*
    {
        const FString Path=FString::Printf(TEXT("/Game/Ridge/Materials/M_Coast%s.M_Coast%s"),Key,Key);
        auto* Asset=LoadObject<UMaterialInterface>(nullptr,*Path);
        return Asset?UMaterialInstanceDynamic::Create(Asset,this):nullptr;
    };
    CoastSky=Light(TEXT("Sky"));
    SeaSurface=Light(TEXT("Water"));
    CoastLand=Light(TEXT("Peak"));
    if(!CoastSky||!SeaSurface||!CoastLand||!CoastFire||!CoastSmoke)return false;
    if(Sea->GetMaterialIndex(TEXT("Water"))==INDEX_NONE||Sea->GetMaterialIndex(TEXT("Peak"))==INDEX_NONE)return false;
    const auto Origin=GetActorLocation();
    const FLinearColor Port(float(Origin.X),float(Origin.Y),float(Origin.Z));
    for(auto* Layer:{SeaSurface.Get(),CoastLand.Get()})
        Layer->SetVectorParameterValue(TEXT("HarbourOrigin"),Port);
    Sea->SetMaterialByName(TEXT("Water"),SeaSurface);
    Sea->SetMaterialByName(TEXT("Peak"),CoastLand);
    Beach->SetMaterialByName(TEXT("Peak"),CoastLand);
    return true;
}

void AFogCabin::BoardCoast(bool On)
{
    // The solo range shares this world. Restore its original lighting and
    // the exact material instance on F6, on entering practice or on teardown.
    if(!On)
    {
        if(auto* PanelMesh=SkyPanel.Get();PanelMesh&&PanelMesh->GetMaterial(0)==CoastSky)
            PanelMesh->SetMaterial(0,OriginalSky);
        for(const auto& Entry:SeaLights)
            if(auto* Sun=Entry.Light.Get())
            {
                Sun->SetIntensity(Entry.Intensity);
                Sun->SetWorldRotation(Entry.Rotation);
                Sun->SetLightColor(FLinearColor::FromSRGBColor(Entry.Color));
            }
        if(auto* Light=SkyFill.Get())Light->SetIntensity(SavedFill);
        if(auto* Air=SeaMist.Get())Air->SetFogInscatteringColor(SavedAir);
        SeaLights.Reset();
        SeaMist.Reset();
        SkyFill.Reset();
        SkyPanel.Reset();
        OriginalSky=nullptr;
        SolarHour=Daylight=LastShelter=-1.f;
        return;
    }
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* Component=It->GetStaticMeshComponent();
        if(Component&&Component->GetStaticMesh()&&Component->GetStaticMesh()->GetFName()==TEXT("SM_AlpineSky"))
        {
            SkyPanel=Component;
            OriginalSky=Component->GetMaterial(0);
            Component->SetMaterial(0,CoastSky);
            break;
        }
    }
    for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It)
        if(auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
            SeaLights.Add(FPortLamp{Sun,Sun->Intensity,Sun->GetComponentRotation(),Sun->LightColor});
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)
        if(auto* Light=It->FindComponentByClass<USkyLightComponent>())
        {
            SkyFill=Light;
            SavedFill=Light->Intensity;
            break;
        }
    for(TActorIterator<AExponentialHeightFog> It(GetWorld());It;++It)
        if(auto* Air=It->FindComponentByClass<UExponentialHeightFogComponent>())
        {
            SeaMist=Air;
            SavedAir=Air->FogInscatteringLuminance;
            break;
        }
    UpdateCoast();
}

void AFogCabin::UpdateCoast()
{
    const auto* Voyage=PC?PC->Voyage():nullptr;
    float Hour=Voyage?Voyage->CoastHour():FFogSun::Now();
#if !UE_BUILD_SHIPPING
    if(PreviewHour>=0)Hour=PreviewHour;
#endif
    const float Enclosed=Shelter();
    if(Hour!=SolarHour||Enclosed!=LastShelter)
    {
        SolarHour=Hour;LastShelter=Enclosed;
        const FFogSun Tide(Hour);
        Daylight=Tide.Day;
        CoastSky->SetVectorParameterValue(TEXT("SolarVector"),Tide.Direction());
        CoastSky->SetVectorParameterValue(TEXT("CoastalLight"),Tide.SkyColor());
        CoastLand->SetVectorParameterValue(TEXT("CoastalLight"),Tide.LandColor());
        SeaSurface->SetVectorParameterValue(TEXT("CoastalLight"),Tide.Lit({.34f,.57f,.88f}));
        const float Dusk=1.f-FMath::SmoothStep(.04f,.56f,Daylight);
        BridgeGlass->SetVectorParameterValue(TEXT("WindowLight"),FLinearColor(.68f,.33f,.099f)*Dusk);
        MastLamps->SetVectorParameterValue(TEXT("WindowLight"),FLinearColor(2.85f,1.93f,1.4f)*Dusk);
        for(const auto& Entry:SeaLights)
            if(auto* Sun=Entry.Light.Get())
            {
                if(Sun->CastShadows)
                {
                    Sun->SetWorldRotation(Tide.LightRotation());
                    Sun->SetLightColor(Tide.KeyColor(FLinearColor::FromSRGBColor(Entry.Color)));
                }
                // The unshadowed horizon fill used over the sea must not shine
                // through the steel roof and erase the pools under each lamp.
                const float Outside=Sun->CastShadows?Tide.Direct:FMath::Lerp(.079f,1.f,Daylight);
                const float Through=Sun->CastShadows?.48f:.11f;
                Sun->SetIntensity(Entry.Intensity*Outside*FMath::Lerp(1.f,Through,Enclosed));
            }
        if(auto* Light=SkyFill.Get())Light->SetIntensity(SavedFill*FMath::Lerp(.175f,1.f,Daylight)*FMath::Lerp(1.f,.30f,Enclosed));
        if(auto* Air=SeaMist.Get())Air->SetFogInscatteringColor(SavedAir*Tide.MistColor());
    }
    // Keep the waterline immersed even at full travel. Do not move the shore,
    // tanks, cabin, collision volumes or the player's camera with the escort.
    Escort->SetRelativeLocationAndRotation({8500,-28900,-1150.+(7.+4.*Swell)*FMath::Sin(SeaTime*.74f)},
        FRotator(.14*FMath::Sin(SeaTime*.69),-12.,(.45+.45*Swell)*FMath::Cos(SeaTime*.92)));
    const FLinearColor State(SeaTime,Daylight,Swell);
    for(auto* Layer:{CoastSmoke.Get(),CoastFire.Get(),CoastLand.Get(),SeaSurface.Get()})
        Layer->SetVectorParameterValue(TEXT("CoastState"),State);
    if(PortLight)PortLight->SetIntensity((.035f+.965f*Daylight)*(13.f-4.6f*Swell)*(1.f+.045f*FMath::Sin(SeaTime*.7f)));
}
