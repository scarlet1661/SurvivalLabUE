using UnrealBuildTool;

public class SurvivalLab : ModuleRules
{
    public SurvivalLab(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.Add("Chaos");
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "NetCore", "Sockets", "Networking", "ApplicationCore", "Slate", "SlateCore", "UMG", "AIModule", "AudioMixer", "RenderCore", "PhysicsCore", "ProceduralMeshComponent"
        });
    }
}
