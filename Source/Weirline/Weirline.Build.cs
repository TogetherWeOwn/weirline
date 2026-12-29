using UnrealBuildTool;

public class Weirline : ModuleRules
{
    public Weirline(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "ProceduralMeshComponent", "AudioMixer", "SQLiteCore", "Slate", "SlateCore", "ApplicationCore"
        });
    }
}
