using UnrealBuildTool;

// Reines Editor-Modul (NFR-06): der erzeugte Code braucht dieses Plugin nicht.
public class BaseClassStudio : ModuleRules
{
	public BaseClassStudio(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ApplicationCore",
			"Slate",
			"SlateCore",
			"InputCore",
			"UnrealEd",
			"MainFrame",
			"WorkspaceMenuStructure",
			"Json",
			"AssetRegistry",
			"Projects",
			"WebSocketNetworking",
		});

		// Live Coding gibt es nur, wo Unreal es baut (Windows). Sonst meldet das Plugin die Faehigkeit nicht.
		if (Target.bWithLiveCoding)
		{
			PrivateDependencyModuleNames.Add("LiveCoding");
		}
	}
}
