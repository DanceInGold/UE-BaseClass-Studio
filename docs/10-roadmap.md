# 10 Roadmap

Meilensteine bauen aufeinander auf. Jeder endet mit etwas Benutzbarem.

```mermaid
flowchart LR
    M0[M0 Konzept<br/>✓ Preview<br/>✓ Doku] --> M1[M1 Kern ✓<br/>Generator + Presets<br/>Offline-App]
    M1 --> M2[M2 Verbindung<br/>Plugin + Protokoll<br/>Dateien schreiben, Build]
    M2 --> M3[M3 Blueprint-Integration<br/>Components einhängen<br/>Tags, Level]
    M3 --> M4[M4 Ausbau<br/>mehrere Quellen<br/>Projekt-Presets, BP-Variablen]
    M4 --> M5[M5 Preset-Editor<br/>und Release]
```

## M0 Konzept ✓

- Interaktive [Preview](../prototype/preview/index.html) mit sieben Presets, Workspace-Mock und Live-C++.
- Diese Dokumentation.

## M1 Kern ✓

Ziel: Aus der App heraus Klassen zusammenstellen und den Code kopieren, ohne Unreal.

- ✓ Monorepo-Gerüst (`app/`, `packages/core`, `presets/`), pnpm-Workspaces.
- ✓ Preset-Schema und die sieben Presets als JSON, dazu 31 Bausteine.
- ✓ `@bcs/core`: Regel-Engine, Generator, ZIP-Export, CLI, Snapshot-Tests.
- ✓ App im Offline-Modus mit vier Schritten (Klasse, Funktionen, Schnittstellen, Code), Live-Vorschau und Beispiel-Workspace. Tauri-Hülle baut.
- ✓ Build-Testmatrix: ~300 Kombinationen, in CI gegen Unreal-Stubs, lokal mit echtem UE 5.8 per `pnpm build:matrix` (Windows, macOS, Linux).
- ✓ CI auf Windows, macOS und Linux.

Der echte Matrix-Build ist am 2026-12-08 auf macOS mit UE 5.8 durchgelaufen (`pnpm build:matrix`, rund 300 Klassen). Der erste Versuch scheiterte im Header-Tool an `Units="kW"`. Das ist behoben und als eigene Prüfung nachgebaut ([Entwicklung](11-entwicklung.md)). Ein Lauf unter Windows steht noch aus.

Offen aus M1: Der Schritt „Platzierung“ (FR-A04) kommt mit dem Plugin in M2/M3, weil er Workspace-Daten aus dem Editor braucht.

Anforderungen: FR-P01 bis FR-P10, FR-P12, FR-G01 bis FR-G05, FR-G07, FR-G08, FR-S01, FR-S02, FR-S05, FR-A02, NFR-01, NFR-08, NFR-09.

## M2 Verbindung

Ziel: Die App spricht mit dem Editor und schreibt echte Dateien.

M2 entsteht in drei Teilen, damit jeder für sich prüfbar bleibt:

**Teil 1: Protokoll, Mock und App ✓**

- ✓ Protokoll als Paket `@bcs/protocol`: Typen, JSON-Schema, Client mit Anmeldung, Ping und automatischem Wiederverbinden.
- ✓ Mock-Plugin `@bcs/mock-plugin` (`pnpm mock`): spielt den Editor, schreibt echte Dateien, simuliert den Neustart.
- ✓ `generate.plan` und `generate.apply`: erst die Liste, dann die Bestätigung. Eigene Klassen und von Hand geänderte Dateien bleiben (FR-E01, FR-E05).
- ✓ Prüfsumme im Kopfkommentar, damit Änderungen von Hand an erzeugten Dateien auffallen (FR-G06).
- ✓ Zielordner im Modul wählbar und in der `.bcsproj` gespeichert (FR-G09).
- ✓ App: Verbindungsstatus mit Projekt und Engine-Version, Workspace vom Editor, Schritt „Schreiben“ (FR-A01, FR-A03).

**Teil 2: Unreal-Plugin**

Geschrieben, der erste Build mit Unreal Engine 5.8 auf Windows und macOS steht noch aus (`pnpm build:plugin`).

- Plugin-Gerüst mit Editor-Fenster und Bridge-Server (FR-E07, [ADR 0007](adr/0007-websocket-server-des-plugins.md)).
- Workspace: schneller Scan von Blueprints, Widgets, Level und C++ (FR-W01, FR-W02, FR-W06, FR-W07).
- Dieselben Regeln fürs Schreiben wie im Mock (FR-E01, FR-E05).
- Offen: Build-Ablauf aus der App mit Schließen und Neustart des Editors (FR-E02). Das Plugin kann den Editor schon schließen, das Bauen und Starten übernimmt die Desktop-App.

**Teil 3: Oberfläche ✓**

- ✓ Graph aller Klassen und Verbindungen als eigene Ansicht (FR-S07).
- ✓ Schritt „Platzierung“: Zielordner und die Blueprints, in denen die Klasse verwendet wird, mit Anleitung zum Einhängen von Hand (FR-A04). Das Einhängen selbst übernimmt ab M3 das Plugin.
- ✓ Arbeitsstand `.bcsproj` neben der `.uproject` speichern und öffnen, über das Plugin (FR-P11).
- ✓ Quelle wählbar finden: am selben Actor, per Tag, über die Actor-Klasse oder per Referenz. Generierte Quellen über ihr Event, vorhandenes C++ per Timer (FR-S03, FR-S04).

**Noch offen in M2:** der Build aus der App (FR-E02). Die Desktop-App schließt dafür den Editor über das Plugin, ruft UnrealBuildTool auf und startet den Editor wieder. Das lässt sich erst sinnvoll bauen und prüfen, wenn das Plugin einmal mit Unreal gelaufen ist.

Anforderungen: FR-P11, FR-G06, FR-G09, FR-S03, FR-S04, FR-S07, FR-W01, FR-W02, FR-W06, FR-W07, FR-E01, FR-E02, FR-E05, FR-E07, FR-A01, FR-A03, FR-A04.

## M3 Blueprint-Integration

Ziel: Generierte Klassen landen ohne Handarbeit in den richtigen Blueprints.

- Tiefer Scan: Component-Bäume, Variablen, Tags.
- Components anhängen, Widgets umhängen, Undo.
- Level-Filter.
- Prüfungen (Tag existiert nicht, Quelle nicht erreichbar).

Anforderungen: FR-W03, FR-W04, FR-W05, FR-W08, FR-E03, FR-E04, FR-E06.

## M4 Ausbau

- Mehrere Quellen pro Klasse.
- Projekt-eigene Presets.
- Blueprint-Variablen über Verschieben oder Interface.
- Mehrere Editor-Instanzen.
- Neue Presets aus den „Ideen für später“ im [Katalog](presets/README.md).

Anforderungen: FR-P14, FR-S06, FR-S08, FR-A05.

## M5 Preset-Editor und Release

- Presets und Bausteine in der App bearbeiten, mit Live-Vorschau und Testbuild.
- Installer für die App, Plugin-Paket für mehrere Engine-Versionen.
- Englische Oberfläche.

Anforderungen: FR-P13, NFR-11.
