using UnrealBuildTool;

public class SurvivalLabTarget : TargetRules
{
    public SurvivalLabTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("SurvivalLab");
    }
}
