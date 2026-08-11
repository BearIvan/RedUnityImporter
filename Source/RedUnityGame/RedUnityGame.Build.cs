using UnrealBuildTool;

public class RedUnityGame : ModuleRules
{
	public RedUnityGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"AudioMixer",
				"MediaAssets",
				"UMG"
			});
	}
}
