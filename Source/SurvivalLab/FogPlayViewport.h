#pragma once

#include "Engine/GameViewportClient.h"
#include "FogPlayViewport.generated.h"

UCLASS(Transient)
class UFogPlayViewport final : public UGameViewportClient
{
    GENERATED_BODY()
#if WITH_EDITOR
    virtual bool InputKey(const FInputKeyEventArgs& Args) override;
#endif
};
