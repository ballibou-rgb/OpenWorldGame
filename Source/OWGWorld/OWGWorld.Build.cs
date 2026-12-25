using UnrealBuildTool;

public class OWGWorld : ModuleRules
{
	public OWGWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "OWGCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "NetCore", "OWGData" });
	}
}
