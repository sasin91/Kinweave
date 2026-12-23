using UnrealBuildTool;

public class KinweaveTarget : TargetRules
{
    public KinweaveTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Kinweave");
    }
}
