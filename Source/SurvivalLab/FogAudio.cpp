#include "FogRun.h"
#include "FogCabin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    USoundWave* Sample(const TCHAR* Name)
    {
        auto* Sound=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Line/S_%s.S_%s"),Name,Name));
        ensureMsgf(Sound,TEXT("Missing route sound %s"),Name);
        return Sound;
    }
}

void AFogRun::LoadFieldSounds()
{
    for(auto* Key:{TEXT("accept"),TEXT("award"),TEXT("return"),TEXT("loss"),TEXT("rail"),TEXT("lift"),TEXT("ridgewind"),TEXT("ping"),
        TEXT("send"),TEXT("block"),TEXT("guard"),TEXT("door"),TEXT("impact"),
        TEXT("reporta1"),TEXT("reporta2"),TEXT("reporta3"),TEXT("reportb1"),TEXT("reportb2"),TEXT("reportb3"),
        TEXT("reportc1"),TEXT("reportc2"),TEXT("reportc3"),TEXT("apron"),TEXT("tidewall"),TEXT("canopy"),
        TEXT("haulclip"),TEXT("haulcloth"),TEXT("haulscrape"),TEXT("loader"),TEXT("steelplate"),
        TEXT("wakecast"),TEXT("flashcast"),TEXT("searing"),TEXT("casthit")})
    {
        if(auto* Wave=Sample(Key))FieldSounds.Add(FName(Key),Wave);
    }
    // The other player's report is a mono source in world space. The
    // engine filters its upper band with distance and direct occlusion.
    ReportFalloff=NewObject<USoundAttenuation>(this);
    auto& A=ReportFalloff->Attenuation;
    A.bSpatialize=true;
    A.bAttenuate=true;
    A.AttenuationShape=EAttenuationShape::Sphere;
    A.AttenuationShapeExtents=FVector(235,0,0);
    A.FalloffDistance=9100.f;
    A.bAttenuateWithLPF=true;
    A.LPFRadiusMin=500.f;
    A.LPFRadiusMax=5700.f;
    A.LPFFrequencyAtMin=16400.f;
    A.LPFFrequencyAtMax=1920.f;
    A.bEnableOcclusion=true;
    A.OcclusionTraceChannel=ECC_Visibility;
    A.OcclusionLowPassFilterFrequency=1250.f;
    A.OcclusionVolumeAttenuation=.46f;
    if(auto* Bed=FieldSounds.FindRef(TEXT("ridgewind")).Get())
        AirSound=UGameplayStatics::SpawnSound2D(this,Bed,.036f,1.f,0.f,nullptr,false,true);
}

void AFogRun::FireSound(FFogRunner& Source,FVector From)
{
    // Sound never reads or advances the random stream for the raid, hits or AI.
    const int Family=FMath::Clamp(int(Source.Worn.Rank[FogStore::Primary])-1,0,2);
    const int Device=Source.Worn.Details[FogStore::Primary].Mod;
    static constexpr int Takes[]={0,1,2,0,2,1,0,2,1,2,0,1};
    static constexpr float Variation[]={.99f,1.017f,1.002f,.982f,1.01f,1.f,1.026f};
    const uint32 N=Source.AudioIndex++ + uint32(Source.Id*13+Family*5);
    const int Take=Takes[N%UE_ARRAY_COUNT(Takes)];
    const FName Dry(*FString::Printf(TEXT("report%c%d"),'a'+Family,Take+1));
    const float Speed=Variation[N%UE_ARRAY_COUNT(Variation)]*(Device==1?.972f:Device==2?1.029f:1.f);
    const auto* Ch=Source.Body.Get();
    if(!Ch||!Player().Body.IsValid())return;
    const float Dist=FVector::Distance(From,Player().Body->FieldEye());
    if(Source.Id&&Dist>9400.f)return;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FogReflections),false,Ch);
    const bool Roof=GetWorld()->LineTraceTestByChannel(From,From+FVector(0,0,835),ECC_Visibility,Query);
    const FName Tail=Roof?TEXT("canopy"):R().MapId?TEXT("tidewall"):TEXT("apron");
    const float Gain=Device==1?.54f:Device==2?.63f:.59f;
    const float Air=Roof?.265f:.209f;
    if(!Source.Id)
    {
        FieldCue(Dry,Gain,Speed);
        FieldCue(Tail,Air,Speed*.975f);
    }
    else
    {
        // Apply only a gentle reduction here. The directional mixer has
        // already removed top end and halved a report across the courtyard.
        const float Near=.49f+.30f/(1.f+Dist/1950.f);
        auto Place=[&](FName Key,float Level)
        {
            if(auto* Sound=FieldSounds.FindRef(Key).Get())
                UGameplayStatics::PlaySoundAtLocation(this,Sound,From,FRotator::ZeroRotator,
                    Level*Near,Speed,0.f,ReportFalloff.Get(),nullptr,Source.Body.Get());
        };
        // Far away the sharp report thins out first and the returning
        // echo carries. Both still share one emitter and one falloff.
        const float Far=FMath::Clamp((Dist-900.f)/5600.f,0.f,1.f);
        Place(Dry,Gain*(1.f-.15f*Far));
        Place(Tail,Air*1.14f*(1.f+Far));
    }
}

