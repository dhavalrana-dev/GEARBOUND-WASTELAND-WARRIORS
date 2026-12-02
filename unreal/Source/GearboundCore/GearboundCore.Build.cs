using UnrealBuildTool;

/// Deterministic, presentation-free gameplay rules ported from the shared-rule C# core.
/// Everything outside Private/Tests and GearboundCoreModule.cpp is plain C++20 with no Unreal headers,
/// so unreal/Tools/CoreParity can compile and replay the shared fixtures without the editor.
public class GearboundCore : ModuleRules
{
	public GearboundCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new[] { "Core" });
		// Plain C++ sources use anonymous-namespace helpers; keep them out of unity blobs.
		bUseUnity = false;
	}
}
