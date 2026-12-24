#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "AudioDevice.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// Travel from spawn to extraction under ordinary movement and interception.
// Only use the route that was actually suggested to the player. Never place
// actors or adjust opponents, carrying limits, the clock or damage here.
void ARidgeController::LineWalkBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    if(!bTesting||bChangingWorld||!V||!Ch||Stage==9999)return;
    if(V->SampleCount>0&&FParse::Param(FCommandLine::Get(),TEXT("RidgeCircuit")))
    {
        LineCircuitBench();return;
    }
    if(!InFog())
    {
        if(Elapsed<.35f||Stage)return;
        const bool Fresh=Page==EFogPage::Depot&&!V->bWriteBlocked&&V->Ledger.Revision==0&&V->Slot<0&&
            V->SlotName(0).StartsWith(TEXT("Test_Fog_LineWalk_"))&&!V->bPractice&&V->MapId==0;
        Require(Fresh,TEXT("walk starts at first launch in its own empty depot"));
        if(!Fresh){EndBench();return;}
        BenchTaps.Add(EKeys::Enter);Advance();return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    const auto& S=Run->R();const auto& W=Run->Player();const auto& M=S.Line;
    const auto Here=Ch->FootPoint();
    const int Target=Run->Objective();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto Show=[&](const FString& Caption){if(Render)TakeFrame(Caption);};
    auto Log=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Display,TEXT("FOG_WALK %s stage=%d t=%.2f xy=%d,%d near=%d target=%d route=%d next=%s speed=%.1f link=%.0f mail=%d areas=%d"),
            Why,Stage,S.Elapsed,int(Here.X),int(Here.Y),Run->Near(W),Target,Run->Hint.Num(),
            Run->Hint.Num()?*Run->Hint[0].ToCompactString():TEXT("none"),Ch->GetVelocity().Size2D(),W.Link,S.MailCarrier(),W.CountAreas());
    };
    auto Check=[&](bool OK,const TCHAR* Why)
    {
        Require(OK,Why);
        if(!OK){Log(TEXT("stop"));Show(TEXT("walk-error"));EndBench();}
        return OK;
    };
    const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("RidgeLineMix"));
    auto Mix=[&](const TCHAR* Name,bool BeginNext)
    {
        if(!Measure)return true;
        FAudioDeviceHandle Device=GetWorld()->GetAudioDevice();
        if(!Check(Device&&Device->IsNonRealtime(),TEXT("off-line action mixer ready")))return false;
        if(Name)
        {
            float Channels=0,Hz=0;
            const auto& Samples=Device->StopRecording(nullptr,Channels,Hz);
            double Power=0;
            float Peak=0;
            for(float Sample:Samples){Power+=Sample*Sample;Peak=FMath::Max(Peak,FMath::Abs(Sample));}
            const double Rms=FMath::Sqrt(Power/FMath::Max(1,Samples.Num()));
            UE_LOG(LogTemp,Display,TEXT("FOG_MIX %s channels=%.0f hz=%.0f samples=%d rms=%.6f peak=%.5f"),
                Name,Channels,Hz,Samples.Num(),Rms,Peak);
            if(!Check(Channels>=1&&Hz>=22050&&Samples.Num()>Channels*Hz&&Rms>.0001&&Rms<.3&&Peak<.99f&&
                FMath::IsFinite(Rms),TEXT("action mix produces audible finite PCM with peak headroom")))return false;
        }
        if(BeginNext)Device->StartRecording(nullptr,17.f);
        return true;
    };
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto Next=[&](){Log(TEXT("ok"));Advance();};
    if(Stage==13)
    {
        // Resolve emits the seal and return cues on the final gameplay tick.
        // Let the offline mixer play them before reading back the last buffer.
        if(Elapsed<(Measure?1.25f:.5f))return;
        if(!Mix(TEXT("extraction"),false))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCircuit")))
        {
            V->SampleCount=1;V->Phase=0;Tap(EKeys::Enter);Advance(14);return;
        }
        EndBench();return;
    }
    if(Stage>=10&&Stage<=12&&S.LastOpponent>0&&FMath::Abs(W.LastHit-S.Elapsed)<.01f)
        UE_LOG(LogTemp,Display,TEXT("FOG_WALK hit t=%.2f at=%s source=%d from=%s health=%.1f stamina=%.1f stance=%d"),
            S.Elapsed,*Here.ToCompactString(),S.LastOpponent,*S.LossAt.ToCompactString(),W.Link,
            Ch->Vitals->Status.Stamina,int(Ch->Stance));
    if((S.bEnded&&Stage!=12)||Elapsed>20.f)
    {
        Check(false,TEXT("the unassisted route must remain alive and make progress"));return;
    }
    if(Stage==0&&Elapsed>.5f)
    {
        if(!Check(Target==0&&S.Active()==5&&S.Contract==0&&S.bIntroduction&&!S.bPractice&&W.Cargo.IsEmpty()&&S.Elapsed<1.f&&
            S.Fitted.Empty()&&!W.bHasPack&&!W.bEquipped&&W.CarrierLeft()==0&&W.Link==100,
            TEXT("real first run starts with four active rivals and case 01 guidance")))return;
        if(!Mix(nullptr,true))return;
        Show(TEXT("walk-00-start"));Inject(EKeys::W,true);Next();return;
    }
    if(Stage==1||Stage==5||Stage==8||Stage==11)
    {
        const int Want=Stage==1?0:Stage==5?1:Stage==8?35:42;
        const auto Spot=Run->Spot(Want);
        const float Distance=FVector::Dist2D(Spot,Here);
        // Follow the same on-foot pace as the two basin legs. The old runner
        // walked every exposed stretch and depended on the retired hit buffer.
        const bool Fast=(Stage==8||Stage==11)&&Distance>410;
        if(bSprintLock!=Fast)Tap(EKeys::CapsLock);
        // In the open, repeated dressing inputs between incoming hits pin the
        // runner at the terminal. Cross first, then use the same quiet window
        // as the other on-foot legs. The relay's emergency action is still tested.
        // Commit to boarding before starting a further dressing at the exit.
        if(Target!=Want&&!(Stage==5&&Here.X< -3778&&S.bFork))
        {
            Check(false,TEXT("the HUD suggests the correct next stop"));return;
        }
        if(Stage==11?(Run->Near(W)==42&&W.Activity==EFogActivity::None&&Distance<158):Distance<147)
        {
            Inject(EKeys::W,false);
            if(Stage==11&&Ch->Stance==ERidgeStance::Standing)Tap(EKeys::Z);
            if(Stage==11)Tap(EKeys::F);
            Next();return;
        }
        FVector Aim=Spot;
        if(Target==Want)
        {
            for(const auto& P:Run->Hint)
            {
                if(FVector::Dist2D(Here,P)<63)continue;
                Aim=P;break;
            }
        }
        auto View=GetControlRotation();
        const double Delta=FMath::FindDeltaAngleDegrees(View.Yaw,(Aim-Here).Rotation().Yaw);
        View.Yaw+=FMath::Clamp(Delta,-4.2,4.2);
        View.Pitch=-4;
        SetControlRotation(View);
        if(Stage==8&&!bObserved&&Elapsed>2.3f){Show(TEXT("walk-04-route"));bObserved=true;}
        if(Elapsed>4.f&&int(Elapsed*60)%180==0)Log(TEXT("running"));
        return;
    }
    if(Elapsed<.35f)return;
    if(Stage==2||Stage==6)
    {
        if(!Check(Run->Near(W)==(Stage==2?0:1),TEXT("walked to search range without crossing the lid")))return;
        Tap(EKeys::F);Next();return;
    }
    if(Stage==3||Stage==7)
    {
        if(Elapsed<1.0f||W.Activity==EFogActivity::Search)return;
        const auto* C=S.Cache(Stage==3?0:1);
        if(!Check(C&&C->bSearched,TEXT("F finished opening the case")))return;
        if(Stage==3)
        {
            Show(TEXT("walk-01-found"));
            if(Check(PackCaseForBench(),TEXT("select first case items one at a time")))Next();
            return;
        }
        if(!bObserved){Show(TEXT("walk-03-mail"));Tap(EKeys::Eight);bObserved=true;return;}
        if(Elapsed<1.40f)return;
        if(!Check(W.bMail&&W.CountAreas()==2&&Target==35&&Ch->Pack()->CargoCells>=4,
            TEXT("taking the parcel stamps the second zone and directs to the relay")))return;
        if(!Mix(TEXT("pickup"),true))return;
        Tap(EKeys::G);Inject(EKeys::W,true);Next();return;
    }
    if(Stage==4)
    {
        if(!Check(S.bFork&&W.Count(1)&&W.CountAreas()==1&&Target==40,
            TEXT("the guaranteed stamp presents a real fork and a reachable early exit")))return;
        Show(TEXT("walk-02-choice"));Inject(EKeys::W,true);Next();return;
    }
    if(Stage==9)
    {
        if(!Check(Run->Near(W)==35,TEXT("the actual marker leads within terminal reach")))return;
        Tap(EKeys::F);Next();return;
    }
    if(Stage==10)
    {
        // Circle the north edge of the terminal. The panel itself shields
        // the check-in from the west approach; the open lane beyond does not.
        const auto Panel=Run->Spot(35);
        if(Elapsed<3.2f)
        {
            auto View=GetControlRotation();
            View.Yaw+=FMath::Clamp(FMath::FindDeltaAngleDegrees(View.Yaw,-90.),-4.2,4.2);
            SetControlRotation(View);
            const bool Step=Elapsed<1.4f&&Here.Y>Panel.Y-123;
            if(bWDown!=Step)Inject(EKeys::W,Step);
            const bool Cross=!Step&&Here.X<Panel.X+106&&Elapsed<2.25f;
            if(Held.Contains(EKeys::D)!=Cross)Inject(EKeys::D,Cross);
            const bool Tuck=Here.X>=Panel.X+106&&Here.Y<Panel.Y-97&&Elapsed<3.f;
            if(Held.Contains(EKeys::S)!=Tuck)Inject(EKeys::S,Tuck);
        }
        // InputKey is consumed on the subsequent controller tick. Take
        // cover before dressing without moving the round clock.
        if(V->Phase==0&&Here.X>=Panel.X+106&&Here.Y>=Panel.Y-97&&
            W.Link<=76&&W.Activity==EFogActivity::None&&W.RushReady<=S.Elapsed)
        {
            Tap(EKeys::X);V->Phase=1;return;
        }
        if(V->Phase==1)
        {
            Tap(EKeys::Four);V->Phase=2;return;
        }
        if(V->Phase==2)
        {
            V->Phase=3;
            UE_LOG(LogTemp,Display,TEXT("FOG_PROTECT rest=%.2f holding=%d charge=%d repair=%d"),
                W.RushUntil-S.Elapsed,Ch->Pack()->bScanner,W.Charge,int(W.Activity));
            if(!Check(W.RushUntil>S.Elapsed&&W.Activity==EFogActivity::Mend,
                TEXT("emergency pace and treatment can coexist but a hit still interrupts")))return;
            Log(TEXT("protect"));
        }
        if(!M.bVerified&&Elapsed<4.3f)
        {
            if(!bObserved&&Elapsed>1.6f){Show(TEXT("walk-05-check"));bObserved=true;}
            return;
        }
        if(!Mix(TEXT("interception"),true))return;
        if(!Check(M.bVerified&&Target==42&&W.bMail&&V->Phase!=1,TEXT("a standing player can check in and is sent north")))return;
        Inject(EKeys::W,true);Next();return;
    }
    if(Stage==12)
    {
        if(!S.bEnded&&Elapsed<6.f)
        {
            if(W.Exit==42&&W.Link<=76&&S.Elapsed-W.LastHit>2.6f&&W.Activity==EFogActivity::None&&
                Ch->Pack()->Pieces(ERidgeItem::Patch)>0)Tap(EKeys::Four);
            if(!bObserved&&Elapsed>1.f){Show(TEXT("walk-06-gate"));bObserved=true;}
            return;
        }
        Log(TEXT("finish"));
        if(!Check(W.Outcome==EFogOutcome::Evacuated&&S.bSaved&&S.ExitUsed==42&&S.TaskReward==800&&
            M.Credit==1060&&M.SpeedPay==480&&V->Ledger.Credits==4320&&S.Trip>55&&V->Ledger.LineRuns==1&&
            V->Ledger.Quantity()==W.Cargo.Num()&&W.Count(1)>0,TEXT("complete 01 to 02 to relay to north on foot, both rewards and the full cargo saved")))return;
        Show(TEXT("walk-07-result"));Next();return;
    }
}
#endif
