#pragma once

#include "CoreMinimal.h"

/**
 * Startet die Desktop-App UE BaseClass Studio aus dem Editor (FR-E07). Die App bekommt das Projekt
 * mit (--project) und verbindet sich dann von selbst.
 *
 * Den Pfad der App merkt sich das Plugin pro Benutzer in den Editor-Einstellungen. Ohne Eintrag sucht es
 * am Standardort des Installers: unter Windows im Benutzerordner der Programme, unter macOS in /Applications.
 */
namespace BcsAppLauncher
{
	/** Eingestellter Pfad, sonst der erste vorhandene Standardort, sonst leer. */
	FString AppPath();

	/** Nur der eingestellte Pfad, ohne Standardorte. */
	FString ConfiguredAppPath();

	/** Speichert den Pfad. Leer: wieder die Standardorte nutzen. */
	void SetAppPath(const FString& Path);

	/** Startet die App mit dem Projekt. Bei einem Fehler steht der Grund in OutError. */
	bool Launch(FString& OutError);
}
