using UnrealBuildTool;

public class BcsMatrixEditorTarget : TargetRules
{
	public BcsMatrixEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BcsMatrix");
	}
}
