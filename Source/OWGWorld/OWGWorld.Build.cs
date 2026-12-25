using UnrealBuildTool;

public class OWGWorld : ModuleRules
{
	public OWGWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[] { "NetCore", "OWGCore", "OWGData" });
	}
}
