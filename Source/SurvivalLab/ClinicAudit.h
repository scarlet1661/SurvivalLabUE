#pragma once
#include "ClinicSim.h"

namespace Clinic
{
    // The lab button and the headless acceptance pass run identical isolated cases.
    void Audit(const FClinicTuning& Tables,TFunctionRef<void(bool,const TCHAR*)> Test);
}
