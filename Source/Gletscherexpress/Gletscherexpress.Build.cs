using UnrealBuildTool;

public class Gletscherexpress : ModuleRules
{
	public Gletscherexpress(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"RenderCore",
			"RHI",
			"AudioMixer"
		});

		// SimCore (engine-unabhängiger Steuerungskern) und Game-Klassen per "SimCore/..." bzw. "Game/..." einbinden
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
