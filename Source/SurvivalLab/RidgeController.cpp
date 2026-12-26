#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogVisit.h"
#include "FogParty.h"
#include "FogBuddy.h"
#include "FogCabin.h"
#include "ClinicControl.h"
#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Camera/PlayerCameraManager.h"
#include "AudioDevice.h"

ARidgeController::ARidgeController()
{
    bShowMouseCursor=true;
    bEnableClickEvents=false;
    Bay=CreateDefaultSubobject<UClinicControl>(TEXT("TrainingMedicalInput"));
    bAutoManageActiveCameraTarget=true;
}
ARidgeCharacter* ARidgeController::Runner()const{return Cast<ARidgeCharacter>(GetPawn());}
void ARidgeController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    // Set up each world's authored key, never the shadowless ambient fill.
    // Contact length is measured in cm, not a percentage of the viewport.
    for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It)
    {
        auto* Key=It->FindComponentByClass<UDirectionalLightComponent>();
        if(!Key||!Key->CastShadows||Key->Mobility!=EComponentMobility::Movable)continue;
        Key->ContactShadowLengthInWS=true;
        Key->ContactShadowLength=5.6f;
        Key->ContactShadowCastingIntensity=.52f;
        Key->ContactShadowNonCastingIntensity=0.f;
        Key->SetShadowBias(.414f);
        Key->SetShadowSlopeBias(.52f);
        Key->SetCascadeDistributionExponent(3.47f);
        Key->SetCascadeTransitionFraction(.18f);
        Key->SetShadowDistanceFadeoutFraction(.15f);
        Key->MarkRenderStateDirty();
    }
#if !UE_BUILD_SHIPPING
    for(auto Param:{TEXT("RidgeClinic"),TEXT("RidgeClinicUI"),TEXT("RidgeCheck"),TEXT("RidgeStride"),TEXT("RidgeClimb"),TEXT("RidgeReel"),TEXT("RidgeNet"),TEXT("RidgeRoute"),TEXT("RidgeInput"),TEXT("RidgeProfile"),TEXT("RidgeAudio"),TEXT("RidgeRival"),TEXT("RidgeFog"),TEXT("RidgeRecover"),TEXT("RidgeContest"),TEXT("RidgeGates")})
        bTesting|=FParse::Param(FCommandLine::Get(),Param);
    for(auto Param:{TEXT("RidgeFog"),TEXT("RidgeRecover"),TEXT("RidgeContest"),TEXT("RidgeGates")})
        bFogCheck|=FParse::Param(FCommandLine::Get(),Param);
    if(bFogCheck&&Voyage()){Checks=Voyage()->CheckTotal;Fails=Voyage()->Rejected;}
#endif
    if(GetNetMode()==NM_Client&&InFog())GetWorld()->SpawnActor<AFogRun>();
    if(PlayerCameraManager){PlayerCameraManager->ViewPitchMin=-72;PlayerCameraManager->ViewPitchMax=72;}
    FocusLost=FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this,&ARidgeController::LostFocus);
    Reactivate=FCoreDelegates::ApplicationHasReactivatedDelegate.AddUObject(this,&ARidgeController::RegainFocus);
    SetCapture(false);
    LoadBindings();
    if(auto* V=Voyage())
    {
        Sensitivity=V->Sensitivity;Volume=V->Volume;
        if(GetNetMode()==NM_Standalone&&GetWorld()->GetMapName().EndsWith(TEXT("Fogline")))
        {
            V->Load();
            if(auto* Call=UFogVisit::Get(GetWorld()))Call->OnShip(*this);
            if(auto* Room=UFogParty::Get(GetWorld()))Room->Clear();
            bStartDepot=V->bBackToCamp;
            UFogOrigin::Restore(*this);
            if(bStartDepot&&FirstReel()&&(!PersonalStory||(!PersonalStory->Active()&&!PersonalStory->Path)))PlayNews(false);
            V->bBackToCamp=true;
        }
        else if(GetNetMode()==NM_Standalone)UFogOrigin::Restore(*this);
    }
    RestoreAppearance();
    CompassSetting(false);
    SetMix(Volume);
    if(!InFog()&&Page==EFogPage::Field)Notice(TEXT("基地 06     /     空格跳跃，长按攀爬，F1 查看操作"));
}
void ARidgeController::EndPlay(const EEndPlayReason::Type Why)
{
    VideoSheet.Close(*this);
    CloseNews(false);
    StopPlayback();
    if(IsValid(Quarters)&&!bChangingWorld&&Why!=EEndPlayReason::LevelTransition)Quarters->TrackPage(true);
    if(FocusLost.IsValid())FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(FocusLost);
    if(Reactivate.IsValid())FCoreDelegates::ApplicationHasReactivatedDelegate.Remove(Reactivate);
    Super::EndPlay(Why);
}
void ARidgeController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);ResetHeld();
    if(HasActorBegunPlay())RestoreAppearance();
}
FString ARidgeController::AppearanceFile()const
{
    const FString Root=FPaths::ProjectSavedDir();
    if(bTesting)
    {
        // Use the existing sanitised suffix to isolate fresh and recovery runs.
        if(!bFogCheck||!Voyage())return {};
        return Root/TEXT("RidgeTests")/(Voyage()->SlotName(0)+TEXT("-look.ini"));
    }
    return Root/TEXT("Config/FoglineAppearance.ini");
}
bool ARidgeController::DebugField()const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return FParse::Param(FCommandLine::Get(),TEXT("FogDebugHUD"));
#endif
}

void ARidgeController::MapDoubleTap()
{
    if(Page!=EFogPage::Field||!InFog())return;
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Now-OverviewFirst<=.38&&Now>=OverviewFirst)
    {
        OverviewEnd=Now<OverviewEnd?-1.:Now+6.;
        OverviewFirst=-1.;
    }
    else OverviewFirst=Now;
}

bool ARidgeController::OverviewVisible()const
{
    return Page==EFogPage::Field&&GetWorld()->GetRealTimeSeconds()<OverviewEnd;
}

