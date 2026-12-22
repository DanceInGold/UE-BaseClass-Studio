using UnrealBuildTool;

public class BcsMatrix : ModuleRules
{
	public BcsMatrix(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Ohne Unity-Build fällt jedes fehlende Include auf, das sonst eine Nachbardatei mitbringt.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "EnhancedInput", "AssetRegistry", "ProceduralMeshComponent", "Json" });
	}
}
