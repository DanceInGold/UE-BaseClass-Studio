#pragma once

#include "CoreMinimal.h"

class FJsonObject;

/**
 * Schneller Scan des Projekts (FR-W01, FR-W02, FR-W06): Blueprints mit Elternklasse, Widget-Blueprints,
 * Level und die C++-Klassen der Projektmodule. Laedt keine Assets, fragt nur Asset Registry und Reflection.
 * Component-Baeume, Variablen und Tags kommen mit dem tiefen Scan in Meilenstein 3.
 */
namespace BcsWorkspace
{
	/** Namen der Module aus der .uproject. */
	TArray<FString> ProjectModules();

	/** Zum Beispiel "5.8". */
	FString EngineVersion();

	/** Schnappschuss im Format "bcs-workspace", Version 1 (siehe packages/core/src/types.ts). */
	TSharedRef<FJsonObject> BuildSnapshot(int32& OutBlueprintCount);
}
