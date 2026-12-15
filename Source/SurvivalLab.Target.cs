using UnrealBuildTool;

public class SurvivalLabTarget : TargetRules
{
    public SurvivalLabTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("SurvivalLab");
    }
}
