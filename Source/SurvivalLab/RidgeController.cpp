#include "RidgeController.h"
#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Camera/PlayerCameraManager.h"
#include "AudioDevice.h"

ARidgeController::ARidgeController()
{
    bShowMouseCursor=true;
    bEnableClickEvents=false;
    bAutoManageActiveCameraTarget=true;
}
ARidgeCharacter* ARidgeController::Runner()const{return Cast<ARidgeCharacter>(GetPawn());}
void ARidgeController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
#if !UE_BUILD_SHIPPING
    for(auto Param:{TEXT("RidgeCheck"),TEXT("RidgeStride"),TEXT("RidgeClimb"),TEXT("RidgeReel"),TEXT("RidgeNet"),TEXT("RidgeRoute"),TEXT("RidgeInput"),TEXT("RidgeProfile"),TEXT("RidgeAudio"),TEXT("RidgeRival"),TEXT("RidgeFog"),TEXT("RidgeRecover"),TEXT("RidgeContest"),TEXT("RidgeGates")})
        bTesting|=FParse::Param(FCommandLine::Get(),Param);
    for(auto Param:{TEXT("RidgeFog"),TEXT("RidgeRecover"),TEXT("RidgeContest"),TEXT("RidgeGates")})
        bFogCheck|=FParse::Param(FCommandLine::Get(),Param);
    if(bFogCheck&&Voyage()){Checks=Voyage()->CheckTotal;Fails=Voyage()->Rejected;}
