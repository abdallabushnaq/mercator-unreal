using UnrealBuildTool;

public class MercatorUnreal : ModuleRules
{
	public MercatorUnreal(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;  // every file for itself: small helpers have the same names in several of them
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RenderCore", "RHI", "InputCore", "Json", "Slate", "SlateCore", "MeshDescription", "StaticMeshDescription", "AudioMixer", "AudioExtensions", "MetasoundFrontend", "MetasoundGraphCore", "SignalProcessing", "VorbisAudioDecoder" });
		PrivateIncludePathModuleNames.Add("TargetPlatform");  // only the header that says what is in a sound file
		PrivateDefinitions.AddRange(new string[] { "METASOUND_PLUGIN=MercatorUnreal", "METASOUND_MODULE=MercatorUnreal" });
	}
}
