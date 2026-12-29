using UnrealBuildTool;

public class WeirlineClientTarget : TargetRules
{
    public WeirlineClientTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Client;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Weirline");
    }
}
