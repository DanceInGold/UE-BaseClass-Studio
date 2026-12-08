#pragma once

#include "CoreMinimal.h"

/** Woher eine Datei auf der Platte stammt. Gegenstueck zu FileOrigin in packages/core/src/stamp.ts. */
enum class EBcsFileOrigin : uint8
{
	/** Vom Tool erzeugt und seitdem unveraendert. */
	Tool,
	/** Vom Tool erzeugt, danach von Hand geaendert (oder ohne Pruefsumme). */
	ToolEdited,
	/** Einmal vom Tool angelegt, gehoert dem Nutzer. */
	User,
	/** Keine Datei des Tools. */
	Foreign,
};

/**
 * Pruefsumme im Kopfkommentar erzeugter Dateien (FR-G06).
 * Muss genauso rechnen wie packages/core/src/stamp.ts: FNV-1a ueber alles nach der ersten Zeile,
 * als UTF-8 und mit LF als Zeilenende.
 */
namespace BcsStamp
{
	/** FNV-1a, 32 Bit, ueber die UTF-8-Bytes des Textes, als 8 Hex-Zeichen in Kleinbuchstaben. */
	FString Fnv1a(const FString& Text);

	/** CRLF wird zu LF. */
	FString NormalizeLineEndings(const FString& Text);

	/** Ordnet den Inhalt einer Datei ein. */
	EBcsFileOrigin Inspect(const FString& Content);
}
