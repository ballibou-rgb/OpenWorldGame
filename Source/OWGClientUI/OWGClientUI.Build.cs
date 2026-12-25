using UnrealBuildTool;

public class OWGClientUI : ModuleRules
{
	public OWGClientUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "OWGCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "HTTP", "Json", "Slate", "SlateCore", "OWGData", "OWGSurvival", "OWGWorld", "OpenWorldGame" });
	}
}
