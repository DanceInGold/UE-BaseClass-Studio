# 10 Roadmap

Stand: 14.12.2026. Meilensteine bauen aufeinander auf. Jeder endet mit etwas Benutzbarem.

```mermaid
flowchart LR
    M0[M0 Konzept ✓] --> M1[M1 Kern ✓]
    M1 --> M2[M2 Verbindung<br/>fast fertig]
    M2 --> T[Terminal-Runde<br/>PRs 26–29]
    T --> B[M2b Build und Start<br/>aus dem Tool ✓]
    B --> TS[Turmsystem-Runde<br/>Funktionen und Fähigkeiten]
    TS --> V1[M4a Turmsystem-Ansicht<br/>+ Steuerpult]
    V1 --> M3[M3 Blueprint-Integration]
    M3 --> V2[M4b Terminal-Live-Editor]
    V2 --> V3[M4c 3D-Vorschau<br/>Turmsystem]
    V3 --> M5[M5 Ausbau]
    M5 --> M6[M6 Preset-Editor<br/>und Release]
```

**Grobe Größen:** S ≈ ein PR, M ≈ zwei bis drei PRs, L ≈ vier bis sechs PRs, XL = mehrere Runden mit eigenem Konzept.

Für alles gilt weiter: läuft gleichwertig unter Windows und macOS ([ADR 0006](adr/0006-windows-und-macos-gleichwertig.md)), jede generierte Klasse ist per `bcs.<Kurzname>.<Befehl>`, CVar `bcs.<Kurzname>.Debug` und `Log…()` testbar, alles Debug in `#if !UE_BUILD_SHIPPING`, neutrale Begriffe (Turmsystem, Erfassungssystem).

## Überblick

| # | Meilenstein | Stand | Größe | Hängt ab von |
|---|---|---|---|---|
| M0 | Konzept | ✓ | | |
| M1 | Kern: Generator, Presets, Offline-App | ✓ | | |
| M2 | Verbindung App und Plugin | ✓ | | M1 |
| – | Terminal-Runde (Kamera, Werteliste, Editor-Komfort, Preset-Doku) | 4 offene PRs | S | |
| M2b | **Projektdateien, Build und Editor-Start aus dem Tool** | umgesetzt, Test in Unreal offen | M | M2 |
| – | **Turmsystem-Runde: Funktionen und Fähigkeiten vervollständigen** | neu, Umfang noch offen | M | M2b |
| M4a | **Turmsystem-Ansicht in der App** und Steuerpult im Spiel | neu | M | M2b hilfreich |
| M3 | Blueprint-Integration | offen | L | M2b |
| M4b | **Terminal-Live-Editor** | neu, Vorstufe in PR 28 | M–L | M3 (Teil 2) |
| M4c | **3D-Vorschau für das Turmsystem mit Event-Knöpfen** | neu | L–XL | M3, M4a |
| M5 | Ausbau (mehrere Quellen, Projekt-Presets, Ideen für später) | offen | L | |
| M6 | Preset-Editor und Release | offen | L | |

