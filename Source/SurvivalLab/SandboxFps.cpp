#include "RidgeController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"

// A small perf readout for maps under /Game/Sandbox. It is deliberately drawn
// after AHUD::PostRender so the regular HUD may return early without hiding it.
// bShowHUD is respected, so the headless -RidgeSandbox captures stay clean.
void ARidgeHUD::PostRender()
{
    Super::PostRender();
#if !UE_BUILD_SHIPPING
    if(!bShowHUD||!Canvas||!GetWorld())return;
    if(!GetWorld()->GetOutermost()->GetName().Contains(TEXT("/Game/Sandbox/")))
    {
        SandboxFpsLast=0.0;
        SandboxFpsMs=0.f;
        return;
    }
    const double Now=FPlatformTime::Seconds();
    if(SandboxFpsLast>0.0)
    {
        const double Raw=(Now-SandboxFpsLast)*1000.0;
        // Ignore a paused/loading hitch so the readout recovers on the next frames.
        if(Raw>0.0&&Raw<500.0)
            SandboxFpsMs=SandboxFpsMs<=0.f?(float)Raw:SandboxFpsMs+((float)Raw-SandboxFpsMs)*0.1f;
    }
    SandboxFpsLast=Now;
    if(SandboxFpsMs<=0.f)return;
    const float Fps=1000.f/SandboxFpsMs;
    const float S=FMath::Clamp(Canvas->SizeY/1080.f,.8f,2.f);
    const float W=292.f*S,H=54.f*S;
    // Below the regular top-right HUD block so the mode label stays readable.
    const float X=Canvas->SizeX-W-20.f*S,Y=160.f*S;
    const FLinearColor Accent=Fps>=60.f?FLinearColor(.58f,.80f,.52f,.95f):Fps>=30.f?FLinearColor(.82f,.67f,.39f,.95f):FLinearColor(.88f,.38f,.32f,.95f);
    DrawRect(FLinearColor(.015f,.020f,.024f,.88f),X,Y,W,H);
    DrawRect(Accent,X,Y,5.f*S,H);
    const FString Line=FString::Printf(TEXT("%d FPS   %.1f ms"),FMath::RoundToInt(Fps),SandboxFpsMs);
    DrawText(Line,FLinearColor(.95f,.94f,.89f,1.f),X+18.f*S,Y+13.f*S,GEngine->GetLargeFont(),1.12f*S,false);
#endif
}
