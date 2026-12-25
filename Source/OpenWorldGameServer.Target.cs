using UnrealBuildTool;

public class OpenWorldGameServerTarget : TargetRules
{
	public OpenWorldGameServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "OWGCore", "OpenWorldGame" });
	}
}
