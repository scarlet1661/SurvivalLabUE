#include "FogPlayViewport.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"

bool UFogPlayViewport::InputKey(const FInputKeyEventArgs& Args)
{
    if(Args.Key!=EKeys::Escape||!GetWorld()||GetWorld()->WorldType!=EWorldType::PIE||
        IsSimulateInEditorViewport()||FSlateApplication::Get().GetModifierKeys().AnyModifiersDown())
        return Super::InputKey(Args);

    // PIE runs StopPlaySession before the player's input bindings. Suppress
    // that debugger call for a plain Escape only, including auto-repeat.
    // Route through the normal console, remapping and release path. Consume
    // it even during scene transitions so it cannot bubble to SLevelViewport.
    TGuardValue<FOnGameViewportInputKey> Guard(OnGameViewportInputKey(),FOnGameViewportInputKey{});
    Super::InputKey(Args);
    return true;
}
#endif
