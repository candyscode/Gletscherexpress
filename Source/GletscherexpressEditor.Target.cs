using UnrealBuildTool;

public class GletscherexpressEditorTarget : TargetRules
{
	public GletscherexpressEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Gletscherexpress");
	}
}
