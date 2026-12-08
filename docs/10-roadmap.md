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

- Plugin-Gerüst mit Editor-Fenster und Bridge-Server.
- Protokoll-Schema, Mock-Plugin.
- Workspace: schneller Scan (Blueprints, Widgets, Level, C++).
- `generate.plan` und `generate.apply`, Build-Ablauf mit Neustart.
- Projektdatei `.bcsproj`.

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
