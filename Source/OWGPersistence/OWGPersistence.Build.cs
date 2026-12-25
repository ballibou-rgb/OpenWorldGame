using UnrealBuildTool;

public class OWGPersistence : ModuleRules
{
	public OWGPersistence(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "OWGCore", "SQLiteCore" });
	}
}
