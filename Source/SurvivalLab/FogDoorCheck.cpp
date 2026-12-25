#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogDoorway.h"
#include "FogShotFX.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"
#include "AudioDevice.h"
#include "Audio.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void FogDoorCheck(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    auto* Run=PC.Fog();
    auto* Ch=PC.Runner();
    auto& S=V->Round;
    const auto Wait=PC.Elapsed;
    const int Stage=PC.Stage;
    auto Guard=[&](bool Ok,const FString& Text)
    {
        PC.Require(Ok,Text);
        if(!Ok)PC.EndBench();
        return Ok;
    };
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank117"))&&PC.Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated passage check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=0;
        PC.Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    if(!S.Runners.IsValidIndex(1)||!S.Runners[1].Pilot.IsValid()||!S.Runners[1].Body.IsValid())
    {
        Guard(false,TEXT("missing runner pair"));return;
    }
    auto& Gate=Run->SouthCurtain;
    const auto O=Gate.Origin;
    auto& Other=S.Runners[1];
    auto* Rival=Other.Body.Get();
    auto* Pilot=Other.Pilot.Get();
    auto Local=[&](){return Rival->FootPoint()-O;};
    auto ClearShot=[&](double H)
    {
        FHitResult Hit;
        const bool Stopped=PC.GetWorld()->SweepSingleByChannel(Hit,O+FVector(-48,-88,H),O+FVector(-48,88,H),
            FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(3.5),FCollisionQueryParams(NAME_None,false,Ch));
        return Stopped?Hit.GetComponent()==Gate.Curtain.Get()?0:-1:1;
    };
    auto SetHeight=[&](double Gap)
    {
        Gate.Apply(Gap);
        S.Districts.FindChecked(0).ParcelShutter=Gap;
    };
    auto Visible=[&]()
    {
        FVector Spot;
        return RidgeRace::Visible(*Rival,*Ch,RidgeRace::Eyes(*Rival),FVector(0,-1,0),.5,500,Spot);
    };
    auto Path=[&]()
    {
        const auto P=FogDoorway::Listen(*Rival,*Ch);
        UE_LOG(LogTemp,Display,TEXT("DOOR_MIX gap=%.1f gain=%.3f hz=%.0f at=%s rival=%s contact=%d"),
            Gate.Gap,P.Gain,P.Cutoff,*(P.Origin-O).ToString(),*Local().ToString(),int(Pilot->HasContact()));
        return P;
    };
    auto Shot=[&](const TCHAR* Title)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))PC.TakeFrame(Title);
    };
    const bool Mix=FParse::Param(FCommandLine::Get(),TEXT("DoorMix"));
    if(Mix&&Stage)
    {
        auto Device=PC.GetWorld()->GetAudioDevice();
        if(!Device||!Device->IsNonRealtime()){Guard(false,TEXT("must be offline mixer"));return;}
        const int Sample=(Stage-1)/2;
        static double Rms[4]={};
        if(Stage%2)
        {
            if(Wait<.54f)return;
            FVector At;
            FRotator Facing;
            PC.GetPlayerViewPoint(At,Facing);
            UE_LOG(LogTemp,Display,TEXT("DOOR_ORIENTATION sample=%d eye=%s cam=%.2f input=%.2f"),Sample,*(At-O).ToString(),Facing.Yaw,PC.GetControlRotation().Yaw);
            Device->StartRecording(nullptr,2.f);
            Rival->Cue(Rival->StepSound(Rival->FootPoint(),1),.24f,1.f);
            PC.Advance();return;
        }
        if(Wait<.66f)return;
        float Channels=0,Hz=0;
        const auto& Buffer=Device->StopRecording(nullptr,Channels,Hz);
        if(!Guard(Channels==2&&Hz>=32000&&Buffer.Num()>Hz&&Buffer.Num()%2==0,TEXT("offline stereo step")))return;
        double L=0,R=0;
        for(int I=0;I<Buffer.Num();I+=2)
        {
            L+=FMath::Square(double(Buffer[I]));R+=FMath::Square(double(Buffer[I+1]));
        }
        Rms[Sample]=FMath::Sqrt((L+R)/Buffer.Num());
        UE_LOG(LogTemp,Display,TEXT("DOOR_AUDIO index=%d gap=%.0f L=%.7f R=%.7f rms=%.7f"),
            Sample,Gate.Gap,FMath::Sqrt(2*L/Buffer.Num()),FMath::Sqrt(2*R/Buffer.Num()),Rms[Sample]);
        if(!Guard(Rms[Sample]>1.e-6&&Rms[Sample]<.5,TEXT("audible footstep within expected level range")))return;
        if(Sample==3)
        {
            if(!Guard(L>R*1.4&&Rms[1]<Rms[2]&&Rms[2]<Rms[0]&&Rms[1]<Rms[0]*.4,
                TEXT("same step muffled, partially transmitted, clear and panned left")))return;
            PC.EndBench();return;
        }
        if(!Sample&&!Guard(R>L*1.4,TEXT("step to listener right")))return;
        SetHeight(Sample==0?0.:Sample==1?91.:235.);
        if(Sample==2){PC.SetControlRotation(FRotator(0,135,0));Ch->ResetCamera();}
        PC.Advance();return;
    }
    if(!Stage)
    {
        if(Wait<1.f)return;
        if(!Guard(Gate.Curtain.IsValid()&&Gate.Slats.Num()==20&&Run->ShotFX&&Other.IsActive()&&Run->Player().IsActive()&&
            S.bPractice&&!S.bEnded&&PC.Page==EFogPage::Field,TEXT("two live runners at existing door")))return;
        for(auto& W:S.Runners)if(W.Id&&W.Pilot.IsValid())
        {
            W.Pilot->StopRace();W.Pilot->SetActorTickEnabled(false);W.NextPlan=1.e5f;
        }
        Pilot->SkillRank=0;Pilot->ReactionSeconds=30.f;Pilot->SightRadius=580.f;Other.Target=-1;
        Pilot->SetActorTickEnabled(true);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Rival->GetCharacterMovement()->StopMovementImmediately();
        Rival->SetActorLocationAndRotation(O+FVector(0,126,92),FRotator(0,-90,0),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->SetActorLocation(O+FVector(0,-171,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        PC.SetControlRotation((O+FVector(0,0,101)-Ch->FieldEye()).Rotation());
        Pilot->SetControlRotation(FRotator(0,-90,0));Pilot->Watch();
        if(Mix)
        {
            Pilot->SetActorTickEnabled(false);
            if(Run->AirSound)Run->AirSound->Stop();
            PC.SetControlRotation(FRotator(0,45,0));Ch->ResetCamera();
        }
        PC.Advance();return;
    }
    if(Stage==1)
    {
        if(Wait<.67f)return;
        const auto M=Path();
        if(!Guard(Visible()&&Pilot->HasContact()&&M.Gain>.96f&&M.Cutoff>16000.f&&ClearShot(140)==1&&
           (M.Origin-Ch->FieldEye()).Y>0,TEXT("clear audio, sight, pilot contact and pulse")))return;
        const auto Clip=Rival->StepSound(Rival->FootPoint(),Rival->Sole);
        if(!Guard(Rival->Sounds.Contains(Clip)&&Rival->Sounds.FindRef(Clip)!=nullptr,TEXT("foot sample available")))return;
        Rival->Cue(Clip,.24f);Shot(TEXT("01-seen"));PC.Advance();return;
    }
    if(Stage==2)
    {
        if(Wait<.23f)return;
        SetHeight(0);
        PC.Advance();return;
    }
    if(Stage==3)
    {
        if(Wait<.4f)return;
        const auto M=Path();
        if(!Guard(!Visible()&&!Pilot->HasContact()&&M.Gain<.22f&&M.Cutoff<1000.f&&ClearShot(143)==0&&ClearShot(56)==0,
            TEXT("lost actual lock, muffled source and blocked pulses")))return;
        if(!Guard(S.Blocks==0&&ClearShot(137)==0,TEXT("closed seam also stops flight")))return;
        S.Pulses.Add({O+FVector(46,-92,137),FVector(0,31000,0),0});
        // Six centimetres above the joint. The face must support the entire metal scar.
        S.Pulses.Add({O+FVector(-48,-92,143),FVector(0,31000,0),0});
        PC.Advance();return;
    }
    if(Stage==4)
    {
        if(Wait<.06f)return;
        if(!Guard(S.Blocks==2&&S.Pulses.IsEmpty(),TEXT("panel and seam each consume their own flight once")))return;
        auto* Leaf=Gate.Slats[11].Get();
        bool Marked=false;
        for(const auto& P:Leaf->GetAttachChildren())
            if(const auto* Piece=Cast<UStaticMeshComponent>(P);Piece&&Piece->IsVisible()&&Piece->GetStaticMesh())
            {
                UE_LOG(LogTemp,Display,TEXT("DOOR_MARK %s z=%.1f"),*Piece->GetStaticMesh()->GetName(),Piece->GetComponentLocation().Z);
                Marked|=Piece->GetStaticMesh()->GetName().Contains(TEXT("Metal"))&&Piece->GetComponentLocation().X<O.X;
            }
        if(!Guard(Marked,TEXT("metal strike anchored to struck slat")))return;
        Shot(TEXT("02-blocked"));PC.Advance();return;
    }
    if(Stage==5)
    {
        if(Wait<.31f)return;
        SetHeight(91);PC.Advance();return;
    }
    if(Stage==6)
    {
        if(Wait<.42f)return;
        const auto M=Path();
        if(!Guard(!Visible()&&!Pilot->HasContact()&&M.Gain>.19f&&M.Gain<.98f&&M.Cutoff>820&&M.Cutoff<17500&&
            ClearShot(143)==0&&ClearShot(56)==1&&(M.Origin-Ch->FieldEye()).Y>0,TEXT("low gap transmits only lower path")))return;
        if(!Guard(!Gate.Slats[11]->GetAttachChildren().IsEmpty()&&Gate.Slats[11]->GetAttachChildren()[0]->GetComponentLocation().Z>225.,TEXT("metal mark rises with surface")))return;
        Shot(TEXT("03-gap"));Pilot->SetRoute({O+FVector(0,-80,0)},false,130);
        Pilot->SetInteractionStops({});PC.Advance();return;
    }
    if(Stage==7)
    {
        if(Wait<1.2f)return;
        Path();
        if(!Guard(Pilot->IsRacing()&&Pilot->GetRouteIndex()==0&&Local().Y>38.&&FMath::Abs(Local().X)<22.&&
           !Pilot->HasContact(),TEXT("pilot keeps waypoint without crossing or circling jamb")))return;
        SetHeight(235);
        bool Hanging=false;
        for(const auto& Slat:Gate.Slats)for(const auto& Scar:Slat->GetAttachChildren())
            Hanging|=Scar->IsVisible();
        if(!Guard(!Hanging&&ClearShot(143)==1&&ClearShot(137)==1,
            TEXT("mark retracts with slat and no invisible blocker remains")))return;
        PC.Advance();return;
    }
    if(Stage==8)
    {
        if(Wait<.15f)return;
        Path();
        if(!Guard(Visible()&&Pilot->HasContact(),TEXT("pilot reacquires through reopening")))return;
        Shot(TEXT("04-pursuit"));PC.Advance();return;
    }
    if(Stage==9)
    {
        if(Wait<2.&&Local().Y>-32.)return;
        Path();
        if(!Guard(Local().Y<-30.&&FMath::Abs(Local().X)<48.&&Rival->Sole>0,TEXT("same pilot walks through on same route")))return;
        Shot(TEXT("05-crossed"));PC.Advance();return;
    }
    if(Wait>.3f)PC.EndBench();
}
#endif
