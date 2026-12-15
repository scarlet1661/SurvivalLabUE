using UnrealBuildTool;

public class SurvivalLabEditorTarget : TargetRules
{
    public SurvivalLabEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("SurvivalLab");
    }
}
