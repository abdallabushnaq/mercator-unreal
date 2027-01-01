using UnrealBuildTool;

public class MercatorUnreal : ModuleRules
{
	public MercatorUnreal(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;  // every file for itself: small helpers have the same names in several of them
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RenderCore", "InputCore", "Json", "Slate", "SlateCore", "MeshDescription", "StaticMeshDescription", "AudioMixer", "AudioExtensions", "MetasoundFrontend", "MetasoundGraphCore", "SignalProcessing" });
		PrivateDefinitions.AddRange(new string[] { "METASOUND_PLUGIN=MercatorUnreal", "METASOUND_MODULE=MercatorUnreal" });
	}
}
