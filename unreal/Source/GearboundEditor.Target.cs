using UnrealBuildTool;

public class GearboundEditorTarget : TargetRules
{
	public GearboundEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "Gearbound", "GearboundCore" });
	}
}
