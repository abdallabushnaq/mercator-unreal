using UnrealBuildTool;

public class MercatorUnrealEditorTarget : TargetRules
{
	public MercatorUnrealEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MercatorUnreal");
	}
}
