using UnrealBuildTool;

public class BcsMatrixTarget : TargetRules
{
	public BcsMatrixTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BcsMatrix");
	}
}
