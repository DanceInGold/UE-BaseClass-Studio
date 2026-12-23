#pragma once

#include "CoreMinimal.h"

/**
 * Startet die App UE BaseClass Studio aus dem Editor (FR-E07). Die App bekommt das Projekt mit
 * (--project) und verbindet sich dann von selbst.
 *
 * Erlaubt als Pfad:
 * - die installierte App: .exe unter Windows, .app unter macOS, oder deren Installationsordner,
 * - der Repo-Ordner des Tools: dann die dort gebaute Desktop-App (pnpm --filter @bcs/app tauri build),
 *   und ohne gebaute App die App im Browser (pnpm dev, Entwicklermodus im Fenster an),
 * - leer: Standardort des Installers.
 *
 * Den Pfad merkt sich das Plugin pro Benutzer in den Editor-Einstellungen.
 */
namespace BcsAppLauncher
{
	/** Eingestellter Pfad, sonst der erste vorhandene Standardort, sonst leer. */
	FString AppPath();

	/** Nur der eingestellte Pfad, ohne Standardorte. */
	FString ConfiguredAppPath();

	/** Speichert den Pfad. Leer: wieder die Standardorte nutzen. */
	void SetAppPath(const FString& Path);

	/**
	 * Startet die App mit dem Projekt.
	 * @param View        Ansicht, die gleich offen sein soll ("world": Weltkarte), leer fuer die normale.
	 * @param BrowserLink Link fuer die App im Browser (mit Port und Token), leer wenn der Entwicklermodus aus ist.
	 * @param OutMessage  Bei Erfolg, was gestartet wurde. Bei einem Fehler der Grund und was zu tun ist.
	 */
	bool Launch(const FString& View, const FString& BrowserLink, FString& OutMessage);
}
