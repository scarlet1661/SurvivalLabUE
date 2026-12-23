#pragma once
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SceneViewport.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
namespace FogProbe
{
    enum class EProbe { Down, Move, Up, DoubleDown, Hover, WheelUp, WheelDown };
    // Deliver events to this one offscreen viewport. Do not move the system cursor
    // or post window messages. In particular, never call DispatchClick directly.
    inline bool ProbePointer(UWorld* World,FVector2D Pos,EProbe Action,FVector2D From,FKey Button=EKeys::LeftMouseButton)
    {
        auto* Client=World->GetGameViewport();
        auto* Scene=Client?Client->GetGameViewport():nullptr;
        if(!Scene||!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))return false;
        const FGeometry Bounds=FGeometry::MakeRoot(FVector2f(Scene->GetSizeXY()),FSlateLayoutTransform());
        TSet<FKey> HeldKeys;
        if(Action==EProbe::WheelUp||Action==EProbe::WheelDown)
        {
            FPointerEvent Scroll(0,Pos,From,HeldKeys,EKeys::Invalid,Action==EProbe::WheelUp?1.f:-1.f,FModifierKeysState());
            return Scene->OnMouseWheel(Bounds,Scroll).IsEventHandled();
        }
        if(Action!=EProbe::Up&&Action!=EProbe::Hover)HeldKeys.Add(Button);
        FPointerEvent Event(0,Pos,From,HeldKeys,(Action==EProbe::Move||Action==EProbe::Hover)?EKeys::Invalid:Button,0.f,FModifierKeysState());
        if(Action==EProbe::DoubleDown)return Scene->OnMouseButtonDoubleClick(Bounds,Event).IsEventHandled();
        if(Action==EProbe::Down)return Scene->OnMouseButtonDown(Bounds,Event).IsEventHandled();
        if(Action==EProbe::Up)return Scene->OnMouseButtonUp(Bounds,Event).IsEventHandled();
        Scene->OnMouseMove(Bounds,Event);
        return true;
    }
}
#endif
