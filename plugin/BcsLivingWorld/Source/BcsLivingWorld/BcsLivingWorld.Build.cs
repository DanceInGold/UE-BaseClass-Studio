using UnrealBuildTool;

public class BcsLivingWorld : ModuleRules
{
	public BcsLivingWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Niagara", "ProceduralMeshComponent", "Water" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "InputCore", "Json", "Projects", "RHI", "RenderCore", "Slate", "SlateCore" });

		// Read while the game runs, a packaged game only takes along what is named here
		RuntimeDependencies.Add("$(PluginDir)/Resources/settlements.json", StagedFileType.UFS);
		RuntimeDependencies.Add("$(PluginDir)/Resources/cities/*.bcscity", StagedFileType.UFS);
		RuntimeDependencies.Add("$(PluginDir)/Resources/cities/*.json", StagedFileType.UFS);
	}
}
