#pragma once
// Opt-in only for isolated, offline editor rehearsals. Nothing in player builds.
#if WITH_EDITOR
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FogCopy
{
    inline bool Enabled()
    {
        static const bool Active=[]()
        {
            const TCHAR* Cmd=FCommandLine::Get();
            FString Slot;
            return FParse::Param(Cmd,TEXT("RidgeCopyAudit"))&&FParse::Param(Cmd,TEXT("RenderOffscreen"))&&
                FParse::Value(Cmd,TEXT("RidgeSlot="),Slot)&&Slot.StartsWith(TEXT("Copy"))&&
                (FParse::Param(Cmd,TEXT("RidgeFog"))||FParse::Param(Cmd,TEXT("RidgeClinicUI")));
        }();
        return Active;
    }
    // Opt in at capture time. The full, non-deduplicated draw list is only
    // measured on requested frames in the isolated editor test profile.
    inline uint64 Requested=MAX_uint64;
    inline FString Shot;
    inline void Capture(const FString& Stem)
    {
        const auto* Cmd=FCommandLine::Get();
        if(!FParse::Param(Cmd,TEXT("RidgeSheet"))||!FParse::Param(Cmd,TEXT("RidgeCopyAudit"))||
            !FParse::Param(Cmd,TEXT("RenderOffscreen")))return;
        FString Slot;
        if(!FParse::Value(Cmd,TEXT("RidgeSlot="),Slot)||
            !(Slot.StartsWith(TEXT("Copy_"))||Slot.StartsWith(TEXT("Stores_Copy_"))||
              Slot.StartsWith(TEXT("Cabin_Copy_"))||Slot.StartsWith(TEXT("Cabin_SlipCopy_"))||
              Slot.StartsWith(TEXT("Fabrication_Copy_"))||
              Slot.StartsWith(TEXT("Service_Copy_"))))return;
        Requested=GFrameCounter;
        Shot=Stem.Replace(TEXT(" "),TEXT("_"));
    }

    inline void LineBox(const TCHAR* Layer,int32 Page,const FString& Text,FVector2D Pixel,
        FVector2D Span,double Fit,double Em)
    {
        if(Requested!=GFrameCounter||!IsInGameThread())return;
        UE_LOG(LogTemp,Display,TEXT("COPY_BOX %s %s %d %.1f %.1f %.1f %.1f %.3f %.2f %s"),
            *Shot,Layer,Page,Pixel.X,Pixel.Y,Span.X,Span.Y,Fit,Em,*Text.ReplaceCharWithEscapedChar());
    }

    inline void Record(const TCHAR* Layer,int32 Page,int32 Stage,const FString& Label,
        float X,float Y,float W,float Size,double Fit)
    {
        if(!IsInGameThread())return;
        static TSet<FString> Seen;
        // The preparation comparison measures the whole page in each state.
        static const bool PerFrame=FParse::Param(FCommandLine::Get(),TEXT("RidgePrepAudit"))||
            FParse::Param(FCommandLine::Get(),TEXT("RidgeHudPriority"));
        static uint64 LastFrame=0;
        if(PerFrame&&LastFrame!=GFrameCounter){Seen.Reset();LastFrame=GFrameCounter;}
        const FString Row=FString::Printf(TEXT("%s %d %.0f %.0f %.0f %.1f %.3f %s"),
            Layer,Page,X,Y,W,Size,Fit,*Label.ReplaceCharWithEscapedChar());
        if(!Seen.Contains(Row))
        {
            Seen.Add(Row);
            UE_LOG(LogTemp,Display,TEXT("COPY_DRAW %d %s"),Stage,*Row);
        }
    }
}
#endif
