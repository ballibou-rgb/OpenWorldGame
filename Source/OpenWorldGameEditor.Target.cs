using UnrealBuildTool;

public class OpenWorldGameEditorTarget : TargetRules
{
	public OpenWorldGameEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "OpenWorldGame", "OWGClientUI" });
	}
}
