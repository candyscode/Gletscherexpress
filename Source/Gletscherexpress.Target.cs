using UnrealBuildTool;

public class GletscherexpressTarget : TargetRules
{
	public GletscherexpressTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Gletscherexpress");
	}
}