#endif
    if(PlayerCameraManager){PlayerCameraManager->ViewPitchMin=-72;PlayerCameraManager->ViewPitchMax=72;}
    FocusLost=FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this,&ARidgeController::LostFocus);
    Reactivate=FCoreDelegates::ApplicationHasReactivatedDelegate.AddUObject(this,&ARidgeController::RegainFocus);
    SetCapture(false);
    if(auto* V=Voyage())
    {
        Sensitivity=V->Sensitivity;Volume=V->Volume;
        if(GetNetMode()==NM_Standalone&&GetWorld()->GetMapName().EndsWith(TEXT("Fogline")))
        {
            V->Load();
            bStartDepot=V->bBackToCamp;
            V->bBackToCamp=true;
        }
    }
    SetMix(Volume);
    if(!InFog()&&Page==EFogPage::Field)Notice(TEXT("RIDGE 06     /     W + hold SPACE to climb     /     F1 controls"));
}
void ARidgeController::EndPlay(const EEndPlayReason::Type Why)
{
    if(FocusLost.IsValid())FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(FocusLost);
    if(Reactivate.IsValid())FCoreDelegates::ApplicationHasReactivatedDelegate.Remove(Reactivate);
    Super::EndPlay(Why);
}
void ARidgeController::OnPossess(APawn* InPawn){Super::OnPossess(InPawn);ResetHeld();}
void ARidgeController::OnUnPossess(){ResetHeld();Super::OnUnPossess();}
void ARidgeController::LostFocus()
{
    if(bTesting)return;
    ResetHeld();SetCapture(false);
    if(auto* Run=Fog();Run&&Run->bReady&&Page==EFogPage::Field&&!bChangingWorld)ViewPage(EFogPage::Pause);
}
void ARidgeController::RegainFocus(){MouseAccum=FVector2D::ZeroVector;CaptureTime=GetWorld()->GetTimeSeconds();}
void ARidgeController::SetCapture(bool On)
{
    MouseAccum=FVector2D::ZeroVector;CaptureTime=GetWorld()->GetTimeSeconds();
    bCaptured=On&&!bTesting&&!bMenu&&!bBag&&!bHelp&&Page==EFogPage::Field&&!bChangingWorld;
    if(!IsLocalController()||bTesting||!GetWorld()->GetGameViewport())return;
    bShowMouseCursor=!bCaptured;
    if(bCaptured)
    {
        FInputModeGameOnly M; M.SetConsumeCaptureMouseDown(false);SetInputMode(M);
        GetWorld()->GetGameViewport()->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
    }
    else
    {
        FInputModeGameAndUI M;M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false);
        SetInputMode(M);
        GetWorld()->GetGameViewport()->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
    }
}
void ARidgeController::Notice(const FString& Text){Message=Text;MessageEnd=GetWorld()->GetTimeSeconds()+2.65f;}
void ARidgeController::SetMix(float Level)
{
    if(!FMath::IsFinite(Level))return;
    Volume=FMath::Clamp(Level,0.f,1.f);
    if(auto Device=GetWorld()->GetAudioDevice())Device->SetTransientPrimaryVolume(Volume);
}
void ARidgeController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("Stride"),this,&ARidgeController::ForwardInput);
    InputComponent->BindAxis(TEXT("Strafe"),this,&ARidgeController::SideInput);
    InputComponent->BindAxis(TEXT("LookYaw"),this,&ARidgeController::YawInput);
    InputComponent->BindAxis(TEXT("LookPitch"),this,&ARidgeController::PitchInput);
    const FKey Keys[]={EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::CapsLock,EKeys::LeftShift,EKeys::RightShift,
        EKeys::Z,EKeys::SpaceBar,EKeys::LeftControl,EKeys::RightControl,EKeys::Q,EKeys::E,EKeys::LeftAlt,EKeys::RightAlt,
        EKeys::MiddleMouseButton,EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::C,EKeys::J,EKeys::H,EKeys::L,
        EKeys::Tab,EKeys::F,EKeys::Escape,EKeys::M,EKeys::One,EKeys::Four,EKeys::Up,EKeys::Down,EKeys::Left,
        EKeys::Right,EKeys::Enter,EKeys::Delete,EKeys::Home,EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5,
        EKeys::MouseScrollUp,EKeys::MouseScrollDown,EKeys::Equals,EKeys::Hyphen,EKeys::V,EKeys::B,EKeys::R,
        EKeys::F6,EKeys::G,EKeys::I,EKeys::K,EKeys::N,EKeys::P,EKeys::T,EKeys::U,EKeys::Y,EKeys::Two,EKeys::Three,
        EKeys::Five,EKeys::Six,EKeys::LeftBracket,EKeys::RightBracket};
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
    bSprintLock=bTapSprint=bWDown=false;Forward=Side=0;LastW=-1;
    MouseAccum=FVector2D::ZeroVector;Held.Reset();bMouseSpace=false;
    if(auto* Ch=Runner())
    {
        Ch->bHoldingSpace=false;Ch->bFreeLook=false;Ch->Modifiers(false,false,0,0,false);
        Ch->StopJumping();
    }
}
void ARidgeController::ToggleBag()
{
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
void ARidgeController::OnClick()
{
    float X=0,Y=0;
    if(!bCaptured&&GetMousePosition(X,Y))
        if(auto* H=Cast<ARidgeHUD>(GetHUD());H&&H->DispatchClick(X,Y))return;
    if(!bMenu&&!bBag&&!bHelp&&!bCaptured)SetCapture(true);
}
void ARidgeController::Hotkey(FKey K){Key(K);KeyUp(K);}
void ARidgeController::Key(FKey K)
{
    auto* Ch=Runner();
    if(!Ch||bStartDepot)return;
    if(FogKey(K))return;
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
        if(K==EKeys::Left||K==EKeys::Right)Sensitivity=FMath::Clamp(Sensitivity+(K==EKeys::Left?-.1f:.1f),.2f,2.f);
        if(K==EKeys::Down||K==EKeys::Up)SetMix(Volume+(K==EKeys::Down?-.1f:.1f));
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
            else Notice(TEXT("Empty slot   /   Restock at supply"));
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
    if(K==EKeys::SpaceBar)Ch->Space(true);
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
    if(K==EKeys::LeftMouseButton&&bMouseSpace){bMouseSpace=false;KeyUp(EKeys::SpaceBar);}
    Held.Remove(K);
    if((K==EKeys::K||K==EKeys::RightMouseButton)&&Fog()&&Runner())
        Runner()->bClose=Held.Contains(EKeys::K)||Held.Contains(EKeys::RightMouseButton);
    if(K==EKeys::W){bTapSprint=bWDown=false;}
    if(auto* Ch=Runner())
    {
        if(K==EKeys::MiddleMouseButton)Ch->bFreeLook=false;
        if(K==EKeys::SpaceBar&&!bBag&&!bHelp&&!bMenu&&Page==EFogPage::Field)Ch->Space(false);
    }
}
void ARidgeController::ApplyAxes(float Dt)
{
    auto* Ch=Runner();
    if(!Ch||bBag||bHelp||bMenu||Page!=EFogPage::Field||bChangingWorld)return;
    if(auto* Run=Fog();Run&&Run->bReady)
    {
        const int32 Horizontal=int32(Held.Contains(EKeys::Right))-int32(Held.Contains(EKeys::Left));
        const int32 Vertical=int32(Held.Contains(EKeys::Up))-int32(Held.Contains(EKeys::Down));
        if(Horizontal||Vertical)
        {
            const float Rate=Ch->bClose?47.f:99.f;
            if(!Ch->Transit.IsClimb())AddYawInput(Horizontal*Rate*Dt);
            AddPitchInput(Vertical*Rate*.72f*Dt);
        }
        if(Held.Contains(EKeys::J)||Held.Contains(EKeys::LeftMouseButton))Run->Pulse(0);
    }
    const bool bAlt=Held.Contains(EKeys::LeftAlt)||Held.Contains(EKeys::RightAlt);
    const bool Walk=Held.Contains(EKeys::LeftControl)||Held.Contains(EKeys::RightControl);
    const int32 Tilt=int32(Held.Contains(EKeys::E))-int32(Held.Contains(EKeys::Q));
    const int32 Step=bAlt?int32(Held.Contains(EKeys::D))-int32(Held.Contains(EKeys::A)):0;
    Ch->Modifiers((bSprintLock||bTapSprint)&&Ch->Stance==ERidgeStance::Standing,Walk,Tilt,Step,bAlt);
    Ch->MoveAxes(bAlt&&Step?0:Forward,bAlt?0:Side);
}
void ARidgeController::UpdateRotation(float Dt)
{
    // UE clears RotationInput at the end of PlayerTick. Consume this frame's deltas
    // before the normal camera manager updates and clamps the player viewpoint.
    if(IsLocalController())ApplyLook();
    Super::UpdateRotation(Dt);
}
void ARidgeController::ApplyLook()
{
    auto* Ch=Runner();
    const FVector2D Delta=MouseAccum;MouseAccum=FVector2D::ZeroVector;
    if(!Ch||bBag||bHelp||bMenu||Page!=EFogPage::Field||bChangingWorld)return;
    const float Age=GetWorld()->GetTimeSeconds()-CaptureTime;
    if(!bCaptured||Age<.07f||Delta.Size()>(Age<.30f?115:460))return;
    const auto Scaled=Delta.GetClampedToMaxSize(138.)*(.109*Sensitivity);
    if(Ch->bFreeLook)
    {
        Ch->FreePitch=FMath::Clamp(float(Ch->FreePitch+Scaled.Y),-48.f,50.f);
        const float Desired=Ch->FreeYaw+Scaled.X;
        Ch->FreeYaw=FMath::Clamp(Desired,-83.f,83.f);
        if(!Ch->Transit.IsBusy())AddYawInput(Desired-Ch->FreeYaw);
    }
    else
    {
        if(!Ch->Transit.IsClimb())AddYawInput(Scaled.X);
        AddPitchInput(Scaled.Y);
    }
}
void ARidgeController::TickActor(float Dt,ELevelTick Kind,FActorTickFunction& Fn)
{
    Super::TickActor(Dt,Kind,Fn);
#if !UE_BUILD_SHIPPING
    if(bFogCheck&&Kind==LEVELTICK_PauseTick&&!ShouldPerformFullTickWhenPaused()&&IsLocalController()&&!bChangingWorld)
        Bench(1.f/60);
#endif
}
void ARidgeController::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
    if(!IsLocalController())return;
    // Let the character settle and evaluate its pose before pausing the base.
    if(bStartDepot)
    {
        if(!Runner()||GetWorld()->GetTimeSeconds()<.18f)return;
        bStartDepot=false;
        ViewPage(EFogPage::Depot);
    }
#if !UE_BUILD_SHIPPING
    if(bTesting)Bench(Dt);
#endif
    ApplyAxes(Dt);
}