void ARidgeController::CompassSetting(bool Toggle)
{
    if(!IsLocalController())return;
    if(Toggle){bCompass=!bCompass;SaveDisplay();return;}
    const FString Base=AppearanceFile();
    if(Base.IsEmpty())return;
    const FString Path=FPaths::ChangeExtension(Base,TEXT("hud.ini"));
    if(!FPaths::FileExists(Path))return;
    FConfigFile File;
    File.Read(Path);
    int32 Percent=0;
    if(File.GetInt(TEXT("Display"),TEXT("MixPercent"),Percent)&&Percent>=0&&Percent<=100)Volume=Percent/100.f;
    File.GetBool(TEXT("Display"),TEXT("Compass"),bCompass);
    File.GetBool(TEXT("Display"),TEXT("LargePrint"),bLargePrint);
    File.GetBool(TEXT("Display"),TEXT("ReduceMotion"),bReduceMotion);
    File.GetBool(TEXT("Display"),TEXT("DepartureHints"),bDepartureHints);
    int32 Learned=0;
    if(File.GetInt(TEXT("Display"),TEXT("FirstSteps"),Learned)&&Learned>=0&&Learned<=FFogFirst::All)
        FirstSteps.Learned=Learned;
    int32 Loaded=0;
    if(File.GetInt(TEXT("Display"),TEXT("HorizontalFOV"),Loaded)&&Loaded>=70&&Loaded<=110&&Loaded%5==0)
        ViewDegrees=Loaded;
    // Persist slider ticks, independent of locale and of per-map controller lifetime.
    if(File.GetInt(TEXT("Display"),TEXT("MouseTenths"),Loaded)&&Loaded>=2&&Loaded<=20)
    {
        Sensitivity=Loaded/10.f;
        if(auto* V=Voyage())V->Sensitivity=Sensitivity;
    }
}

void ARidgeController::StepSensitivity(bool Increase,bool ShowValue)
{
    if(!IsLocalController())return;
    const int32 Tick=FMath::Clamp(FMath::RoundToInt(Sensitivity*10.f)+(Increase?1:-1),2,20);
    if(ShowValue)Notice(FString::Printf(TEXT("视角灵敏度   %.1f"),Tick/10.f));
    if(Sensitivity==Tick/10.f)return;
    Sensitivity=Tick/10.f;
    if(auto* V=Voyage())V->Sensitivity=Sensitivity;
    SaveDisplay();
}

