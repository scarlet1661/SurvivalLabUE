using UnrealBuildTool;

public class SurvivalLab : ModuleRules
{
    public SurvivalLab(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "NetCore", "Slate", "SlateCore", "UMG", "AIModule", "AudioMixer", "RenderCore", "PhysicsCore", "ProceduralMeshComponent"
        });
    }
}
