#pragma once
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SceneViewport.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
namespace FogProbe
{
    enum class EProbe { Down, Move, Up };
    // Deliver events to this one offscreen viewport. Do not move the system cursor
    // or post window messages. In particular, never call DispatchClick directly.
    inline bool ProbePointer(UWorld* World,FVector2D Pos,EProbe Action,FVector2D From)
    {
        auto* Client=World->GetGameViewport();
        auto* Scene=Client?Client->GetGameViewport():nullptr;
        if(!Scene||!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))return false;
        const FGeometry Bounds=FGeometry::MakeRoot(FVector2f(Scene->GetSizeXY()),FSlateLayoutTransform());
        const FKey Left=EKeys::LeftMouseButton;
        TSet<FKey> HeldKeys;
        if(Action!=EProbe::Up)HeldKeys.Add(Left);
        FPointerEvent Event(0,Pos,From,HeldKeys,Action==EProbe::Move?EKeys::Invalid:Left,0.f,FModifierKeysState());
        if(Action==EProbe::Down)return Scene->OnMouseButtonDown(Bounds,Event).IsEventHandled();
        if(Action==EProbe::Up)return Scene->OnMouseButtonUp(Bounds,Event).IsEventHandled();
        Scene->OnMouseMove(Bounds,Event);
        return true;
    }
}
#endif
