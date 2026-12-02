using UnrealBuildTool;

/// Game module: presentation, input and UI. Gameplay rules live in GearboundCore.
public class Gearbound : ModuleRules
{
	public Gearbound(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "GearboundCore" });
	}
}
