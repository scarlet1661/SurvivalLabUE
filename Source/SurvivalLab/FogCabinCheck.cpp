#include "FogCabin.h"
#include "FogParty.h"
#include "FogOrigin.h"
#include "FogSun.h"
#include "ClinicBody.h"
#include "Components/SpotLightComponent.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "FogCabinStores.h"
#include "FogCabinLayout.h"
#include "FogPointerCheck.h"
#include "FogShotFX.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Camera/PlayerCameraManager.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "FogRecord.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "SkeletalRenderPublic.h"
#include "FogBerthCheck.h"
#endif
void ARidgeController::CabinBench()
{
    auto* V=Voyage();auto* Ch=Runner();auto* Room=Quarters.Get();
    if(!bTesting||!V||!Ch||bChangingWorld||Stage==9999||bStartDepot)return;
    auto Check=[&](bool Pass,const TCHAR* Detail)
    {
        Require(Pass,Detail);
        if(!Pass)
        {
            UE_LOG(LogTemp,Display,TEXT("CABIN_FAIL stage=%d page=%d local=%s target=%d view=%s"),Stage,int(Page),
                *(Ch->FootPoint()-(Room?Room->GetActorLocation():FVector::ZeroVector)).ToString(),Room?Room->Target():-1,*GetControlRotation().ToString());
            EndBench();
        }
        return Pass;
    };
    auto Shot=[&](const TCHAR* File){if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(File);};
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeReceiptCheck")))
    {
#include "FogReceiptCheck.inl"
        return;
    }
    auto HasLayer=[](const AActor* HostActor,FName ModelName,const FVector& Offset)
    {
        int Found=0;
        for(auto* Piece:HostActor->GetComponents())
        {
            auto* Model=Cast<UStaticMeshComponent>(Piece);
            if(!Model||!Model->GetStaticMesh()||Model->GetStaticMesh()->GetFName()!=ModelName)continue;
            if(!Model->IsRegistered()||!Model->IsVisible()||Model->IsCollisionEnabled()||
               !Model->GetRelativeTransform().Equals(FTransform(Offset),.01))return false;
            ++Found;
        }
        return Found==1;
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeLaneCheck"))){LaneBench();return;}
    if(Elapsed<.15f)return;
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmark")))
    {
        if(Room)Room->BookmarkBench();else Check(false,TEXT("bookmark uses live cabin"));
        return;
    }
    if(V->Phase==200)
    {
        auto* Session=Fog();
        if(!Session||!Session->bReady||Session->R().Runners.IsEmpty()){if(Overall>20.f)Check(false,TEXT("raid entry after deck"));return;}
        const auto& W=Session->Player();
        if(!Check(W.bEquipped&&W.Charge==30&&W.Worn.Assigned(FogStore::Box)==1&&W.Condition.Food>98&&
           W.Condition.Sim.S.Water>98&&!V->Round.bPractice,TEXT("same actor in live raid receives one ration and one ammo packet with chosen rifle")))return;
        if(!Check(W.Worn.Rank[FogStore::OtherPrimary]!=0,TEXT("second primary actually entered the same raid")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBlurryLoss")))
        {
            auto& Condition=Session->Player().Condition;
            if(!Check(Condition.Sim.S.Blur()==0.,TEXT("new raid after training starts clear")))return;
            Condition.Hit(FFogBodyState::Head,18,false);
            Ch->Clinical->ProjectMobility(Condition.Sim.S);
            FMinimalViewInfo Injured;
            Ch->CalcCamera(0.f,Injured);
            if(!Check(Injured.PostProcessSettings.bOverride_DepthOfFieldFocalDistance&&
                Condition.Sim.S.Alive(),TEXT("loss starts with a blurred lens")))return;
        }
        Session->EndRound(EFogOutcome::Lost);
        if(!Check(V->Round.bSaved&&V->Round.bEnded&&Session->ShowingLoss(),TEXT("death settles before the fall")))return;
        V->Expected=V->Ledger.Revision;V->SampleCount=V->Ledger.Credits;
        V->Phase=201;Advance();return;
    }
    if(V->Phase==201)
    {
        auto* Session=Fog();
        if(!Session||Page!=EFogPage::Resolve){Check(false,TEXT("death still on the report route"));return;}
        if(Elapsed>7.f){Check(false,TEXT("death sequence hands off to the report"));return;}
        if(Session->ShowingLoss()||Session->ReportAge()<1.06f)return;
        Shot(TEXT("cabin-loss-two-guns"));
        V->Phase=202;Advance();return;
    }
    if(V->Phase==202)
    {
        Hotkey(EKeys::Enter);
        if(!Check(bChangingWorld&&V->bWakeInBerth,TEXT("return after death arms one wake on board")))return;
        V->Phase=203;return;
    }
    if(!Room||!Room->bReady){Check(false,TEXT("cabin shell, living area, sea and door loaded"));return;}
    if(V->Phase==203)
    {
        if(!bObserved&&Room->RestTime>.35f)
        {
            if(!Check(Room->Resting()&&Room->bAfterLoss&&!V->bWakeInBerth&&Ch->Pose.Recline>.97f,
                TEXT("wake first opens with the actual actor lying down")))return;
            Shot(TEXT("cabin-wake"));bObserved=true;
        }
        if(Room->Resting()&&Elapsed<4.f)return;
        const auto& WakeLens=PlayerCameraManager->GetCameraCacheView().PostProcessSettings;
        if(!Check(!WakeLens.bOverride_DepthOfFieldFocalDistance&&!WakeLens.bOverride_DepthOfFieldFstop&&
            !WakeLens.bOverride_DepthOfFieldDepthBlurAmount&&!WakeLens.bOverride_DepthOfFieldDepthBlurRadius,
            TEXT("cabin wake releases the previous raid lens")))return;
        if(!Check(bObserved&&!Room->Resting()&&Room->Panel==ECabinPage::Room&&Ch->Pose.Recline<0.f&&
            !bMenu&&!V->bWakeInBerth&&V->Ledger.Revision==V->Expected&&V->Ledger.Credits==V->SampleCount&&
            V->Ledger.Cabin.Stress>0&&!V->Selected.Rank[FogStore::Primary]&&!V->Selected.Rank[FogStore::OtherPrimary],
            TEXT("return restores control without undoing losses, paying twice or granting rest")))return;
        EndBench();return;
    }
    const bool Mixing=FParse::Param(FCommandLine::Get(),TEXT("RidgeLineMix"));
    auto Device=GetWorld()->GetAudioDevice();
    if(Mixing&&(!Device||!Device->IsNonRealtime())){Check(false,TEXT("the scene probe requires an isolated mixer"));return;}
    auto BeginMix=[&](){Device->StartRecording(nullptr,2.f);};
    auto ReadMix=[&](const TCHAR* Key,bool Muted)
    {
        float Channels=0,Hz=0;
        const auto& Buffer=Device->StopRecording(nullptr,Channels,Hz);
        double Energy=0;
        float Peak=0;
        for(float X:Buffer){Energy+=double(X)*X;Peak=FMath::Max(Peak,FMath::Abs(X));}
        const auto Rms=FMath::Sqrt(Energy/FMath::Max(1,Buffer.Num()));
        // Measure the two drive harmonics in the actual stereo master.
        auto Tone=[&](double Frequency)
        {
            if(Hz<=0||Channels!=2||Buffer.Num()<2)return 0.;
            const int Frames=Buffer.Num()/2;
            const double Step=2.*PI*Frequency/Hz;
            double X=0.,Y=0.;
            for(int I=0;I<Frames;++I)
            {
                const double Center=.5*(Buffer[2*I]+Buffer[2*I+1]);
                X+=Center*FMath::Cos(I*Step);Y+=Center*FMath::Sin(I*Step);
            }
            return 2.*FMath::Sqrt(X*X+Y*Y)/Frames;
        };
        const double Motor=Tone(58.)+Tone(116.);
        UE_LOG(LogTemp,Display,TEXT("CABIN_MIX %s %.0f Hz rms %.7f peak %.6f motor %.7f ship %.5f sea %.5f"),
            Key,Hz,Rms,Peak,Motor,Room->InsideGain,Room->WaterGain);
        if(Stage==0&&!Check(Motor>.0005,TEXT("mechanical low hum reaches the cabin mix")))return false;
        return Check(Channels==2&&Hz>=32000&&Buffer.Num()>.36f*Hz*Channels&&FMath::IsFinite(Rms)&&Peak<.98f&&
            (Muted?Peak<.00002f:Rms>.00012),Key);
    };
    if(Mixing&&Stage==401)
    {
        if(Elapsed<.35f)return;
        BeginMix();Room->PlayFitting(TEXT("hatch"),.15f);Advance(402);return;
    }
    if(Mixing&&Stage==402)
    {
        if(Elapsed<1.15f)return;
        if(!ReadMix(TEXT("ship and sliding door muted"),true))return;
        SetMix(KitPeak);Advance(1);return;
    }
    const auto Base=Room->GetActorLocation();
    const auto Feet=Ch->FootPoint()-Base;
    auto* Move=Ch->GetCharacterMovement();
    using namespace CabinStock;
    const int Gun=FogStore::Kind(FogStore::Primary,1);
    const int Jacket=FogStore::Kind(FogStore::Vest,1);
    const int Small=FogStore::Sidearms;
    FFogSpec Scuffed;
    Scuffed.Wear=7;Scuffed.Front.Rank=2;Scuffed.Front.Wear=11;
    FFogSpec Built;
    Built.Grip=2;Built.Sight=1;Built.Butt=1;
    auto& L=V->Ledger;
    auto& LockerSave=L.Cabin;
    const bool Reading=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
#include "FogSortProbe.inl"
#include "FogCabinWayfinding.inl"
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFirstHelp")))
    {
        using namespace FogProbe;
        if(Elapsed<(Stage==0?.95f:.29f))return;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&Room->Inside()&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated on-board guide")))return;
        auto Tap=[&](FKey K)
        {
            const auto* B=H->Buttons.FindByPredicate([&](const auto& A){return A.Key==K;});
            if(!Check(B&&B->Size.X>=80,TEXT("review control remains visible")))return false;
            const auto P=FVector2D(H->Left,H->Top)+(B->P+B->Size*.5)*H->Scale;
            return Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
                TEXT("guide handles the viewport click"));
        };
        static FString Profile;
        auto Tag=[&](){return PersonalStory?PersonalStory->Identity.ToString()+PersonalStory->Alias+PersonalStory->Signal():FString(TEXT("guest"));};
        if(Stage==0)
        {
            Profile=Tag();
            if(!Check(Page==EFogPage::Field&&Reading!=bDepartureHints&&FirstSteps.Learned==0,TEXT("fresh or cold-skipped steps, no forged completions")))return;
            V->Expected=L.Revision;
            Hotkey(EKeys::Escape);Advance();return;
        }
        if(Stage==1)
        {
            if(!Check(Page==EFogPage::Depot&&(Reading?FirstSteps.LastLine.IsEmpty():FirstSteps.LastLine.Contains(TEXT("4"))),
                TEXT("first issue tip at registration only, cold skip starts quiet")))return;
            Shot(Reading?TEXT("06-hidden"):TEXT("01-issue"));
            if(Tap(EKeys::F1))Advance();
            return;
        }
        if(Stage==2)
        {
            if(!Check(FirstSteps.bGuide&&L.Revision==V->Expected&&!bChangingWorld,TEXT("replay remains available without leaving action desk")))return;
            Shot(Reading?TEXT("07-revisit"):TEXT("02-review"));
            if(Tap(EKeys::Home))Advance();
            return;
        }
        if(Stage==3)
        {
            if(!Check(bDepartureHints==Reading&&FirstSteps.bGuide,TEXT("hide and restore in the guide")))return;
            if(Tap(EKeys::Escape))Advance();
            return;
        }
        if(Stage==4)
        {
            if(!Check(!FirstSteps.bGuide&&FirstSteps.Learned==0&&Page==EFogPage::Depot&&Tag()==Profile&&L.Revision==V->Expected&&
                FirstSteps.LastLine.IsEmpty()!=Reading,TEXT("guide back returns once, registration and identity remain unchanged")))return;
            if(!Reading){EndBench();return;}
            V->bPractice=false;V->Module=0;L.Modules[0]=0;
            Advance();return;
        }
        if(Stage==5)
        {
            if(!Check(FirstSteps.bMissing&&FirstSteps.LastLine.StartsWith(TEXT("R ")),TEXT("missing component points directly to the preset")))return;
            Shot(TEXT("08-repair"));Advance(91);return;
        }
        if(Stage==91){Hotkey(EKeys::R);Advance(6);return;}
        if(Stage==6)
        {
            if(!Check(Page==EFogPage::Presets,TEXT("recommendation opens the actual preset screen")))return;
            Hotkey(EKeys::Enter);Hotkey(EKeys::Escape);Advance();return;
        }
        if(Stage==7)
        {
            if(!Check(Page==EFogPage::Depot&&V->Module<0&&!FirstSteps.bMissing&&V->Report.Contains(TEXT("已卸下"))&&L.Revision==V->Expected,
                TEXT("after removing missing component the next valid action returns")))return;
            // Old progress without a guide section: do not erase or reissue anything.
            L.Expeditions=4;L.Returns=3;V->Report.Reset();
            Advance();return;
        }
        Require(FirstSteps.LastLine.IsEmpty()&&Tag()==Profile&&!bChangingWorld&&L.Revision==V->Expected&&L.Expeditions==4&&L.Returns==3,
            TEXT("returning player does not see first-fit advice"));
        Shot(TEXT("09-seasoned"));EndBench();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeDestinations")))
    {
        using namespace FogProbe;
        if(Elapsed<.32f)return;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        auto* Team=UFogParty::Get(GetWorld());
        if(!H||!Team||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||
           !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
        {Check(false,TEXT("isolated destination preview only"));return;}
        auto& Field=Room->Reach;
        auto Tap=[&](FKey K)
        {
            const auto* B=H->Buttons.FindByPredicate([&](const auto& A){return A.Key==K;});
            if(!Check(B&&B->Size.X>110&&B->Size.Y>34,TEXT("destination or exit has a public target")))return false;
            const auto P=FVector2D(H->Left,H->Top)+(B->P+B->Size*.5)*H->Scale;
            return Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
                TEXT("scene viewport consumes actual press and release"));
        };
        auto Here=[&](){return Page==EFogPage::Field&&Room->Inside()&&Room->Panel==ECabinPage::Room&&
            !Field.Active()&&!Team->bChoose&&!bMenu;};
        auto LiveBase=[&]()
        {
            return Field.Active()&&Field.bValid&&Field.Site.Active()==Reading&&
                (Reading?Field.Here(*Room)==L.Camp.Lot:Field.Book.Mine(FogReach::Member(*this))<0);
        };
        auto Dock=[&]()
        {
            for(FKey Key:{EKeys::Escape,EKeys::Tab,EKeys::F3,EKeys::L,EKeys::Y,EKeys::Five,EKeys::I})
                if(!H->Buttons.ContainsByPredicate([&](const auto& B){return B.Key==Key&&B.Size.X>110&&B.Size.Y>34;}))return false;
            return true;
        };
        switch(Stage)
        {
        case 4000:
            if(Elapsed<10.1f)return;
            if(!Check(Here()&&Dock()&&Room->Target()!=4,TEXT("persistent shortcuts away from radio after ten seconds")))return;
            Shot(TEXT("room-idle"));break;
        case 4001:
            // The bench normally disables capture. Exercise the routed captured
            // branch without grabbing the desktop cursor or changing window focus.
            bCaptured=true;
            Hotkey(EKeys::LeftMouseButton);
            if(!Check(Here(),TEXT("captured click never activates a stale destination")))return;
            bCaptured=true;
            Hotkey(EKeys::Escape);break;
        case 4002:
            if(!Check(Page==EFogPage::Depot&&!bCaptured,TEXT("one Escape opens the desk from free look")))return;
            Hotkey(EKeys::Escape);break;
        case 4003:
            if(!Check(Here()&&Dock()&&FVector::Dist(ProbeOrigin,Ch->GetActorLocation())<2.,TEXT("return to same bunk without walking")))return;
            if(!Tap(EKeys::Escape))return;break;
        case 4004:
            if(!Check(Page==EFogPage::Depot,TEXT("compass click lands on preparation")))return;
            Hotkey(EKeys::Escape);break;
        case 4005:if(!Tap(EKeys::F3))return;break;
        case 4006:
            if(!Check(PersonalVitals&&Page==EFogPage::Field,TEXT("personal button opens only the personal card")))return;
            Hotkey(EKeys::Escape);break;
        case 4007:
            if(!Check(!PersonalVitals&&Here(),TEXT("back from card does not open the desk")))return;
            if(!Tap(EKeys::Tab))return;break;
        case 4008:
            if(!Check(Room->Panel==ECabinPage::Drawer&&Room->Site==Locker,TEXT("locker button reaches the physical locker")))return;
            Shot(TEXT("dock-locker"));break;
        case 4009:if(!Tap(EKeys::F4))return;break;
        case 4010:
            if(!Check(Page==EFogPage::Depot,TEXT("single click from locker to preparation")))return;
            Hotkey(EKeys::Escape);
            Room->Show(ECabinPage::Passage);Hotkey(EKeys::One);break;
        case 4011:
            if(!Check(Room->Panel==ECabinPage::Deck,TEXT("passage leads to embarkation choices")))return;
            Shot(TEXT("dock-passage"));break;
        case 4012:if(!Tap(EKeys::F4))return;break;
        case 4013:
            if(!Check(Page==EFogPage::Depot&&L.Revision==V->Expected&&L.Credits==V->SampleCount,
                TEXT("deck shortcut never buys a ride or updates storage")))return;
            Hotkey(EKeys::Escape);break;
        case 4014:if(!Tap(EKeys::K))return;break;
        case 4015:
            if(!Check(PersonalStory&&PersonalStory->Active(),TEXT("optional identity entry opens from the room")))return;
            Hotkey(EKeys::End);break;
        case 4016:
            if(!Check(!PersonalStory->Active()&&Here(),TEXT("postponing optional history returns to the same room")))return;
            if(!Tap(EKeys::Y))return;break;
        case 4017:
            if(!Check(NewsAt>=0&&bReplaying,TEXT("room news button replays the bulletin")))return;
            Hotkey(EKeys::Escape);break;
        case 4018:
            if(!Check(NewsAt<0&&Here()&&Dock()&&L.Revision==V->Expected,TEXT("replay leaves all navigation and inventory intact")))return;
            if(!Tap(EKeys::O))return;break;
        case 4019:
            if(!Check(Page==EFogPage::Itinerary&&PanelReturn==EFogPage::Depot&&PreviewField==V->MapId,
                TEXT("first trip can be previewed from the bunk")))return;
            if(!bObserved&&FParse::Param(FCommandLine::Get(),TEXT("RidgeSheet")))
            {
                Shot(TEXT("itinerary"));bObserved=true;return;
            }
            Hotkey(EKeys::Right);Hotkey(EKeys::Escape);break;
        case 4020:
            if(!Check(Page==EFogPage::Depot&&V->MapId==0&&L.Credits==V->SampleCount&&L.Revision==V->Expected,
                TEXT("return to fitting without changing the expedition")))return;
            Hotkey(EKeys::Escape);break;
        case 4021:
            if(!Check(Here()&&Room->Target()!=4&&FVector::Dist(ProbeOrigin,Ch->GetActorLocation())<2.,
                TEXT("trip cancel stays in the same room without radio interaction")))return;
            if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeSheet"))){Advance(1);return;}
            Room->Show(ECabinPage::Passage);Hotkey(EKeys::Four);break;
        case 4022:
            if(!Check(Room->Panel==ECabinPage::Mess,TEXT("barracks sheet from passage")))return;
            Shot(TEXT("barracks"));break;
        case 4023:
            Hotkey(EKeys::Escape);Room->Show(ECabinPage::Berth);break;
        case 4024:
            if(!Check(Room->Panel==ECabinPage::Berth,TEXT("rest sheet ready before confirmation")))return;
            Shot(TEXT("berth"));break;
        case 4025:
            Hotkey(EKeys::Escape);
            if(!Check(Here()&&L.Revision==V->Expected,TEXT("no rest or meal confirmed when inspecting")))return;
            Advance(1);return;
        case 0:
            if(Elapsed<1.f)return;
            if(!Check(Here()&&Dock(),TEXT("all room shortcuts present at first rendered entry")))return;
            if(!Check(Here()&&L.Camp.Pitched()==Reading&&!V->Suspended(),TEXT("matching cabin, tent and isolated profile")))return;
            V->Expected=L.Revision;V->SampleCount=L.Credits;Hotkey(EKeys::L);
            if(!Reading)
            {
                ProbeOrigin=Ch->GetActorLocation();
                Shot(TEXT("room-arrival"));Advance(4000);return;
            }
            break;
        case 1:Shot(TEXT("cabin"));break;
        case 2:if(!Tap(EKeys::I))return;break;
        case 3:
            if(!Check(Team->bChoose&&!Team->Active()&&Page==EFogPage::Depot&&Room->bPartyFromCabin,
                TEXT("from room to existing LAN chooser with no host launched")))return;
            Shot(TEXT("party"));break;
        case 4:if(!Tap(EKeys::Escape))return;break;
        case 5:
            if(!Check(Here()&&!Room->bPartyFromCabin,TEXT("back to the same quarters")))return;
            Hotkey(EKeys::L);break;
        case 6:if(!Tap(EKeys::Five))return;break;
        case 7:
            if(!Check(LiveBase()&&!Field.bFromDepot,TEXT("direct cabin visit, no extra claim or tent")))return;
            Shot(TEXT("land"));break;
        case 8:Hotkey(EKeys::G);
            if(!Check(Here(),TEXT("G returns cabin shortcut to cabin")))return;
            Hotkey(EKeys::Escape);break;
        case 9:Shot(TEXT("departure"));break;
        case 10:if(!Tap(EKeys::Five))return;break;
        case 11:
            if(!Check(LiveBase()&&Field.bFromDepot&&Page==EFogPage::Field&&!bFitDrag,
                TEXT("direct departure view to outdoor lot without spinning the preview")))return;
            Hotkey(EKeys::M);break;
        case 12:if(!Tap(EKeys::G))return;break;
        case 13:
            if(!Check(!Field.Active()&&Page==EFogPage::Depot,TEXT("map return goes back to action desk")))return;
            if(!Tap(EKeys::I))return;
            break;
        case 14:
            if(!Check(Team->bChoose&&!Team->Active()&&!Room->bPartyFromCabin,TEXT("party from departure is selection only")))return;
            Hotkey(EKeys::Escape);
            if(!Check(!Team->bChoose&&Page==EFogPage::Depot,TEXT("escape returns to action desk")))return;
            V->Round.bStarted=V->Round.bAway=true;V->Round.bEnded=false;
            break;
        case 15:Shot(TEXT("suspended"));break;
        case 16:if(!Tap(EKeys::Five))return;break;
        case 17:
            if(!Check(!Field.Active()&&V->Report.Contains(TEXT("暂存"))&&V->Suspended(),
                TEXT("a suspended run explains why the camp is unavailable")))return;
            V->Report.Reset();
            if(!Tap(EKeys::I))return;
            break;
        case 18:
            if(!Check(!Team->bChoose&&Page==EFogPage::Depot&&V->Report.Contains(TEXT("暂存")),
                TEXT("a suspended run explains why LAN is unavailable")))return;
            Hotkey(EKeys::Escape);Hotkey(EKeys::I);Hotkey(EKeys::Five);
            if(!Check(Here()&&Room->Hint.Contains(TEXT("暂存"))&&V->Suspended(),TEXT("both cabin shortcuts guard a suspended run")))return;
            Hotkey(EKeys::E);
            if(!Check(Here()&&Room->Hint.Contains(TEXT("暂存"))&&V->Suspended(),TEXT("suspended equipment stays locked in quarters")))return;
            V->Round.bStarted=V->Round.bAway=false;
            if(!Check(L.Credits==V->SampleCount&&L.Revision==V->Expected&&L.Camp.Pitched()==Reading&&
                !Team->Active()&&!bChangingWorld,TEXT("no fee, save, camp, network or deployment side effects")))return;
            EndBench();return;
        }
        Advance();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeEscapeView")))
    {
        auto* Client=GetWorld()->GetGameViewport();
        auto* View=Client?Client->GetGameViewport():nullptr;
        if(Stage==0)
        {
            if(Elapsed<.6f)return;
            if(!Check(View&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&Room->Inside()&&
                Page==EFogPage::Field&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                TEXT("dedicated offscreen cabin viewport with an isolated profile")))return;
            UE_LOG(LogTemp,Display,TEXT("RIDGE_ESC PIE=%d client=%s"),int(GetWorld()->WorldType==EWorldType::PIE),
                *Client->GetClass()->GetName());
            V->Expected=L.Revision;
        }
        // Go through the actual scene viewport. A controller Hotkey call
        // bypasses the editor's Stop Play Session binding entirely.
        if(!View){Check(false,TEXT("game viewport stays alive"));return;}
        const auto Bounds=FGeometry::MakeRoot(FVector2f(View->GetSizeXY()),FSlateLayoutTransform());
        const auto Esc=[&](bool Press,bool Repeat=false)
        {
            const FKeyEvent Event(EKeys::Escape,FModifierKeysState(),0u,Repeat,0,27);
            if(Press)View->OnKeyDown(Bounds,Event);
            else View->OnKeyUp(Bounds,Event);
        };
        if(Stage==0){Esc(true);Advance();return;}
        if(Stage==1)
        {
            if(!Check(Page==EFogPage::Depot&&!bCaptured,TEXT("viewport Escape releases input and opens action desk")))return;
            Esc(true,true);Advance();return;
        }
        if(Stage==2)
        {
            if(!Check(Page==EFogPage::Depot,TEXT("holding Escape does not bounce between pages")))return;
            Esc(false);Hotkey(EKeys::P);Hotkey(EKeys::Home);
            if(!Check(Page==EFogPage::ExitGame,TEXT("explicit Exit command opens the confirmation")))return;
            Advance();return;
        }
        if(Stage==3){Shot(TEXT("escape-confirm"));Esc(true);Advance();return;}
        if(Stage==4)
        {
            if(!Check(Page==EFogPage::Settings,TEXT("Escape cancels exit and leaves settings open")))return;
            Esc(false);Advance();return;
        }
        if(Stage==5||Stage==7||Stage==9){Esc(true);Advance();return;}
        if(Stage==6||Stage==8)
        {
            if(!Check(Stage==6?Page==EFogPage::Depot:Page==EFogPage::Field&&Room->Inside(),
                TEXT("one press returns exactly one page")))return;
            Esc(false);
            if(Stage==8)Hotkey(EKeys::Tab);
            Advance();return;
        }
        Esc(false);
        Check(Room->Panel==ECabinPage::Room&&Page==EFogPage::Field&&L.Revision==V->Expected&&!bChangingWorld,
            TEXT("last Escape closes the locker without quitting or changing the save"));
        EndBench();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnView")))
    {
        if(Stage==0)
        {
            if(Elapsed<1.f)return;
            if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&Room->Inside()&&
                Page==EFogPage::Field&&V->Selected.Empty(),TEXT("isolated stationary turn in cabin")))return;
            Ch->IdleOffset=-GetWorld()->GetRealTimeSeconds();
            Hotkey(EKeys::Escape);Advance(240);return;
        }
        TurnBench(true);return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeReadyView")))
    {
        // Exercise the actual front-page mannequin on an isolated profile.
        // Vary only the unsaved fitting selection, never the stored loadout.
        struct FKit {int Rifle,Short,Armor;};
        constexpr FKit Kits[]={{0,1,0},{0,2,3},{1,1,3},{2,0,0},{3,2,2},{0,2,2},{0,0,0}};
        if(Stage==0)
        {
            if(Elapsed<1.f)return;
            if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&Room->Inside()&&
                Page==EFogPage::Field&&V->Selected.Empty(),TEXT("fitting review starts in a separate cabin")))return;
            V->Expected=L.Revision;
            Hotkey(EKeys::Escape);Subtest=0;Advance();return;
        }
        if(Stage==4)
        {
            Hotkey(EKeys::Escape);
            Require(Page==EFogPage::Field&&!Ch->UsingSidearm()&&!Ch->bFitting,
                TEXT("leaving the preview restores the unarmed cabin character"));
            Require(V->Selected.Empty()&&L.Revision==V->Expected&&Subtest==UE_ARRAY_COUNT(Kits),
                TEXT("completed fitting low ready review"));
            EndBench();return;
        }
        if(Stage>=6&&Stage<=9)
        {
            // Keep the normal cabin lens and the same breathing phase. Let
            // the planted feet finish each turn before sampling the new view.
            auto* Figure=Ch->GetMesh();
            const FVector CameraAt=PlayerCameraManager->GetCameraLocation();
            const float Lens=PlayerCameraManager->GetFOVAngle();
            const float Azimuth=(CameraAt-Figure->GetComponentLocation()).Rotation().Yaw;
            if(Stage==6)
            {
                ProbeOrigin=CameraAt;ClockProbe=Lens;FitYaw=-Azimuth;
                Advance();return;
            }
            if(Elapsed<1.25f)return;
            Ch->IdleOffset=1.5f-GetWorld()->GetRealTimeSeconds();
            Ch->TickFitting();
            const auto InFigure=Figure->GetComponentTransform().Inverse();
            const auto AtJoint=[&](FName Key){return InFigure.TransformPosition(Figure->GetSocketLocation(Key));};
            const auto Hips=AtJoint(TEXT("Pelvis")),Skull=AtJoint(TEXT("Head"));
            const auto UpperL=AtJoint(TEXT("Arm_L")),UpperR=AtJoint(TEXT("Arm_R"));
            const auto WristL=AtJoint(TEXT("Hand_L")),WristR=AtJoint(TEXT("Hand_R"));
            const double Span=FVector::Distance(UpperL,UpperR);
            const double ViewYaw=FRotator::NormalizeAxis(Azimuth-Figure->GetComponentRotation().Yaw);
            Require(CameraAt.Equals(ProbeOrigin,.01)&&FMath::Abs(Lens-ClockProbe)<.01&&
                FMath::Abs(FMath::FindDeltaAngleDegrees(ViewYaw,90.*(Stage-7)))<.1&&
                FMath::Abs(Ch->Pose.IdleTime-1.5f)<.01f,TEXT("same cabin lens, mark and breath at each quarter turn"));
            if(Stage==7)
            {
                const auto& Ref=Figure->GetSkinnedAsset()->GetRefSkeleton();
                auto Bind=Ref.GetRefBonePose();
                for(int32 J=1;J<Bind.Num();++J)Bind[J]*=Bind[Ref.GetParentIndex(J)];
                double MirrorError=0;
                for(const TCHAR* Pair:{TEXT("Clavicle"),TEXT("Arm"),TEXT("Forearm"),TEXT("Hand"),
                    TEXT("Thigh"),TEXT("Shin"),TEXT("Foot"),TEXT("Ball")})
                {
                    const int32 A=Ref.FindBoneIndex(FName(*(FString(Pair)+TEXT("_L"))));
                    const int32 B=Ref.FindBoneIndex(FName(*(FString(Pair)+TEXT("_R"))));
                    if(!Check(Bind.IsValidIndex(A)&&Bind.IsValidIndex(B),TEXT("both sides of the rest chain exist")))return;
                    const FVector Mirrored=Bind[A].GetLocation()*FVector(1,-1,1);
                    MirrorError=FMath::Max(MirrorError,FVector::Distance(Mirrored,Bind[B].GetLocation()));
                }
                UE_LOG(LogTemp,Display,TEXT("PATROL_FORM reference_max_mirror_cm=%.4f"),MirrorError);
                Require(MirrorError<.1,TEXT("paired arm and leg pivots match in the reference skeleton"));
            }
            const auto Flex=[](FVector Upper,FVector Hinge,FVector End)
            {
                return FMath::RadiansToDegrees(FMath::Acos((Hinge-Upper).GetSafeNormal()|(End-Hinge).GetSafeNormal()));
            };
            const double BendL=Flex(UpperL,AtJoint(TEXT("Forearm_L")),WristL);
            const double BendR=Flex(UpperR,AtJoint(TEXT("Forearm_R")),WristR);
            UE_LOG(LogTemp,Display,TEXT("PATROL_FORM yaw=%.2f fov=%.3f span=%.2f flex=%.2f/%.2f head_hip=%s L=%s R=%s"),
                ViewYaw,Lens,Span,BendL,BendR,*(Skull-Hips).ToCompactString(),*(WristL-Hips).ToCompactString(),*(WristR-Hips).ToCompactString());
            Require(FMath::Min(BendL,BendR)>5&&FMath::Max(BendL,BendR)<41&&Skull.X>Hips.X&&Skull.X<Hips.X+6,
                TEXT("neither elbow locked, head over the body and just ahead of the belt"));
            Require(Span>29&&Span<48&&WristL.Y<Hips.Y-14&&WristR.Y>Hips.Y+14&&
                FMath::Max(WristL.Z,WristR.Z)<Hips.Z+4&&FMath::Abs(UpperL.Z-UpperR.Z)<5,
                TEXT("relaxed shoulders with both hands clear of the hips"));
            Shot(Stage==7?TEXT("form-front"):Stage==8?TEXT("form-side"):TEXT("form-back"));
            FitYaw+=90;Advance(Stage==9?4:Stage+1);return;
        }
        const auto [LongGun,ShortGun,Armor]=Kits[Subtest];
        if(Stage==1)
        {
            if(!Check(Page==EFogPage::Depot,TEXT("low ready on actual embarkation page")))return;
            V->Selected=FFogEquipment{};
            V->Selected.Rank[FogStore::Primary]=LongGun;
            V->Selected.Rank[FogStore::SideSlot]=ShortGun;
            V->Selected.Rank[FogStore::Vest]=V->Selected.Rank[FogStore::Rig]=V->Selected.Rank[FogStore::Pack]=Armor;
            FitYaw=0;
            SyncFitting();
            Ch->IdleOffset=1.f-GetWorld()->GetRealTimeSeconds();
            Advance();return;
        }
        if(Elapsed<.52f)return;
        auto* Body=Ch->GetMesh();
        const auto InBody=Body->GetComponentTransform().Inverse();
        const auto Joint=[&](FName Name){return InBody.TransformPosition(Body->GetSocketLocation(Name));};
        const bool Pistol=ShortGun&&!LongGun;
        const bool RifleVisible=Ch->LinkProp&&Ch->LinkProp->IsVisible();
        const bool PistolVisible=Ch->SideFrame&&Ch->SideFrame->IsVisible();
        const auto* WeaponMesh=LongGun?Ch->LinkProp.Get():Pistol?Ch->SideFrame.Get():nullptr;
        const FVector Hip=Joint(TEXT("Pelvis")),Right=Joint(TEXT("Hand_R"))-Hip,Left=Joint(TEXT("Hand_L"))-Hip;
        const auto Axis=WeaponMesh?InBody.TransformVectorNoScale(WeaponMesh->GetForwardVector()):FVector::ZeroVector;
        const float Pitch=Axis.Rotation().Pitch;
        UE_LOG(LogTemp,Display,TEXT("READY kit=%d view=%d rifle=%d pistol=%d seat=%s pitch=%.2f yaw=%.2f hip=%s R=%s L=%s"),
            Subtest,Stage,int(RifleVisible),Ch->Pose.Pistol,PistolVisible?*Ch->SideFrame->GetAttachSocketName().ToString():TEXT("none"),
            Pitch,Axis.Rotation().Yaw,*Hip.ToCompactString(),*Right.ToCompactString(),*Left.ToCompactString());
        Require(RifleVisible==bool(LongGun)&&PistolVisible==bool(ShortGun)&&Ch->Pose.Pistol==ShortGun&&
            (!ShortGun||Ch->SideFrame->GetAttachSocketName()==(Pistol?TEXT("Hand_R"):TEXT("Pelvis")))&&
            !Ch->bSideOut,TEXT("selected primary takes priority and only one pistol is worn"));
        if(LongGun||Pistol)
        {
            Require(Pitch<-24.f&&Pitch>-69.f&&Right.Z<32.&&Left.Z<32.&&Right.X>10.&&Left.X>10.,
                TEXT("muzzle below horizon and both wrists low in front of torso"));
            Require(Pistol?FVector::Dist(Right,Left)<18.:FVector::Dist(Right,Left)>19.,
                TEXT("pistol hands meet while the rifle has a separated support grip"));
            if(Pistol)Require(FMath::Max(Right.Z,Left.Z)<8.&&FMath::Min(Right.Z,Left.Z)>-6.,
                TEXT("both pistol wrists rest at belt level"));
        }
        else Require(Ch->Pose.SideDraw==0.f&&Ch->Pose.Carry==0.f,TEXT("empty hands after the last weapon is removed"));
        TakeFrame(FString::Printf(TEXT("ready-%d-%s"),Subtest,Stage==2?TEXT("front"):Stage==3?TEXT("side"):TEXT("back")));
        if(Stage==2)
        {
            ProbeOrigin=Hip;
            FitYaw=78;
            Ch->IdleOffset=8.5f-GetWorld()->GetRealTimeSeconds();
            Advance();return;
        }
        if(Stage==3)
        {
            Require(FMath::Abs(Hip.Y-ProbeOrigin.Y)>.6&&FMath::Abs(Hip.Y-ProbeOrigin.Y)<9.,
                TEXT("fitting idle transfers weight between planted feet"));
            FitYaw=180;Advance(5);return;
        }
        if(Subtest==5)
        {
            V->Selected.Pouches={FogStore::Rifle(0,0),FogStore::Supply(0,4,true)};
            const auto Pockets=V->Selected.PocketGrid();
            if(!Check(Pockets.Tiles.Num()==2&&V->BeginDeskPack(Pockets.Tiles[0],false,Pockets.Tiles[1],false),
                TEXT("start packing from the two physical rig items")))return;
            Ch->TickFitting();
            Require(!Ch->Pose.SideDraw&&Ch->SideFrame&&Ch->SideFrame->GetAttachSocketName()==TEXT("Pelvis"),
                TEXT("stow the preview pistol before handling loose rounds"));
            V->DeskPack={};
            Ch->TickFitting();
            Require(!V->DeskPack.Goal&&Ch->Pose.SideDraw==1.f&&Ch->SideFrame&&
                Ch->SideFrame->GetAttachSocketName()==TEXT("Hand_R")&&V->Selected.Pouches[1]==FogStore::Supply(0,4,true),
                TEXT("cancel quantity preview and resume the low hold without inventory changes"));
        }
        Advance(++Subtest<UE_ARRAY_COUNT(Kits)?1:6);return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBerthView")))
    {
#if WITH_EDITOR
        static RidgeTest::FBerthProbe Bed;
#endif
        if(Stage==0)
        {
            if(Elapsed<.55f)return;
#if WITH_EDITOR
            if(!Check(Bed.Init(Room),TEXT("upper berth carries only webbing and lower berth has actual pillow and cover")))return;
#endif
            SetControlRotation((Base+Cabin06::Interact[1].At-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==1)
        {
            Hotkey(EKeys::F);
            if(!Check(Room->Panel==ECabinPage::Berth,TEXT("F opens the lower bunk from the aisle")))return;
            L.Cabin.Stress=27;V->Expected=L.Revision;
            Hotkey(EKeys::F3);
            if(!Check(PersonalVitals&&PersonalVitals->Stress==27&&Room->Panel==ECabinPage::Berth&&
                L.Revision==V->Expected,TEXT("personal card shows 27 stress before rest without altering it")))return;
            Hotkey(EKeys::Escape);
            Hotkey(EKeys::Enter);
            if(!Check(Room->Resting()&&L.Cabin.Stress==0&&L.Revision==V->Expected+1,
                TEXT("rest clears pressure once and starts the body motion")))return;
            V->SampleCount=0;Subtest=0;Advance();return;
        }
        if(Stage==2)
        {
            const float T=Room->RestTime;
            const bool Film=FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
            if(Film)TakeFrame(FString::Printf(TEXT("rest-frame-%04d"),V->SampleCount++));
            if(T>=0.f)
            {
                const auto AtBone=[&](FName Joint){return Ch->GetMesh()->GetSocketLocation(Joint)-Base;};
                const auto Cranium=AtBone(TEXT("Head")),Seat=AtBone(TEXT("Pelvis"));
#if WITH_EDITOR
                if(T>.17f&&T<4.16f&&!Bed.Inspect(Ch->GetMesh(),Base,T,Ch->Pose.Recline))
                {Check(false,TEXT("sample the deformed body and both gloves over the lower berth"));return;}
#endif
                if(Cranium.Y<-106.&&Cranium.Z>126.)
                {
                    UE_LOG(LogTemp,Display,TEXT("BERTH_RAIL t=%.3f skull=%s"),T,*Cranium.ToString());
                    Check(false,TEXT("head clears the upper bed frame throughout"));return;
                }
                static constexpr float Samples[]={.21f,.43f,.69f,.94f,1.16f,1.38f,1.74f,2.5f,2.95f,3.51f,4.02f};
                if(Subtest<UE_ARRAY_COUNT(Samples)&&T>=Samples[Subtest])
                {
                    UE_LOG(LogTemp,Display,TEXT("BERTH_SAMPLE t=%.3f skull=%s hip=%s toes=%s palm=%s"),
                        T,*Cranium.ToString(),*Seat.ToString(),*AtBone(TEXT("Foot_L")).ToString(),*AtBone(TEXT("Hand_R")).ToString());
                    if(!Film)TakeFrame(FString::Printf(TEXT("berth-%02d"),Subtest));
                    ++Subtest;
                }
                if(!bObserved&&T>=1.75f)
                {
                    const auto OnBlanket=[](const FVector& Heel){return Heel.Z>=73.&&Heel.Z<=81.&&Heel.X>-21.&&Heel.X<1.;};
                    if(!Check(OnBlanket(AtBone(TEXT("Foot_L")))&&OnBlanket(AtBone(TEXT("Foot_R"))),
                        TEXT("both boots rest on the folded blanket")))return;
                    if(!Check(FVector::Dist(Cranium,{-157,-157,79})<10.&&FMath::Abs(Seat.Z-69.)<5&&
                        Ch->Pose.ShutEyes>.6f&&FVector::Dist2D(Feet,Cabin06::Interact[1].Stand)<2.,
                        TEXT("pillow supports sleeping head and the collision stays safely on deck")))return;
                    bObserved=true;
                }
                if(T>1.9f&&T<2.25f)Hotkey(EKeys::Tab);
                return;
            }
#if WITH_EDITOR
            if(!Check(Bed.Pass(),TEXT("palms brace on descent and ascent, pillow and blanket support the sleeper")))return;
#endif
            if(!Check(bObserved&&Subtest==11&&Page==EFogPage::Field&&Room->Panel==ECabinPage::Room&&
                !bMenu&&Ch->Pose.Recline<0&&L.Revision==V->Expected+1,TEXT("wake returns controls after one rest payment")))return;
            Room->Show(ECabinPage::Berth);Hotkey(EKeys::Enter);Advance();return;
        }
        if(Elapsed<.41f)return;
        Hotkey(EKeys::Escape);
        if(!Check(!Room->Resting()&&Room->Panel==ECabinPage::Room&&!bMenu&&L.Revision==V->Expected+1,
            TEXT("rest when already recovered is skippable and never writes twice")))return;
        EndBench();return;
    }
    auto CheckTools=[&]()
    {
        if(!Check(Room->DisplayStands.Num()==4,TEXT("one support under each selected exhibit")))return false;
        struct FTool { int Kind,Cell; const TCHAR* Name; const TCHAR* Support; };
        for(const auto& Item:{FTool{FogStore::Kind(FogStore::Helmet,2),2,TEXT("SM_Helmet2"),TEXT("SM_ExhibitHead06")},
            FTool{3,3,TEXT("SM_PrismCell"),TEXT("SM_ExhibitPrism06")},FTool{5,4,TEXT("SM_Porcelain"),TEXT("SM_ExhibitTray06")},
            FTool{6,5,TEXT("SM_DawnQuartz"),TEXT("SM_ExhibitTray06")}})
        {
            int Matches=0;
            for(const auto& Part:Room->Exhibits)
            {
                if(!Part||!Part->GetStaticMesh()||Part->GetStaticMesh()->GetName()!=Item.Name)continue;
                ++Matches;
                const FBox Box=Part->GetStaticMesh()->GetBoundingBox().TransformBy(Part->GetRelativeTransform());
                const FVector Center=Box.GetCenter(),Size=Box.GetSize();
                const FVector Site=Cabin06::Display[Item.Cell*2].At;
                const bool Helmet=Item.Cell==2;
                if(Item.Kind==6&&!Check(Part->GetRelativeTransform().TransformVectorNoScale(FVector::RightVector).Y>.99,
                    TEXT("thermal pack label faces the aisle")))return false;
                if(!Check(FMath::Abs(Center.X-Site.X-11.3)<.1&&FMath::Abs(Center.Y-Site.Y)<.1&&
                    Size.X<42.1&&Size.Y<23.1&&Box.Max.Z<Site.Z+35.1&&Box.Min.Z>Site.Z+(Helmet?2.:10.)&&
                    (Helmet||(Size.X>Size.Y&&Part->GetRelativeScale3D().Equals(FVector::OneVector,.001))),
                    TEXT("stock clears the rail and shelf above, with tools at original scale and facing across shelf")))return false;
                int Seats=0;
                for(const auto& Base:Room->DisplayStands)
                {
                    if(!Base||!Base->GetStaticMesh()||Base->GetStaticMesh()->GetName()!=Item.Support)continue;
                    const FBox Foot=Base->GetStaticMesh()->GetBoundingBox().TransformBy(Base->GetRelativeTransform());
                    if(FVector::Dist2D(Center,Foot.GetCenter())>.1)continue;
                    ++Seats;
                    const double Contact=Helmet?Box.Max.Z-.32:Box.Min.Z+(Item.Kind==3?1.11:0.);
                    if(!Check(FMath::Abs(Foot.Min.Z-Site.Z)<.1&&FMath::Abs(Foot.Max.Z-Contact)<.1&&
                        Foot.GetSize().X<=42.&&Foot.GetSize().Y<=23.&&Base->GetCollisionEnabled()==ECollisionEnabled::NoCollision,
                        TEXT("support on shelf matches helmet crown, instrument socket or padded feet")))return false;
                }
                if(!Check(Seats==1,TEXT("one physical mount at the same shelf location")))return false;
            }
            if(!Check(Matches==1&&LockerSave.Showcase.Contains(FFogTile{Item.Kind,Item.Cell}),
                TEXT("one placed utility tool per inventory record")))return false;
        }
        return true;
    };
    auto Recovered=[&]()
    {
        return Check(L.Valid()&&L.Placed()&&!V->bWriteBlocked&&V->Slot>=0&&L.Waiting()==0&&L.Wearing.Num()==0,
            TEXT("two-slot save readable without overflow or invented worn equipment"))&&
            Check(LockerSave.Racks.Num()==6&&LockerSave.Racks.Contains(FFogTile{Gun,5,false,Built})&&
                LockerSave.ShortA==1&&LockerSave.ShortA2==1&&LockerSave.ShortB1==1,
                TEXT("A and B hold distinct long weapons, variant parts and mixed drawers"))&&
            Check(LockerSave.Wardrobe.Contains(FFogTile{Jacket,1,false,Scuffed})&&L.HasPiece(Jacket,FFogSpec{})&&
                !L.HasPiece(Jacket,Scuffed)&&LockerSave.Showcase.Num()==4&&LockerSave.Showcase.Contains(FFogTile{FogStore::Kind(FogStore::Helmet,2),2})&&
                LockerSave.Locker.IsEmpty()&&L.Shelves.Contains(FFogTile{FogStore::RifleFull,1263,false})&&Contraband(L,L.Shelves)==30,
                TEXT("plate damage, one plain duplicate, magazine and display survive exactly once"))&&
            Check(Room->ExhibitRevision==L.Revision&&Room->Exhibits.Num()>=15,TEXT("cabin uses the actual occupied mounts on load"))&&CheckTools();
    };
    if(Reading&&Stage==72)
    {
        if(Elapsed<.64f)return;
        for(TActorIterator<AFogPoint> It(GetWorld());It;++It)
            if(It->NodeId>=Fog::FirstDrop&&!Check(false,TEXT("no range drop left in the cabin world")))return;
        if(!Check(!bChangingWorld&&Room->Inside()&&Room==Quarters.Get()&&!Fog()&&!Ch->TrialKit&&
            Ch->Pack()==Ch->Record()->Pack.Get()&&!Ch->bRangeSafe&&!Ch->bFieldRunner&&
            !Ch->Pack()->bSeparateHands&&(!Ch->LinkProp||!Ch->LinkProp->IsVisible())&&
            L.Revision==V->Expected,TEXT("unchanged training pack and no held weapon on return to cabin")))return;
        if(Mixing&&!Check(IsValid(Room->EngineBed)&&IsValid(Room->SeaBed)&&!IsValid(Ch->AmbientLoop),
            TEXT("cabin audio is restored after real range exit")))return;
        Room->Show(ECabinPage::Passage);Hotkey(EKeys::Two);Advance();return;
    }
    if(Reading&&Stage==73)
    {
        if(Elapsed<.92f)return;
        if(!Check(Fog()&&Fog()->Sighting()&&Fog()->Player().Charge==30&&Ch->TrialKit&&
            Ch->Pack()!=Ch->Record()->Pack.Get(),TEXT("second entrance borrows a clean, detached kit")))return;
        Hotkey(EKeys::J);Advance();return;
    }
    if(Reading&&Stage==74)
    {
        if(!Check(Fog()->Player().Charge==29,TEXT("second visit can fire immediately")))return;
        Hotkey(EKeys::R);Advance();return;
    }
    if(Reading&&Stage==75)
    {
        if(Elapsed<.66f)return;
        if(!Check(Fog()->Player().Activity==EFogActivity::Charge,TEXT("second visit has a live reload")))return;
        auto* Same=Ch;
        Hotkey(EKeys::F6);
        if(!Check(!bChangingWorld&&!Fog()&&Runner()==Same&&Room->Inside()&&!Ch->TrialKit&&Ch->Pose.ReloadPhase<0&&
            !Ch->bReturningMagazine,TEXT("F6 can leave mid-reload without restarting the level")))return;
        V->Phase=199;Advance();return;
    }
    if(Reading&&V->Phase==199)
    {
        if(Elapsed<.72f)return;
        if(!Check(!InFog()&&!Fog()&&Room->Inside()&&V->Selected.Rank[FogStore::Primary]==1&&
            V->Selected.Assigned(FogStore::RifleFull)==1&&L.Count(FogStore::RifleFull)==3&&
            V->Selected.Details[FogStore::OtherPrimary]==Built&&V->Selected.PlannedMagazine(FogStore::OtherPrimary)==INDEX_NONE&&
            L.Revision==V->Expected&&L.Expeditions==0&&L.Credits==1990&&LockerSave.Fed==1&&
            LockerSave.Issued==0&&!V->Round.bStarted,TEXT("gunnery deck exit returns to same chamber, no borrowed ammo retained or personal ammo used")))return;
        Hotkey(EKeys::Escape);
        const int Predicted=CabinStock::Contraband(L,V->LockerItems());
        const int Balance=L.Credits-V->Fee();
        V->Phase=200;
        Hotkey(EKeys::Enter);
        if(!Check(Predicted==CabinStock::Contraband(L,L.Shelves)&&LockerSave.LastInspection==1&&
            (LockerSave.LastFine==0||LockerSave.LastFine==CabinStock::Fine(Predicted,Balance))&&L.Credits==Balance-LockerSave.LastFine,
            TEXT("approved loadout excluded and actual post-departure balance matches quote")))return;
        if(!Check(bChangingWorld&&L.Expeditions==1&&!LockerSave.Fed&&L.Count(FogStore::RifleFull)==2&&L.Count(FogStore::Box)==2&&
            V->Round.bMessMeal&&V->Round.Fitted.Assigned(FogStore::Box)==1,TEXT("one standard pack on departure, no warehouse subtraction or meal replay")))return;
        return;
    }
    if(Reading&&Stage>=60)
    {
        auto* Range=Fog();
        if(!Range||!Range->Sighting()||!Range->bReady||Range->R().Runners.Num()!=1)
        {Check(false,TEXT("isolated gunnery round on deck"));return;}
        auto& W=Range->Player();
        const FVector Origin=Range->GetActorLocation();
        if(Stage==60)
        {
            if(Elapsed<1.1f)return;
            if(!Check(InFog()&&Move->IsMovingOnGround()&&W.bEquipped&&W.Charge==30&&W.Body.Get()==Ch&&
                W.Worn.Details[0]==V->Selected.Details[0]&&!Ch->bRangeSafe&&Range->LaneClear()&&Ch->Pose.Carry>.95f,
                TEXT("field hands, loadout and sights on a walkable shooting lane")))return;
            if(Mixing&&!Check(!IsValid(Room->EngineBed)&&!IsValid(Room->SeaBed)&&!IsValid(Ch->AmbientLoop)&&
                IsValid(Range->AirSound),TEXT("range replaces the cabin and training loops")))return;
            if(!Check(HasLayer(Range,TEXT("SM_WatchRange06"),FVector::ZeroVector),
                TEXT("range fittings share the shooting bay origin, clear of the projectile channel")))return;
            const auto& RangeLens=PlayerCameraManager->GetCameraCacheView().PostProcessSettings;
            if(!Check(!RangeLens.bOverride_DepthOfFieldFocalDistance&&!RangeLens.bOverride_DepthOfFieldFstop&&
                !RangeLens.bOverride_DepthOfFieldDepthBlurRadius&&!RangeLens.bOverride_DepthOfFieldDepthBlurAmount&&
                W.Condition.Sim.S.Blur()==0.,TEXT("training starts with a clear clinical lens")))return;
            Shot(TEXT("cabin-lanes"));
            if(!Check(FieldBindings.FindRef(EKeys::Zero)==EKeys::Z&&FieldBindings.FindRef(EKeys::Z)==EKeys::Zero,
                TEXT("fresh process reads the exchanged knife and prone keys from the isolated profile")))return;
            if(!Check(KeyName(EKeys::F)==TEXT("Num0")&&KeyName(EKeys::Tab)==TEXT("Num1")&&
            KeyName(EKeys::M)==TEXT("Num2")&&KeyName(EKeys::U)==TEXT("Num3")&&KeyName(EKeys::Escape)==TEXT("Num4"),
            TEXT("extra back key, tab, map, orders and interact round-trip with the exact captions")))return;
        Advance(3915);return;
    }
    if(Stage==3915)
    {
        if(Elapsed<.18f)return;
        auto Pair=FieldBindings;
        for(const FKey Action:{EKeys::F,EKeys::Tab,EKeys::U,EKeys::M,EKeys::Escape})Pair.Remove(Action);
        if(!Check(SaveBindings(Pair)&&FieldBindings.Num()==2,TEXT("restore ordinary interface keys before range drill")))return;
        Inject(EKeys::Zero,true);Inject(EKeys::Zero,false);Advance(216);return;
        }
        if(Stage==216)
        {
            if(Elapsed<1.2f)return;
            if(!Check(Ch->Stance==ERidgeStance::Prone&&Ch->Pose.Prone>.9f&&!Ch->HandlingKnife(),
                TEXT("physical zero goes prone without drawing after remapping")))return;
            Inject(EKeys::Zero,true);Inject(EKeys::Zero,false);Advance();return;
        }
        if(Stage==217)
        {
            if(Elapsed<1.1f)return;
            if(!Check(Ch->Stance==ERidgeStance::Standing&&Move->IsMovingOnGround(),TEXT("remapped prone toggles standing")))return;
            Advance(208);return;
        }
        if(Stage==208)
        {
            SetControlRotation((Origin+FVector(-471,-60,95)-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==209)
        {
            if(Elapsed<.88f)return;
            Shot(TEXT("cabin-board"));Advance(61);return;
        }
        if(Stage==61)
        {
            SetControlRotation((Origin+FVector(31,487,141)-Ch->FieldEye()).Rotation());
            Key(EKeys::RightMouseButton);Advance();return;
        }
        if(Stage==62)
        {
            if(Elapsed<.6f)return;
            Hotkey(EKeys::J);
            int Crew=0;
            for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
                if(*It!=Ch&&It->BodyAsset&&It->GetMesh()->IsVisible()&&!It->IsHidden()&&
                    It->GetClass()==Ch->GetClass()&&FVector::Dist(It->GetActorLocation(),Origin)<630)
                    ++Crew;
            if(!Check(Crew==2,TEXT("both crewmates have visible fully bound player meshes")))return;
            if(!Check(!Range->LaneClear()&&Ch->bRangeSafe&&!Ch->bClose&&Ch->Pose.Crowded>.9f&&
                !Range->R().Sent&&W.Charge==30,TEXT("lowered carry and fire interlock looking at the other crew")))return;
            Shot(TEXT("cabin-safety"));Inject(EKeys::Z,true);Inject(EKeys::Z,false);Advance(210);return;
        }
        if(Stage==210)
        {
            if(Elapsed<.76f)return;
            Hotkey(EKeys::J);
            if(!Check(Ch->bKnifeOut&&Ch->Pose.Blade>.99f&&Ch->Pose.BladeSwing<0.f&&
                !Range->LaneClear()&&!Range->R().Hits&&W.Charge==30,
                TEXT("deck crew interlock also prevents a swing and leaves rifle loaded")))return;
            Inject(EKeys::Z,true);Inject(EKeys::Z,false);Advance(211);return;
        }
        if(Stage==211)
        {
            if(Elapsed<.75f)return;
            if(!Check(!Ch->HandlingKnife()&&Ch->Pose.Sling==0.f&&!Ch->bClose&&Ch->bRangeSafe,
                TEXT("sheathing cannot override the safety sector")))return;
            Advance(63);return;
        }
        if(Stage==63)
        {
            SetControlRotation((Origin+FVector(1000,-210,150)-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==64)
        {
            if(Elapsed<.94f)return;
            if(!Check(!Ch->bRangeSafe&&Ch->bClose&&Ch->Pose.Focus>.93f,TEXT("held aim resumes when clear")))return;
            Shot(TEXT("cabin-zero"));Hotkey(EKeys::J);Advance();return;
        }
        if(Stage==65)
        {
            if(Elapsed<.24f)return;
            if(!Check(Range->R().Sent==1&&Range->R().Hits==1&&W.Charge==29,TEXT("real projectile hit the swinging plate from the rifle")))return;
            const auto* FX=Range->ShotFX.Get();
            UStaticMeshComponent* Scar=FX&&FX->Scars.Num()==1?FX->Scars[0].Get():nullptr;
            auto* Target=Scar?Cast<UStaticMeshComponent>(Scar->GetAttachParent()):nullptr;
            if(!Check(Target&&Target->GetStaticMesh()&&Target->GetStaticMesh()->GetName()==TEXT("SM_SightingPlate06")&&
                FMath::Abs(Target->GetRelativeRotation().Pitch)>.5&&Scar->GetStaticMesh()->GetName().StartsWith(TEXT("SM_HitMetal"))&&
                Scar->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("strike remains on the moving steel target")))return;
            Shot(TEXT("cabin-steel-hit"));
            KeyUp(EKeys::RightMouseButton);Hotkey(EKeys::R);
            if(!Check(W.Activity==EFogActivity::Charge,TEXT("uses production reload state")))return;
            Hotkey(EKeys::Zero);
            if(!Check(!Ch->HandlingKnife()&&W.Activity==EFogActivity::Charge,
                TEXT("0 cannot start a blade draw during the magazine exchange")))return;
            Advance();return;
        }
        if(Stage==66)
        {
            if(Elapsed<3.6f)return;
            if(!Check(W.Charge==30&&W.Activity==EFogActivity::None&&W.Worn.Assigned(FogStore::Rifle(0,29))==1,
                TEXT("training magazine exchanged, partial returned to pocket")))return;
            Hotkey(EKeys::Tab);
            if(!Check(Page==EFogPage::Inventory,TEXT("field inventory also usable in trial")))return;
            Advance(212);return;
        }
        if(Stage==212||Stage==213)
        {
            using namespace FogProbe;
            auto* H=Cast<ARidgeHUD>(GetHUD());
            if(!Check(H&&Page==EFogPage::Inventory,TEXT("range uses live inventory HUD")))return;
            auto Click=[&](FVector2D P,FKey Mouse)
            {
                P=FVector2D(H->Left,H->Top)+P*H->Scale;
                return ProbePointer(GetWorld(),P,EProbe::Down,P,Mouse)&&ProbePointer(GetWorld(),P,EProbe::Up,P,Mouse);
            };
            const int Partial=FogStore::Rifle(0,29);
            const int Slot=W.Worn.Pouches.IndexOfByKey(Partial);
            if(Stage==212)
            {
                const auto* Hit=H->Buttons.FindByPredicate([Slot](const auto& B){return B.Key==EKeys::F7&&B.Index==Slot;});
                if(!Check(Hit&&Slot>=0&&!Range->Node(0)&&Click(Hit->P+Hit->Size*.5,EKeys::RightMouseButton),
                    TEXT("right click a partial magazine on the deck without case zero")))return;
                Advance(213);return;
            }
            const auto& M=H->ItemMenu;
            const int Row=M.Lines.IndexOfByPredicate([](const auto& Entry){return Entry.Op==EFogItemOp::Discard;});
            if(!Check(M.Open()&&M.Place==EFogItemPlace::Pocket&&M.Tile.Kind==Partial&&M.Index==Slot&&Row>=0&&
                Click(M.At+FVector2D(62,M.Top()+(Row+.5)*M.Step),EKeys::LeftMouseButton),
                TEXT("choose discard on the exact training magazine")))return;
            Advance(214);return;
        }
        if(Stage==214)
        {
            const int Id=Range->Near(W);
            auto* P=Range->Node(Id);
            if(!Check(Id>=Fog::FirstDrop&&P&&P->Inserts.Num()==1&&P->Inserts[0]->IsVisible()&&P->Inserts[0]->GetStaticMesh()&&
                !W.Worn.Assigned(FogStore::Rifle(0,29))&&Range->R().Caches.Num()==1&&W.Charge==30,
                TEXT("the partial magazine exists only on the range floor")))return;
            Hotkey(EKeys::Tab);
            Hotkey(EKeys::F);
            Advance(215);return;
        }
        if(Stage==215)
        {
            if(!Check(Page==EFogPage::Transfer&&SearchId>=Fog::FirstDrop,TEXT("F reopens a nearby training drop before issuing ammunition")))return;
            Shot(TEXT("cabin-range-recover"));
            Hotkey(EKeys::Right);Hotkey(EKeys::V);
            if(!Check(W.Worn.Assigned(FogStore::Rifle(0,29))==1&&W.Charge==30,TEXT("recover the exact partial magazine without free rounds")))return;
            Hotkey(EKeys::G);
            if(!Check(Page==EFogPage::Field&&Range->Points.IsEmpty()&&Range->R().Caches.IsEmpty()&&L.Revision==V->Expected,
                TEXT("closing the empty drop cleans it without touching the ledger")))return;
            const int Partial=FogStore::Rifle(0,29);
            if(!Check(Range->ReleaseExtra(Partial,INDEX_NONE,W.Worn.Pouches.IndexOfByKey(Partial))&&Range->R().Caches.Num()==1,
                TEXT("second drop for aimed pickup on deck")))return;
            const auto* Drop=Range->Node(Range->R().Caches[0].Serial);
            if(!Check(Drop&&Drop->Inserts.Num()==1,TEXT("deck drop has a single visual")))return;
            SetControlRotation((Drop->Inserts[0]->Bounds.Origin-Ch->FieldEye()).Rotation());
            Advance(218);return;
        }
        if(Stage==218)
        {
            if(Elapsed<.3f)return;
            if(!Check(Range->PickupPrompt(Range->Near(W)).Contains(TEXT("拾取")),TEXT("aimed deck prompt is pickup")))return;
            Shot(TEXT("deck-mag-aligned"));
            const auto Aligned=GetControlRotation();
            const auto& Ground=Range->R().Caches[0];
            const auto* Visual=Range->Node(Ground.Serial);
            SetControlRotation(FRotator(-8.,Aligned.Yaw+55.,0.));
            double AwayScore=0.;
            const bool Released=Visual&&Range->AimPiece(*Visual,Ground,AwayScore)<0;
            SetControlRotation(Aligned);
            if(!Check(Released,TEXT("turning away releases the deck magazine immediately")))return;
            const auto Previous=W.Worn.Pouches.Num();
            Key(EKeys::F);Key(EKeys::F);KeyUp(EKeys::F);
            if(!Check(Page==EFogPage::Field&&W.Worn.Pouches.Num()==Previous+1&&
                W.Worn.Assigned(FogStore::Rifle(0,29))==1&&W.Charge==30&&Range->Points.IsEmpty()&&
                Range->R().Caches.IsEmpty()&&L.Revision==V->Expected,TEXT("aimed F recovers one deck mag without issuing, opening or saving")))return;
            SetControlRotation(FRotator(-.3,0,0));
            Hotkey(EKeys::Three);Advance(67);return;
        }
        if(Stage==67)
        {
            if(Elapsed<1.7f)return;
            if(!Check(W.Worn.Details[0]==Built&&W.OtherMagazine==FogStore::RifleFull&&W.Charge==30&&W.bMagazine&&
                W.Activity==EFogActivity::None,TEXT("the second rifle has its own training magazine and sight")))return;
            SetControlRotation((Origin+FVector(2500,0,150)-Ch->FieldEye()).Rotation());
            Key(EKeys::RightMouseButton);Advance();return;
        }
        if(Stage==68||Stage==70)
        {
            if(Elapsed<1.1f)return;
            if(!Check(Ch->bClose&&Ch->Pose.Focus>.97f&&Range->LaneClear(),TEXT("a real sight picture before firing")))return;
            Shot(Stage==68?TEXT("cabin-mid"):TEXT("cabin-far"));
            Hotkey(EKeys::J);Advance();return;
        }
        if(Stage==69)
        {
            if(Elapsed<.35f)return;
            if(!Check(Range->R().Sent==2&&Range->R().Hits==2&&W.Charge==29,TEXT("second build hits the 25 m plate")))return;
            SetControlRotation((Origin+FVector(5000,210,150)-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==71)
        {
            if(Elapsed<.35f)return;
            if(!Check(Range->R().Sent==3&&Range->R().Hits==3&&W.Charge==28&&W.OtherMagazine==FogStore::RifleFull,
                TEXT("50 m lane stays clear of the middle stand and the other rifle is unchanged")))return;
            KeyUp(EKeys::RightMouseButton);
            const int PracticePacket=FogStore::Supply(0,30,true);
            const int Packet=W.Worn.Pouches.IndexOfByKey(PracticePacket);
            if(!Check(Packet>=0&&Range->ReleaseExtra(PracticePacket,INDEX_NONE,Packet)&&Range->Points.Num()==1,
                TEXT("leave a training packet behind when leaving the deck")))return;
            Hotkey(EKeys::Escape);
            if(!Check(!bChangingWorld&&!Fog()&&Ch==Runner()&&Room==Quarters.Get()&&Room->Inside(),
                TEXT("real exit keeps the original operator, cabin and level")))return;
            Advance();
            return;
        }
        return;
    }
    if(Reading&&Stage==0)
    {
        if(Elapsed<.75f)return;
        if(!Recovered())return;
        if(!Check(!V->NeedsReport()&&LockerSave.Fed==1&&LockerSave.Issued==0&&L.Credits==1990&&LockerSave.Shifts==1&&
            !Room->SettleShift()&&L.Credits==1990,TEXT("cold read retains meal, one payment and unclaimed registration")))return;
        Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Depot,TEXT("cold read retains the normal embarkation controls")))return;
        if(!Check(!bDepartureHints&&bCompass&&ViewDegrees==80,TEXT("cold read restores hidden deployment hints separately from compass and FOV")))return;
        Hotkey(EKeys::H);
        if(!Check(bDepartureHints,TEXT("deployment explanations can be restored from the ordinary departure page")))return;
        auto Stock=Items(L,RackA);
        const auto* Rifle=Stock.FindByPredicate([&](const auto& T){return T.Kind==Gun&&T.Cell==0;});
        if(!Check(Rifle&&Transfer(*V,{L.Revision,RackA,Depot,*Rifle,-1,false})&&
            V->Choose(FogStore::Primary,1)&&V->AddSupply(FogStore::RifleFull),TEXT("withdraw displayed A1, fit a weapon and one magazine")))return;
        const auto SecondStock=Items(L,RackB);
        const auto* Second=SecondStock.FindByPredicate([&](const auto& T){return T.Kind==Gun&&T.State==Built;});
        if(!Check(Second&&Transfer(*V,{L.Revision,RackB,Depot,*Second,-1,false}),TEXT("withdraw the separate optic build")))return;
        const int SecondCell=L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==Gun&&T.State==Built;});
        if(!Check(SecondCell>=0&&V->Choose(FogStore::OtherPrimary,1,SecondCell)&&
            V->Selected.Details[FogStore::OtherPrimary]==Built&&V->Selected.PlannedMagazine(FogStore::OtherPrimary)==INDEX_NONE,
            TEXT("reserve is not using the same actual magazine")))return;
        V->Expected=L.Revision;
        Hotkey(EKeys::Escape);
        Room->Show(ECabinPage::Passage);
        Hotkey(EKeys::Two);
        Advance(60);return;
    }
    if(Stage==0)
    {
        if(Mixing&&!bObserved)
        {
            KitPeak=Volume;SetMix(1.f);BeginMix();bObserved=true;
        }
        if(Elapsed<1.6f)return;
        if(Mixing&&(!Check(!IsValid(Ch->AmbientLoop)&&Room->CabinSounds.Num()==5&&IsValid(Room->EngineBed)&&
            IsValid(Room->SeaBed)&&Room->WaterGain<Room->InsideGain,TEXT("only cabin ambience near the bunk"))||
            !ReadMix(TEXT("room engine and underdeck wash"),false)))return;
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&!V->bWriteBlocked&&Room->Inside()&&
           Page==EFogPage::Field&&Ch->View==ERidgeCamera::Eye&&Move->IsMovingOnGround()&&FVector::Dist(Feet,Cabin06::Spawn)<5.,
           TEXT("single player opens inside 06, eyes at the cabin spawn, separate save")))return;
        int Stow=0;
        for(auto* Piece:Room->GetComponents())
        {
            if(auto* Bin=Cast<UBoxComponent>(Piece);Bin&&Bin->GetFName()==TEXT("DryCorner")&&
               Bin->IsCollisionEnabled()&&Bin->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block&&
               Bin->GetRelativeLocation().Equals(FVector(-247.5,-171.5,90),.01)&&
               Bin->GetUnscaledBoxExtent().Equals(FVector(42.5,28.5,90),.01))++Stow;
        }
        if(!Check(HasLayer(Room,TEXT("SM_Cabin06"),FVector::ZeroVector)&&
            HasLayer(Room,TEXT("SM_LivedIn06"),FVector::ZeroVector)&&Stow==1&&Base.Equals(FVector(30000.,-30000.,6200.),.1),
           TEXT("one fitted bunk layer, blocked stow and verified room origin for the sky")))return;
        int Returns=0;
        for(auto* Lamp:Room->GetComponents())
            if(auto* Rect=Cast<URectLightComponent>(Lamp);Rect&&
                (Rect->GetFName()==TEXT("PortReturn")||Rect->GetFName()==TEXT("LockerReturn"))&&
                !Rect->CastShadows&&Rect->Intensity>0.f&&Rect->AttenuationRadius<=310.f)++Returns;
        if(!Check(Room->LastShelter==1.f&&Returns==2&&Room->PortLight&&Room->PortLight->CastShadows,
            TEXT("closed hull screens the sea fill with projected port light and two short local bounces")))return;
        Shot(TEXT("cabin-entry"));
        if(Mixing){SetMix(0.f);Advance(401);}else Advance();
        return;
    }
    if(Stage==1)
    {
        if(Feet.X<218.f&&Elapsed<4.f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>=218&&Room->Aperture==0.f&&Room->Target()==0,TEXT("walk from bunk to closed hatch using real movement")))return;
        Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.6f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>230&&Feet.X<275&&Room->Aperture==0.f,TEXT("closed door blocks the capsule")))return;
        Hotkey(EKeys::F);Advance();return;
    }
    if(Stage==3)
    {
        if(Elapsed<.72f)return;
        const double Actual=Room->Latch->GetComponentLocation().Y-Base.Y;
        if(!Check(Actual>18&&Actual<88&&Room->Panel==ECabinPage::Room,TEXT("hatch collision follows a partially opened leaf")))return;
        Shot(TEXT("cabin-hatch"));Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<1.25f)return;
        if(!Check(Room->Panel==ECabinPage::Passage&&bMenu&&Room->Aperture>.999f,TEXT("one interaction opens the four destinations")))return;
        if(!Check(Room->Crew.Num()==3&&Room->HallFocus>.75f&&Room->CrewRate<.42f&&Room->CrewRate>.29f,
            TEXT("the open hatch slows the moving workers without pausing the menu")))return;
        for(auto* Worker: {Room->Crew[0].Get(),Room->Crew[1].Get(),Room->Crew[2].Get()})
            if(!Check(Worker->IsVisible()&&!Worker->IsCollisionEnabled()&&Worker->GetAttachChildren().Num()==1&&
                Worker->GetAttachChildren()[0]->IsVisible()&&CastChecked<USkeletalMeshComponent>(Worker->GetAttachChildren()[0])->LeaderPoseComponent.Get()==Worker,
                TEXT("working crew have live fitted clothes and no player collision")))return;
        ProbeOrigin=Room->Crew[1]->GetRelativeLocation();
        KitOrigin=Room->Crew[1]->GetSocketLocation(TEXT("Foot_L"))-Room->Crew[1]->GetComponentLocation();
        Shot(TEXT("cabin-passage"));Advance();return;
    }
    if(Stage==5)
    {
        if(Elapsed<.82f)return;
        auto* Sailor=Room->Crew[1].Get();
        const auto Distance=Sailor->GetRelativeLocation().Y-ProbeOrigin.Y;
        if(!Check(Distance>27&&Distance<39&&FVector::Dist(KitOrigin,Sailor->GetSocketLocation(TEXT("Foot_L"))-Sailor->GetComponentLocation())>5,
            TEXT("the deckhand crosses the hatch on foot at a fraction of walking speed")))return;
        Shot(TEXT("cabin-crossing"));Advance(501);return;
    }
    if(Stage==501)
    {
        Hotkey(EKeys::One);
        if(!Check(Room->Panel==ECabinPage::Deck,TEXT("deck routes open")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Three);
        if(!Check(Room->Panel==ECabinPage::Smith,TEXT("gunsmith opens from the passage")))return;
        Advance(502);return;
    }
    if(Stage==502)
    {
        if(Elapsed<.82f)return;
        auto* Smith=Room->Crew[0].Get();
        const auto Head=Smith->GetSocketLocation(TEXT("Head"))-Base;
        const auto Wrist=Smith->GetSocketLocation(TEXT("Hand_R"))-Base;
        const auto Second=Smith->GetSocketLocation(TEXT("Hand_L"))-Base;
        UE_LOG(LogTemp,Display,TEXT("CREW_WORKSHOP head=%s left=%s right=%s"),*Head.ToString(),*Second.ToString(),*Wrist.ToString());
        if(!Check(Room->CounterFocus>.99f&&Room->CrewRate>.99f&&Ch->LastCam.X-Base.X>770&&Head.X>890&&Head.Z>140&&
            Wrist.Z>94&&Second.Z>94&&Wrist.X<893&&Second.X<893,TEXT("the crew desk frames a person with both hands at the counter")))return;
        Shot(TEXT("cabin-armourer"));Advance(503);return;
    }
    if(Stage==503)
    {
#if WITH_EDITOR
        auto* Smith=Room->Crew[0].Get();
        TArray<FFinalSkinVertex> Skin;
        Smith->GetCPUSkinnedVertices(Skin,0);
        FVector2D Lowest(999.,999.);
        for(const auto& Vert:Skin)
        {
            const FVector At=Smith->GetComponentTransform().TransformPosition(FVector(Vert.Position))-Base;
            if(At.X<890.&&At.X>831.&&At.Z>75.&&FMath::Abs(At.Y)<45.)
                Lowest[At.Y>0?1:0]=FMath::Min(Lowest[At.Y>0?1:0],At.Z);
        }
        UE_LOG(LogTemp,Display,TEXT("CREW_GLOVES mat=95 surface=%s"),*Lowest.ToString());
        if(!Check(Lowest.X>93.5&&Lowest.X<96.8&&Lowest.Y>93.5&&Lowest.Y<96.8,TEXT("both gloves settle on the worktop")))return;
#endif
        Hotkey(EKeys::Escape);Hotkey(EKeys::Four);
        if(!Check(Room->Panel==ECabinPage::Mess,TEXT("barracks opens from the passage")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Escape);
        Advance(6);return;
    }
    if(Stage==6)
    {
        if(Feet.X<382&&Elapsed<2.f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>320&&Room->Panel==ECabinPage::Passage,TEXT("walk past the open leaf without snagging")))return;
        Hotkey(EKeys::Escape);Advance();return;
    }
    if(Stage==7)
    {
        if(Feet.X>8.f&&Elapsed<3.4f){Forward=-1;return;}
        Forward=0;
        if(!Check(Feet.X<40.f&&Move->IsMovingOnGround(),TEXT("reverse through the sill without being pushed by the door")))return;
        Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<2.f)return;
        if(!Check(Room->Aperture==0.f&&Room->Panel==ECabinPage::Room,TEXT("hatch shuts after clearing the doorway")))return;
        if(!Check(Room->HallFocus==0.f&&Room->CrewRate==1.f&&!Room->Crew[1]->IsVisible()&&
            !Room->Crew[1]->IsComponentTickEnabled(),TEXT("returning to the room releases the camera and suspends hidden models")))return;
        ProbeOrigin=Ch->GetActorLocation();
        KitOrigin=Ch->GetMesh()->GetRelativeLocation();
        ClockProbe=GetControlRotation().Yaw;
        Hotkey(EKeys::Tab);
        if(!Check(Page==EFogPage::Field&&Room->Panel==ECabinPage::Drawer&&Room->Site==CabinStock::Locker&&
            !bCaptured,TEXT("Tab opens the very same personal locker as the cabin door handle")))return;
        Advance(8201);return;
    }
    if(Stage==8201)
    {
        Shot(TEXT("cabin-quick-locker"));Advance();return;
    }
    if((Stage>=8210&&Stage<=8214)||Stage==8216)
    {
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H&&H->Scale>0,TEXT("cabin panel has viewport coordinates")))return;
        const FVector2D Start((H->Width-1272)*.5,(H->Height-714)*.5);
        auto Drag=[&](FVector2D A,FVector2D B)
        {
            PointerDownAt=(Start+A)*H->Scale;Key(EKeys::LeftMouseButton);
            PointerUpAt=(Start+B)*H->Scale;KeyUp(EKeys::LeftMouseButton);
        };
        auto Ready=[](int Cell){return FVector2D(694+Cell%16*34,135+Cell/16*34);};
        const FVector2D Bag(454+3*34,151+2*34),Store(694+4*34,135+7*34);
        const int PackId=FogStore::Kind(FogStore::Pack,1);
        const int Mag=FogStore::RifleFull;
        if(Stage==8210)
        {
            const int I=FogStore::FindPiece(L.Shelves,PackId,{});
            if(!Check(I>=0&&V->Selected.Empty(),TEXT("fresh pack in ready storage")))return;
            const auto P=Ready(L.Shelves[I].Cell);
            Drag(P,P);Inject(EKeys::LeftAlt,false);
            if(!Check(V->Selected.Rank[FogStore::Pack]==1&&V->LockerItems().Num()==9&&Room->InHand.Kind<0,
                TEXT("Alt-click in the actual Tab drawer equips an empty pack")))return;
            Advance();return;
        }
        if(Stage==8211)
        {
            const int I=FogStore::FindPiece(L.Shelves,Mag,{});
            if(!Check(I>=0&&!L.Shelves[I].bTurned,TEXT("two-cell magazine in ready storage")))return;
            const int Cell=L.Shelves[I].Cell;
            Drag(Ready(Cell+16),Ready(Cell+16));
            if(!Check(Room->InHand.Kind==Mag&&V->Selected.Packed.IsEmpty(),TEXT("simple click in drawer only selects")))return;
            Hotkey(EKeys::F4);
            if(!Check(!VideoSheet.Open()&&Room->Panel==ECabinPage::Drawer&&Room->InHand.Kind==Mag&&V->Selected.Packed.IsEmpty(),
                TEXT("desk shortcut cannot drop a selected magazine")))return;
            PointerDownAt=(Start+Ready(Cell+16))*H->Scale;Key(EKeys::LeftMouseButton);
            if(!Check(Room->InHand.Kind==Mag&&Room->bPressed&&Room->Offset.Y==1,
                TEXT("grab second row after refusing to open the desk")))return;
            PointerUpAt=(Start+Bag)*H->Scale;KeyUp(EKeys::LeftMouseButton);
            if(!Check(V->Selected.Packed.Contains(FFogTile{Mag,8,false})&&V->LockerItems().Num()==8&&
                V->FitReady(),TEXT("lower half of a magazine lands at the exact cell in the travel bag")))return;
            Advance();return;
        }
        if(Stage==8212)
        {
            Shot(TEXT("cabin-tab-backpack"));Advance();return;
        }
        if(Stage==8213)
        {
            const int Revision=L.Revision;
            Drag(Bag,Store);
            if(!Check(V->Selected.Packed.IsEmpty()&&LockerSave.Locker.IsEmpty()&&L.Shelves.Contains(FFogTile{Mag,100,false})&&
                V->LockerItems().Contains(FFogTile{Mag,100,false})&&
                L.Revision==Revision+1&&L.Count(Mag)==3&&V->FitReady(),TEXT("pre-return reservation moves into physical locker once")))return;
            Inject(EKeys::LeftControl,true);Advance();return;
        }
        if(Stage==8214)
        {
            Drag(Store,Store);Inject(EKeys::LeftControl,false);
            if(!Check(V->Selected.Packed.Num()==1&&V->Selected.Packed[0].Kind==Mag&&LockerSave.Locker.IsEmpty()&&
                V->LockerItems().Num()==8&&L.Count(Mag)==3&&V->FitReady(),TEXT("Ctrl-click from locker into the worn pack, no duplicate")))return;
            if(!Check(V->SetFit({})&&V->LockerItems().Num()==10&&L.Placed()&&Room->InHand.Kind<0,
                TEXT("first fitting can be undone after either direction of drawer transfer")))return;
            Advance(8216);return;
        }
        const int Rifle=FogStore::Kind(FogStore::Primary,1);
        const int I=FogStore::FindPiece(L.Shelves,Rifle,{});
        if(!Check(I>=0,TEXT("fresh rifle available for a direct slot drop")))return;
        const FVector2D Grip=Ready(L.Shelves[I].Cell);
        Drag(Grip,FVector2D(110,118+3*51+24));
        if(!Check(V->Selected.Empty()&&V->LockerItems().Num()==10&&Room->InHand.Kind<0&&V->Report==TEXT("该位置无法穿戴"),
            TEXT("dropping a rifle on the helmet card keeps it in the same locker")))return;
        Drag(Grip,FVector2D(110,118+51+24));
        if(!Check(V->Selected.bSecondActive&&V->Selected.Rank[V->Selected.PrimaryAt(1)]==1&&
            !V->Selected.Rank[V->Selected.PrimaryAt(0)]&&V->FitReady()&&!V->LockerItems().Contains(L.Shelves[I]),
            TEXT("direct drop onto the second weapon card reserves only that rifle in slot two")))return;
        if(!Check(V->SetFit({})&&V->LockerItems().Num()==10,TEXT("cancel returns the reserved second rifle")))return;
        Hotkey(EKeys::Tab);Advance(8215);return;
    }
    if(Stage==8202)
    {
        Hotkey(EKeys::One);
        if(!Check(Page==EFogPage::Warehouse,TEXT("the locker still offers the complete ready shelf and gun desk")))return;
        Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Depot,TEXT("the cabin can open the embarkation page")))return;
        Hotkey(EKeys::Tab);
        if(!Check(Room->Panel==ECabinPage::Drawer&&Room->Site==CabinStock::Locker&&Page==EFogPage::Field,
            TEXT("embarkation and cabin open one physical locker")))return;
        Hotkey(EKeys::Tab);Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Depot&&Room->Panel==ECabinPage::Room,TEXT("Tab closes the drawer without opening a second inventory")))return;
        Hotkey(EKeys::P);Hotkey(EKeys::K);Advance(811);return;
    }
    if(Stage>=811&&Stage<=815)
    {
        using namespace FogProbe;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H&&EditingKeys()&&Page==EFogPage::Settings,TEXT("depot settings keep key edits in their own panel")))return;
        if(Stage==811)
        {
            if(FieldBindings.Num()){KeyPanelAction(-2);KeyPanelAction(-2);}
            if(!Check(FieldBindings.IsEmpty()&&KeyGroup==0,TEXT("defaults keep Z for prone and zero for the knife")))return;
            Shot(TEXT("cabin-key-combat"));Advance();return;
        }
        if(Stage==812)
        {
            const auto* Hit=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::F10&&B.Index==0;});
            if(!Check(Hit!=nullptr,TEXT("a real clickable knife row exists in the first group")))return;
            const auto P=FVector2D(H->Left,H->Top)+(Hit->P+Hit->Size*.5)*H->Scale;
            if(!Check(ProbePointer(GetWorld(),P,EProbe::Down,P,EKeys::LeftMouseButton)&&
                ProbePointer(GetWorld(),P,EProbe::Up,P,EKeys::LeftMouseButton),TEXT("click the knife row")))return;
            Advance();return;
        }
        if(Stage==813)
        {
            if(!Check(AwaitingKey==EKeys::Zero,TEXT("listening for the knife binding")))return;
            Inject(EKeys::Escape,true);Inject(EKeys::Escape,false);
            if(!Check(!AwaitingKey.IsValid()&&EditingKeys()&&!FieldBindings.Num(),TEXT("escape cancels capture only")))return;
            KeyPanelAction(0);Inject(EKeys::Z,true);Inject(EKeys::Z,false);
            if(!Check(SwapFrom==EKeys::Zero&&SwapWith==EKeys::Z&&FieldBindings.IsEmpty()&&
                KeyFeedback.Contains(TEXT("拔刀"))&&KeyFeedback.Contains(TEXT("趴")),TEXT("name both actions before swapping")))return;
            Hotkey(EKeys::Escape);
            if(!Check(EditingKeys()&&!SwapFrom.IsValid()&&FieldBindings.IsEmpty(),TEXT("cancel does not change bindings")))return;
            KeyPanelAction(0);Inject(EKeys::Z,true);Inject(EKeys::Z,false);Hotkey(EKeys::Enter);
            if(!Check(FieldBindings.Num()==2&&FieldBindings.FindRef(EKeys::Zero)==EKeys::Z&&FieldBindings.FindRef(EKeys::Z)==EKeys::Zero&&
                !AwaitingKey.IsValid()&&!PressedBindings.Num(),TEXT("a conflict exchanges the exact pair and consumes the release")))return;
            Advance();return;
        }
        if(Stage==814)
        {
            if(!Check(Ch->Stance==ERidgeStance::Standing&&!Ch->HandlingKnife(),TEXT("rebinding never triggers the action")))return;
            Hotkey(EKeys::Tab);
            if(!Check(KeyGroup==1,TEXT("move to the movement category")))return;
            KeyPanelAction(-2);
            if(!Check(bRestoreKeys,TEXT("reset waits for a separate confirmation")))return;
            Hotkey(EKeys::ThumbMouseButton);
            if(!Check(!bRestoreKeys&&KeyGroup==1&&FieldBindings.FindRef(EKeys::Zero)==EKeys::Z,
                TEXT("Mouse Back only cancels the reset request and keeps the new binding")))return;
            KeyPanelAction(-12);
            KeyPanelAction(30); // field orders
            if(!Check(AwaitingKey==EKeys::U,TEXT("listen only to the indicated tab")))return;
            Inject(EKeys::NumPadThree,true);Inject(EKeys::NumPadThree,false);
            KeyPanelAction(31); // map
            Inject(EKeys::NumPadTwo,true);Inject(EKeys::NumPadTwo,false);
            KeyPanelAction(28); // inventory
            Inject(EKeys::NumPadOne,true);Inject(EKeys::NumPadOne,false);
            KeyPanelAction(39); // optional return key
            if(!Check(AwaitingKey==EKeys::Escape,TEXT("listen for an extra back key")))return;
            Inject(EKeys::M,true);Inject(EKeys::M,false);
            if(!Check(AwaitingKey==EKeys::Escape&&FieldBindings.FindRef(EKeys::M)==EKeys::NumPadTwo,
                TEXT("combat or tab keys cannot displace Escape")))return;
            Inject(EKeys::NumPadFour,true);Inject(EKeys::NumPadFour,false);
            KeyPanelAction(-10);KeyPanelAction(12);
            if(!Check(AwaitingKey==EKeys::F,TEXT("listen for interact")))return;
            Inject(EKeys::NumPadZero,true);Inject(EKeys::NumPadZero,false);
            if(!Check(KeyName(EKeys::F)==TEXT("Num0")&&KeyName(EKeys::Tab)==TEXT("Num1")&&
                KeyName(EKeys::M)==TEXT("Num2")&&KeyName(EKeys::U)==TEXT("Num3")&&KeyName(EKeys::Escape)==TEXT("Num4")&&
                PressedBindings.IsEmpty()&&!Held.Num(),TEXT("new hints visible immediately without firing or moving")))return;
            KeyPanelAction(-11);
            Advance();return;
        }
        Shot(TEXT("cabin-key-move"));
        Advance(816);return;
    }
    if(Stage==816)
    {
        Hotkey(EKeys::Escape);Hotkey(EKeys::Escape);
        if(!Check(!EditingKeys()&&Page==EFogPage::Depot,TEXT("back returns through settings without starting an action")))return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))){Advance(801);return;}
        Advance(803);return;
    }
    if(Stage==801||Stage==802||(Stage>=804&&Stage<=808))
    {
        using namespace FogProbe;
        if(Elapsed<.45f)return;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        const auto Eye=Base+FVector(232,79,119);
        const auto Mark=Base+FVector(-108,-12,0);
        const auto ExpectedView=(Mark+FVector(0,0,91)-Eye).GetSafeNormal();
        const auto* Body=Ch->GetMesh();
        if(!Check(H&&!H->bShelteredFit&&!bInspectFit&&Room->Inside()&&Ch->DepotMeshHome.IsSet()&&
            Body->GetComponentLocation().Equals(Mark,.05)&&Ch->GetActorLocation().Equals(ProbeOrigin,.05)&&
            Ch->LastCam.Equals(Eye,.05)&&Ch->LastHeading.Vector().Equals(ExpectedView,.001)&&
            PlayerCameraManager&&PlayerCameraManager->GetCameraLocation().Equals(Eye,.1)&&
            FMath::Abs(FRotator::NormalizeAxis(Body->GetComponentRotation().Yaw+FitYaw))<.05,
            TEXT("stationary camera, real cabin floor and turning mesh stay separate from the pawn")))return;
        if(Stage==801)KitMin=PlayerCameraManager->GetFOVAngle();
        if(!Check(KitMin>40&&FMath::IsNearlyEqual(KitMin,PlayerCameraManager->GetFOVAngle(),.01f)&&!bFitDrag,
            TEXT("drag never changes focal length or leaves the figure captured")))return;
        auto DragFigure=[&](double Pixels,int Next)
        {
            const auto A=FVector2D(H->Left,H->Top)+FVector2D(H->Width*.5f,H->Height*.5f)*H->Scale;
            const auto B=A+FVector2D(Pixels,0)*H->Scale;
            if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
                ProbePointer(GetWorld(),B,EProbe::Up,A),TEXT("drag the operator through the real menu")))Advance(Next);
        };
        if(Stage==801)
        {
            if(!Check(Ch->WornMask==0&&FMath::Abs(FitYaw)<.1,TEXT("empty figure starts on the front mark")))return;
            Shot(TEXT("cabin-depot-front"));DragFigure(288,802);return;
        }
        if(Stage==802)
        {
            if(!Check(FMath::Abs(FitYaw)>178.f,TEXT("the operator can turn his back on the fixed camera")))return;
            Shot(TEXT("cabin-depot-rear"));DragFigure(-144,804);return;
        }
        if(Stage==804)
        {
            if(!Check(FMath::Abs(FitYaw-90)<1.f,TEXT("side view after reverse drag")))return;
            Shot(TEXT("cabin-depot-side"));DragFigure(576,805);return;
        }
        if(Stage==805)
        {
            if(!Check(FMath::Abs(FitYaw-90)<1.f,TEXT("full extra revolution keeps the mark and framing")))return;
            Hotkey(EKeys::Home);Advance(806);return;
        }
        if(Stage==806)
        {
            if(!Check(FMath::Abs(FitYaw)<.01f&&V->Selected.Empty()&&V->ChooseSet(),
                TEXT("Home resets just the operator before equipping a real loadout")))return;
            SyncFitting();Advance(807);return;
        }
        if(!Check(Ch->bPreviewPrimary&&Ch->bWearingPack&&Ch->LinkProp&&Ch->LinkProp->IsVisible()&&
            FVector::Dist(Ch->LinkProp->GetComponentLocation(),Body->GetSocketLocation(TEXT("Hand_R")))<50.,
            TEXT("carried weapon follows the posed hand on both sides of the turntable")))return;
        if(Stage==807)
        {
            Shot(TEXT("cabin-depot-equipped"));DragFigure(288,808);return;
        }
        auto* PackLayer=Ch->Wearables[FogStore::Pack].Get();
        if(!Check(PackLayer&&PackLayer->GetSceneProxy()&&PackLayer->IsVisible()&&
            PackLayer->GetComponentTransform().Equals(Body->GetComponentTransform(),.02),
            TEXT("backpack mesh still follows the rotated skeleton in the world view")))return;
        Shot(TEXT("cabin-depot-pack"));Advance(809);return;
    }
    if(Stage==809)
    {
        if(Elapsed<.12f)return;
        if(!Check(FMath::Abs(FitYaw)>178.f&&V->SetFit({})&&V->Selected.Empty(),TEXT("turn fully equipped, then restore empty fitting")))return;
        SyncFitting();Advance(803);return;
    }
    if(Stage==803)
    {
        Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Field&&Ch->View==ERidgeCamera::Eye&&!Ch->DepotMeshHome.IsSet()&&
            Ch->GetMesh()->GetRelativeLocation().Equals(KitOrigin,.05)&&Ch->GetActorLocation().Equals(ProbeOrigin,.05)&&
            FMath::Abs(FRotator::NormalizeAxis(GetControlRotation().Yaw-ClockProbe))<.05,
            TEXT("return from the depot to the original body, heading and first-person position")))return;
        Room->PreviewHour=1.f;
        Room->UpdateCoast();
        auto* Sky=Room->SkyPanel.Get();
        auto* Before=Room->OriginalSky.Get();
        const auto SavedLights=Room->SeaLights;
        Hotkey(EKeys::F6);
        if(!Check(Sky&&Before&&Sky->GetMaterial(0)==Before&&Room->Daylight<0.f&&SavedLights.Num()==2,
            TEXT("F6 restores the range sky material and clears the cabin clock")))return;
        for(const auto& Entry:SavedLights)
            if(!Check(Entry.Light.IsValid()&&FMath::IsNearlyEqual(Entry.Light->Intensity,Entry.Intensity)&&
                Entry.Light->LightColor==Entry.Color&&Entry.Light->GetComponentRotation().Equals(Entry.Rotation,.01),
                TEXT("no night dimming left on range lights after leaving the cabin")))return;
        Room->PreviewHour=-1.f;
        Advance(9);return;
    }
    if(Stage==9)
    {
        if(Mixing&&!Check(!IsValid(Room->EngineBed)&&!IsValid(Room->SeaBed)&&IsValid(Ch->AmbientLoop),TEXT("training bed restored without stale cabin sound")))return;
        if(!Check(!Room->Inside()&&FVector::Dist(Room->Home.GetLocation(),Ch->GetActorLocation())<8.&&Move->IsMovingOnGround(),TEXT("F6 restores the separate training start")))return;
        Hotkey(EKeys::F6);Advance();return;
    }
    if(Stage==10)
    {
        if(!Check(Room->Inside()&&FVector::Dist(Feet,Cabin06::Spawn)<5,TEXT("F6 back without world or profile duplication")))return;
        Hotkey(EKeys::F3);Advance(1250);return;
    }
    if(Stage==1250)
    {
        if(!Check(PersonalVitals&&Room->Inside()&&Page==EFogPage::Field&&Room->Panel==ECabinPage::Room&&
            PersonalVitals->Food==(V->Ledger.Cabin.Fed?100:90)&&PersonalVitals->Stress==V->Ledger.Cabin.Stress,
            TEXT("personal card projects current meal and carried stress without leaving the cabin")))return;
        Shot(TEXT("personal-room"));Advance(1252);return;
    }
    if(Stage==1252)
    {
        Hotkey(EKeys::Tab);Hotkey(EKeys::Escape);Advance(1251);return;
    }
    if(Stage==1251)
    {
        if(!Check(!PersonalVitals&&Room->Inside()&&Room->Panel==ECabinPage::Room&&FVector::Dist(Feet,Cabin06::Spawn)<5,
            TEXT("personal card closes in the same cabin location")))return;
        SetControlRotation((FVector(-284,-168,92)-Feet-FVector(0,0,157)).Rotation());
        Ch->ResetCamera();Advance(207);return;
    }
    if(Stage==207)
    {
        if(Elapsed<.65f)return;
        Shot(TEXT("cabin-dry"));
        if(Mixing){Advance(406);return;}
        Subtest=1;Advance(11);return;
    }
    if(Stage==406)
    {
        if(Elapsed<.2f)return;
        SetControlRotation((Cabin06::Interact[7].At-Feet-FVector(0,0,157)).Rotation());
        Ch->ResetCamera();Advance(403);return;
    }
    if(Stage==403)
    {
        if(Elapsed<.6f)return;
        Shot(TEXT("cabin-clothes"));Advance(405);return;
    }
    if(Stage==405)
    {
        if(Elapsed<.2f)return;
        SetControlRotation((FVector(205,-168,72)-Feet-FVector(0,0,157)).Rotation());
        Ch->ResetCamera();Advance(404);return;
    }
    if(Stage==404)
    {
        if(Elapsed<.6f)return;
        Shot(TEXT("cabin-drawers"));
        Subtest=1;Advance(11);return;
    }
    if(Stage==11)
    {
        const auto& Spot=Subtest==9?Cabin06::Inspect[0]:Subtest==10?Cabin06::Sound[0]:Cabin06::Interact[Subtest];
        Move->StopMovementImmediately();
        const auto At=Base+Spot.Stand+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f);
        Ch->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);
        SetControlRotation((Spot.At-Spot.Stand-FVector(0,0,157)).Rotation());
        Ch->ResetCamera();Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<.45f)return;
        if(Mixing&&(Subtest==1||Subtest==9))
        {
            if(!bObserved){BeginMix();bObserved=true;return;}
            if(Elapsed<1.55f)return;
            if(!ReadMix(Subtest==1?TEXT("bunk at rest"):TEXT("standing by glass"),false))return;
            if(Subtest==1&&!Check(Room->WaterGain<.012f&&Room->InsideGain>.036f,TEXT("closed interior keeps a quiet sea bed")))return;
            if(Subtest==9&&!Check(Room->Panel==ECabinPage::Room&&Room->CloseLook<.01f&&
                Room->WaterGain>.020f&&Room->WaterGain<Room->InsideGain,
                TEXT("approaching the port raises the wash before pressing F, below the engine")))return;
        }
        UE_LOG(LogTemp,Display,TEXT("CABIN_SITE want=%d hit=%d loc=%s"),Subtest,Room->Target(),*Feet.ToString());
        if(!Check(Room->Target()==Subtest&&Move->IsMovingOnGround(),TEXT("measured interaction position stands on deck and points at the intended site")))return;
        if(Subtest==1)Shot(TEXT("cabin-berth"));
        if(Subtest==4)
        {
            if(!Check(Room->RadioScale&&!Room->RadioScale->IsVisible()&&
                Room->RadioScale->GetRelativeTransform().TransformPosition(FVector(0,-11,0)).Equals(FVector(188,-183,89),.1),
                TEXT("the unpowered physical dial shares its transform with the cabin workbench")))return;
            Shot(TEXT("cabin-duty-station"));Advance(8129);return;
        }
        if(Subtest==5)Shot(TEXT("cabin-racks"));
        if(Subtest==9)
        {
            if(Room->Panel==ECabinPage::Room){Hotkey(EKeys::F);Advance(27);return;}
        }
        if(++Subtest<11){Advance(11);return;}
        Advance();return;
    }
    if(Stage==8129){Hotkey(EKeys::F);Advance(8130);return;}
    if(Stage==8130)
    {
        if(Elapsed<.6f)return;
        if(!Check(Page==EFogPage::Watch&&Room->Panel==ECabinPage::Room&&!L.Journal&&L.Revision==0,
            TEXT("using the radio in the new cabin opens the untouched physical watch without a save")))return;
        Shot(TEXT("cabin-duty-empty"));Advance(8132);return;
    }
    if(Stage==8132)
    {
        Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Depot,TEXT("watch returns to preparation in one step")))return;
        Hotkey(EKeys::Escape);Advance(8131);return;
    }
    if(Stage==8131)
    {
        if(!Check(Page==EFogPage::Field&&Room->Inside()&&Room->Target()==4&&L.Revision==0,
            TEXT("leaving the watch returns to the same physical radio in the cabin")))return;
        ++Subtest;Advance(11);return;
    }
    auto MovePiece=[&](int A,int B,int K,int Where,const FFogSpec& Spec=FFogSpec{})
    {
        const auto Group=Items(L,A);
        for(const auto& T:Group)if(T.Kind==K&&T.State==Spec)
            return Transfer(*V,{L.Revision,A,B,T,Where,false});
        return false;
    };
    if(Stage==13)
    {
        if(!Check(L.Revision==0&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_")),TEXT("visiting cabin stations made no account edits")))return;
        Hotkey(EKeys::Tab);Inject(EKeys::LeftAlt,true);Advance(8210);return;
    }
    if(Stage==8215)
    {
        auto Set=L;
        if(!Check(Set.Deposit(Jacket,Scuffed)&&Set.Deposit(Gun,Built)&&Set.Deposit(Small)&&Set.Deposit(Small)&&
            Set.Deposit(Small+1)&&Set.Deposit(FogStore::Kind(FogStore::Helmet,2)),TEXT("load exact variants in a clean fixture")))return;
        if(!Check(Set.Deposit(3)&&Set.Deposit(5)&&Set.Deposit(6),TEXT("three modern stock tools fit the isolated ledger")))return;
        for(int I=1;I<5;++I)Set.Cabin.Racks.Emplace(Gun+(I%3),I);
        if(!Check(V->Commit(Set)&&L.Waiting()==0,TEXT("stock the five physical sockets without losing items")))return;
        if(!Check(MovePiece(Depot,RackB,Gun,0,Built)&&MovePiece(Depot,RackA,Gun,0)&&
            MovePiece(Depot,RackA,Small,5)&&MovePiece(Depot,RackB,Small,5)&&
            MovePiece(Depot,RackA,Small+1,6),TEXT("two long cabinets and both short collections")))return;
        const auto Stamp=L.Key();
        const int Rev=L.Revision;
        if(!Check(!MovePiece(RackB,RackA,Gun,-1,Built)&&!MovePiece(Depot,Wardrobe,FogStore::Box,-1)&&
            !MovePiece(Depot,RackA,Jacket,2,Scuffed)&&!MovePiece(Depot,Locker,Jacket,1279,Scuffed)&&
            L.Key()==Stamp&&L.Revision==Rev,TEXT("full, wrong type and edge drops preserve both containers")))return;
        if(!Check(MovePiece(Depot,Wardrobe,Jacket,1,Scuffed)&&MovePiece(Wardrobe,Depot,Jacket,-1,Scuffed)&&
            L.HasPiece(Jacket,Scuffed)&&L.HasPiece(Jacket,FFogSpec{})&&MovePiece(Depot,Wardrobe,Jacket,1,Scuffed)&&
            MovePiece(Depot,Case,FogStore::Kind(FogStore::Helmet,2),2),TEXT("remove just the damaged copy; restore the plate and the shelf model")))return;
        if(!Check(MovePiece(Depot,Case,3,3)&&MovePiece(Depot,Case,5,4)&&MovePiece(Depot,Case,6,5),
            TEXT("transfer three goods from stock to the actual display case")))return;
        const auto& Spot=Cabin06::Interact[Case];
        Move->StopMovementImmediately();
        Ch->SetActorLocation(Base+Spot.Stand+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation((Spot.At-Spot.Stand-FVector(0,0,133)).Rotation());
        Ch->ResetCamera();Advance(410);return;
    }
    if(Stage==410)
    {
        if(Elapsed<.65f)return;
        if(!CheckTools())return;
        Shot(TEXT("cabin-showcase"));Advance(411);return;
    }
    if(Stage==411)
    {
        const auto& Spot=Cabin06::Interact[Case];
        Ch->SetActorLocation(Base+Spot.Stand+FVector(0,26,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(5.5,-90.,0.));
        Ch->ResetCamera();Advance(414);return;
    }
    if(Stage==414)
    {
        if(Elapsed<.5f)return;
        if(!Check(Move->IsMovingOnGround(),TEXT("wider view from the deck is grounded")))return;
        Shot(TEXT("cabin-showcase-wide"));Advance(415);return;
    }
    if(Stage==415)
    {
        if(!Check(MovePiece(Case,Depot,6,-1),TEXT("remove thermal pack from showcase by normal transfer")))return;
        Advance(412);return;
    }
    if(Stage==412)
    {
        if(Elapsed<.18f)return;
        if(!Check(Room->ExhibitRevision==L.Revision&&Room->DisplayStands.Num()==3&&LockerSave.Showcase.Num()==3&&
            !Room->Exhibits.ContainsByPredicate([](const auto& Part){return Part&&Part->GetStaticMesh()&&Part->GetStaticMesh()->GetName()==TEXT("SM_DawnQuartz");}),
            TEXT("taking an exhibit removes the right prop and its stand")))return;
        if(!Check(MovePiece(Depot,Case,6,5),TEXT("return same thermal pack to its old slot")))return;
        Advance(413);return;
    }
    if(Stage==413)
    {
        if(Elapsed<.18f||!CheckTools())return;
        Room->Site=RackA;Room->Show(ECabinPage::Drawer);Advance(14);return;
    }
    if(Stage==14)
    {
        if(Elapsed<.4f)return;
        Shot(TEXT("cabin-collection"));
        if(!Check(Room->Exhibits.Num()>=12,TEXT("meshes on racks, lower drawers, wardrobe and display")))return;
        Advance();return;
    }
    if(Stage==15)
    {
        Hotkey(EKeys::Escape);
        Move->StopMovementImmediately();
        const auto Stand=Cabin06::Interact[5].Stand;
        Ch->SetActorLocation(Base+FVector(165,Stand.Y-73,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-17,80,0));
        Ch->ResetCamera();Advance();return;
    }
    if(Stage==16)
    {
        if(Elapsed<.45f)return;
        Shot(TEXT("cabin-guns"));Advance();return;
    }
    if(Stage==17)
    {
        Room->Site=Locker;Room->Show(ECabinPage::Drawer);
        for(int I=0;I<7;++I)Hotkey(EKeys::Down);
        auto* HUD=Cast<ARidgeHUD>(GetHUD());
        if(!Check(HUD&&Room->DrawerTop==65,TEXT("scroll stops at row eighty")))return;
        const auto* Found=L.Shelves.FindByPredicate([](const FFogTile& T){return T.Kind==FogStore::RifleFull&&!T.bTurned;});
        if(!Check(Found!=nullptr,TEXT("upright two-cell magazine available for input exercise")))return;
        const auto Saved=*Found;
        const auto Origin=FVector2D((HUD->Width-1272)*.5,(HUD->Height-714)*.5);
        auto Pointer=[&](bool Press,FVector2D At)
        {
            if(HUD->Width>0)
            {
                if(Press){PointerDownAt=At*HUD->Scale;Key(EKeys::LeftMouseButton);}
                else{PointerUpAt=At*HUD->Scale;KeyUp(EKeys::LeftMouseButton);}
            }
            else Room->DrawerPointer(Press,At);
        };
        const FVector2D From=Origin+FVector2D(694+Saved.Cell%16*34,135+(Saved.Cell/16+1)*34);
        const FVector2D AtEnd=Origin+FVector2D(694+15*34,135+14*34);
        const int Before=L.Revision;
        Hotkey(EKeys::Home);Pointer(true,From);
        if(!Check(Room->InHand==Saved&&Room->Offset.Y==1,TEXT("pick by the lower cell at real HUD scale")))return;
        Hotkey(EKeys::R);
        for(int I=0;I<7;++I)Hotkey(EKeys::PageDown);
        Pointer(false,AtEnd);
        if(!Check(LockerSave.Locker.IsEmpty()&&L.Shelves.Contains(Saved)&&L.Revision==Before,TEXT("rotated magazine crossing the last column is refused")))return;
        Hotkey(EKeys::Home);Pointer(true,From);
        for(int I=0;I<7;++I)Hotkey(EKeys::PageDown);
        Pointer(false,AtEnd);
        if(!Check(LockerSave.Locker.IsEmpty()&&L.Shelves.Contains(FFogTile{FogStore::RifleFull,1263,false})&&!L.Shelves.Contains(Saved)&&L.Revision==Before+1&&
            L.Count(FogStore::RifleFull)==3,TEXT("drag to last two cells; both cells belong to one item")))return;
        if(!Check(!Transfer(*V,{Before,Depot,Locker,Saved,0,false})&&L.Revision==Before+1,TEXT("duplicate release rejected on the prior revision")))return;
        const auto Copy=L;
        FFogSpec Loaded=Built;
        Loaded.Seated=FogStore::RifleFull;
        const int Limit=L.ReadyRows()*FogStore::DepotWidth;
        const int Packet=FogStore::Supply(1,60,true);
        const FFogTile Border(FogStore::RifleFull,Limit-16);
        if(!Check(AtRisk(L,Border)==30&&AtRisk(L,{Border.Kind,Border.Cell,true})==0&&
            !AtRisk(L,{Packet,Limit-1})&&AtRisk(L,{Packet,Limit})==60&&
            !AtRisk(L,{FogStore::RifleMag,Limit})&&!AtRisk(L,{Gun,Limit,false,Built})&&
            Loaded.Valid(Gun)&&AtRisk(L,{Gun,Limit+32,false,Loaded})==30,
            TEXT("whole item rule covers rotation, exact boundary, loose stacks and gun wells")))return;
        auto Draw=Copy;
        Draw.Tier=1;
        if(!Check(Draw.ReadyRows()==L.ReadyRows()+2&&!AtRisk(Draw,Border)&&!AtRisk(Draw,{Packet,Limit}),
            TEXT("newly upgraded ready rows exempt the same real cells")))return;
        Draw=Copy;
        Draw.Shelves={{Packet,0},{FogStore::RifleFull,16,true},{FogStore::RifleMag,Limit}};
        ++Draw.Expeditions;
        if(!Check(!Contraband(Draw,Draw.Shelves)&&Inspect(Draw,L.Expeditions,0)&&Draw.Credits==L.Credits&&!Draw.Cabin.LastFine,
            TEXT("even a positive draw cannot charge legal ammo and empty magazines")))return;
        Draw=Copy;
        Draw.Shelves={Border,{Packet,Limit+1},{Gun,Limit+32,false,Loaded}};
        if(!Check(Contraband(Draw,Draw.Shelves)==120&&Fine(120,1000)==252&&Fine(180,1000)==360&&
            Fine(30,0)==0&&Fine(30,12)==12&&RiskText(30,72).Contains(TEXT("72 CR"))&&
            RiskText(0,500)==TEXT("无超线存弹"),TEXT("shelf warning and fines use loaded rounds and post-fee cash cap")))return;
        Draw.Credits=21;++Draw.Expeditions;
        if(!Check(Inspect(Draw,L.Expeditions,0)&&Draw.Cabin.LastFine==21&&Draw.Credits==0&&
            !Inspect(Draw,L.Expeditions,0)&&Draw.Cabin.LastFine==21,TEXT("small wallet debited precisely once")))return;
        for(int Roll=0;Roll<4;++Roll)
        {
            Draw=Copy;
            Draw.Cabin.LastFine=39;
            if(!Check(!Inspect(Draw,L.Expeditions,Roll)&&Draw.Credits==L.Credits,
                TEXT("browsing or returning to the same trip cannot charge")))return;
            ++Draw.Expeditions;
            if(!Check(Inspect(Draw,L.Expeditions,Roll)&&Draw.Cabin.LastFine==(Roll?0:72)&&Draw.Credits==L.Credits-(Roll?0:72),
                TEXT("one of four draws bills only the magazine outside the safe rows")))return;
        }
        Draw=Copy;
        ++Draw.Expeditions;
        if(!Check(Inspect(Draw,L.Expeditions,0)&&Draw.Credits==L.Credits-72&&
            !Inspect(Draw,L.Expeditions,0)&&Draw.Credits==L.Credits-72,TEXT("inspection charged only once on this deployment")))return;
        Draw=Copy;++Draw.Expeditions;
        if(!Check(Inspect(Draw,L.Expeditions,3)&&Draw.Credits==L.Credits&&Draw.Cabin.LastFine==0,TEXT("passed inspection does not charge")))return;
        const int LastMag=L.Shelves.IndexOfByKey(FFogTile{FogStore::RifleFull,1263,false});
        const auto OriginalFit=V->Selected;
        if(!Check(LastMag>=0&&V->AddSupply(FogStore::RifleFull,LastMag)&&!Contraband(L,V->LockerItems())&&
            L.Credits==Copy.Credits&&V->SetFit(OriginalFit)&&Contraband(L,V->LockerItems())==30&&L.Revision==Copy.Revision,
            TEXT("equipping the risky twin removes only its quote and undo restores it without debit")))return;
        Pointer(true,AtEnd);Pointer(false,AtEnd);
        Advance();return;
    }
    if(Stage==18)
    {
        if(Elapsed<.4f)return;
        if(!Recovered())return;
        Shot(TEXT("cabin-locker"));Advance();return;
    }
    if(Stage==27)
    {
        if(Elapsed<.8f)return;
        if(Mixing)
        {
            if(!bObserved){BeginMix();bObserved=true;return;}
            if(Elapsed<1.9f)return;
            if(!ReadMix(TEXT("looking through glass"),false)||
                !Check(Room->WaterGain>Room->InsideGain,TEXT("sea becomes the louder layer near the window")))return;
        }
        if(!Check(Room->Panel==ECabinPage::Window&&Room->CloseLook>.99f&&Room->SeaSurface&&Room->PortLight&&
            FVector::Dist(Ch->LastCam,Base+FVector(240,-186,157))<3.,TEXT("window inspection stays inside the rim and moves to a live sea surface")))return;
        if(!Check(HasLayer(Room,TEXT("SM_CabinCoast06"),FVector::ZeroVector)&&
            HasLayer(Room,TEXT("SM_CabinFire06"),FVector::ZeroVector)&&
            HasLayer(Room,TEXT("SM_CabinSmoke06"),FVector::ZeroVector)&&
            Room->CoastFire&&Room->CoastSmoke&&Room->SkyPanel.IsValid()&&
            Room->SkyPanel->GetMaterial(0)==Room->CoastSky,
            TEXT("one shared shore with rooted fire and smoke visible from ship and deck")))return;
        int Tanks=0;
        for(auto* Item:Room->GetComponents())
        {
            auto* M=Cast<UStaticMeshComponent>(Item);
            if(!M||!M->GetStaticMesh()||M->GetStaticMesh()->GetFName()!=TEXT("SM_CabinTank06"))continue;
            const bool West=M->GetRelativeLocation().X<-3000;
            if(!Check(M->IsRegistered()&&M->IsVisible()&&!M->IsCollisionEnabled()&&
                M->GetRelativeLocation().Equals(West?FVector(-4300,-28396.91,-871.38):FVector(-1950,-28522.41,-1100),.1)&&
                FMath::Abs(M->GetRelativeScale3D().X-(West?1.:400./520.))<.001,
                TEXT("sized fuel tanks stay anchored to the two foundations without phantom collisions")))return;
            Tanks+=West?1:3;
        }
        if(!Check(Tanks==4&&Room->Escort&&!Room->Escort->IsCollisionEnabled()&&Room->Escort->IsVisible()&&
            Room->Escort->GetStaticMesh()->GetFName()==TEXT("SM_CabinEscort06")&&
            FMath::Abs(Room->Escort->GetStaticMesh()->GetBounds().BoxExtent.X-4800)<2,
            TEXT("one tank each side of the wreck and a full 96 m escort beyond the porthole")))return;
        Room->PreviewHour=12.f;
        Advance(2710);return;
    }
    if(Stage==2710||Stage==2711)
    {
        if(Elapsed<.7f)return;
        const bool Day=Stage==2710;
        const auto State=Room->CoastFire->K2_GetVectorParameterValue(TEXT("CoastState"));
        const auto Hull=Room->Escort->GetRelativeLocation();
        if(!Check(State.Equals(Room->CoastSmoke->K2_GetVectorParameterValue(TEXT("CoastState")),.001f)&&
            Room->CoastSky->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(FFogSun(Day?12.f:1.f).Direction(),.0001f)&&
            State.R>0&&State.G==(Day?1.f:0.f)&&FMath::Abs(Hull.Z+1150.)<14&&Room->CloseLook>.99f&&
            Room->CoastSky->K2_GetVectorParameterValue(TEXT("CoastalLight")).Equals(
                Day?FLinearColor::White:FLinearColor(.033f,.056f,.101f),.0001f)&&
            Room->CoastLand->K2_GetVectorParameterValue(TEXT("CoastalLight")).Equals(FFogSun(Day?12.f:1.f).LandColor(),.0001f),
            TEXT("port sky, rising smoke and shore fires agree on day and night and keep a wet waterline")))return;
        if(!Check(Room->BridgeGlass&&Room->MastLamps&&Room->BridgeGlass!=Room->MastLamps&&
            Room->Escort->GetMaterial(Room->Escort->GetMaterialIndex(TEXT("CoastBridge")))==Room->BridgeGlass&&
            Room->Escort->GetMaterial(Room->Escort->GetMaterialIndex(TEXT("CoastLens")))==Room->MastLamps&&
            (Room->BridgeGlass->K2_GetVectorParameterValue(TEXT("WindowLight")).R>.5f)==!Day&&
            (Room->MastLamps->K2_GetVectorParameterValue(TEXT("WindowLight")).R>2.f)==!Day&&
            Room->SeaSurface->K2_GetVectorParameterValue(TEXT("CoastState")).Equals(State,.001f)&&
            Room->CoastLand->K2_GetVectorParameterValue(TEXT("CoastState")).Equals(State,.001f),
            TEXT("ship glass and mast lamps on separate hull sections with shore and water lighting in sync")))return;
        if(!Day&&!Check(State.R>ClockProbe&&!ProbeOrigin.Equals(Hull,.0001),TEXT("independent heave and advancing plume time at the window")))return;
        ProbeOrigin=Hull;
        ClockProbe=State.R;
        if(!Check(Room->LastShelter==0.f,TEXT("porthole clears indoor attenuation before looking to sea")))return;
        Shot(Day?TEXT("cabin-sea"):TEXT("cabin-sea-night"));
        Room->PreviewHour=Day?1.f:-1.f;
        Advance(Day?2711:28);return;
    }
    if(Stage==28)
    {
        Hotkey(EKeys::Escape);
        if(Mixing){Advance(407);return;}
        ++Subtest;Advance(11);return;
    }
    if(Stage==407)
    {
        if(Elapsed<1.2f)return;
        if(!Check(Room->Panel==ECabinPage::Room&&Room->CloseLook<.01f&&Room->WaterGain>.020f&&
            Room->WaterGain<Room->InsideGain,TEXT("leaving inspection restores standing distance without muting the window")))return;
        ++Subtest;Advance(11);return;
    }
    if(Stage==19)
    {
        Hotkey(EKeys::RightMouseButton);
        if(!Check(Room->InHand.Kind<0&&Room->Panel==ECabinPage::Drawer,TEXT("right-click cancels item without closing the locker")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeShelfCheck")))
        {
            const auto Key=L.Key();
            for(int I=0;I<3;++I)Hotkey(EKeys::Seven);
            if(!Check(ShelfGroup==3&&ShelfMark.Kind>=0&&ShelfMatches(ShelfMark.Kind),
                TEXT("drawer filter picks a matching item at its physical cell")))return;
            for(int I=0;I<L.Shelves.Num()&&ShelfMark.Cell!=1263;++I)Hotkey(EKeys::Eight);
            if(!Check(ShelfMark.Cell==1263&&L.Key()==Key&&Room->DrawerTop==65,
                TEXT("next matching item wraps and locates the lower half of the last magazine")))return;
        }
        Hotkey(EKeys::One);Advance(1901);return;
    }
    if(Stage==1901)
    {
        Shot(TEXT("locker-risk-shared"));Advance(1902);return;
    }
    if(Stage==1902)
    {
        auto* H=Cast<ARidgeHUD>(GetHUD());
        const FFogTile Last(FogStore::RifleFull,1263,false);
        const FFogTile Near(FogStore::RifleFull,1262,false);
        if(!Check(H&&Page==EFogPage::Warehouse&&H->BoardPage==Page&&ShelfTop==61&&
            H->Board.Tiles.Contains(Last)&&H->Board.Tiles==V->LockerItems()&&H->Board.At(1279)==H->Board.At(1263),
            TEXT("fitting desk opens at the shared bottom row and shows both cells of the same magazine")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeShelfCheck"))&&
           !Check(ShelfGroup==3&&L.Shelves.IsValidIndex(Choice)&&L.Shelves[Choice]==Last&&ShelfMark==Last,
                TEXT("desk restores drawer category, exact item, condition and cell")))return;
        const auto Point=H->BoardAt+FVector2D(15.5,79.5)*H->CellSide;
        const int Revision=L.Revision;
        if(!Check(H->DropAt(Point)==1279&&H->DropAt(Point+FVector2D(0,H->CellSide))<0&&H->BeginDrag(this,Point),
            TEXT("last visible cell hit-tests and the row beyond it does not")))return;
        H->ReleaseDrag(this,Point-FVector2D(H->CellSide,0));
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeShelfCheck")))
        {
            if(!Check(ShelfMark==Near,TEXT("moving a real tile also moves its focus")))return;
            Hotkey(EKeys::Tab);Hotkey(EKeys::Tab);
            if(!Check(Room->Panel==ECabinPage::Drawer&&Room->Site==Locker&&Room->DrawerTop==65&&ShelfMark==Near&&ShelfGroup==3,
                TEXT("cabin reopens on the same moved tile without resetting the filter")))return;
            Hotkey(EKeys::One);
            if(!Check(Page==EFogPage::Warehouse&&L.Shelves.IsValidIndex(Choice)&&L.Shelves[Choice]==Near,
                TEXT("both entry points still refer to the single moved item")))return;
        }
        if(!Check(L.Revision==Revision+1&&V->LockerItems().Contains(Near)&&!L.Shelves.Contains(Last)&&L.Placed(),
            TEXT("dragging by the lower cell on the fitting desk moves the same physical magazine")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Tab);
        if(!Check(Page==EFogPage::Field&&Room->Panel==ECabinPage::Drawer&&Room->Site==Locker&&
            Transfer(*V,{L.Revision,Locker,Locker,Near,1263,false})&&V->LockerItems().Contains(Last)&&
            !L.Shelves.Contains(Near)&&L.Count(FogStore::RifleFull)==3&&L.Placed(),
            TEXT("return to the cabin drawer and restore that item without a second stock count")))return;
        Hotkey(EKeys::Escape);
        const int Prev=L.Revision;
        if(!Check(V->NeedsReport()&&!V->Start()&&L.Revision==Prev&&L.Expeditions==0,
            TEXT("formal deployment refused before report without taking inventory")))return;
        V->bPractice=true;
        if(!Check(!V->NeedsReport(),TEXT("practice exempt from gun desk")))return;
        V->bPractice=false;
        Room->Show(ECabinPage::Passage);
        Hotkey(EKeys::Four);Hotkey(EKeys::Three);Hotkey(EKeys::Three);
        if(!Check(LockerSave.Fed==1&&L.Revision==Prev+1&&L.Credits==1800,TEXT("free crew meal once until launch")))return;
        Hotkey(EKeys::F3);
        if(!Check(PersonalVitals&&PersonalVitals->Food==100&&PersonalVitals->Sim.S.Water==100&&
            LockerSave.Fed==1&&L.Revision==Prev+1,TEXT("meal preview does not consume the departure meal or save")))return;
        Hotkey(EKeys::F3);
        Hotkey(EKeys::Escape);Hotkey(EKeys::One);Hotkey(EKeys::Three);
        if(!Check(Room->DeckShift==0&&Room->Wheels.Num()==3&&Room->Panel==ECabinPage::Room,TEXT("maintenance uses real deck assets, independent of live inventory")))return;
        Hotkey(EKeys::Escape);
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSheet"))){Advance(1991);return;}
    }
    if(Stage==1991||Stage==1902)
    {
        if(Stage==1991)
        {
            if(!Check(Room->Panel==ECabinPage::Maintenance,TEXT("interrupted valve task has a return choice")))return;
            if(!bObserved){Shot(TEXT("deck-pause"));bObserved=true;return;}
        }
        Hotkey(EKeys::F4);
        if(!Check(Page==EFogPage::Depot&&Room->DeckShift<0&&LockerSave.Cards==0&&L.Credits==1800,
            TEXT("maintenance reaches preparation in two inputs without awarding unfinished work")))return;
        Hotkey(EKeys::Escape);Room->Show(ECabinPage::Deck);Hotkey(EKeys::Three);
        if(!Check(Room->DeckShift==0&&Room->Panel==ECabinPage::Room,TEXT("may resume the same inspection")))return;
        Subtest=0;Advance(20);return;
    }
    const FVector DeckBase=Base+FVector(0,-1000,525);
    auto AimStation=[&](int I)
    {
        constexpr double EyeZ=157.;
        const FVector Faces[]={{-492,-361,107},{787,-131,107},{393,383,107},{-921,532,91}};
        const FVector Stations[]={{-492,-225,0},{655,-131,0},{393,252,0},{-921,402,0}};
        Move->StopMovementImmediately();
        Ch->SetActorLocation(DeckBase+Stations[I]+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1.),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);
        SetControlRotation((Faces[I]-Stations[I]-FVector(0,0,EyeZ)).Rotation());
        Ch->ResetCamera();
    };
    if(Stage==20)
    {
        if(Elapsed<.65f)return;
        if(Mixing)
        {
            if(!bObserved){BeginMix();bObserved=true;return;}
            if(Elapsed<1.75f)return;
            if(!ReadMix(TEXT("open deck"),false)||
                !Check(Room->WaterGain>.053f&&Room->InsideGain<.015f,TEXT("waves take over on deck")))return;
        }
        if(!Check(Move->IsMovingOnGround()&&FMath::Abs(Feet.Z-525)<5,TEXT("walkable steel deck with retained player")))return;
        const auto Offset=DeckBase-Base;
        if(!Check(HasLayer(Room,TEXT("SM_WatchDeck06"),Offset),
            TEXT("one maintenance detail layer registered with the service deck")))return;
        for(const auto& At:{FVector(-850,-562,0),FVector(1082,262,0)})
        {
            FHitResult Hit;
            const FVector Start=DeckBase+At+FVector(0,0,110);
            if(!Check(GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,122),ECC_Pawn)&&
                Hit.GetActor()==Room&&FMath::Abs(Hit.ImpactPoint.Z-DeckBase.Z-55.)<.2,
                TEXT("raised mooring posts have a real 55 cm player barrier")))return;
        }
        if(!Check(Room->LastShelter==0.f,TEXT("service deck receives outdoor fill even at the same hour")))return;
        Shot(TEXT("cabin-deck"));Advance(2010);return;
    }
    if(Stage==2010)
    {
        Room->PreviewHour=12.f;
        SetControlRotation(FRotator(-3,-90,0));
        Ch->ResetCamera();
        Advance(2011);return;
    }
    if(Stage==2011||Stage==2012)
    {
        if(Elapsed<.75f)return;
        const bool Day=Stage==2011;
        if(!Check(Room->DeckShift==0&&Room->Daylight==(Day?1.f:0.f)&&Room->CloseLook<.01f&&
            FMath::Abs(Ch->LastCam.Z-DeckBase.Z-157.)<30.&&Move->IsMovingOnGround(),
            TEXT("maintenance deck sees the same horizon at actual player eye height without window zoom")))return;
        int Lit=0,Shadowed=0;
        for(const auto& Lamp:Room->DeckLamps)
        {
            if(IsValid(Lamp)&&Lamp->IsVisible()&&Lamp->Intensity>0.f)
            {
                ++Lit;
                if(Lamp->CastShadows)++Shadowed;
            }
        }
        if(!Check(Room->DeckLamps.Num()==10&&Lit==(Day?0:10)&&Shadowed==(Day?0:4),
            TEXT("deck fixtures extinguish at noon and cast local shadows at night")))return;
        Shot(Day?TEXT("deck-sea"):TEXT("deck-sea-night"));
        Room->PreviewHour=Day?1.f:-1.f;
        Advance(Day?2012:230);return;
    }
    if(Stage==230)
    {
        Move->StopMovementImmediately();
        Ch->SetActorLocation(DeckBase+FVector(-640,-330,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1.),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);
        SetControlRotation(FVector(-210,-280,-147).Rotation());
        Ch->ResetCamera();
        Advance();return;
    }
    if(Stage==231)
    {
        if(Elapsed<.6f)return;
        Shot(TEXT("cabin-moor"));Advance(21);return;
    }
    if(Stage==21)
    {
        Room->PreviewHour=Subtest==1?1.f:12.f;
        AimStation(Subtest);Advance();return;
    }
    if(Stage==22)
    {
        if(Elapsed<.38f)return;
        if(!Check(Room->ValveTarget()==Subtest&&Move->IsMovingOnGround(),TEXT("reachable valve faces player")))return;
        if(!Check(Room->Witness.Num()==3&&Room->Needles.Num()==6&&!Room->Witness[Subtest]->IsVisible()&&
            (Subtest==0||Room->Witness[Subtest-1]->IsVisible()),TEXT("instrument panel restores persisted valve receipts on re-entry")))return;
        Hotkey(EKeys::F);Hotkey(EKeys::F);
        if(!Check(Room->Valve==Subtest&&LockerSave.Cards==(1<<Subtest)-1,TEXT("duplicate F cannot skip work")))return;
        Advance();return;
    }
    if(Stage==23)
    {
        if(Elapsed<.65f)return;
        if(Mixing&&!Check(IsValid(Room->WheelSound)&&Room->WheelSound->IsPlaying(),TEXT("mechanical sound follows an active turn")))return;
        if(!Check(Room->Stroke>.2f&&Room->Stroke<.9f,TEXT("valve in motion before result")))return;
        const auto Angle=Room->Needles[Subtest*2]->GetRelativeRotation().Roll;
        if(!Check(!Room->Witness[Subtest]->IsVisible()&&(Subtest==0?Angle>-41.&&Angle<87.:
            Subtest==1?Angle<69.&&Angle>-19.:Angle>-48.&&Angle<2.),TEXT("pressure responds before the receipt light")))return;
        Shot(Subtest==0?TEXT("cabin-valve"):Subtest==1?TEXT("cabin-pump-night"):TEXT("cabin-return"));
        Advance();return;
    }
    if(Stage==24)
    {
        if(Elapsed<1.45f)return;
        if(Mixing&&!Check(!IsValid(Room->WheelSound),TEXT("valve clears its voice on release")))return;
        if(!Check(Room->Witness[Subtest]->IsVisible(),TEXT("only the completed job turns on its witness")))return;
        if(Subtest==1)Shot(TEXT("cabin-pump-checked"));
        if(!Check(Room->Valve==-1&&LockerSave.Cards==(2<<Subtest)-1&&L.Credits==1800,TEXT("one valve persists and does not pay early")))return;
        const int Rev=L.Revision;
        Hotkey(EKeys::F);
        if(!Check(L.Revision==Rev&&Room->Valve<0,TEXT("finished valve cannot be farmed repeatedly")))return;
        if(Subtest==0)
        {
            Hotkey(EKeys::Escape);Hotkey(EKeys::Enter);
            if(!Check(Room->DeckShift<0&&Room->DeckParts.IsEmpty()&&Room->DeckLamps.IsEmpty()&&Room->Witness.IsEmpty()&&Room->Needles.IsEmpty()&&LockerSave.Cards==1&&L.Credits==1800,TEXT("early exit without earnings keeps partial inspection")))return;
            Room->Show(ECabinPage::Deck);Hotkey(EKeys::Three);
        }
        if(++Subtest<3){Advance(21);return;}
        Room->PreviewHour=-1.f;
        AimStation(3);Advance();return;
    }
    if(Stage==25)
    {
        if(!Check(Room->ValveTarget()==3,TEXT("return at numbered hatch")))return;
        Hotkey(EKeys::F);
        if(!Check(Room->DeckShift<0&&Room->DeckLamps.IsEmpty()&&LockerSave.Shifts==1&&L.Credits==1990&&!LockerSave.Cards&&!Room->SettleShift()&&
            L.Expeditions==0&&L.Credits==1990&&L.Count(FogStore::RifleFull)==3,TEXT("one receipt, no rare rewards, no double payout or expedition loss")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Enter);
        if(!Check(!bChangingWorld&&Room->Panel==ECabinPage::Smith&&bDepartureHints&&Room->Hint.Contains(TEXT("4")),
            TEXT("action desk routes unregistered deployment to the gun desk")))return;
        Shot(TEXT("cabin-issue"));Advance();return;
    }
    if(Stage==26)
    {
        Hotkey(EKeys::Four);
        if(!Check(!V->NeedsReport()&&Page==EFogPage::Depot&&LockerSave.Issued==0&&L.Count(FogStore::Box)==2,TEXT("registration reserves, never gives sellable stock before departure")))return;
        const int Rev=L.Revision;
        Hotkey(EKeys::Escape);Room->Show(ECabinPage::Smith);Hotkey(EKeys::Four);
        if(!Check(L.Revision==Rev&&L.Count(FogStore::Box)==2,TEXT("second registration on same expedition is inert")))return;
        Advance(1903);return;
    }
    if(Stage==1903)
    {
        if(Elapsed<.45f)return;
        Shot(TEXT("locker-risk-departure"));
        Advance(1904);return;
    }
    if(Stage==1904)
    {
        // A plan can become unaffordable after fitting. Keep the real ledger intact.
        const int Rev=L.Revision;
        L.Credits=230;V->Kit=1;
        Hotkey(EKeys::Enter);
        if(!Check(!bChangingWorld&&L.Revision==Rev&&!L.Expeditions&&L.Credits==230&&
            DepartureReason.Contains(TEXT("10 CR"))&&V->Report.IsEmpty()&&bDepartureHints,
            TEXT("deployment explains the exact shortage before charging the player")))return;
        Advance(1905);return;
    }
    if(Stage==1905)
    {
        if(Elapsed<.3f)return;
        Shot(TEXT("cabin-refusal"));
        Advance(1906);return;
    }
    if(Stage==1906)
    {
        using namespace FogProbe;
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!Check(H!=nullptr,TEXT("departure page HUD active")))return;
        const auto* Toggle=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::H;});
        if(!Check(Toggle!=nullptr,TEXT("collapse departure explanation control is present")))return;
        const auto P=FVector2D(H->Left,H->Top)+(Toggle->P+Toggle->Size*.5)*H->Scale;
        if(!Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
            TEXT("real mouse click on hide deployment explanations")))return;
        Advance(1909);return;
    }
    if(Stage==1909)
    {
        if(Elapsed<.15f)return;
        if(!Check(!bDepartureHints&&Page==EFogPage::Depot,TEXT("mouse toggle applied before retry")))return;
        const int Rev=L.Revision;
        Hotkey(EKeys::Enter);
        if(!Check(!bDepartureHints&&!bChangingWorld&&L.Revision==Rev&&!L.Expeditions&&L.Credits==230&&
            DepartureReason.Contains(TEXT("10 CR"))&&V->Report.IsEmpty(),
            TEXT("hidden deployment explanations never bypass the fare or mutate supplies")))return;
        Advance(1907);return;
    }
    if(Stage==1907)
    {
        if(Elapsed<.25f)return;
        Shot(TEXT("cabin-refusal-muted"));Advance(1908);return;
    }
    if(Stage==1908)
    {
        Hotkey(EKeys::Up);
        if(!Check(DepartureReason.IsEmpty(),TEXT("changing departure plan clears the old reason")))return;
        V->Kit=0;L.Credits=1990;
        EndBench();
    }
}
#endif