**Empfohlene Reihenfolge:** Terminal-Runde abschließen → M2b → Turmsystem-Runde → M4a → M3 → M4b → M4c → M5 → M6. Begründung im [letzten Abschnitt](#warum-diese-reihenfolge).

---

## Erledigt

### M0 Konzept ✓

Interaktive [Preview](../prototype/preview/index.html), diese Dokumentation, ADRs.

### M1 Kern ✓

- Monorepo (`app/`, `packages/core`, `presets/`), Preset-Schema, inzwischen 14 Presets und rund 70 Bausteine.
- `@bcs/core`: Regel-Engine, Generator, ZIP-Export, CLI, Snapshot-Tests.
- App mit Schritten Klasse, Funktionen, Schnittstellen, Code; Tauri-Hülle baut.
- Build-Matrix gegen Unreal-Stubs in CI (Windows, macOS, Linux) und lokal mit echtem UE 5.8 (`pnpm build:matrix`), auf macOS durchgelaufen.

### M2 Verbindung, bis auf den Build ✓

- Protokoll `@bcs/protocol`, Mock-Plugin, `generate.plan` / `generate.apply`, Prüfsummen, Zielordner, `.bcsproj` im Projekt.
- Unreal-Plugin mit Bridge-Server und Workspace-Scan, installierbar mit `pnpm build:plugin --install` und `node update-tool.mjs`.
- Graph, Schritt „Platzierung“, Quellen finden, Projektübersicht mit veralteten Klassen und Aktualisieren.
- Terminal-Grundlagen: Fenster, Tabs, HELM, Helligkeit, eigene Bilder, Mauszeiger am Terminal-Platz.

## Terminal-Runde abschließen (offen, S)

Vier PRs warten auf Test in Unreal und Merge, in dieser Reihenfolge, weil sie aufeinander aufbauen:

1. #26 Kamera für Terminal und Inhalt Kamerasicht
2. #27 Werteliste und Datenmarkierung der Ausgaben
3. #28 Editor-Komfort: Kamera-Gizmo, Terminal mit Standardinhalten, Fenster-Vorschau
4. #29 Neue Preset-Doku (bei Konflikten die Löschung der alten Seiten behalten)

Dazu: Matrix-Build einmal unter Windows mit UE 5.8 (`pnpm build:matrix`), der steht seit M1 aus.

---

## M2b Projektdateien, Build und Editor-Start aus dem Tool (M)

> **Umgesetzt** (14.12.2026), wartet auf den Test mit echtem Unreal unter Windows und macOS:
>
> | Teil | Wo |
> |---|---|
> | Kommandozeile `pnpm unreal info\|projectfiles\|build\|start\|stop\|all`, `update-tool.mjs --build --start` | `scripts/unreal.mjs`, `scripts/lib/unreal.mjs` |
> | Engine aus `EngineAssociation` (Launcher-Liste, Registry, `Install.ini`) | `scripts/lib/unreal.mjs`, `app/src-tauri/src/unreal.rs` |
> | Desktop-App: Karte „Bauen und starten“ im Schritt „Schreiben“, Log zeilenweise, Abbrechen, Engine-Ordner einstellbar | `app/src/components/BuildPanel.tsx`, `app/src/buildFlow.ts`, Tauri-Befehle `unreal_*` |
> | Fehler nach Klasse (MSVC, Clang, UHT, Linker) | `packages/core/src/buildlog.ts` |
> | Live Coding über das Plugin (`editor.liveCoding`, nur Windows) | `BcsBridgeServer.cpp` |
> | Plugin öffnet die App mit dem Projekt (`--project`) | `BcsAppLauncher.cpp`, Fenster **Tools > BaseClass Studio** |
>
> Offen: Startet das Plugin die App, während sie schon läuft, öffnet Windows ein zweites Fenster und macOS holt die laufende App nur nach vorn, ohne das Projekt zu wechseln.

Ziel: Nach „Schreiben“ ein Knopf, der alles bis zum offenen Editor erledigt. Heute sind das in der Anleitung [Neue Versionen testen](anleitungen/neue-versionen-testen.md) die Schritte B1, B7 und B8 von Hand.

### Was es schon gibt

| Baustein | Wo | Was es kann |
|---|---|---|
| Engine finden | `scripts/lib/unreal.mjs` (`findEngine`) | `--engine`, `UE_ROOT` oder Standardort des Launchers, kennt `Build.bat` / `Build.sh` und die Plattform (Win64, Mac, Linux) |
| Plugin bauen und installieren | `scripts/build-plugin.mjs` | RunUAT BuildPlugin, Kopieren ins Projekt, wartet bei offenem Editor, `--test` startet den Editor ohne Fenster für die Plugin-Tests |
| Alles in einem | `update-tool.mjs` | Branch holen, `pnpm install`, Pakete bauen, Plugin installieren, Desktop-App neu bauen, merkt sich das Projekt |
| Projekt bauen | `scripts/build-matrix.mjs` | Ruft UnrealBuildTool für das Editor-Target eines Testprojekts auf, Log in `out/` |
| Editor schließen | Protokoll `editor.requestRestart`, Event `editor.closing` | Das Plugin schließt den Editor auf Wunsch der App, die App verbindet sich danach neu |
| Hinweis Live Coding | App, Schritt „Schreiben“ | Erkennt, ob nur `.cpp` geändert wurde (`needsFullBuild`) |

### Was fehlt

1. **Kommandozeile zuerst** (S): ein Skript `pnpm unreal <befehl> [projekt]` mit `projectfiles`, `build`, `start`, `stop` und `all`, aufgebaut auf `scripts/lib/unreal.mjs` und der Projekt-Erinnerung von `update-tool.mjs`.
   - Projektdateien: Windows `Engine/Build/BatchFiles/GenerateProjectFiles.bat -project=<.uproject> -game`, macOS `Engine/Build/BatchFiles/Mac/GenerateProjectFiles.sh -project=<.uproject> -game` (Xcode-Workspace).
   - Build: `Build.bat` / `Build.sh` mit `<Projekt>Editor Win64|Mac Development -Project=<.uproject> -WaitMutex`, Log nach `out/`.
   - Start: Windows `Engine/Binaries/Win64/UnrealEditor.exe <.uproject>`, macOS `Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor <.uproject>`, losgelöst vom Skript.
   - Engine-Version aus `EngineAssociation` der `.uproject` lesen, damit `--engine` meist entfällt.
   - `update-tool.mjs --build --start` hängt Build und Start an, dann ist B1 bis B8 ein Aufruf.
2. **Desktop-App** (M): Tauri-Befehle, die dasselbe Skript bzw. dieselbe Logik starten und das Log zeilenweise an die App geben. Ablauf in Schritt „Schreiben“: Dateien schreiben → Editor über das Plugin schließen → warten, bis der Prozess weg ist → Projektdateien, falls neue Dateien → Build → Editor starten → automatisch wieder verbinden. Nur `.cpp` geändert: Live Coding über das Plugin auslösen (geplante Methode `editor.liveCoding`).
3. **Fehler zuordnen** (S): Compiler-Meldungen nach Datei parsen und der Klasse in der App zuordnen (FR-E02). MSVC- und Clang-Format.
4. **Plugin startet die App** (S, FR-E07): Knopf im Plugin-Fenster, Pfad der App aus den Einstellungen.

Im Browser-Modus der App (`pnpm dev`) gibt es keine Prozesse, dort bleibt der Hinweis mit den Befehlen zum Kopieren.

**Risiken:** macOS braucht Xcode samt Kommandozeilen-Werkzeugen, Windows Visual Studio oder die Build Tools. Ein offener Rider oder Visual Studio kann Dateien sperren. Die Tauri-Rechte für Prozesse müssen eng auf die Engine-Programme begrenzt sein.

Anforderungen: FR-E02, FR-E07.

---

## Turmsystem-Runde: Funktionen und Fähigkeiten (M, Umfang offen)

Ziel: Das Preset Turmsystem fachlich vollständig machen, bevor die Ansicht (M4a) und die 3D-Vorschau (M4c) darauf aufsetzen. Sonst müssten beide nach jeder neuen Funktion nachgezogen werden.

Heute da: Teile, Sockets und Ausrichtung (`tu_core`), Auslösen (`tu_fire`), Munition (`tu_ammo`), Überhitzung (`tu_heat`), Sperrzonen (`tu_zones`), Reichweite (`tu_range`), Debug (`tu_debug`), mit #26 die Kamera (`cam`), Projektil und Trefferchance (`tu_shot`).

Was fehlt, wird mit Thies gesammelt. Bekannte Kandidaten aus der Doku:

- Server-RPC für `Fire` vom Client (Multiplayer ist heute eingeschränkt).
- Weitere Fähigkeiten als eigene Bausteine, jeder mit Debug nach Projektkonvention (`bcs.<Kurzname>.<Befehl>`, `Log…()`).

Jede neue Funktion kommt als Baustein mit Regeln, Ausgaben mit `label` und `einheit` (für die Werteliste) und einer Detailseite nach der neuen Preset-Doku.

---

## Grundsatz für die visuellen Editoren (M4a–M4c)

Die drei neuen Ideen haben dieselbe Regel: **Das Tool setzt nur Standardwerte. Im Unreal-Editor bleibt alles einstellbar wie bisher.** Die Struktur der Presets ändert sich dafür nicht, die Editoren sind nur eine andere Oberfläche für dieselben Werte.

Werte landen auf zwei Wegen in Unreal:

| Ebene | Was | Wie | Feineinstellung in Unreal |
|---|---|---|---|
| 1. C++-Standardwerte | Zahlen, Schalter, Farben, Tasten, Texte, also alles, was heute schon Preset-Parameter ist | Wie bisher: Parameter in der `.bcsproj` → Generator schreibt sie als Standardwert der Base-Klasse | Im Blueprint überschreiben. Der Pfeil „Auf Standard zurücksetzen“ führt zurück zum Wert aus dem Tool |
| 2. Blueprint-Standardwerte | Was C++ nicht sinnvoll vorbelegen kann: Widget-Klassen in der `Windows`-Liste des Terminals, Assets, Meshes, Sockets | Das Plugin setzt die Werte im Class Default Object eines Blueprints, mit Rückgängig | Ganz normal im Details-Panel |

Wichtig dabei: Ein im Blueprint überschriebener Wert bleibt, auch wenn das Tool später einen neuen Standard setzt. Das ist gewollt, Feineinstellungen gehen nicht verloren. Für Ebene 2 fragt das Plugin vor dem Überschreiben eines schon geänderten Werts nach.

Ebene 1 geht sofort, Ebene 2 braucht das Schreiben in Blueprints aus M3.

---

## M4a Turmsystem-Ansicht in der App, Steuerpult im Spiel (M)

Ziel: Werte des Turmsystems sehen statt raten, im Editor nur noch Feineinstellung.

**Ansicht in der App** (M, reine App, kein Unreal nötig):

- Draufsicht und Seitenansicht des Turmsystems mit Drehbereich, Zonen (`tu_zones`), Toleranz und Ziel.
- Kleine Simulation in `packages/core` (wie `terminal.ts` für die Fenster), damit App und Tests dieselbe Logik nutzen: Drehen mit Geschwindigkeit und Beschleunigung, Rückstoß, Feuerrate und Muster, Hitze mit Abkühlung (`tu_heat`), Munition und Nachladen (`tu_ammo`).
- Knöpfe in der Ansicht: Ziel setzen (Klick), Feuern, Dauerfeuer, Überhitzen, Munition leer. Dazu eine Zeitleiste „10 s Dauerfeuer“ mit Hitze und Munition als Kurve.
- Regler schreiben direkt in die vorhandenen Parameter (Ebene 1). Kein neues Datenformat.
- Ehrlich beschriftet als Näherung. Ein Test vergleicht die Formeln der Simulation mit dem generierten C++.

**Steuerpult im laufenden Spiel** (S–M): Die App zeigt Knöpfe für die vorhandenen Konsolenbefehle (`bcs.<Kurzname>.Aim`, `.List`, `.Targets`, `.Debug` …) und schickt sie über das Plugin an das laufende PIE. Neue Protokoll-Methode `editor.exec`, die nur Befehle mit `bcs.` annimmt und nur außerhalb von Shipping existiert. Das ist der günstigste Weg zu „Knöpfe, die Events auslösen“ und hilft bei jedem Preset, nicht nur beim Turmsystem.

---

## M3 Blueprint-Integration (L)

Ziel: Generierte Klassen landen ohne Handarbeit in den richtigen Blueprints. Unverändert aus der bisherigen Planung, jetzt zusätzlich Grundlage für Ebene 2 der visuellen Editoren.

- Tiefer Scan: Component-Bäume, Variablen, Tags.
- Components anhängen, Widgets umhängen, Undo.
- **Neu:** Blueprint anlegen (auch Widget-Blueprint) und Standardwerte im Class Default Object setzen, mit Nachfrage bei schon geänderten Werten.
- Level-Filter.
- Prüfungen (Tag existiert nicht, Quelle nicht erreichbar).

Anforderungen: FR-W03, FR-W04, FR-W05, FR-W08, FR-E03, FR-E04, FR-E06.

---

## M4b Terminal-Live-Editor (M–L)

Ziel: Ein bestimmtes Terminal im Tool gestalten und fertig in Unreal haben. Die Struktur des Terminal-Presets bleibt, der Editor füllt sie nur mit Standardwerten.

Baut auf der Fenster-Vorschau und dem Schnellstart aus PR 28 auf (`packages/core/src/terminal.ts`).

**Teil 1, in der App** (M, Ebene 1, geht vor M3):

- Raster wählen und Fenster frei ziehen, Inhalte per Drag and Drop in Fenster legen, Reihenfolge der Tabs, `SwitchKey`, `bShowTabs`, Abstand, Farben, Helligkeit.
- Werteliste gestalten: Zeilen aus den Ausgaben aller Klassen im Projekt wählen (dieselben `BcsData`-Ausgaben wie das Dropdown in Unreal), Einheit, Nachkommastellen.
- Vorschau mit Beispieldaten aus den Ausgaben, also mit Zahlen statt leerer Kästen. Optional mit echten Werten, solange PIE läuft (über das Plugin gelesen).
- Mehrere benannte Terminals pro Projekt (z. B. Brücke, Feuerleitstand), gespeichert in der `.bcsproj`.

**Teil 2, über das Plugin** (M, Ebene 2, braucht M3):

- „In Unreal anlegen“: Das Plugin erzeugt oder aktualisiert den Widget-Blueprint des Terminals und setzt die `Windows`-Liste mit den Inhalts-Widgets als Standardwert. Das ist die Idee „Layout-Vorlagen über das Plugin“ aus dem [Terminal-Konzept](konzepte/terminal-fenster-und-kamera.md).
- Danach ist alles im Widget-Blueprint wie gewohnt änderbar. Ein erneutes Übernehmen fragt bei Werten nach, die dort schon geändert wurden.

**Wo der Editor lebt:** in der App, nicht als eigenes Fenster im Unreal-Editor. Die App ist schneller zu entwickeln, läuft ohne offenen Editor und auf beiden Systemen gleich. Das Plugin schreibt nur. Ein Editor direkt in Unreal (Slate) wäre möglich, ist aber deutlich teurer und brächte für ein 2D-Layout wenig.

---

## M4c 3D-Vorschau für das Turmsystem mit Event-Knöpfen (L–XL)

Ziel: Das echte Turmsystem in 3D sehen, Werte ändern und Events per Knopf auslösen, ohne ein Level zu starten.

**Empfehlung: im Unreal-Plugin, nicht in der App.** Ein eigenes Editor-Fenster mit Vorschau-Szene (`FAdvancedPreviewScene` und `SEditorViewport`, wie im Static-Mesh-Editor):

- Spawnt den Blueprint des Turmsystems mit seinem echten Mesh und tickt ihn. Es läuft der **generierte Code selbst**, es gibt keine zweite Logik, die abweichen kann.
- Ein Ziel-Dummy, den man im Viewport verschiebt. Das Erfassungssystem sieht ihn wie im Spiel.
- Knöpfe rufen die vorhandenen UFUNCTIONs und Konsolenbefehle auf: Ziel setzen, Feuern, Dauerfeuer, Überhitzen, Munition leer, Nachladen, Treffer, zurücksetzen. Dazu laufend die Werte aus `Data` (wie die Werteliste) und die Debug-Zeichnungen aus `bcs.<Kurzname>.Debug 1`.
- Rechts ein Details-Panel der Vorschau-Instanz. „Als Standard übernehmen“ schreibt die geänderten Werte in den Blueprint (Ebene 2) oder zurück in die Parameter der App (Ebene 1).

**Die Alternative in der App** (three.js) wäre ohne Unreal nutzbar, bräuchte aber einen Export des Meshes und eine nachgebaute Logik, die mit jeder Änderung am Preset nachgezogen werden muss. Deshalb nur als einfache Darstellung von M4a gedacht, nicht als 3D-Vorschau.

**Vorgehen in Stufen**, jede für sich nützlich:

1. Fenster mit Viewport, Blueprint wählen, Mesh und Sockets sehen, Drehbereich als Gizmo (S–M).
2. Ticken, Ziel-Dummy, Knöpfe für Events (M).
3. Details-Panel und „Als Standard übernehmen“ (M).
4. Verallgemeinern: dieselbe Vorschau für andere Presets mit Events (Erfassungssystem, Antrieb, Health) (L).

**Risiken:** Was in der Vorschau-Welt nicht da ist (Spielmodus, Controller, Netzwerk, andere Actors), muss die Vorschau ersetzen oder die Funktion bleibt dort aus. Ticken außerhalb von PIE braucht Sorgfalt, damit nichts in das Level oder das Asset geschrieben wird. Mehr Plugin-Code heißt mehr Prüfung mit jeder Engine-Version.

---

## M5 Ausbau (L)

- Mehrere Quellen pro Klasse.
- Projekt-eigene Presets.
- Blueprint-Variablen über Verschieben oder Interface.
- Mehrere Editor-Instanzen.
- Neue Presets aus den Ideen im [Katalog](presets/README.md).
- Ideen für später aus dem [Terminal-Konzept](konzepte/terminal-fenster-und-kamera.md), z. B. automatischer Fensterwechsel bei Ereignissen, Bild im Bild, Verlauf als Kurve, Konsole als Inhalt, Fokus per Gamepad, gemeinsame Auswahl über zwei Terminals, Server-RPCs, Gizmo für Actor-Klassen, weitere Kameras.

Anforderungen: FR-P14, FR-S06, FR-S08, FR-A05.

## M6 Preset-Editor und Release (L)

- Presets und Bausteine in der App bearbeiten, mit Live-Vorschau und Testbuild (nutzt den Build aus M2b).
- Installer für die App: Windows (MSI oder NSIS), macOS (DMG, signiert und notarisiert).
- Plugin-Paket für mehrere Engine-Versionen.
- Englische Oberfläche.

Anforderungen: FR-P13, NFR-11.

---

## Warum diese Reihenfolge

1. **Terminal-Runde zuerst**, weil vier PRs aufeinander aufbauen und jeder weitere Schritt sonst auf einem veralteten Stand landet.
2. **M2b vor allem anderen**, weil jeder Test heute acht Handschritte kostet. Der Build aus dem Tool macht jede spätere Runde schneller, und das meiste liegt schon in den Skripten.
3. **Turmsystem-Runde direkt danach**, damit Ansicht und 3D-Vorschau auf dem vollständigen Funktionsumfang aufbauen.
4. **M4a vor M3**, weil die Turmsystem-Ansicht nur die App braucht und sofort sichtbaren Nutzen bringt. Das Steuerpult ist klein und hilft beim Testen aller Presets.
5. **M3 vor M4b Teil 2 und M4c**, weil beide Werte in Blueprints schreiben. Das gehört einmal sauber gebaut, mit Rückgängig und Nachfrage.
6. **M4c zuletzt unter den neuen Ideen**, weil es das größte Stück Plugin-Code ist. Mit M4a ist der Nutzen „Werte im Tool sehen“ vorher schon zum großen Teil da.

Neue Anforderungen für M2b und M4 werden in [Anforderungen](02-anforderungen.md) ergänzt, wenn der jeweilige Meilenstein startet.
