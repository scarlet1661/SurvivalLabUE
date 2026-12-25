#include "FogRun.h"
#include "FogDoorway.h"
#include "Engine/World.h"
#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "FogBasin.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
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

namespace FogDoorway
{
    FPath Listen(const ARidgeCharacter& Source,const ARidgeCharacter& Listener)
    {
        const FVector From=Source.FootPoint()+FVector(0,0,24);
        const FVector Ear=Listener.FieldEye();
        const FVector Mid=(Ear+From)*.5;
        const FVector Side=(Ear-From).GetSafeNormal2D().RotateAngleAxis(90,FVector::UpVector);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FootAcoustic),false,&Source);
        Query.AddIgnoredActor(&Listener);
        const UWorld* World=Source.GetWorld();
        auto Clear=[&](FVector A,FVector B){return !World->LineTraceTestByChannel(A,B,ECC_Visibility,Query);};
        // Sample the direct path and short paths around it. A narrow gap
        // transmits some of the high end, unlike a solid steel leaf.
        const double Width=FMath::Clamp(FVector::Dist2D(Ear,From)*.22,8.,65.);
        const bool Direct=Clear(From,Ear);
        int Weight=Direct?4:0;
        FVector Portal=FVector::ZeroVector;
        int Open=0;
        for(const FVector& Offset:{Side*Width,-Side*Width,FVector(0,0,58),FVector(0,0,-52)})
        {
            const FVector Bend=Mid+Offset;
            if(Clear(From,Bend)&&Clear(Bend,Ear)){++Open;Portal+=Bend;}
        }
        Weight+=Open;
        const float Exposure=Weight*.125f;
        FVector Origin=From;
        if(!Direct&&Open)
        {
            // Bend toward the audible gap without moving the source closer.
            Origin=Ear+(Portal/Open-Ear).GetSafeNormal()*FVector::Dist(Ear,From);
        }
        return {Origin,.19f+.81f*Exposure,820.f+17580.f*Exposure*Exposure};
    }
}

void AFogRun::RemoteCue(const ARidgeCharacter& Source,const ARidgeCharacter& Listener,USoundWave* Wave,float Gain,float Rate)const
{
    if(!FootFalloff)return;
    const auto MixPath=FogDoorway::Listen(Source,Listener);
    if(auto* Sound=UGameplayStatics::SpawnSoundAtLocation(this,Wave,MixPath.Origin,FRotator::ZeroRotator,
        Gain*MixPath.Gain,Rate,0.f,FootFalloff.Get()))
    {
        Sound->SetLowPassFilterEnabled(true);
        Sound->SetLowPassFilterFrequency(MixPath.Cutoff);
    }
}

