using UnrealBuildTool;

public class GearboundTarget : TargetRules
{
	public GearboundTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "Gearbound", "GearboundCore" });
	}
}
