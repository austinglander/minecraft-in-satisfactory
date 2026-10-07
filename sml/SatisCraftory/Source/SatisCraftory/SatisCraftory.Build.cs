using UnrealBuildTool;
using System.IO;

// From SML's Alpakit "C++ & Blueprint" template, trimmed to what SatisCraftory uses.
public class SatisCraftory : ModuleRules
{
	public SatisCraftory(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"Chaos",
			"InputCore",
			"SlateCore", "Slate", "UMG",
			"NetCore",
			"GameplayTags",
			"Json", "JsonUtilities",
			"ProceduralMeshComponent"
		});

		// Header stubs
		PublicDependencyModuleNames.AddRange(new string[] { "DummyHeaders" });

		if (Target.Type == TargetRules.TargetType.Editor) {
			PublicDependencyModuleNames.AddRange(new string[] { "AnimGraph" });
		}
		PublicDependencyModuleNames.AddRange(new string[] { "FactoryGame", "SML" });

		// The shared-memory protocol header lives in the repo's protocol/ folder (shared with the
		// Minecraft side). Mods/SatisCraftory in the SML project is a junction to <repo>/sml/SatisCraftory.
		string RealPluginDir = new DirectoryInfo(PluginDirectory).ResolveLinkTarget(true)?.FullName ?? PluginDirectory;
		PrivateIncludePaths.Add(Path.GetFullPath(Path.Combine(RealPluginDir, "..", "..", "protocol")));
	}
}
