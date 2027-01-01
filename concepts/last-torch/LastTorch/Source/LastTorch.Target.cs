using UnrealBuildTool;

public class LastTorchTarget : TargetRules
{
	public LastTorchTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LastTorch");
	}
}