bool ARidgeController::SaveDisplay()
{
    bSettingsUnsaved=true;
    const FString Base=AppearanceFile();
    if(Base.IsEmpty())return false;
    const FString Path=FPaths::ChangeExtension(Base,TEXT("hud.ini"));
    FConfigFile File,ReadBack;
    if(FPaths::FileExists(Path))File.Read(Path);
    File.SetBool(TEXT("Display"),TEXT("Compass"),bCompass);
    File.SetBool(TEXT("Display"),TEXT("LargePrint"),bLargePrint);
    File.SetBool(TEXT("Display"),TEXT("ReduceMotion"),bReduceMotion);
    File.SetBool(TEXT("Display"),TEXT("DepartureHints"),bDepartureHints);
    File.SetInt64(TEXT("Display"),TEXT("FirstSteps"),FirstSteps.Learned);
    File.SetInt64(TEXT("Display"),TEXT("HorizontalFOV"),ViewDegrees);
    const int32 Tick=FMath::RoundToInt(Sensitivity*10.f);
    File.SetInt64(TEXT("Display"),TEXT("MouseTenths"),Tick);
    const int32 Mix=FMath::RoundToInt(Volume*100.f);
    File.SetInt64(TEXT("Display"),TEXT("MixPercent"),Mix);
    FString Contents;
    File.WriteToString(Contents);
    bool Check=!bCompass,Show=!bDepartureHints,Large=!bLargePrint,Reduced=!bReduceMotion;
    int32 Lens=0,Mouse=0,ReadMix=-1,ReadSteps=-1;
    const FString Temp=Path+TEXT(".tmp");
    auto& Files=IFileManager::Get();
    const bool Saved=!Contents.IsEmpty()&&FFileHelper::SaveStringToFile(Contents,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if(Saved)ReadBack.Read(Temp);
    if(!Saved||!ReadBack.GetBool(TEXT("Display"),TEXT("Compass"),Check)||Check!=bCompass||
       !ReadBack.GetBool(TEXT("Display"),TEXT("LargePrint"),Large)||Large!=bLargePrint||
       !ReadBack.GetBool(TEXT("Display"),TEXT("ReduceMotion"),Reduced)||Reduced!=bReduceMotion||
        !ReadBack.GetBool(TEXT("Display"),TEXT("DepartureHints"),Show)||Show!=bDepartureHints||
       !ReadBack.GetInt(TEXT("Display"),TEXT("FirstSteps"),ReadSteps)||ReadSteps!=FirstSteps.Learned||
       !ReadBack.GetInt(TEXT("Display"),TEXT("HorizontalFOV"),Lens)||Lens!=ViewDegrees||
       !ReadBack.GetInt(TEXT("Display"),TEXT("MouseTenths"),Mouse)||Mouse!=Tick||
       !ReadBack.GetInt(TEXT("Display"),TEXT("MixPercent"),ReadMix)||ReadMix!=Mix||
       !Files.Move(*Path,*Temp,true))
    {
        Files.Delete(*Temp,false);
        Notice(TEXT("设置已生效，但未能保存到本机。"));
        UE_LOG(LogTemp,Warning,TEXT("Failed to persist display choices"));
        return false;
    }
    bSettingsUnsaved=false;
    return true;
}

void ARidgeController::SetViewDegrees(int32 Angle)
{
    if(!IsLocalController())return;
    const int32 NewValue=5*FMath::RoundToInt(FMath::Clamp(Angle,70,110)/5.f);
    if(NewValue==ViewDegrees)return;
    ViewDegrees=NewValue;
    SaveDisplay();
}

bool ARidgeController::ViewKey(FKey K)
{
    if(K==EKeys::T)
    {
        bLargePrint=!bLargePrint;
        SaveDisplay();
        return true;
    }
    if(K!=EKeys::Hyphen&&K!=EKeys::Equals)return false;
    SetViewDegrees(ViewDegrees+(K==EKeys::Equals?5:-5));
    return true;
}

float ARidgeController::LensDegrees(float AtDefault)const
{
    // Scale the tangent of the half angle, keeping the apparent magnification of each lens.
    if(ViewDegrees==80)return AtDefault;
    if(AtDefault==80.f)return float(ViewDegrees);
    const float Scale=FMath::Tan(FMath::DegreesToRadians(ViewDegrees*.5f))/FMath::Tan(FMath::DegreesToRadians(40.f));
    return 2.f*FMath::RadiansToDegrees(FMath::Atan(Scale*FMath::Tan(FMath::DegreesToRadians(AtDefault*.5f))));
}

void ARidgeController::RestoreAppearance()
{
    if(GetNetMode()!=NM_Standalone||!IsLocalController()||!Runner())return;
    if(PersonalStory&&PersonalStory->Fixed()){Runner()->SetSilverLook(false);return;}
    const FString Path=AppearanceFile();
    if(Path.IsEmpty()||!FPaths::FileExists(Path))return;
    FConfigFile ChoiceFile;
    ChoiceFile.Read(Path);
    bool bSilver=false;
    if(!ChoiceFile.GetBool(TEXT("Appearance"),TEXT("SilverH"),bSilver))
    {
        UE_LOG(LogTemp,Warning,TEXT("Unreadable appearance setting, using Trail 06"));
    }
    else if(!Runner()->SetSilverLook(bSilver))Notice(TEXT("外观未载入，保留当前造型"));
}
void ARidgeController::CycleAppearance()
{
    auto* Ch=Runner();
    if(GetNetMode()!=NM_Standalone||Page!=EFogPage::Depot||!Ch)return;
    if(PersonalStory&&PersonalStory->Fixed()){Notice(TEXT("面容已随工牌固定"));return;}
    if(!Ch->SetSilverLook(!Ch->IsSilver())){Notice(TEXT("外观未载入，保留当前造型"));return;}
    Ch->Cue(TEXT("button"),.15f);
    const FString Path=AppearanceFile();
    if(Path.IsEmpty())return;
    FConfigFile ChoiceFile;
    ChoiceFile.SetBool(TEXT("Appearance"),TEXT("SilverH"),Ch->IsSilver());
    // This small, local file is outside the engine config hierarchy. Normal
    // config flushing is suppressed in a multiprocess test. Write only the
    // per-player file (or the isolated proof file), then verify it on disk.
    FString Contents,ReadBack;
    ChoiceFile.WriteToString(Contents);
    if(Contents.IsEmpty()||
       !FFileHelper::SaveStringToFile(Contents,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)||
       !FFileHelper::LoadFileToString(ReadBack,*Path)||!Contents.Equals(ReadBack,ESearchCase::CaseSensitive))
    {
        UE_LOG(LogTemp,Warning,TEXT("Could not save the local appearance preference"));
        Notice(TEXT("外观已切换，但本地设置保存失败"));
    }
}
void ARidgeController::OnUnPossess(){ResetHeld();Super::OnUnPossess();}
void ARidgeController::LostFocus()
{
    if(VideoSheet.Preview())VideoSheet.Undo(*this,TEXT("切换窗口，已还原"));
    if(SwapFrom.IsValid()){CancelKeyExchange();KeyFeedback.Reset();}
    if(bTesting)return;
    NewsFocus(true);
    Bay->TrackFocus(false);
    PressedBindings.Reset();
    AwaitingKey=EKeys::Invalid;
    ResetHeld();SetCapture(false);
    if(auto* Run=Fog();Run&&Run->bReady&&Page==EFogPage::Field&&!bChangingWorld)ViewPage(EFogPage::Pause);
}
void ARidgeController::RegainFocus(){NewsFocus(false);Bay->TrackFocus(true);MouseAccum=RemainingLook=FVector2D::ZeroVector;CaptureTime=GetWorld()->GetTimeSeconds();}
void ARidgeController::SetCapture(bool On)
{
    MouseAccum=RemainingLook=FVector2D::ZeroVector;CaptureTime=GetWorld()->GetTimeSeconds();
    if(!On){bLiveTrigger=false;EndRemedy(false);}
    bCaptured=On&&!bTesting&&!bMenu&&!bBag&&!bHelp&&Page==EFogPage::Field&&!bChangingWorld;
    if(!IsLocalController()||!GetWorld()->GetGameViewport())return;
    if(bTesting&&!(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&
        (FParse::Param(FCommandLine::Get(),TEXT("RidgeDisplay"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeClinicUI"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeKit")))))return;
    bShowMouseCursor=!bCaptured;
    if(bCaptured)
    {
        FInputModeGameOnly M; M.SetConsumeCaptureMouseDown(false);SetInputMode(M);
        GetWorld()->GetGameViewport()->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
    }
    else
    {
        FInputModeGameAndUI M;M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false);
        // GameAndUI sets CaptureDuringMouseDown. NoCapture swallows the first
        // viewport press before a Canvas button (or a drag) can receive it.
        SetInputMode(M);
    }
}
void ARidgeController::Notice(const FString& Text){Message=Text;MessageEnd=GetWorld()->GetRealTimeSeconds()+2.65f;}
void ARidgeController::SetMix(float Level)
{
    if(!FMath::IsFinite(Level))return;
    Volume=FMath::Clamp(Level,0.f,1.f);
    if(auto* V=Voyage())V->Volume=Volume;
    if(auto Device=GetWorld()->GetAudioDevice())Device->SetTransientPrimaryVolume(Volume);
}
void ARidgeController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("Stride"),this,&ARidgeController::ForwardInput);
    InputComponent->BindAxis(TEXT("Strafe"),this,&ARidgeController::SideInput);
    InputComponent->BindAxis(TEXT("LookYaw"),this,&ARidgeController::YawInput);
    InputComponent->BindAxis(TEXT("LookPitch"),this,&ARidgeController::PitchInput);
    const FKey Keys[]={EKeys::ThumbMouseButton,EKeys::ThumbMouseButton2,EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::CapsLock,EKeys::LeftShift,EKeys::RightShift,
        EKeys::Z,EKeys::SpaceBar,EKeys::LeftControl,EKeys::RightControl,EKeys::Q,EKeys::E,EKeys::LeftAlt,EKeys::RightAlt,
        EKeys::MiddleMouseButton,EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::C,EKeys::J,EKeys::H,EKeys::L,
        EKeys::Tab,EKeys::F,EKeys::Escape,EKeys::M,EKeys::Zero,EKeys::Nine,EKeys::One,EKeys::Four,EKeys::Up,EKeys::Down,EKeys::Left,
        EKeys::Right,EKeys::Enter,EKeys::BackSpace,EKeys::Delete,EKeys::Home,EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5,
        EKeys::MouseScrollUp,EKeys::MouseScrollDown,EKeys::Equals,EKeys::Hyphen,EKeys::V,EKeys::B,EKeys::R,
        EKeys::F7,EKeys::Tilde,EKeys::F6,EKeys::G,EKeys::I,EKeys::K,EKeys::N,EKeys::P,EKeys::T,EKeys::U,EKeys::Y,EKeys::Two,EKeys::Three,
        EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::X,EKeys::O,EKeys::PageDown,EKeys::PageUp,EKeys::LeftBracket,EKeys::RightBracket};
    for(const FKey& K:Keys)
    {
        InputComponent->BindKey(K,IE_Pressed,this,&ARidgeController::Key).bExecuteWhenPaused=true;
        InputComponent->BindKey(K,IE_Released,this,&ARidgeController::KeyUp).bExecuteWhenPaused=true;
    }
}
void ARidgeController::ForwardInput(float Value){Forward=Value;}
void ARidgeController::SideInput(float Value){Side=Value;}
void ARidgeController::YawInput(float A){if(FMath::IsFinite(A))MouseAccum.X+=A;}
void ARidgeController::PitchInput(float A){if(FMath::IsFinite(A))MouseAccum.Y+=A;}
void ARidgeController::ResetHeld()
{
    if(auto* Body=Runner();Body&&Body->Buddy&&Body->Buddy->Mark.bArmed&&IsLocalController())
    {
        if(Held.Contains(EKeys::LeftMouseButton)||Held.Contains(EKeys::J))Body->Buddy->Control(EFogFireKey::Release);
        if(Held.Contains(EKeys::RightMouseButton)||Held.Contains(EKeys::K))Body->Buddy->Control(EFogFireKey::Lower);
    }
    if(auto* Run=Fog())
    {
        Run->EndHaul();
        if(Run->bReady&&!Run->R().Runners.IsEmpty()&&Run->Player().Activity==EFogActivity::Toss)Run->Abort(Run->Player());
    }
    if(auto* H=Cast<ARidgeHUD>(GetHUD()))H->CancelDrag();
    bFitDrag=false;
    EndRemedy(false);
    bSprintLock=bTapSprint=bWDown=false;Forward=Side=0;LastW=-1;
    if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())Run->Player().CountView.Stop();
    MouseAccum=RemainingLook=FVector2D::ZeroVector;Held.Reset();bMouseSpace=false;bLiveTrigger=false;
    if(auto* Ch=Runner())
    {
        Ch->bHoldingSpace=false;Ch->bFreeLook=false;Ch->bSingleAim=false;Ch->bClose=false;Ch->Modifiers(false,false,0,0,false);
        Ch->StopJumping();
    }
}
void ARidgeController::ToggleBag()
{
    if(Bay&&Bay->Here()&&!bMenu&&!bHelp){Bay->Open(bBag?EClinicPage::Closed:EClinicPage::Gear);return;}
    if(!Runner())return;
    if(!bBag){bWasActive=bCaptured;ResetHeld();}
    bBag=!bBag;bMenu=bHelp=false;bHealth=false;
    Runner()->Cue(bBag?TEXT("unzip"):TEXT("zip"),.24f);
    SetCapture(!bBag&&bWasActive);
}
void ARidgeController::SetMenu(bool Open)
{
    if(Open){ResetHeld();bWasActive=false;}
    bMenu=Open;bBag=bHelp=false;SetCapture(false);
}
void ARidgeController::ViewCycle()
{
    if(auto* Ch=Runner())
    {
        Ch->View=ERidgeCamera((uint8(Ch->View)+1)%3);Ch->bClose=false;Ch->Cue(TEXT("button"),.15f);
    }
}
bool ARidgeController::InputKey(const FInputKeyEventArgs& Params)
{
    if(PersonalStory&&PersonalStory->Active()&&Params.Event!=IE_Released)
    {
        if(Params.Event==IE_Pressed)PersonalStory->Key(*this,Params.Key==EKeys::ThumbMouseButton?EKeys::Escape:Params.Key);
        return true;
    }
    if(NewsAt>=0&&Params.Event!=IE_Released)
    {
        if(Params.Event==IE_Pressed)NewsKey(Params.Key==EKeys::ThumbMouseButton?EKeys::Escape:Params.Key);
        return true;
    }
    if(Params.Event!=IE_Axis)
    {
        FKey Mapped=Params.Key;
        if(BindingEvent(Params,Mapped))return true;
        if(Mapped!=Params.Key)
        {
            auto Translated=Params;
            Translated.Key=Mapped;
            return Super::InputKey(Translated);
        }
    }
    // SceneViewport coalesces raw samples into one axis event. Only guard
    // isolated recenter jumps while acquiring focus, never a whole swipe.
    if(Params.Event==IE_Axis&&(Params.Key==EKeys::MouseX||Params.Key==EKeys::MouseY))
    {
        const float Value=FMath::Abs(Params.AmountDepressed);
        const float Age=GetWorld()->GetTimeSeconds()-CaptureTime;
        if(!FMath::IsFinite(Value)||(bCaptured&&Params.NumSamples<=1&&Age<.42f&&
            Value>(Age<.07f?190.f:900.f)))return true;
    }
    // Key bindings run on the next input tick. Sample the viewport at the
    // original events so short drags do not collapse to a click at release.
    if(!bCaptured&&(Params.Key==EKeys::LeftMouseButton||
        ((Page==EFogPage::Inventory||Page==EFogPage::Transfer||AtFittingDesk()||bBag)&&Params.Key==EKeys::RightMouseButton&&Params.Event!=IE_Released))&&
       (Params.Event==IE_Pressed||Params.Event==IE_DoubleClick||Params.Event==IE_Released))
    {
        float X=0,Y=0;
        auto& Sample=Params.Event==IE_Released?PointerUpAt:PointerDownAt;
        Sample=GetMousePosition(X,Y)?FVector2D(X,Y):FVector2D(-1,-1);
    }
    // Some platforms deliver a second press as a double-click. Consume it
    // through the regular mouse binding so drag and single click still work.
    if((AtFittingDesk()||Page==EFogPage::Inventory||Page==EFogPage::Transfer)&&
        Params.Key==EKeys::LeftMouseButton&&Params.Event==IE_DoubleClick)
    {
        auto Down=Params;Down.Event=IE_Pressed;
        return Super::InputKey(Down);
    }
    return Super::InputKey(Params);
}
void ARidgeController::OnClick()
{
    if(!bCaptured&&PointerDownAt.X>=0)
        if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&H->DispatchClick(PointerDownAt.X,PointerDownAt.Y))return;
    if(Page==EFogPage::Field&&!bMenu&&!bBag&&!bHelp&&!bCaptured)SetCapture(true);
}
void ARidgeController::Hotkey(FKey K){Key(K);KeyUp(K);}
void ARidgeController::Key(FKey K)
{
    // Mouse Back belongs to the top panel. Bare field input still equips a grenade.
    if(K==EKeys::ThumbMouseButton&&(Page!=EFogPage::Field||PersonalVitals||bMenu||bHelp||bBag||
        bLeaveCrew||(Quarters&&Quarters->Inside()&&Quarters->Panel!=ECabinPage::Room)))K=EKeys::Escape;
    if(PersonalStory&&PersonalStory->Active()){PersonalStory->Key(*this,K);return;}
    if(NewsAt>=0){NewsKey(K);return;}
    auto* Ch=Runner();
    if(!Ch||bStartDepot)return;
    if(auto* Run=UFogBuddy::Field(this);Run&&Run->Ride.Showing())
    {
        if(K==EKeys::SpaceBar||K==EKeys::Enter||K==EKeys::Escape)Run->FinishRide();
        return;
    }
    if(auto* Room=UFogParty::Get(GetWorld());Room&&Room->Input(*this,K))return;
    if(auto* Call=UFogVisit::Get(GetWorld());Call&&Call->Together(GetWorld())&&Call->Key(*this,K))return;
    if(GetNetMode()!=NM_Standalone&&InFog())
    {
        if(CrewKey(K))return;
    }
    else
    {
        if((PersonalVitals||K==EKeys::F3)&&PersonalKey(K))return;
        if(Quarters&&Quarters->Route(K))return;
        if(Bay&&Bay->Key(K,true))return;
        // The locker and party overlays also set bMenu. They route their own keys first.
        if((Page==EFogPage::Settings||Page==EFogPage::Pause||bMenu)&&!EditingKeys()&&SettingsInput(K))return;
        if(FogKey(K))return;
    }
    if(K==EKeys::Escape)
    {
        if(bBag){bWasActive=false;ToggleBag();}
        else if(bHelp){bHelp=false;SetCapture(false);}
        else SetMenu(!bMenu);
        return;
    }
    if(K==EKeys::F1)
    {
        if(!bHelp){bWasActive=bCaptured;ResetHeld();}
        bBag=bMenu=false;bHelp=!bHelp;SetCapture(!bHelp&&bWasActive);return;
    }
    if(K==EKeys::Tab&&!bMenu){ToggleBag();return;}
    if(bMenu)
    {
        if(K==EKeys::Enter){SetMenu(false);}
        if(K==EKeys::Home){SetMenu(false);Ch->ServerResetLane(-1);}
        if(K==EKeys::F){UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);}
        return;
    }
    if(bHelp)return;
    if(bBag)
    {
        if(K==EKeys::Left||K==EKeys::Right||K==EKeys::H)bHealth=!bHealth;
        if(K==EKeys::Up||K==EKeys::MouseScrollUp)Selected=(Selected+int32(ERidgeItem::Count)-1)%int32(ERidgeItem::Count);
        if(K==EKeys::Down||K==EKeys::MouseScrollDown)Selected=(Selected+1)%int32(ERidgeItem::Count);
        if(K==EKeys::Enter||K==EKeys::Delete)
        {
            if(Ch->Pack()&&Ch->Pack()->Pieces(ERidgeItem(Selected)))Ch->ServerItem(ERidgeItem(Selected),K==EKeys::Delete);
            else Notice(TEXT("此格为空，请到补给处领取"));
        }
        return;
    }
    if(K==EKeys::L){SetCapture(!bCaptured);return;}
    Held.Add(K);
    const float T=GetWorld()->GetTimeSeconds();
    if(K==EKeys::W){bTapSprint=T-LastW<.27f;LastW=T;bWDown=true;}
    if(K==EKeys::CapsLock)bSprintLock=!bSprintLock;
    if(K==EKeys::C)ViewCycle();
    if(K==EKeys::J)Ch->bClose=!Ch->bClose;
    if(K==EKeys::V){Ch->View=ERidgeCamera::Front;Ch->bClose=!Ch->bClose;}
    if(K==EKeys::MiddleMouseButton)Ch->bFreeLook=true;
    if((K==EKeys::LeftShift||K==EKeys::RightShift)&&!Ch->Transit.IsBusy()){Ch->PressShift();bSprintLock=bTapSprint=false;}
    if(K==EKeys::Z){Ch->PressProne();bSprintLock=bTapSprint=false;}
    if(K==EKeys::SpaceBar)
    {
        // Presses can arrive together before the next movement tick. Use this
        // chord's direction, not last frame's lean (including after a reversal).
        if(Ch->Stance==ERidgeStance::Prone&&!Ch->Transit.IsBusy())
        {
            const bool Left=Held.Contains(EKeys::Q),Right=Held.Contains(EKeys::E);
            if(Left&&Right)return;
            Ch->Modifiers(false,Ch->bWalk,int(Right)-int(Left),Ch->Reach,Ch->bSlow);
        }
        Ch->Space(true);
    }
    if(K==EKeys::F)Ch->UseLocal();
    if(K==EKeys::H)Ch->ServerHand();
    if(K==EKeys::M)Ch->ServerMirror();
    if(K==EKeys::One||K==EKeys::Four)Ch->ServerCameraRig(K==EKeys::One);
    if(K==EKeys::B){ToggleBag();bHealth=true;}
    const FKey Lanes[]={EKeys::Home,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
    for(int32 I=0;I<5;++I)if(K==Lanes[I])
    {
        ResetHeld();Ch->ServerResetLane(I-1);Ch->ResetCamera();break;
    }
}
void ARidgeController::KeyUp(FKey K)
{
    if(NewsAt>=0||(PersonalStory&&PersonalStory->Active()))return;
    if(auto* Ch=Runner();Ch&&Ch->Buddy&&Ch->Buddy->Mark.bArmed&&
        (K==EKeys::LeftMouseButton||K==EKeys::J||K==EKeys::RightMouseButton||K==EKeys::K||K==EKeys::R)&&Held.Remove(K))
    {
        if((K==EKeys::LeftMouseButton||K==EKeys::J)&&!Held.Contains(EKeys::LeftMouseButton)&&!Held.Contains(EKeys::J))
            Ch->Buddy->Control(EFogFireKey::Release);
        if((K==EKeys::RightMouseButton||K==EKeys::K)&&!Held.Contains(EKeys::RightMouseButton)&&!Held.Contains(EKeys::K))
            Ch->Buddy->Control(EFogFireKey::Lower);
    }
    if(K==EKeys::Four&&RemedyDown>=0.){EndRemedy(true);return;}
    if((K==EKeys::J||K==EKeys::LeftMouseButton)&&!Held.Contains(K==EKeys::J?EKeys::LeftMouseButton:EKeys::J))bLiveTrigger=false;
    if(K==EKeys::V)if(auto* Run=Fog())Run->EndHaul();
    if(Quarters&&Quarters->Inside()&&Page==EFogPage::Field)
    {
        if(K==EKeys::LeftMouseButton&&Quarters->Panel==ECabinPage::Drawer)
            if(auto* H=Cast<ARidgeHUD>(GetHUD()))Quarters->DrawerPointer(false,PointerUpAt/H->Scale);
        Held.Remove(K);
        return;
    }
    if(Bay&&Bay->Key(K,false)){Held.Remove(K);return;}
    if(K==EKeys::LeftMouseButton)
    {
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(bGunDrag)
        {
            if(H&&PointerUpAt.X>=0)MoveRifle((PointerUpAt-FVector2D(H->Left,H->Top))/H->Scale);
            bGunDrag=false;
        }
        else if(H&&H->bRoundGrab)
        {
            if(PointerUpAt.X>=0)H->RotateRound((PointerUpAt-FVector2D(H->Left,H->Top))/H->Scale);
            H->bRoundGrab=false;
        }
        else if(bFitDrag||(H&&H->Dragging()))
        {
            if(H&&PointerUpAt.X>=0)
            {
                const FVector2D At=(PointerUpAt-FVector2D(H->Left,H->Top))/H->Scale;
                if(bFitDrag)MoveFitDrag(At,true);
                else H->ReleaseDrag(this,At);
            }
            else if(H)H->CancelDrag();
            bFitDrag=false;
        }
    }
    if(K==EKeys::LeftMouseButton&&bMouseSpace){bMouseSpace=false;KeyUp(EKeys::SpaceBar);}
    Held.Remove(K);
    if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty()&&Run->Player().Activity==EFogActivity::Toss)
    {
        auto& Toss=Run->Player().Toss;
        if((K==EKeys::J||K==EKeys::LeftMouseButton)&&Toss.bStarted)Toss.bReleased=true;
        if((K==EKeys::RightMouseButton||K==EKeys::K)&&!Toss.bReleased)Toss.bLow=false;
    }
    if((K==EKeys::J||K==EKeys::LeftMouseButton)&&!Held.Contains(EKeys::J)&&!Held.Contains(EKeys::LeftMouseButton))
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())Run->Player().CountView.Stop();
    if((K==EKeys::K||K==EKeys::RightMouseButton||K==EKeys::MiddleMouseButton)&&Fog()&&Runner())
        SyncFieldAim();
    if(K==EKeys::W){bTapSprint=bWDown=false;}
    if(auto* Ch=Runner())
    {
        if(K==EKeys::MiddleMouseButton&&!Fog())Ch->bFreeLook=false;
        if(K==EKeys::SpaceBar&&!bBag&&!bHelp&&!bMenu&&Page==EFogPage::Field)Ch->Space(false);
    }
}
void ARidgeController::SyncFieldAim()
{
    auto* Ch=Runner();
    if(!Ch)return;
    if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty()&&Run->Player().Activity==EFogActivity::Toss)
    {Ch->bSingleAim=Ch->bFreeLook=Ch->bClose=false;return;}
    if(RemedyDown>=0.){Ch->bSingleAim=Ch->bFreeLook=Ch->bClose=false;return;}
    const bool Middle=Held.Contains(EKeys::MiddleMouseButton);
    const bool Focus=!Ch->HandlingKnife()&&!Ch->bRangeSafe&&Ch->HasWeaponSupport(Middle)&&
        (Held.Contains(EKeys::RightMouseButton)||Held.Contains(EKeys::K));
    Ch->bSingleAim=Middle&&(Focus||Ch->CanPointOnLedge());
    Ch->bFreeLook=Middle&&!Ch->bSingleAim;
    Ch->bClose=Focus;
    if(Focus)bSprintLock=bTapSprint=false;
}
void ARidgeController::ApplyAxes(float Dt)
{
    auto* Ch=Runner();
    if(!Ch||bBag||bHelp||bMenu||Page!=EFogPage::Field||bChangingWorld)return;
    if(bLeaveCrew)return;
    if(Ch->bHauling)
    {
        bLiveTrigger=false;
        Ch->Modifiers(false,true,0,0,false);
        Ch->MoveAxes(Forward*.67f,Side*.55f);
        return;
    }
    if(Quarters&&Quarters->Inside())
    {
        Ch->Modifiers(false,true,0,0,false);
        Ch->MoveAxes(Forward,Side);
        return;
    }
    if(auto* Run=Fog();Run&&Run->bReady)
    {
        // Re-evaluate held aim across takeoff and landing even without a new key event.
        if(Held.Contains(EKeys::RightMouseButton)||Held.Contains(EKeys::K)||Held.Contains(EKeys::MiddleMouseButton))SyncFieldAim();
        const int32 Horizontal=int32(Held.Contains(EKeys::Right))-int32(Held.Contains(EKeys::Left));
        const int32 Vertical=int32(Held.Contains(EKeys::Up))-int32(Held.Contains(EKeys::Down));
        if(RemedyDown<0.&&(Horizontal||Vertical))
        {
            const float Rate=Ch->bClose?47.f:99.f;
            if(Ch->bFreeLook||Ch->bSingleAim)Ch->TurnHead(Horizontal*Rate*Dt,Vertical*Rate*.72f*Dt);
            else
            {
                if(!Ch->Transit.IsClimb())AddYawInput(Horizontal*Rate*Dt);
                AddPitchInput(Vertical*Rate*.72f*Dt);
            }
        }
        if(bLiveTrigger)bLiveTrigger=Run->Pulse(0,true);
    }
    const bool bAlt=Held.Contains(EKeys::LeftAlt)||Held.Contains(EKeys::RightAlt);
    const bool Walk=Held.Contains(EKeys::LeftControl)||Held.Contains(EKeys::RightControl);
    const int32 Tilt=int32(Held.Contains(EKeys::E))-int32(Held.Contains(EKeys::Q));
    const int32 Step=bAlt?int32(Held.Contains(EKeys::D))-int32(Held.Contains(EKeys::A)):0;
    Ch->Modifiers((bSprintLock||bTapSprint)&&Ch->Stance==ERidgeStance::Standing&&
        !(Ch->bFieldRunner&&(Ch->bClose||Tilt)),Walk,Tilt,Step,bAlt);
    Ch->MoveAxes(bAlt&&Step?0:Forward,bAlt?0:Side);
}
void ARidgeController::UpdateRotation(float Dt)
{
    // Process relative input before PlayerTick consumes RotationInput.
    if(IsLocalController())ApplyLook(Dt);
    Super::UpdateRotation(Dt);
}
void ARidgeController::ApplyLook(float Dt)
{
    auto* Ch=Runner();
    const FVector2D Counts=MouseAccum;
    if(RemedyDown>=0.)
    {
        MouseAccum=RemainingLook=FVector2D::ZeroVector;
        TrackRemedy(Counts);
        return;
    }
    MouseAccum=FVector2D::ZeroVector;
    if(!Ch||bBag||bHelp||bMenu||Page!=EFogPage::Field||bChangingWorld||!bCaptured||IsLookInputIgnored())
    {
        RemainingLook=FVector2D::ZeroVector;
        return;
    }
    const bool Free=Ch->bFreeLook||Ch->bSingleAim;
    if(Free!=bHeadTurn)RemainingLook=FVector2D::ZeroVector;
    bHeadTurn=Free;
    const double Window=FMath::Clamp(double(Dt),0.,.05);
    // Preserve the integrated mouse travel across frame boundaries. Limit only
    // the unpresented *angle*. A correction reverses immediately on that axis.
    auto Step=[Window](double& Pending,double Degrees,double Rate,double Low,double High)
    {
        if(Pending*Degrees<0.)Pending=0.;
        const double Requested=FMath::Clamp(Pending+Degrees,Low,High);
        const double Applied=FMath::Clamp(Requested,-Rate*Window,Rate*Window);
        const double Reserve=Rate*.18;
        Pending=FMath::Clamp(Requested-Applied,-Reserve,Reserve);
        return Applied;
    };
    // Match the lens transition on both axes. Looking around the weapon,
    // using a 1x sight and changing the base FOV preserve unzoomed travel.
    const double Power=Free||!Ch->bFieldRunner?1.:1.+Ch->ScopeBlend();
    const auto Degrees=Counts*(.109*Sensitivity/Power);
    const double Pitch=GetControlRotation().GetNormalized().Pitch;
    if(Free)
    {
        const double X=Step(RemainingLook.X,Degrees.X,515.,-Ch->HeadTurn-Ch->FreeYaw,Ch->HeadTurn-Ch->FreeYaw);
        const double Y=Step(RemainingLook.Y,Degrees.Y,410.,FMath::Max(-double(Ch->GlanceDown),-76.-Pitch)-Ch->FreePitch,
            FMath::Min(double(Ch->GlanceUp),79.-Pitch)-Ch->FreePitch);
        Ch->TurnHead(float(X),float(Y));
        return;
    }
    const bool Prone=Ch->Stance==ERidgeStance::Prone;
    const double Rate=(Prone?390.:Ch->Stance==ERidgeStance::Low?620.:780.)*(Ch->bClose?.79:1.);
    if(Ch->Transit.IsClimb())RemainingLook.X=0.;
    else
    {
        const double Lead=FMath::FindDeltaAngleDegrees(Ch->GetActorRotation().Yaw,GetControlRotation().Yaw);
        const double Stop=Prone?19.:36.;
        const double Turn=Step(RemainingLook.X,Degrees.X,Rate,-180.,180.);
        const double Shown=FMath::Clamp(Turn,FMath::Min(0.,-Stop-Lead),FMath::Max(0.,Stop-Lead));
        RemainingLook.X=FMath::Clamp(RemainingLook.X+Turn-Shown,-Rate*.18,Rate*.18);
        AddYawInput(float(Shown));
    }
    AddPitchInput(float(Step(RemainingLook.Y,Degrees.Y,Ch->bClose?384.:560.,
        FMath::Min(0.,-72.-Pitch),FMath::Max(0.,72.-Pitch))));
}
void ARidgeController::TickActor(float Dt,ELevelTick Kind,FActorTickFunction& Fn)
{
    Super::TickActor(Dt,Kind,Fn);
    if(VideoSheet.Open()&&IsLocalController())VideoSheet.Update(*this);
    if(NewsAt<0&&(!PersonalStory||!PersonalStory->Active())&&Quarters&&IsLocalController()&&!bChangingWorld)Quarters->TrackPage();
    if(Kind==LEVELTICK_PauseTick&&IsLocalController()&&!bChangingWorld&&!InFog()&&
        (Page==EFogPage::Depot||Page==EFogPage::Loadout||Page==EFogPage::Warehouse))
    {
        if(auto* Ch=Runner())Ch->TickFitting();
        if(PlayerCameraManager)PlayerCameraManager->UpdateCamera(0.f);
    }
    // PlayerTick can be skipped while a local menu pauses the world. UI audio
    // and its subtitle clock both continue through that pause.
    if(Page==EFogPage::Watch&&IsLocalController()&&!bChangingWorld)TickPlayback();
    if(IsLocalController()&&!bChangingWorld)
    {
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().bAway&&!Run->R().bEnded&&!Run->R().Runners.IsEmpty())
        {
            auto& State=Run->Player().Condition;
            const double Now=GetWorld()->GetRealTimeSeconds();
            const bool Was=State.Obscured();
            State.Sim.RealTime(FMath::Max(0.,Now-State.LastReal),false);
            State.LastReal=Now;
            State.Sim.Inspect(Page==EFogPage::Health);
            if(Was&&!State.Obscured()&&Page==EFogPage::Health)MarkCare(Run->Player().QuickCareSite());
        }
    }
