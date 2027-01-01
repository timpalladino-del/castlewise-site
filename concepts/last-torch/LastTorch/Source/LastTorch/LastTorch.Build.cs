using UnrealBuildTool;

public class LastTorch : ModuleRules
{
	public LastTorch(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;                      // Sim/ is plain C++ that also builds outside the engine; keep its files separate
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "ApplicationCore", "ProceduralMeshComponent" });
		PrivateIncludePaths.Add(ModuleDirectory);
	}
}
