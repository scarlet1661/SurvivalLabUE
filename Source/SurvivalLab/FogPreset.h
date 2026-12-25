#pragma once
#include "FogStorage.h"
#include "InputCoreTypes.h"

class ARidgeController;
class ARidgeHUD;
class UFogVoyage;

// Saved preferences hold only stable equipment kinds. No item state or count
// can enter the depot through a preference file.
struct FFogPresetPane
{
    struct FCard
    {
        int32 Items[FogStore::WearSlots]{};
        int Count()const;
        bool Read(const FString& File);
        bool Save(const FString& File)const;
    };
    FCard Cards[3];
    bool Damaged[3]{};
    bool Open=false,Replacing=false,HasUndo=false;
    int Pick=0,Change=0,Missing=0,Keep=0;
    bool Short[FogStore::WearSlots]{};
    FFogEquipment Source,Target,Undo;
    FString Stamp,Problem,Status;
    bool CanApply()const{return Change>0&&!Missing&&Problem.IsEmpty();}
    void Preview(const UFogVoyage& V);
    void Enter(ARidgeController& PC);
    bool Handle(ARidgeController& PC,FKey K);
    void Draw(ARidgeHUD& H,float X,float Y)const;
};
