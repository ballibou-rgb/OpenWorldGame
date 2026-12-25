using UnrealBuildTool;

public class OWGSurvival : ModuleRules
{
	public OWGSurvival(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "OWGCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "NetCore", "OWGData" });
	}
}
