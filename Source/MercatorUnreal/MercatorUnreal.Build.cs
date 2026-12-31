using UnrealBuildTool;

public class MercatorUnreal : ModuleRules
{
	public MercatorUnreal(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "Slate", "SlateCore", "MeshDescription", "StaticMeshDescription" });
	}
}
