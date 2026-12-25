#include "RidgeController.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundWave.h"

#if !UE_BUILD_SHIPPING
// Scripted branch coverage. Only this fixture moves to the requested scene.
// Ordinary input routes are separate so that travel time cannot be mistaken
// for the time spent standing at a terminal.
void ARidgeController::WatchBench()
{
    using namespace FogWatch;
    auto* V=Voyage();auto* Ch=Runner();
    if(!bTesting||!Ch||!V||bChangingWorld||Stage==9999||bStartDepot)return;
    const auto* Cmd=FCommandLine::Get();
    if(FParse::Param(Cmd,TEXT("RidgeCabin"))||FParse::Param(Cmd,TEXT("RidgeCabinRead")))
    {CabinBench();return;}
    if(FParse::Param(Cmd,TEXT("RidgeCallWalk"))||FParse::Param(Cmd,TEXT("RidgeCallEast"))||FParse::Param(Cmd,TEXT("RidgeCallPractice")))
    {WatchRouteBench();return;}
    const bool Visor=FParse::Param(Cmd,TEXT("RidgeVisor"))||FParse::Param(Cmd,TEXT("RidgeVisorRead"));
    // Menu delays must not skip the first frames of an in-game transition.
    const bool HandPass=InFog()&&FParse::Param(Cmd,TEXT("RidgePistolFit"))&&
        (Stage==120||(FParse::Param(Cmd,TEXT("RidgePistolClip"))&&(Stage==117||(Stage>=121&&Stage<=124))));
    if(Elapsed<.22f&&!HandPass&&!(Visor&&(Stage==39||(Stage>=41&&Stage<=44))&&InFog()))return;
    if(Visor)
    {VisorBench();return;}
    if(FParse::Param(Cmd,TEXT("RidgeService"))||FParse::Param(Cmd,TEXT("RidgeServiceRead")))
    {ServiceBench();return;}
    if(FParse::Param(Cmd,TEXT("RidgeFabrication"))||FParse::Param(Cmd,TEXT("RidgeFabricationRead"))||
        FParse::Param(Cmd,TEXT("RidgeFabricationBatch"))||FParse::Param(Cmd,TEXT("RidgeFabricationBatchRead")))
    {FabricationBench();return;}
    if(FParse::Param(Cmd,TEXT("RidgeVisorOld"))||FParse::Param(Cmd,TEXT("RidgeVisorOldRead"))||
        FParse::Param(Cmd,TEXT("RidgeServiceOld"))||FParse::Param(Cmd,TEXT("RidgeServiceOldRead"))||
        FParse::Param(Cmd,TEXT("RidgeCallOld"))||FParse::Param(Cmd,TEXT("RidgeCallOldRead"))||FParse::Param(Cmd,TEXT("RidgeCallFault")))
    {WatchSaveBench();return;}
    const bool Mix=FParse::Param(Cmd,TEXT("RidgeCallMix"));
    const bool Reverse=FParse::Param(Cmd,TEXT("RidgeAnswer"))||FParse::Param(Cmd,TEXT("RidgeAnswerRead"));
    const bool Cold=FParse::Param(Cmd,TEXT("RidgeCallRead"))||FParse::Param(Cmd,TEXT("RidgeAnswerRead"));
    const bool Frames=!FParse::Param(Cmd,TEXT("RidgeNoFrames"));
    const auto& L=V->Ledger;
    auto& S=V->Round;
    auto& Phase=V->Phase;
    auto Tap=[&](FKey Key){BenchTaps.Add(Key);};
    auto Check=[&](bool b,const TCHAR* Reason)
    {
        Require(b,Reason);
        if(!b)
        {
            UE_LOG(LogTemp,Display,TEXT("WATCH_TIMING line=%d real=%.3f until=%.3f simulated=%.3f"),ReplyLine,GetWorld()->GetRealTimeSeconds(),ReplyUntil,Elapsed);
            UE_LOG(LogTemp,Display,TEXT("WATCH_FAIL phase=%d stage=%d page=%d map=%d t=%.2f at=%s journal=%d report=%s"),
                Phase,Stage,int(Page),S.MapId,S.Elapsed,*Ch->FootPoint().ToCompactString(),L.Journal,*V->Report);
            EndBench();
        }
        return b;
    };
    auto Shot=[&](const FString& Name){if(Frames)TakeFrame(Name);};
    if(!V->SlotName(0).StartsWith(TEXT("Test_Fog_"))||V->bWriteBlocked)
    {Check(false,TEXT("watch checks require an isolated readable save"));return;}
    if(FParse::Param(Cmd,TEXT("RidgeCallSigns")))
    {
        const int SiteId=int(FParse::Param(Cmd,TEXT("RidgeKitBasin")));
        if(!InFog())
        {
            if(!Stage)
            {
                if(!Check(Frames&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_CallSigns_")),TEXT("site camera isolated")))return;
                V->bPractice=true;V->MapId=SiteId;V->Contract=-1;V->Level=0;V->Kit=0;
                Tap(EKeys::Enter);Advance();return;
            }
            return;
        }
        auto* SiteRun=Fog();if(!SiteRun||!SiteRun->bReady)return;
        if(Stage==0)
        {
            if(!Check(S.bPractice&&S.MapId==SiteId,TEXT("use live scene in the correct district")))return;
            auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens!=nullptr,TEXT("station review camera available")))return;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(76);
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Lens);Advance();return;
        }
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Check(Lens!=nullptr,TEXT("station review uses one view target")))return;
        if(Stage>6){EndBench();return;}
        const int Idx=(Stage-1)/2;
        const auto& Place=Stop(SiteId,Idx);
        if(Stage%2)
        {
            const auto* Sign=SiteRun->StopPlates[Idx].Get();
            if(!Check(Sign&&Sign->GetStaticMesh()&&Sign->GetStaticMesh()->GetName()==FString(TEXT("SM_Watch"))+Place.Id&&
                Sign->GetComponentLocation().Equals(Place.Board,.1)&&SiteRun->WatchAudio.Contains(FName(Place.Id)),
                TEXT("station sign, location and recording resolve to a shared id")))return;
            const auto EyeAt=Place.Drop+FVector(0,0,160);
            const FVector Face=Place.Board-FRotator(0,Place.Yaw,0).Vector()*5.5;
            if(!Check(!GetWorld()->LineTraceTestByChannel(EyeAt,Face,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(StationSight),true,Runner())),
                *FString::Printf(TEXT("%s sign visible from the published stop"),Place.Id)))return;
            Lens->SetActorLocationAndRotation(EyeAt,(Place.Board-EyeAt).Rotation());
            Advance();return;
        }
        if(Elapsed>.62f){Shot(FString(TEXT("station-"))+Place.Id);Advance();}
        return;
    }
    if(!InFog())
    {
        if(Cold)
        {
            if(!Check(Page==EFogPage::Depot&&L.HasNote(Both|Reply|Radio)&&L.Returns==2&&L.Expeditions==3&&
                L.Stock[Cell]==1&&L.Recipe==FogStore::Kind(FogStore::Pack,2)&&L.Placed(),TEXT("cold reopen both notes, radio, last cell and one pin")))return;
            const int Saved=L.Revision;
            if(!Check(!V->RepairRadio()&&V->AcknowledgeReply()&&L.Revision==Saved&&L.Stock[Cell]==1,
                TEXT("no extra charge or journal write on replay after restart")))return;
            for(int I=0;I<2;++I)
            {
                auto* File=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                if(!Check(File&&File->Format==14&&File->Ledger.Placed()&&File->Stamp==File->Ledger.Key(),TEXT("both slot digests cover watch progress")))return;
            }
            EndBench();return;
        }
        if(Mix&&Phase==0)
        {
            if(!Check(V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_CallMix_")),TEXT("empty test-only audio slot")))return;
            auto Local=L;Local.Journal=Both|Radio;Local.Returns=2;Local.Expeditions=3;Local.Stock[Cell]=1;
            if(!Check(V->Commit(Local),TEXT("stage the two required records for isolated audio playback")))return;
            Phase=8;
        }
        if(Phase==0&&Stage==0)
        {
            Shot(TEXT("departure"));Tap(EKeys::J);Advance(30);return;
        }
        if(Phase==0&&Stage==30)
        {
            if(!Check(Page==EFogPage::Watch&&!L.Journal, TEXT("J opens the unaltered berth from the ordinary menu")))return;
            Shot(TEXT("empty-cabin"));Tap(EKeys::Escape);Advance(31);return;
        }
        if(Phase==0)
        {
            if(!Check(Page==EFogPage::Depot&&V->Slot<0&&!L.Journal&&L.Recipe==-1&&!V->Selected.Wardrobe(),
                TEXT("fresh voyage begins without active equipment or notes")))return;
            if(!Check(!V->RepairRadio()&&!V->AcknowledgeReply()&&L.Revision==0,
                TEXT("ship cannot repair without the frequency or reveal the ending early")))return;
            auto Fixture=L;Fixture.Stock[Cell]=2;
            if(!Check(V->Commit(Fixture)&&V->PinRecipe(FogStore::Kind(FogStore::Pack,2))&&L.Revision==2&&L.Placed(),
                TEXT("fixture provides only two existing cells and pins an original recipe")))return;
            V->bPractice=false;V->MapId=int(Reverse);V->Contract=-1;V->Level=0;V->Kit=0;
            Phase=1;Tap(EKeys::Enter);Advance();return;
        }
        if(Phase==2)
        {
            if(!Check(V->Suspended()&&S.Watch.bCopied&&L.Journal==0&&S.Elapsed==V->CheckClock&&
                !V->RepairRadio()&&!V->PinRecipe(INDEX_NONE),TEXT("F6 holds the note and clock but no edit or spending")))return;
            Phase=3;
            if(Page==EFogPage::Field)Tap(EKeys::F6);
            Tap(EKeys::Enter);Advance();return;
        }
        if(Phase==6&&Stage==0){Tap(EKeys::J);Advance(32);return;}
        if(Phase==6&&Stage==32)
        {
            if(!Check(Page==EFogPage::Watch&&!L.HasNote(Both),TEXT("one record visible at the desk")))return;
            Shot(TEXT("one-record"));Tap(EKeys::X);Advance(33);return;
        }
        if(Phase==6&&Stage==33)
        {
            if(!Check(L.Stock[Cell]==2&&WorkPending==(Reverse?INDEX_NONE:Radio),TEXT("review changes neither balance nor cell")))return;
            Shot(TEXT("first-option"));
            if(!Reverse)Tap(EKeys::Escape);
            Tap(EKeys::Escape);Advance(34);return;
        }
        if(Phase==4||Phase==6)
        {
            if(Phase==4)
            {
                if(!Check(!L.Journal&&L.Expeditions==1&&L.Returns==0&&!V->RepairRadio(),TEXT("failure returns neither note nor free radio")))return;
                Phase=5;
            }
            else
            {
                if(!Check(L.Journal==Site(int(Reverse))&&L.Returns==1&&!V->AcknowledgeReply(),
                    TEXT("one dated record unlocks neither the discrepancy nor a replay")))return;
                V->MapId=1-int(Reverse);
                if(Reverse)
                {
                    if(!Check(!V->RepairRadio()&&L.Stock[Cell]==2,TEXT("east first cannot pay for a missing frequency")))return;
                }
                else
                {
                    auto* Stale=NewObject<UFogVoyage>(V->GetOuter());Stale->Load();
                    const int Rev=L.Revision;
                    if(!Check(V->RepairRadio()&&!V->RepairRadio()&&!Stale->RepairRadio()&&!Stale->Ledger.HasNote(Radio)&&
                        L.Stock[Cell]==1&&L.Revision==Rev+1,TEXT("single debit survives repeated input and a stale window")))return;
                }
                Phase=7;
            }
            Tap(EKeys::Enter);Advance();return;
        }
        if(Phase==8)
        {
            if(Stage==0)
            {
                if(!Check(L.HasNote(Both)&&L.Returns==2&&L.Expeditions==3&&!L.HasNote(Reply)&&L.HasNote(Radio)!=Reverse,
                    TEXT("both orders end with two real extractions; reply remains optional")))return;
                Tap(EKeys::J);Advance(35);return;
            }
            if(Stage==35)
            {
                if(!Check(Page==EFogPage::Watch&&ReplyLine<0,TEXT("desk does not autoplay")))return;
                Shot(TEXT("both-records"));Tap(EKeys::Enter);Advance();return;
            }
            if(Stage==36)
            {
                if(!Check(ReplyLine==0&&!L.HasNote(Reply),TEXT("hearing the opening does not flag a finished call")))return;
                Tap(EKeys::Escape);Advance();return;
            }
            if(Stage==37)
            {
                if(!Check(Page==EFogPage::Watch&&ReplyLine<0&&!L.HasNote(Reply),TEXT("stop and replay are non-destructive")))return;
                if(Mix)
                {
                    FAudioDeviceHandle Mixer=GetWorld()->GetAudioDevice();
                    if(!Check(Mixer&&Mixer->IsNonRealtime(),TEXT("offline mixer in the paused cabin")))return;
                    Mixer->StartRecording(nullptr,20.f);
                }
                V->CheckClock=GetWorld()->GetRealTimeSeconds();
                Tap(EKeys::Enter);Advance();return;
            }
            if(Stage>=38&&Stage<=40)
            {
                if(ReplyLine<Stage-38&&GetWorld()->GetRealTimeSeconds()-V->CheckClock<8.f)return;
                if(!Check(ReplyLine==Stage-38&&!L.HasNote(Reply)&&L.HasNote(Radio)!=Reverse,
                    TEXT("each of three captions follows the playing track")))return;
                V->CheckClock=GetWorld()->GetRealTimeSeconds();
                Shot(FString::Printf(TEXT("call-%d"),ReplyLine));Advance();return;
            }
            if(Stage==41)
            {
                if(ReplyLine>=0&&GetWorld()->GetRealTimeSeconds()-V->CheckClock<8.f)return;
                if(!Check(L.HasNote(Reply)&&L.HasNote(Radio)!=Reverse&&L.Stock[Cell]==(Reverse?2:1),
                    TEXT("public replay works before repair and after it")))return;
                if(Mix)
                {
                    FAudioDeviceHandle Mixer=GetWorld()->GetAudioDevice();
                    float Channels=0,Hz=0;
                    const auto& Samples=Mixer->StopRecording(nullptr,Channels,Hz);
                    double Squares=0.;float Peak=0;
                    for(float Value:Samples){Squares+=Value*Value;Peak=FMath::Max(Peak,FMath::Abs(Value));}
                    const double Rms=FMath::Sqrt(Squares/FMath::Max(1,Samples.Num()));
                    UE_LOG(LogTemp,Display,TEXT("WATCH_MIX frames=%d channels=%.0f hz=%.0f rms=%.6f peak=%.5f"),
                        Samples.Num(),Channels,Hz,Rms,Peak);
                    if(!Check(Hz>=22050&&Channels>=1&&Samples.Num()>Channels*Hz*14&&Rms>.0001&&Rms<.3&&Peak<.99f&&
                        FMath::IsFinite(Rms),TEXT("paused menu emits the complete exchange without clipping")))return;
                }
                if(Reverse){Tap(EKeys::X);Tap(EKeys::Enter);Tap(EKeys::X);}
                Advance();return;
            }
            if(Stage==42)
            {
                if(!Check(V->AcknowledgeReply()&&L.Journal==15&&L.Stock[Cell]==1&&WorkPending<0,
                    TEXT("one debit and journal completion through the desk")))return;
                Shot(TEXT("repaired-cabin"));Tap(EKeys::Enter);Tap(EKeys::N);Advance();return;
            }
            if(!Check(Page==EFogPage::Fabricate&&ReplyLine<0&&!PlaybackVoice.IsValid(),TEXT("changing pages stops a replay")))return;
            EndBench();return;
        }
        if(Elapsed>4.f)Check(false,TEXT("watch depot progress"));
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady){if(Elapsed>5)Check(false,TEXT("watch scene ready"));return;}
    auto& Me=Run->Player();
    auto& Log=S.Watch;
    const auto& D=Desk(S.MapId);
    const FString District=S.MapId?TEXT("east-"):TEXT("north-");
    auto Place=[&](FVector Feet,FRotator Facing)
    {
        auto* Move=Ch->GetCharacterMovement();Move->StopMovementImmediately();
        Ch->SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);SetControlRotation(Facing);
    };
    auto ToDesk=[&](double Dist=109.)
    {
        const auto Feet=D.Mount+D.Front()*Dist;
        Place(Feet,(D.Dial()-Feet-FVector(0,0,157)).Rotation());
    };
    if(Stage==0)
    {
        if(!Check(Run->WatchFixture&&Run->WatchDial&&Run->WatchMark&&Run->StopPlates[0]&&Run->StopPlates[1]&&Run->StopPlates[2]&&
            Run->WatchAudio.Num()==(S.MapId?6:5)&&Run->WatchAudio.FindRef(S.MapId?TEXT("answer"):TEXT("call"))->Duration<=CallSeconds&&
            !Run->Path.To(Ch->FootPoint(),D.Point(),true,false).IsEmpty(),TEXT("native props, audio, and a walkable path to the independent desk")))return;
        if(Phase==3)
        {
            if(!Check(Log.bCopied&&Log.bCalled&&S.Elapsed-Log.CalledAt>.1&&S.Elapsed-V->CheckClock<1.f&&
                S.Visitor==V->Expected&&!L.Journal&&!Run->WatchVoice,TEXT("resumed note, route and visitor without replay or early deposit")))return;
            Run->EndRound(EFogOutcome::Lost);Advance(15);return;
        }
        if(!Check(!S.bPractice&&!Log.bCalled&&!Log.bCopied&&!Run->HasLoad(Me)&&!Me.bHasPack,
            TEXT("empty arrival; no story items in the bag, safe, or hands")))return;
        if(Phase==7&&!Reverse){Advance(1);return;}
        Advance(2);return;
    }
    if(Stage==1)
    {
        if(Elapsed<.62f)return;
        if(!Check(Early(S)&&!S.bAnnounced&&S.SupplyWave==0&&S.Elapsed<5.f&&Run->SupplyLocation()==Stop(S.MapId,S.SupplySite).Drop,
            TEXT("private forecast for the actual first pad, without triggering the public event")))return;
        Shot(TEXT("first-forecast"));Advance(2);return;
    }
    if(Stage==2)
    {
        if(Phase==7&&!Reverse&&S.Elapsed<4.46f)return;
        Run->Track(1,Fog::East,true);
        if(!S.MapId)
        {
            // Deliberately leave 01 untouched. Any other marked cache works.
            Place(Run->Spot(1)+FVector(-10,92,0),FRotator(-22,-84,0));Advance(3);return;
        }
        ToDesk(268);Advance(6);return;
    }
    if(Stage==3)
    {
        if(!Check(Run->Near(Me)==1&&!Log.bCalled,TEXT("non-intro box can be the first real search")))return;
        Tap(EKeys::F);Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<.79f||Me.Activity==EFogActivity::Search)return;
        if(!Check(S.Cache(1)->bSearched&&!Log.bCalled,TEXT("quick search completes before broadcast")))return;
        Advance();return;
    }
    if(Stage==5)
    {
        if(Elapsed<.86f)return;
        if(!Check(Page==EFogPage::Transfer&&!Log.bCalled,TEXT("no call while comparing stock")))return;
        Tap(EKeys::G);Advance();return;
    }
    if(Stage==6)
    {
        if(Elapsed<1.f)return;
        if(!Check(Log.bCalled&&!Log.bCopied&&S.MarkNode==Fog::East&&Run->Objective()==Fog::East&&
            Page==EFogPage::Field,TEXT("recorded call without taking over the active exit route")))return;
        // Sample the actual tide transition without advancing rivals or this save.
        if(S.MapId)
        {
            if(!Check(IsValid(Run->WatchFloat),TEXT("east gauge available at pump gallery")))return;
            TGuardValue<float> Clock(S.Elapsed,27.9f);
            TGuardValue<float> CallAt(Log.CalledAt,27.f);
            TGuardValue<int32> Last(Log.LastPump,0);
            auto* Voice=Run->WatchVoice.Get();
            Run->TickWatch();
            const double Low=Run->WatchFloat->GetComponentLocation().Z;
            S.Elapsed=28.1f;Run->TickWatch();
            auto* Pump=Run->PumpSound.Get();
            if(FParse::Param(Cmd,TEXT("DeterministicAudio")))
            {
                if(!Check(IsValid(Pump)&&Pump->IsPlaying()&&Pump->GetSound()==Run->WatchAudio.FindRef(TEXT("sluice")),
                    TEXT("pump at change of flow plays on live mixer")))return;
                if(!Check(Pump->VolumeMultiplier>.0f&&Pump->VolumeMultiplier<=.0651f&&
                    IsValid(Voice)&&Voice->IsPlaying()&&Run->WatchVoice==Voice,
                    TEXT("pump is ducked under uninterrupted dispatch")))return;
            }
            S.Elapsed=35.f;Run->TickWatch();
            const double Half=Run->WatchFloat->GetComponentLocation().Z;
            S.Elapsed=42.f;Run->TickWatch();
            if(!Check(FMath::IsNearlyEqual(Half-Low,23.,.05)&&
                FMath::IsNearlyEqual(Run->WatchFloat->GetComponentLocation().Z-Low,46.,.05)&&Run->PumpSound==Pump,
                TEXT("east float follows low, half, high tide without restarting pump")))return;
        }
        if(S.MapId)Run->TickWatch();
        Shot(District+TEXT("radio"));Advance();return;
    }
    if(Stage==7){Tap(EKeys::M);Advance();return;}
    if(Stage==8)
    {
        if(!Check(Page==EFogPage::District&&CanMark(S,L),TEXT("recording can be rediscovered with audio muted")))return;
        Run->Track(0,D.Node,true);
        if(!Check(!Run->Hint.IsEmpty()&&Run->Objective()==D.Node&&S.MarkNode!=Fog::East,TEXT("single optional route replaces exit only on request")))return;
        Shot(District+TEXT("chart"));Advance();return;
    }
    if(Stage==9)
    {
        Tap(EKeys::M);
        Place(D.Mount-D.Front()*95,D.Front().Rotation());
        Advance();return;
    }
    if(Stage==10)
    {
        if(!Check(!Run->CanReachWatch(),TEXT("no recording from behind glazing")))return;
        if(S.MapId)
        {
            const FVector Walkway(3869,-1200,0);
            Place(Walkway,(FVector(3869,-1538,155)-Walkway-FVector(0,0,157)).Rotation());
            Advance(609);return;
        }
        ToDesk();Advance();return;
    }
    if(Stage==609)
    {
        if(Elapsed<.6f)return;
        Shot(TEXT("gallery-levels"));Advance(610);return;
    }
    if(Stage==610)
    {
        ToDesk();Advance(11);return;
    }
    if(Stage==11)
    {
        if(!Check(Run->CanReachWatch()&&Run->Near(Me)==-1&&Run->Prompt().StartsWith(TEXT("F"))&&!Me.bHasPack,
            TEXT("unarmed access, no collision with an existing station prompt")))return;
        if(FParse::Param(Cmd,TEXT("RidgeFocusCheck")))
        {
            auto* Bin=Run->Node(0);
            if(!Check(Bin&&!Bin->IsHidden(),TEXT("physical case available for device overlap")))return;
            const FVector Old=Bin->GetActorLocation();
            const auto View=GetControlRotation();
            Bin->SetActorLocation(Ch->FootPoint()+D.Front()*98.);
            const bool Read=Run->Near(Me)<0&&Run->Prompt()==Run->WatchPrompt();
            SetControlRotation(D.Front().Rotation());
            const bool Inspect=Run->Near(Me)==0&&Run->Prompt()!=Run->WatchPrompt();
            SetControlRotation(View);
            Bin->SetActorLocation(Old);
            if(!Check(Read&&Inspect&&Run->Near(Me)<0,TEXT("looking from a reachable device to a case and back selects one action")))return;
        }
        Shot(District+TEXT("device"));Tap(EKeys::F);Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<.56f)return;
        if(!Check(Me.Activity==EFogActivity::Transcribe&&!Log.bCopied&&Run->WatchMotion>.15f&&
            (!S.MapId||Run->WatchMark->IsVisible()),TEXT("physical transcription takes time and makes progress before interruption")))return;
        ToDesk(208.);Advance();return;
    }
    if(Stage==13)
    {
        if(!Check(Me.Activity==EFogActivity::None&&!Log.bCopied&&Run->WatchMotion==0&&!Run->WatchWork&&
            Run->WatchDial->GetComponentLocation().Equals(D.Dial(),.01)&&Ch->Pose.DeskReach==0&&
            (S.MapId?!Run->WatchMark->IsVisible():Run->WatchMark->GetForwardVector().Equals(-D.Front(),.01)),
            TEXT("walking away restores sheet, flap and arm, cancels foley with nothing deposited")))return;
        ToDesk(102.);Advance();return;
    }
    if(Stage==14){Tap(EKeys::F);Advance(16);return;}
    if(Stage==16)
    {
        if(Elapsed<.48f)return;
        if(!Check(Me.Activity==EFogActivity::Transcribe&&Run->WatchMotion>0,TEXT("mechanism moves while writing")))return;
        if(FParse::Param(Cmd,TEXT("DeterministicAudio"))&&!Check(IsValid(Run->WatchWork)&&Run->WatchWork->IsPlaying()&&
            Run->WatchWork->GetSound()==Run->WatchAudio.FindRef(S.MapId?TEXT("rub"):TEXT("tune")),
            TEXT("hand contact plays the matching physical sound on the live mixer")))return;
        Shot(District+TEXT("touch"));Advance();return;
    }
    if(Stage==17)
    {
        if(Elapsed<1.24f)return;
        const int Rev=L.Revision;const auto Stamp=L.Key();const auto Called=Log.CalledAt;
        Run->Use(0);Run->HearStation();
        if(!Check(Run->WatchMotion==1&&Run->WatchMark->IsVisible()&&!Run->WatchWork&&
            (S.MapId?Run->WatchDial->GetComponentLocation().Equals(D.Dial()+FVector(3,0,-7),.01):
                Run->WatchMark->GetForwardVector().Equals(D.Front(),.01)),
            TEXT("physical impression or fully reversed header persists after completing")))return;
        if(!Check(Log.bCopied&&Called==Log.CalledAt&&Rev==L.Revision&&L.Key()==Stamp&&Run->HasLoad(Me)&&
            Me.Cargo.IsEmpty()&&Me.Vault.IsEmpty()&&Me.Layout.IsEmpty()&&Me.Activity==EFogActivity::None&&
            !CanMark(S,L)&&!L.HasNote(Site(S.MapId)),TEXT("one digital note, no grid or cash, re-entry is idempotent")))return;
        Shot(District+TEXT("recorded"));Advance(611);return;
    }
    if(Stage==611)
    {
        if(Phase==1)
        {
            V->CheckClock=S.Elapsed;V->Expected=S.Visitor;
            Tap(EKeys::Tab);Advance(18);return;
        }
        // Use the portal side wall for cover. A stationary unarmoured operator
        // in the middle of the through-lane is an easy target for arriving rivals.
        // The introductory north trip opens the west home gate. Keep the
        // seven-second live hold and use the other end on subsequent trips.
        const bool HomeGate=Run->Open(Fog::West,Me);
        const int32 Gate=HomeGate?Fog::West:Fog::East;
        if(!Check(Run->Open(Gate,Me)&&Run->GateTime(Gate)==7.f,TEXT("a live freight gate is available for the full hold")))return;
        if(!S.MapId&&!HomeGate)
        {
            // Let the patrol at the coach clear before this unarmed transfer.
            // Leave the clock, agents, routes and required seven-second hold live.
            for(const auto& Rider:S.Runners)
            {
                if(!Rider.Id||!Rider.IsActive()||!Rider.Body.IsValid())continue;
                const auto Foot=Rider.Body->FootPoint();
                if(FVector::Dist2D(Foot,Run->Spot(Gate))<1750.)
                {
                    if(Elapsed>62.f)Check(false,TEXT("freight lane did not clear for the unarmed passenger"));
                    return;
                }
            }
        }
        Place(Run->Spot(Gate)+(HomeGate?FVector(-74,-103,0):FVector(74,-103,0)),FRotator(0,HomeGate?0:180,0));
        Ch->PressProne();Tap(EKeys::F);
        Advance(15);return;
    }
    if(Stage==18)
    {
        if(!Check(Page==EFogPage::Inventory&&S.Elapsed>V->CheckClock,TEXT("inventory shares the live raid clock")))return;
        V->CheckClock=S.Elapsed;Tap(EKeys::B);Advance();return;
    }
    if(Stage==19)
    {
        if(!Check(Page==EFogPage::Health&&S.Elapsed>V->CheckClock&&Log.bCopied,TEXT("health is a separate live page")))return;
        // Sample the clock when the key reaches the controller, not one input frame before.
        Phase=2;Hotkey(EKeys::F6);V->CheckClock=S.Elapsed;Advance(20);return;
    }
    if(Stage==15)
    {
        if(Run->ShowingLoss()&&Elapsed<6.f)return;
        if(Run->Ride.Showing()){if(Elapsed>25.f)Check(false,TEXT("departure returns to the result"));return;}
        if(!S.bEnded){if(Elapsed>12)Check(false,TEXT("normal extraction timer resolves the sortie"));return;}
        if(Phase!=3&&Me.Outcome!=EFogOutcome::Evacuated)
            UE_LOG(LogTemp,Display,TEXT("WATCH_LOSS hits=%d opponent=%d loss=%s"),S.AIHits,S.LastOpponent,*S.LossAt.ToString());
        const auto Digest=L.Key();
        if(!Check(Page==EFogPage::Resolve&&S.bSaved&&Log.bCopied&&L.HasNote(Site(S.MapId))==(Phase!=3)&&
            Me.Outcome==(Phase==3?EFogOutcome::Lost:EFogOutcome::Evacuated)&&Run->Settle()&&Digest==L.Key(),
            TEXT("only a successful return files the note, never pays twice")))return;
        if(Phase!=3)Shot(District+TEXT("filed"));
        Advance(21);return;
    }
    if(Stage==21){++Phase;Tap(EKeys::Enter);Advance();return;}
    if(Elapsed>5)Check(false,TEXT("watch field progress"));
}
#endif
