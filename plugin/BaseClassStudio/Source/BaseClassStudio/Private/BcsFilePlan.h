#pragma once

#include "CoreMinimal.h"

/** Eine erzeugte Datei, wie die App sie mit generate.plan schickt. */
struct FBcsGeneratedFile
{
	/** Pfad relativ zum Zielordner im Modul, mit "/". */
	FString Path;
	FString Content;
	/** true: gehoert dem Nutzer und wird nur angelegt, wenn sie fehlt. */
	bool bUserOwned = false;
};

enum class EBcsPlanKind : uint8
{
	CreateFile,
	OverwriteFile,
	SkipFile,
};

struct FBcsPlanAction
{
	EBcsPlanKind Kind = EBcsPlanKind::SkipFile;
	/** Pfad relativ zum Projektordner, mit "/". */
	FString Path;
	/** Nur bei OverwriteFile. */
	bool bHandEdited = false;
	/** Nur bei SkipFile: userOwned, unchanged, handEdited oder foreign. */
	FString Reason;
	/** Index der Datei in FBcsPlan::Files. */
	int32 FileIndex = INDEX_NONE;
};

struct FBcsPlan
{
	FString PlanId;
	/** Zielordner relativ zum Projekt, z. B. Source/SpaceGame/Systems. */
	FString TargetDir;
	TArray<FBcsPlanAction> Actions;
	bool bNeedsFullBuild = false;
	TArray<FBcsGeneratedFile> Files;
	/** Inhalt jeder Zieldatei zum Zeitpunkt des Plans. Fehlte die Datei, ist der Eintrag nicht gesetzt. */
	TMap<FString, TOptional<FString>> Seen;
};

enum class EBcsPlanError : uint8
{
	None,
	/** Ziel oder Dateipfad fuehrt aus dem Projekt heraus oder ist ungueltig (-32021). */
	PathOutsideProject,
	/** Das Projekt hat sich seit dem Plan geaendert (-32020). */
	Stale,
	/** Schreiben ist fehlgeschlagen (-32603). */
	Internal,
};

/**
 * Plan und Ausfuehrung fuers Schreiben ins Projekt (FR-E01, FR-E05).
 * Dieselben Regeln wie packages/core/src/plan.ts. Was der Mock tut, muss das Plugin auch tun.
 */
namespace BcsFilePlan
{
	/** Aendert nichts auf der Platte. */
	EBcsPlanError MakePlan(
		const FString& Module,
		const FString& Folder,
		TArray<FBcsGeneratedFile> Files,
		bool bOverwriteHandEdited,
		const TArray<FString>& ProjectModules,
		FBcsPlan& OutPlan,
		FString& OutError);

	/** Fuehrt einen Plan aus. Schreibt nichts, wenn sich eine Zieldatei seit dem Plan geaendert hat. */
	EBcsPlanError Apply(const FBcsPlan& Plan, TArray<FString>& OutWritten, TArray<FString>& OutSkipped, FString& OutError);
}
