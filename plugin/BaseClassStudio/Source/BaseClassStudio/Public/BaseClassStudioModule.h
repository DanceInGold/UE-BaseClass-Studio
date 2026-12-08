#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FBcsBridgeServer;
class FSpawnTabArgs;
class SDockTab;

/** Editor-Modul von BaseClass Studio: startet den Bridge-Server und zeigt das Statusfenster (FR-E07). */
class FBaseClassStudioModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	TSharedRef<SDockTab> SpawnStatusTab(const FSpawnTabArgs& Args);

	TSharedPtr<FBcsBridgeServer> Server;
};
