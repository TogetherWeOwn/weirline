using UnrealBuildTool;

public class WeirlinePreviewTarget : TargetRules
{
    public WeirlinePreviewTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Weirline");
    }
}