void AFogRun::LoadFieldSounds()
{
    for(auto* Key:{TEXT("accept"),TEXT("award"),TEXT("return"),TEXT("loss"),TEXT("rail"),TEXT("lift"),TEXT("ridgewind"),TEXT("ping"),
        TEXT("send"),TEXT("block"),TEXT("guard"),TEXT("door"),TEXT("impact"),
        TEXT("reporta1"),TEXT("reporta2"),TEXT("reporta3"),TEXT("reportb1"),TEXT("reportb2"),TEXT("reportb3"),
        TEXT("reportc1"),TEXT("reportc2"),TEXT("reportc3"),TEXT("apron"),TEXT("tidewall"),TEXT("canopy"),
        TEXT("haulclip"),TEXT("haulcloth"),TEXT("haulscrape"),TEXT("loader"),TEXT("steelplate"),
        TEXT("rackpull0"),TEXT("rackpull1"),TEXT("rackhome0"),TEXT("rackhome1"),
        TEXT("casedrop0"),TEXT("casedrop1"),TEXT("casedrop2"),TEXT("casedrop3"),TEXT("casedrop4"),TEXT("casedrop5"),
        TEXT("wakecast"),TEXT("flashcast"),TEXT("searing"),TEXT("casthit")})
    {
        if(auto* Wave=Sample(Key))FieldSounds.Add(FName(Key),Wave);
    }
    // The other player's report is a mono source in world space. The
    // engine filters its upper band with distance and direct occlusion.
    FootFalloff=NewObject<USoundAttenuation>(this);
    FootFalloff->Attenuation.bSpatialize=true;
    FootFalloff->Attenuation.bAttenuate=false; // Cue already applies its on-foot distance law.
    FootFalloff->Attenuation.bEnableOcclusion=false; // The portal samples account for this once.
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

bool AFogRun::CaseSound(const FHitResult& Hit,float Speed,uint32 Take)const
{
    if(!bReady||Speed<=60.f||R().Runners.IsEmpty()||!Player().Body.IsValid())return false;
    const FVector Point=Hit.ImpactPoint;
    const float Distance=FVector::Dist(Point,Player().Body->FieldEye());
    if(Distance>=1450.f||Cast<APawn>(Hit.GetActor()))return false;
    float SurfaceZ=0;
    if(WaterCover(Point,SurfaceZ))return false;
    float Surface=1.f;
    if(auto* Part=Cast<UStaticMeshComponent>(Hit.GetComponent()))
    {
        UStaticMesh* Shape=Part->GetStaticMesh();
        if(Shape)
        {
            const auto& Slots=Shape->GetStaticMaterials();
            int Index=Slots.Num()==1?0:INDEX_NONE;
            if(Hit.FaceIndex>=0&&Slots.Num()>1)
            {
                int Section=INDEX_NONE;
                Part->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex,Section);
                const auto* Data=Shape->GetRenderData();
                if(Data&&Data->LODResources.IsValidIndex(0)&&Data->LODResources[0].Sections.IsValidIndex(Section))
                    Index=Data->LODResources[0].Sections[Section].MaterialIndex;
            }
            const FName Slot=Slots.IsValidIndex(Index)?Slots[Index].MaterialSlotName:NAME_None;
            if(Slot==TEXT("Water")||Slot==TEXT("Dirt")||Slot==TEXT("Leaf")||Slot==TEXT("Rush")||Slot==TEXT("Needles"))return false;
            if(Slot==TEXT("Rubber")||Slot==TEXT("Wood"))Surface=.33f;
        }
    }
    static const FName Samples[]={TEXT("casedrop0"),TEXT("casedrop1"),TEXT("casedrop2"),
        TEXT("casedrop3"),TEXT("casedrop4"),TEXT("casedrop5")};
    auto* Sound=FieldSounds.FindRef(Samples[Take%UE_ARRAY_COUNT(Samples)]).Get();
    if(!Sound)return false;
    const float Near=1.f-FMath::SmoothStep(210.f,1450.f,Distance);
    const float Gain=.325f*Near*Surface*FMath::Min(1.f,Speed/540.f);
    const float Rate=.97f+.06f*((Take*17u)%43u)/42.f;
    // The emitter stays at the contact, including after the actor moves on.
    UGameplayStatics::PlaySoundAtLocation(this,Sound,Point,FRotator::ZeroRotator,Gain,Rate,0.f,ReportFalloff.Get());
    return true;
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
    if(!IsValid(EngineBed)&&!IsValid(SeaBed))return;
    float Open=1.f;
    if(DeckShift<0)
    {
        // The glass passes some wash before the player leans up to it.
        // Keep the machinery dominant in the room, regardless of look direction.
        const FVector Feet=PC->Runner()->FootPoint()-GetActorLocation();
        const float Range=float(FVector::Dist2D(Feet,Cabin06::Inspect[0].At));
        const float ByGlass=1.f-FMath::SmoothStep(100.f,245.f,Range);
        Open=FMath::Max3(.26f*Aperture,.26f*ByGlass,.77f*CloseLook);
    }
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
    BoardCoast(false);
    BoardSound(false);
    Super::EndPlay(Reason);
}