#if !UE_BUILD_SHIPPING
    if((bFogCheck||(bTesting&&FParse::Param(FCommandLine::Get(),TEXT("RidgeAudio"))))&&
        Kind==LEVELTICK_PauseTick&&!ShouldPerformFullTickWhenPaused()&&IsLocalController()&&!bChangingWorld)
    {
        // A paused cabin still animates on real frames. At 120 Hz counting
        // every frame as 1/60 s measured the rear pose halfway through a turn.
        const bool FittingClock=Page==EFogPage::Depot&&FParse::Param(FCommandLine::Get(),TEXT("RidgeCabin"));
        Bench(FittingClock?float(FApp::GetDeltaTime()):1.f/60);
    }
#endif
}
void ARidgeController::PlayerTick(float Dt)
{
#if !UE_BUILD_SHIPPING
    // Read the last completed pose before PlayerTick rotates its parent
    // for this frame. The new bones will not be solved until after this tick.
    const bool ReadPose=bTesting&&IsLocalController()&&
        ((FParse::Param(FCommandLine::Get(),TEXT("RidgeWalkView"))&&FParse::Param(FCommandLine::Get(),TEXT("RidgeStride")))||
         (FParse::Param(FCommandLine::Get(),TEXT("RidgeHallSteps"))&&FParse::Param(FCommandLine::Get(),TEXT("RidgeStreet")))||
         ((FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnView"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeHandMotion"))||
           FParse::Param(FCommandLine::Get(),TEXT("RidgeKneeFire")))&&
          FParse::Param(FCommandLine::Get(),TEXT("RidgeMotion"))));
    if(ReadPose)Bench(Dt);
