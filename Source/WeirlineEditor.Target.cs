using UnrealBuildTool;

public class WeirlineEditorTarget : TargetRules
{
    public WeirlineEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Weirline");
    }
}
