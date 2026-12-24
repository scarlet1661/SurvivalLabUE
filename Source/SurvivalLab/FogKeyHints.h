#pragma once

#include "RidgeController.h"

// Only parse explicit controls in existing field prompts. Never process authored names,
// station labels, translated captions or menu hotkeys a second time after a swap.
namespace FogKeys
{
inline FString Prompt(const ARidgeController* PC,const FString& Raw)
{
    if(!PC||PC->FieldBindings.IsEmpty()||Raw.IsEmpty())return Raw;
    FString Text;
    Text.Reserve(Raw.Len()+10);
    for(int32 I=0;I<Raw.Len();++I)
    {
        const TCHAR Ch=Raw[I];
        if((!I||Raw[I-1]==' ')&&I+1<Raw.Len()&&(Raw[I+1]==' '||Raw[I+1]==TCHAR(0x3002)))
        {
            FKey Action;
            if(Ch=='F')Action=EKeys::F;
            else if(Ch=='G')Action=EKeys::G;
            else if(Ch=='V')Action=EKeys::V;
            else if(Ch=='R'&&I>=2&&Raw[I-2]==TEXT('按'))Action=EKeys::R; // R is also a relay on the map
            else if(Ch=='M')Action=EKeys::M;
            else if(Ch=='B'&&I+2<Raw.Len()&&(Raw[I+2]==TEXT('查')||Raw[I+2]==TEXT('检')))Action=EKeys::B;
            if(Action.IsValid()){Text+=PC->KeyName(Action);continue;}
        }
        Text.AppendChar(Ch);
    }
    return Text;
}
}
