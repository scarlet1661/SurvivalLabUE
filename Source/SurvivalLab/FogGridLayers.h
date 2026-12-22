#pragma once

#include "Engine/Canvas.h"
#include "CanvasTypes.h"

// FCanvas draws larger keys first and batches adjacent uses of the same material.
// Only the flat, non-dragging search page has non-overlapping cells. Its popups,
// notices and health effects stay on the normal canvas above the last reveal.
namespace FogSheet
{
    enum ELayer : int32 { Reveal=0x46470010, Text, Badge, Icon, Base };
    class FScope final
    {
        FCanvas* Active=nullptr;
    public:
        FScope(UCanvas* Surface,ELayer Layer,bool Enabled=true)
        {
            if(!Enabled||!Surface||!Surface->Canvas)return;
            FCanvas* Target=Surface->Canvas;
            const int32 Parent=Target->TopDepthSortKey();
            if(Layer==Base?Parent!=0:!(Parent==Base||(Layer==Text&&Parent==Badge)))return;
            Active=Target;
            Active->PushDepthSortKey(Layer);
        }
        FScope(const FScope&)=delete;
        FScope& operator=(const FScope&)=delete;
        void End()
        {
            if(Active){Active->PopDepthSortKey();Active=nullptr;}
        }
        ~FScope(){End();}
    };
}
