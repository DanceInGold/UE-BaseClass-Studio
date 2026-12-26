using UnrealBuildTool;

public class BcsLivingWorld : ModuleRules
{
	public BcsLivingWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Niagara", "ProceduralMeshComponent", "Water" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "InputCore", "Json", "Projects", "RHI", "RenderCore", "Slate", "SlateCore" });
	}
}
