#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogCabin.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Sound/SoundWave.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
// Capture only the game's non-realtime mixer. There is no device or OS loopback.
namespace
{
    struct FMixWindow
    {
        double L=0,R=0,Seconds=0;
        float Peak=0;
        double Rms()const{return FMath::Sqrt((L*L+R*R)*.5);}
        bool Collect(FAudioDevice* Device,const TCHAR* Label,bool Output=false,double StepBed=0.)
        {
            float Channels=0,Rate=0;
            const auto& Buffer=Device->StopRecording(nullptr,Channels,Rate);
            if(Channels!=2||Rate<32000||Buffer.Num()<.35f*Channels*Rate||Buffer.Num()%2)return false;
            for(int I=0;I<Buffer.Num();I+=2)
            {
                const float Left=Buffer[I],Right=Buffer[I+1];
                if(!FMath::IsFinite(Left)||!FMath::IsFinite(Right))return false;
                L+=double(Left)*Left;R+=double(Right)*Right;
                Peak=FMath::Max(Peak,FMath::Max(FMath::Abs(Left),FMath::Abs(Right)));
            }
            Seconds=Buffer.Num()/(double(Channels)*Rate);
            if(StepBed>0.)
            {
                // Long gaps between the pairs are deliberately quiet. Measure
                // every strike against both the field bed and its own lead-in.
                auto Window=[&](double A,double B)
                {
                    const int First=2*FMath::RoundToInt(A*Rate),Last=2*FMath::RoundToInt(B*Rate);
                    if(First<0||Last>Buffer.Num()||Last<=First)return -1.;
                    double Energy=0.;
                    for(int I=First;I<Last;++I)Energy+=double(Buffer[I])*Buffer[I];
                    return FMath::Sqrt(Energy/(Last-First));
                };
                for(int I=0;I<8;++I)
                {
                    const double At=.13+1.31*(I/2)+.49*(I%2);
                    const double Before=Window(At-.12,At),Strike=Window(At+.02,At+.12);
                    UE_LOG(LogTemp,Display,TEXT("FOG_STEP sample=%d before=%.6f strike=%.6f bed=%.6f"),I,Before,Strike,StepBed);
                    if(Before<0.||Strike<=Before*1.3||Strike<=StepBed)return false;
                }
            }
            L=FMath::Sqrt(L*2./Buffer.Num());R=FMath::Sqrt(R*2./Buffer.Num());
            UE_LOG(LogTemp,Display,TEXT("FOG_MIX %s stereo %d rate %.0f L %.6f R %.6f peak %.5f"),Label,Buffer.Num(),Rate,L,R,Peak);
            if(Output)
            {
                FString Group;
                if(FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group)&&
                    !Group.IsEmpty()&&Group.Len()<=48&&Group==FPaths::MakeValidFileName(Group)&&
                    !Group.Contains(TEXT(".")))
                {
                    TArray<int16> Pcm;
                    Pcm.Reserve(Buffer.Num());
                    for(float S:Buffer)Pcm.Add(int16(FMath::RoundToInt(FMath::Clamp(S,-1.f,1.f)*32767)));
                    TArray<uint8> Wav;
                    SerializeWaveFile(Wav,reinterpret_cast<const uint8*>(Pcm.GetData()),Pcm.Num()*sizeof(int16),2,FMath::RoundToInt(Rate));
                    const auto Out=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(Group+
                        (FCString::Strcmp(Label,TEXT("treads"))==0?TEXT("-treads.wav"):TEXT("-report.wav")));
                    if(!FFileHelper::SaveArrayToFile(Wav,*Out))return false;
                }
            }
            return Peak<.985f;
        }
    };
}

bool ARidgeController::CycleAudio(bool Start)
{
    auto Device=GetWorld()->GetAudioDevice();
    if(!Device||!Device->IsNonRealtime())return false;
    if(Start)
    {
        KitPeak=Volume;
        SetMix(1.f);
        Device->StartRecording(nullptr,10.f);
        ClockProbe=GetWorld()->GetTimeSeconds();
        return true;
    }
    FMixWindow Cycle;
    const bool Ok=Cycle.Collect(Device.GetAudioDevice(),TEXT("cycle"),true);
    SetMix(KitPeak);
    int32 Rate=0;
    FParse::Value(FCommandLine::Get(),TEXT("FPS="),Rate);
    const double ElapsedGame=GetWorld()->GetTimeSeconds()-ClockProbe;
    const bool Synced=FMath::Abs(Cycle.Seconds-ElapsedGame)<.055;
    if(!Synced)UE_LOG(LogTemp,Warning,TEXT("FOG_MIX cycle %.3fs against game %.3fs. Only judge timing at 30 Hz."),
        Cycle.Seconds,ElapsedGame);
    return Ok&&Cycle.Rms()>.001&&Cycle.Seconds>5.&&(Rate!=30||Synced);
}

