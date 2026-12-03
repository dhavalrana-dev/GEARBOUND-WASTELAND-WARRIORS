using UnrealBuildTool;

/// Game module: presentation, input and UI. Gameplay rules live in GearboundCore.
public class Gearbound : ModuleRules
{
	public Gearbound(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "GearboundCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "ImageCore", "ProceduralMeshComponent", "Slate", "SlateCore", "UMG" });
	}
}