void AFogCabin::PlayFitting(FName Key,float Gain,float Rate)
{
    if(!bAboard)return;
    if(auto* Wave=CabinSounds.FindRef(Key).Get())UGameplayStatics::PlaySound2D(this,Wave,Gain,Rate);
}

void AFogCabin::BoardSound(bool On)
{
    for(auto* Track:{EngineBed.Get(),SeaBed.Get(),WheelSound.Get()})if(IsValid(Track))Track->Stop();
    WheelSound=nullptr;EngineBed=nullptr;SeaBed=nullptr;
    if(!On)return;
    if(CabinSounds.IsEmpty())
    {
        for(auto* Key:{TEXT("shiproom"),TEXT("baywash"),TEXT("wheel"),TEXT("wheelstop"),TEXT("hatch")})
            if(auto* Wave=Sample(Key))CabinSounds.Add(Key,Wave);
    }
    auto Start=[&](FName Key,float Gain)
    {
        auto* Wave=CabinSounds.FindRef(Key).Get();
        return Wave?UGameplayStatics::SpawnSound2D(this,Wave,Gain,1.f,0.f,nullptr,false,true):nullptr;
    };
    InsideGain=.041f;WaterGain=.009f;
    EngineBed=Start(TEXT("shiproom"),InsideGain);
    SeaBed=Start(TEXT("baywash"),WaterGain);
}

void AFogCabin::SoundStep(float Dt)
{
    const float Open=DeckShift>=0?1.f:FMath::Max(.26f*Aperture,.77f*CloseLook);
    auto Move=[Dt](UAudioComponent* Bed,float& Gain,float Want)
    {
        if(!IsValid(Bed)||FMath::Abs(Gain-Want)<.00008f)return;
        Gain=FMath::FInterpTo(Gain,Want,Dt,4.6f);
        Bed->SetVolumeMultiplier(Gain);
    };
    Move(EngineBed,InsideGain,FMath::Lerp(.041f,.009f,Open));
    Move(SeaBed,WaterGain,.009f+Open*(.057f+.014f*Swell));
}

void AFogCabin::WheelAudio(bool On)
{
    if(IsValid(WheelSound))WheelSound->Stop();
    WheelSound=nullptr;
    if(On)if(auto* Wave=CabinSounds.FindRef(TEXT("wheel")).Get())
        WheelSound=UGameplayStatics::SpawnSound2D(this,Wave,.32f,1.f,0.f,nullptr,false,true);
}

void AFogCabin::EndPlay(const EEndPlayReason::Type Reason)
{
    BoardSound(false);
    Super::EndPlay(Reason);
}
