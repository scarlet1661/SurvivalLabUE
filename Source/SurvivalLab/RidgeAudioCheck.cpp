#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogStorage.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "AudioDevice.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
// The non-realtime mixer only sees this game's submix. No microphone, OS capture or driver volume.
void ARidgeController::AudioBench()
{
    if(!GetWorld())return;
    FAudioDeviceHandle Device=GetWorld()->GetAudioDevice();
    if(!Device||!Device->IsNonRealtime())
    {
        Require(false,TEXT("a deterministic, non-realtime mixer is required"));EndBench();return;
    }
    auto Begin=[&](){Device->StartRecording(nullptr,3.f);};
    auto Read=[&](const TCHAR* Label)
    {
        float Channels=0,Hz=0;
        const auto& Samples=Device->StopRecording(nullptr,Channels,Hz);
        float Peak=0;double Energy=0;
        for(float S:Samples){Peak=FMath::Max(Peak,FMath::Abs(S));Energy+=S*S;}
        const double Rms=FMath::Sqrt(Energy/FMath::Max(1,Samples.Num()));
        UE_LOG(LogTemp,Display,TEXT("RIDGE_AUDIO %s %d samples ch %.0f Hz %.0f rms %.7f peak %.6f"),Label,Samples.Num(),Channels,Hz,Rms,Peak);
        Require(Channels>=1&&Hz>=22050&&Samples.Num()>Hz*Channels*.28&&FMath::IsFinite(Rms)&&Peak<.99f,TEXT("mixer returns finite, unclipped PCM"));
        return Rms;
    };
    constexpr int Kinds[]={0,7,FogStore::Patch,3,FogStore::Water,FogStore::Mag,1,FogStore::Box,4};
    switch(Stage)
    {
    case 0:
        if(Elapsed>1.25f){Begin();Advance();}
        break;
    case 1:
        if(Elapsed>1.4f)
        {
            const double Rms=Read(TEXT("ambience"));
            Require(Rms>.000015&&Rms<.09,TEXT("audible quiet environmental bed"));
            MaxZ=Rms;Begin();Inject(EKeys::W,true);Advance();
        }break;
    case 2:
        if(Elapsed>1.45f)
        {
            Inject(EKeys::W,false);const double Rms=Read(TEXT("footsteps"));
            Require(Rms>MaxZ*1.13&&Rms<.24,TEXT("motion lifts the mix above ambience"));
            Hotkey(EKeys::Escape);for(int I=0;I<11;++I)Hotkey(EKeys::Down);
            Advance();
        }break;
    case 3:
        if(Elapsed>.5f){Begin();Runner()->Cue(TEXT("snap"),.24f);Advance();}break;
    case 4:
        if(Elapsed>.77f)
        {
            Require(Read(TEXT("menu mute"))<.00001&&Volume==0,TEXT("zero on slider silences both effects and looping ambience"));
            for(int I=0;I<10;++I)Hotkey(EKeys::Up);
            Hotkey(EKeys::Escape);Advance();
        }break;
    case 5:
        if(Elapsed>.4f){Begin();Hotkey(EKeys::Tab);Advance();}break;
    case 6:
        if(Elapsed>.68f){Hotkey(EKeys::Tab);Advance();}break;
    case 7:
        if(Elapsed>.8f)
        {
            Require(Read(TEXT("zipper"))>MaxZ,TEXT("pack sound recovers on unmute"));
            Advance();
        }break;
    case 8:
        if(Elapsed>.44f)
        {
            bool AllClips=true;
            for(int32 I=0;I<4;++I)
                AllClips&=Runner()->Sounds.Contains(FName(*FString::Printf(TEXT("wade%d"),I)));
            Require(AllClips,TEXT("all four basin water contacts are attached"));
            Begin();
            Runner()->WadeDrag=.44f;
            Require(Runner()->StepSound(FVector(-1210,689,0),1)==TEXT("gravel1")&&
                Runner()->StepSound(FVector::ZeroVector,3)==TEXT("sole3"),TEXT("apron scree and hard lane are distinct"));
            Runner()->Footfall(false,Runner()->FootPoint());
            Advance();
        }break;
    case 9:
        if(Elapsed>.48f)
        {
            Runner()->WadeDrag=0;
            const double Rms=Read(TEXT("wet boot"));
            Require(Rms>MaxZ*1.1&&Rms<.24,TEXT("wet contact rises above ambient without overload"));
            Runner()->Dress(0,true);
            TSet<FName> Unique;
            bool Resident=true;
            for(int I=0;I<FogStore::Kinds;++I)
            {
                const auto Key=FogStore::HandlingSound(I);
                const auto* Clip=Runner()->Sounds.FindRef(Key).Get();
                Resident&=Clip&&!Clip->IsLooping()&&Clip->GetDuration()>.1f&&Clip->GetDuration()<.5f;
                Unique.Add(Key);
            }
            TSet<FName> Samples;
            for(int I:Kinds)Samples.Add(FogStore::HandlingSound(I));
            Require(Resident&&Unique.Num()==UE_ARRAY_COUNT(Kinds)&&Samples.Num()==Unique.Num(),
                TEXT("every physical kind maps to one of nine distinct non-looping materials"));
            Subtest=0;UGameplayStatics::SetGamePaused(this,true);Advance();
        }break;
    case 10:
        if(Elapsed>.5f)
        {
            Begin();Runner()->ItemCue(Kinds[Subtest],true);Advance();
        }break;
    case 11:
        if(Elapsed>.55f)
        {
            const auto Key=FogStore::HandlingSound(Kinds[Subtest]);
            const double Rms=Read(*Key.ToString());
            Require(Rms>.0008&&Rms<.11,TEXT("item audible while paused"));
            if(++Subtest==UE_ARRAY_COUNT(Kinds)){UGameplayStatics::SetGamePaused(this,false);EndBench();}
            else Advance(10);
        }break;
    }
}
#endif
