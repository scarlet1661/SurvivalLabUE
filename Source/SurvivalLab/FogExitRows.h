#pragma once
#include "RidgeController.h"

// Keep each route selectable. Join only adjacent requirements with identical status.
struct FFogExitRows
{
    struct FRow { FString Note; FLinearColor Ink; };
    TArray<FRow,TInlineAllocator<5>> Rows;

    void Draw(ARidgeHUD& View,float X,float MidY,float Width,float Pitch)const
    {
        for(int First=0;First<Rows.Num();)
        {
            const auto& Start=Rows[First];
            int Last=First;
            while(Last+1<Rows.Num()&&Rows[Last+1].Note==Start.Note&&Rows[Last+1].Ink==Start.Ink)++Last;
            const float Top=MidY+First*Pitch,Span=(Last-First)*Pitch;
            if(Last>First)
            {
                // Two logical pixels survive the 0.75x small-screen transform.
                View.Panel(X-8,Top,2,Span+2,Start.Ink);
                View.Panel(X-14,Top,8,2,Start.Ink);
                View.Panel(X-14,Top+Span,8,2,Start.Ink);
            }
            View.Type(Start.Note,X,Top+Span*.5f,Width,15,Start.Ink,EFogFace::Text,1);
            First=Last+1;
        }
    }
};