#endif
    Super::PlayerTick(Dt);
    if(!IsLocalController())return;
    if(auto* Party=UFogParty::Get(GetWorld());Party&&Party->Active())Party->Update(*this);
    if(auto* Call=UFogVisit::Get(GetWorld());Call&&Call->Together(GetWorld()))
    {
        Call->Step(*this);
#if !UE_BUILD_SHIPPING
        if(bTesting)Bench(Dt);
#endif
        if(Call->bEntered)ApplyAxes(Dt);
        return;
    }
    Bay->SyncPage();
    if(NewsAt>=0)
    {
        StepNews(Dt);
        if(NewsAt>=0)
        {
#if !UE_BUILD_SHIPPING
            if(bTesting)Bench(Dt);
#endif
            return;
        }
    }
    if(PersonalStory&&PersonalStory->Active())
    {
        PersonalStory->Tick(*this,Dt);
#if !UE_BUILD_SHIPPING
        if(bTesting)Bench(Dt);
#endif
        return;
    }
    // Let the character settle and evaluate its pose before pausing the base.
    if(bStartDepot)
    {
        if(!Runner()||GetWorld()->GetTimeSeconds()<.18f)return;
        bStartDepot=false;
        const auto* Cmd=FCommandLine::Get();
        if(!bTesting||FParse::Param(Cmd,TEXT("RidgeCabin"))||FParse::Param(Cmd,TEXT("RidgeCabinRead")))
        {
            TrainingView=Runner()->View;
            Quarters=GetWorld()->SpawnActor<AFogCabin>(FVector(30000.,-30000.,6200.),FRotator::ZeroRotator);
            if(Quarters&&!Quarters->Open(this))
            {
                Quarters->Destroy();
                Quarters=nullptr;
            }
        }
        if(!Quarters)ViewPage(EFogPage::Depot);
    }
    if(Quarters)Quarters->Step(Dt);
#if !UE_BUILD_SHIPPING
    if(bTesting&&!ReadPose)Bench(Dt);
#endif
    ApplyAxes(Dt);
}
