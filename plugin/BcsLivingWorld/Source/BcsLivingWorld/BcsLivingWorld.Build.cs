using UnrealBuildTool;

public class BcsLivingWorld : ModuleRules
{
	public BcsLivingWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Water" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "Json", "ProceduralMeshComponent", "Projects", "RHI", "RenderCore", "Slate", "SlateCore" });
	}
}
