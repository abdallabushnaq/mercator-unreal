using UnrealBuildTool;

public class MercatorUnrealTarget : TargetRules
{
	public MercatorUnrealTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MercatorUnreal");
	}
}
