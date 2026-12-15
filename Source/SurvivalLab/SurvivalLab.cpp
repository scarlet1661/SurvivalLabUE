#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

#include "Misc/EngineVersion.h"

class FFoglineModule final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        const auto& Version=FEngineVersion::Current();
        UE_LOG(LogTemp,Display,TEXT("FOGLINE_ENGINE %u.%u.%u  %s"),
            uint32(Version.GetMajor()),uint32(Version.GetMinor()),uint32(Version.GetPatch()),*Version.ToString());
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FFoglineModule, SurvivalLab, "SurvivalLab");
