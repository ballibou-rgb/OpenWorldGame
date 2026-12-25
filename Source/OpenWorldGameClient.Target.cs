using UnrealBuildTool;

public class OpenWorldGameClientTarget : TargetRules
{
	public OpenWorldGameClientTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Client;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "OpenWorldGame", "OWGClientUI" });
	}
}
