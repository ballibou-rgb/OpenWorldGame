using UnrealBuildTool;

public class OpenWorldGame : ModuleRules
{
	public OpenWorldGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "OWGCore", "OWGData", "OWGPersistence", "OWGWorld" });
		PrivateDependencyModuleNames.AddRange(new[] { "NetCore", "InputCore", "EnhancedInput", "OWGSurvival" });
	}
}
