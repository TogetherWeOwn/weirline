using UnrealBuildTool;
using System.IO;
using System.Text.RegularExpressions;

public class Weirline : ModuleRules
{
    public Weirline(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "ProceduralMeshComponent", "AudioMixer", "SQLiteCore", "HTTP", "Json", "Slate", "SlateCore", "ApplicationCore"
        });
        PrivateDefinitions.Add("WL_PREVIEW=" + (target.Name == "WeirlinePreview" ? "1" : "0"));
        if (target.Name == "WeirlinePreview")
        {
            string root = Path.Combine(ModuleDirectory, "..", "..", "Local", "Study");
            string host = File.ReadAllText(Path.Combine(root, "Service.txt")).Trim();
            string build = File.ReadAllText(Path.Combine(root, "Build.txt")).Trim();
            if (!Regex.IsMatch(host, "^https://[a-z0-9.-]+$") || !Regex.IsMatch(build, "^[0-9a-f]{64}$"))
                throw new BuildException("The private playtest needs a fixed service and build identifier.");
            PrivateDefinitions.Add("WL_SERVICE=\"" + host + "\"");
            PrivateDefinitions.Add("WL_BUILD=\"" + build + "\"");
        }
    }
}
