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
