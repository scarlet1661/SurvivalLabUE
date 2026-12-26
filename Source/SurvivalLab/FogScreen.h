#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GenericPlatform/GenericWindow.h"

class ARidgeController;

// The pending choice is local to the open sheet. Only a confirmed video
// mode reaches the engine's settings file.
struct FFogScreen
{
    struct FMode
    {
        FIntPoint Size=FIntPoint::ZeroValue;
        EWindowMode::Type Mode=EWindowMode::Windowed;
        bool operator==(const FMode&)const=default;
        FString Label()const;
    };
    enum class EPage : uint8 { Closed,Display,Preview,Defaults };
    EPage Page=EPage::Closed;
    FMode Before,Selected;
    TArray<FMode> Choices;
    FString Message;
    double Until=0.;
    bool Open()const{return Page!=EPage::Closed;}
    bool Preview()const{return Page==EPage::Preview;}
    static FMode Current(ARidgeController& PC);
    static TArray<FMode> Options(FIntPoint Desktop,FIntPoint Work);
    static TArray<FMode> Available(ARidgeController& PC);
    void Begin(ARidgeController& PC,bool Reset);
    void Close(ARidgeController& PC);
    void Update(ARidgeController& PC);
    void Key(ARidgeController& PC,FKey K);
    void Undo(ARidgeController& PC,const TCHAR* Why);
};
