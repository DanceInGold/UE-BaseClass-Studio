#include "BcsLivingTowns.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "IContentBrowserSingleton.h"
#include "LevelEditorViewport.h"
#include "Modules/ModuleManager.h"

/** Tells the towns what only the editor knows, for bcs.Towns.Which, Template, Replace and Restore. */
class FBcsLivingWorldEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UBcsLivingTowns::GetFreeCamera = [](FVector& OutLocation, FRotator& OutRotation)
		{
			// After F8 the game keeps its camera at the player, and the picture comes from the viewport of the level
			if (!GEditor || !GEditor->bIsSimulatingInEditor || !GCurrentLevelEditingViewportClient)
			{
				return false;
			}
			OutLocation = GCurrentLevelEditingViewportClient->GetViewLocation();
			OutRotation = GCurrentLevelEditingViewportClient->GetViewRotation();
			return true;
		};
		UBcsLivingTowns::GetSelectedMesh = []() -> UStaticMesh*
		{
			if (!FModuleManager::Get().IsModuleLoaded(TEXT("ContentBrowser")))
			{
				return nullptr;
			}
			TArray<FAssetData> Selected;
			FModuleManager::GetModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser")).Get().GetSelectedAssets(Selected);
			return Selected.Num() == 1 ? Cast<UStaticMesh>(Selected[0].GetAsset()) : nullptr;
		};
	}

	virtual void ShutdownModule() override
	{
		UBcsLivingTowns::GetFreeCamera = nullptr;
		UBcsLivingTowns::GetSelectedMesh = nullptr;
	}
};

IMPLEMENT_MODULE(FBcsLivingWorldEditorModule, BcsLivingWorldEditor)
