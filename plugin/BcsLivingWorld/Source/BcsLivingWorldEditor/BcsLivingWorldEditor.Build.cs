using UnrealBuildTool;

public class BcsLivingWorldEditor : ModuleRules
{
	public BcsLivingWorldEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "BcsLivingWorld", "ContentBrowser", "ImageCore", "Json", "MeshDescription", "Projects", "StaticMeshDescription", "UnrealEd" });
	}
}
