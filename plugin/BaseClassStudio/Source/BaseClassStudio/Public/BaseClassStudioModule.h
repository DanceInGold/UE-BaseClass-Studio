#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FBcsBridgeServer;
class FBcsCameraVisualizer;
class FBcsWorldMapSetup;
class FSpawnTabArgs;
class SDockTab;

/** Editor-Modul von BaseClass Studio: startet den Bridge-Server, zeigt das Statusfenster (FR-E07) und den Kamera-Gizmo. */
class FBaseClassStudioModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	TSharedRef<SDockTab> SpawnStatusTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnWorldMapTab(const FSpawnTabArgs& Args);
	void RegisterVisualizers();

	TSharedPtr<FBcsBridgeServer> Server;
	TSharedPtr<FBcsCameraVisualizer> CameraVisualizer;
	TSharedPtr<FBcsWorldMapSetup> WorldMapSetup;
	FDelegateHandle PostEngineInitHandle;
};
