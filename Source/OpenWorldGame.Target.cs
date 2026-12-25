using UnrealBuildTool;

public class OpenWorldGameTarget : TargetRules
{
	public OpenWorldGameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "OpenWorldGame", "OWGClientUI" });
	}
}
