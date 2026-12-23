# Unreal-Plugin BaseClass Studio

Die Brücke zwischen Unreal Editor und der App. Das Plugin

- startet beim Öffnen des Editors einen WebSocket-Server auf `127.0.0.1` und legt Port und Token in `Saved/BaseClassStudio/session.json` ab,
- meldet der App Blueprints, Widget-Blueprints, Level und die C++-Klassen des Projekts (schneller Scan),
- schreibt die erzeugten Dateien ins Projekt, nach denselben Regeln wie die Kommandozeile: eigene Klassen und von Hand geänderte Dateien bleiben,
- zeigt im Editor unter **Tools > BaseClass Studio**, ob eine App verbunden ist, und öffnet dort mit **App öffnen** die Desktop-App gleich mit diesem Projekt,
- installiert unter **Tools > Weltkarte installieren** die Karte für das Weltsystem: wählen, laden, bauen, ins Projekt legen ([Kartendaten](../../docs/presets/world/details/kartendaten.md)),
- schließt den Editor auf Wunsch der App vor einem Build und stößt unter Windows Live Coding an,
- zeichnet im Viewport den Blickkegel jeder Kamera aus dem Baustein *Kamera für Terminal* und bringt einen Gizmo, um sie auszurichten.

Es ist ein reines Editor-Plugin. Der erzeugte Code braucht es nicht, ein ausgeliefertes Spiel enthält es nicht.

## App aus dem Editor öffnen

Im Fenster **Tools > BaseClass Studio** neben **App öffnen** steht der Pfad. Was dort hingehört:

| Eintrag | Was der Knopf tut |
|---|---|
| leer | App am Standardort des Installers starten |
| installierte App: `….exe` (Windows) bzw. `….app` (macOS) | diese App mit dem Projekt starten |
| Repo-Ordner des Tools, Desktop-App gebaut (`pnpm --filter @bcs/app tauri build`) | die gebaute App starten |
| Repo-Ordner des Tools, ohne gebaute App | App im Browser öffnen und verbinden. Dafür den Entwicklermodus im Fenster einschalten und `pnpm dev` laufen lassen |

Klappt es nicht, zeigt der Editor einen Dialog mit dem Grund, und das Output Log (`LogBaseClassStudio`) hat denselben Text.

## Bauen und installieren

```text
pnpm build:plugin --install "<Projektordner oder .uproject>"
```

Das baut das Plugin mit Unreal Engine 5.8 und kopiert es nach `<Projekt>/Plugins/BaseClassStudio`. Der Editor muss dabei geschlossen sein. Alle Optionen und die Tests: [docs/11-entwicklung.md](../../docs/11-entwicklung.md#unreal-plugin-bauen-und-testen).

## Aufbau

| Datei | Aufgabe |
|---|---|
| `BaseClassStudioModule` | Start und Ende des Moduls, Fenster im Editor |
| `BcsBridgeServer` | WebSocket-Server, Anmeldung, Methoden des Protokolls ([docs/08](../../docs/08-protokoll-app-plugin.md)) |
| `BcsWorkspaceScan` | Schneller Scan über Asset Registry und Reflection |
| `BcsFilePlan` | Plan und Ausführung fürs Schreiben, Gegenstück zu `packages/core/src/plan.ts` |
| `BcsCameraVisualizer` | Blickkegel und Gizmo für `CameraOffset` an jeder Scene Component mit `GetCameraTransform` und `CameraOffset` |
| `BcsAppLauncher` | App starten (`--project <.uproject>`). Pfad pro Benutzer in den Editor-Einstellungen, sonst Standardort des Installers |
| `BcsWorldMapSetup` | Weltkarte installieren: startet `scripts/world-map.mjs` mit Node und liest dessen JSON-Zeilen. Die Kopie des Skripts legt `pnpm build:plugin` nach `Resources/WorldMap` |
| `BcsWorldMapPanel` | Fenster dazu. Die Karten kommen aus `world/map-packages.json` |
| `BcsStamp` | Prüfsumme im Kopfkommentar, Gegenstück zu `packages/core/src/stamp.ts` |
| `Tests/BcsWorldMapSetupTest` | Automation-Test: Meldungen des Kartenskripts lesen |
| `Tests/BcsStampTest` | Automation-Tests mit denselben Erwartungswerten wie die Tests der App |

Die Quelltexte sind reines ASCII. Umlaute in Meldungen stehen als `\uXXXX`, damit kein Compiler über die Kodierung stolpert.