void ARidgeController::AcousticBench()
{
    auto* Run=Fog();
    auto* Ch=Runner();
    if(!Run||!Ch||!Run->bReady||Stage==9999)return;
    auto& S=Run->R();
    auto& Me=Run->Player();
    auto Check=[&](bool Ok,const TCHAR* Name)
    {
        Require(Ok,Name);
        if(!Ok){UE_LOG(LogTemp,Display,TEXT("FOG_MIX_FAIL stage=%d"),Stage);EndBench();}
        return Ok;
    };
    auto Device=GetWorld()->GetAudioDevice();
    if(!Device||!Device->IsNonRealtime()){Check(false,TEXT("isolated, offline UE mixer"));return;}
    auto Begin=[&](){Device->StartRecording(nullptr,3.f);};
    if(Stage==0)
    {
        if(Elapsed<.59f)return;
        if(!Check(Run->FieldSounds.Num()==44&&S.Runners.Num()>=2&&Me.bEquipped&&Me.Charge==30&&
            !IsValid(Ch->AmbientLoop)&&IsValid(Run->AirSound),TEXT("field has a single ambience and full equipment sound bank")))return;
        for(auto& Rival:S.Runners)if(Rival.Id)
        {
            if(auto* AI=Rival.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
            Rival.NextPlan=1.e5f;
        }
        int Reports=0;
        for(const auto& Row:Run->FieldSounds)if(Row.Key.ToString().StartsWith(TEXT("report")))
        {
            if(!Check(IsValid(Row.Value.Get())&&Row.Value->GetDuration()>.5f&&!Row.Value->IsLooping(),
                TEXT("report includes mechanical decay and never loops")))return;
            ++Reports;
        }
        if(!Check(Reports==9,TEXT("three separate reports on every primary")))return;
        for(const auto* Part:{TEXT("rackpull"),TEXT("rackhome"),TEXT("casedrop")})
        {
            const int Takes=FCString::Strcmp(Part,TEXT("casedrop"))==0?6:2;
            for(int I=0;I<Takes;++I)
            {
                auto* Cue=Run->FieldSounds.FindRef(FName(*FString::Printf(TEXT("%s%d"),Part,I))).Get();
                if(!Check(IsValid(Cue)&&!Cue->IsLooping()&&Cue->GetDuration()>.18f&&Cue->GetDuration()<.42f,
                    TEXT("independent short mechanical one-shot")))return;
            }
        }
        ProbeOrigin=Ch->GetActorLocation();
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
        Ch->SetActorLocation(FVector(-1400,375,3500),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator::ZeroRotator);Ch->ResetCamera();
        KitPeak=Volume;SetMix(1.f);
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.65f)return;
        Begin();Advance();return;
    }
    // Dry test with the same physical playback function used by a live rival.
    auto& Other=S.Runners[1];
    const auto EmitterPoint=[&](int Facing,float Metres)
    {
        return Ch->FieldEye()+FVector(100,100*Facing*Metres,0);
    };
    auto Send=[&](int Facing,float Metres)
    {
        Other.AudioIndex=0;
        Begin();
        Run->FireSound(Other,EmitterPoint(Facing,Metres));
    };
    FMixWindow Audio;
    if(Stage==2)
    {
        if(Elapsed<.97f)return;
        if(!Check(Audio.Collect(Device.GetAudioDevice(),TEXT("air"))&&Audio.Rms()>.00001&&Audio.Rms()<.04,
            TEXT("quiet field bed at full slider")))return;
        KitMin=Audio.Rms();
        Send(-1,6);Advance();return;
    }
    if(Stage>=3&&Stage<=6)
    {
        if(Elapsed<1.31f)return;
        const TCHAR* Phases[]={TEXT("left"),TEXT("right"),TEXT("far-right"),TEXT("occluded")};
        if(!Check(Audio.Collect(Device.GetAudioDevice(),Phases[Stage-3]),TEXT("finite two-channel report without clipping")))return;
        if(Stage==3)
        {
            if(!Check(Audio.L>Audio.R*1.35&&Audio.Rms()>KitMin*1.6,TEXT("a shooter on the left is audible on the left")))return;
            KitOrigin.X=Audio.Rms();Send(1,6);Advance();return;
        }
        if(Stage==4)
        {
            if(!Check(Audio.R>Audio.L*1.35&&Audio.Rms()>KitOrigin.X*.78&&Audio.Rms()<KitOrigin.X*1.28,
                TEXT("the same shooter moved to the right at equal loudness")))return;
            KitOrigin.Y=Audio.Rms();Send(1,47);Advance();return;
        }
        if(Stage==5)
        {
            if(!Check(Audio.Rms()<KitOrigin.Y*.65&&Audio.Rms()>KitMin*1.04,TEXT("distant report is quieter but still present")))return;
            auto* Wall=NewObject<UBoxComponent>(Run);
            Wall->SetBoxExtent({300,30,320});
            Wall->SetCollisionProfileName(TEXT("BlockAll"));
            Wall->SetCanEverAffectNavigation(false);
            Wall->SetWorldLocation(EmitterPoint(1,3));
            Wall->RegisterComponent();
            Send(1,6);Advance();return;
        }
        if(!Check(Audio.Rms()<KitOrigin.Y*.83,TEXT("a wall reduces a shot at the same distance")))return;
        FHitResult Contact;
        Contact.ImpactPoint=EmitterPoint(-1,18);
        if(!Check(!Run->CaseSound(Contact,540.f,0),TEXT("distant case stays inaudible")))return;
        Contact.ImpactPoint=EmitterPoint(-1,2);
        if(!Check(!Run->CaseSound(Contact,55.f,0),TEXT("a settling case does not chatter")))return;
        Begin();
        if(!Check(Run->CaseSound(Contact,540.f,0),TEXT("local case landing emitted")))return;
        Advance(9);return;
    }
    if(Stage==9)
    {
        if(Elapsed<.48f)return;
        if(!Check(Audio.Collect(Device.GetAudioDevice(),TEXT("case-left"))&&Audio.L>Audio.R*1.2,
            TEXT("case contact is spatialised at its landing point")))return;
        // Airborne shots are deliberately blocked. Leave the isolated emitter
        // setup and return to the real spawn surface for the live inputs.
        Ch->SetActorLocation(ProbeOrigin,false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Ch->ResetCamera();Advance(10);return;
    }
    if(Stage==10)
    {
        if(Elapsed<.55f)return;
        if(!Check(Ch->GetCharacterMovement()->IsMovingOnGround(),TEXT("live mixer input on solid ground")))return;
        Begin();Subtest=0;Advance(7);return;
    }
    if(Stage==7)
    {
        // Six live inputs. Keep the full decay in the recording.
        if(Subtest<6&&Elapsed>.16f+.22f*Subtest)
        {
            Hotkey(EKeys::J);++Subtest;
        }
        if(Elapsed<2.53f)return;
        if(!Check(Audio.Collect(Device.GetAudioDevice(),TEXT("burst"),true)&&Audio.Rms()>KitMin*4&&
            S.Sent==6&&Me.AudioIndex==6&&Me.Charge==24,TEXT("six live discharges reach the mixer once each with headroom")))return;
        const auto Timing=FString::Printf(TEXT("six-shot capture %.3fs against game %.3fs"),Audio.Seconds,double(Elapsed));
        int32 Rate=0;
        FParse::Value(FCommandLine::Get(),TEXT("FPS="),Rate);
        if(Rate==30)
        {
            if(!Check(FMath::Abs(Audio.Seconds-Elapsed)<.055,*Timing))return;
        }
        else if(FMath::Abs(Audio.Seconds-Elapsed)>=.055)
            UE_LOG(LogTemp,Warning,TEXT("FOG_MIX %s. Repeat Acoustics at 30 Hz to judge timing."),*Timing);
        SetMix(0.f);Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<.45f)return;
        Begin();Hotkey(EKeys::J);Advance(11);return;
    }
    if(Stage==11)
    {
        if(Elapsed<.75f)return;
        if(!Check(Audio.Collect(Device.GetAudioDevice(),TEXT("muted"))&&Audio.Peak<.00002f&&S.Sent==7,
            TEXT("slider zero mutes both field return and direct report")))return;
        SetMix(1.f);Subtest=0;Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<.6f)return;
        Device->StartRecording(nullptr,6.f);Advance();return;
    }
    // Probe the real supports, with the same boot selection and gain as a
    // foot plant. Interleave a short pause between pairs of steps.
    if(Subtest<8&&Elapsed>.13f+1.31f*(Subtest/2)+.49f*(Subtest%2))
    {
        const FVector Spots[]={{-4800,0,0},{-3413,1149,0},{2266,455,0},{3296,2046,50}};
        const TCHAR* const Groups[]={TEXT("sole"),TEXT("gravel"),TEXT("plate"),TEXT("plank")};
        const int MaterialIndex=Subtest/2;
        const auto Spot=Spots[MaterialIndex];
        FHitResult Floor;
        if(!Check(GetWorld()->LineTraceSingleByChannel(Floor,Spot+FVector(0,0,14),Spot-FVector(0,0,10),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(TreadProbe),false,Ch)),TEXT("boot test has ground collision")))return;
        for(int I=0;I<4;++I)
        {
            const auto Name=Ch->StepSound(Floor.ImpactPoint,I,Floor.GetActor());
            const auto* Clip=Ch->Sounds.FindRef(Name).Get();
            if(!Check(Name==FName(*FString::Printf(TEXT("%s%d"),Groups[MaterialIndex],I))&&IsValid(Clip)&&
                !Clip->IsLooping()&&Clip->GetDuration()>.13f&&Clip->GetDuration()<.52f,
                TEXT("four matching one-shots on the physical surface")))return;
        }
        Ch->Footfall(false,Floor.ImpactPoint,Floor.GetActor());
        ++Subtest;
    }
    if(Elapsed<5.25f)return;
    if(!Check(Subtest==8&&KitMin>0.&&Audio.Collect(Device.GetAudioDevice(),TEXT("treads"),true,KitMin),
        TEXT("eight material-dependent contacts mixed above ambience")))return;
    SetMix(KitPeak);EndBench();
}
#endif
