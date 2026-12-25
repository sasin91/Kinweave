using UnrealBuildTool;

public class Kinweave : ModuleRules
{
    public Kinweave(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "AnimationCore", "ApplicationCore", "EngineSettings", "Json", "ProceduralMeshComponent", "Slate", "SlateCore", "WebSockets" });
    }
}
