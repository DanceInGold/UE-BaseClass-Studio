# 11 Entwicklung

Wie das Repo aufgebaut ist, wie man es baut und testet und in welchen Formaten Arbeitsstände und Workspace-Daten gespeichert werden. Stand: Meilenstein 2, Teil 2.

## Repository

```text
UE-BaseClass-Studio/
├── app/                      Desktop-App: React-Oberfläche (Vite) in einer Tauri-Hülle
│   ├── src/                  Oberfläche: Schritte, Vorschau, Zustand
│   └── src-tauri/            Rust-Hülle: liest die Sitzungsdatei des Plugins, später UBT und Editor-Start
├── packages/
│   ├── core/                 @bcs/core: Katalog, Regel-Engine, Generator, ZIP, CLI
│   ├── protocol/             @bcs/protocol: Nachrichten App ↔ Plugin, JSON-Schema, Client
│   └── mock-plugin/          @bcs/mock-plugin: spielt das Unreal-Plugin, für Entwicklung und Tests
├── presets/
│   ├── schema/               JSON-Schemas für Presets und Bausteine
│   ├── themes/               *.preset.json  (24 Themen-Presets)
│   └── bausteine/            *.baustein.json (129 Bausteine)
├── examples/spacegame/       Beispiel-Arbeitsstand (.bcsproj) und Workspace-Schnappschuss
├── tests/
│   ├── snapshots/            Erwartete Generator-Ausgaben, eine Datei pro erzeugter Datei
│   ├── cpp-stubs/            Mini-Nachbildung der Unreal-Header für die Syntaxprüfung
│   └── matrix/               Minimales UE-5.8-Projekt für den echten Build der Testmatrix
├── blender/                  Blender-Plugin für eigene Gebäude-Module
├── kit-app/                  @bcs/kit-app: Gebäude-Studio, eigene Desktop-App für Bausätze und Module
├── plugin/BaseClassStudio/   Unreal-Editor-Plugin (C++): Bridge-Server, Scan, Dateien schreiben
├── world/                    Grundkarte (.bcsmap), Seegebiete und Wasserwege (waterways/) für die Weltkarte
├── scripts/                  world-map.mjs, check-cpp-syntax.mjs, check-unity.mjs, build-matrix.mjs, build-plugin.mjs (Node, laufen überall)
├── prototype/preview/        Preview aus der Konzeptphase
└── docs/
```

```mermaid
flowchart LR
    subgraph Daten
        PR[(presets/*.json)]
        SC[(presets/schema)]
        EX[(examples/)]
    end
    subgraph Core["packages/core (@bcs/core)"]
        CAT[catalog.ts<br/>Laden + Schema + Prüfung]
        RUL[rules.ts<br/>Regel-Engine]
        GEN[generator.ts<br/>Code erzeugen]
        TPL[template.ts<br/>Platzhalter]
        ZIP[zip.ts]
        CLI[cli.ts]
        MAT[matrix.ts]
    end
    subgraph App["app"]
        UI[React-Oberfläche]
        TAU[Tauri-Hülle]
    end
    PR --> CAT
    SC --> CAT
    CAT --> RUL --> GEN
    TPL --> GEN
    GEN --> ZIP
    CAT & RUL & GEN & ZIP --> UI
    CAT & GEN & MAT --> CLI
    UI --> TAU
    EX --> UI
    EX --> CLI
```

## Voraussetzungen

Alles läuft gleichwertig unter **Windows und macOS**, Linux wird mitgeprüft ([ADR 0006](adr/0006-windows-und-macos-gleichwertig.md)). Die Befehle sind auf allen Systemen dieselben.

| Werkzeug | Version | Wofür | Windows | macOS |
|---|---|---|---|---|
| Node.js | 22 oder neuer | alles in TypeScript, alle Skripte | Installer von nodejs.org oder `winget install OpenJS.NodeJS.LTS` | `brew install node` |
| pnpm | 10 | Monorepo | `corepack enable`, ab Node 25 `npm install -g pnpm` (siehe [Windows-Hinweise](#windows-hinweise)) | `corepack enable`, ab Node 25 `npm install -g pnpm` |
| clang++ oder g++ | C++20 | `pnpm check:cpp` | `winget install LLVM.LLVM` | `xcode-select --install` |
| Rust | stabil | nur Desktop-Hülle (`tauri dev`) | rustup, dazu die „C++ Build Tools“ von Visual Studio | rustup, dazu die Xcode Command Line Tools |
| Unreal Engine | 5.8 | nur `pnpm build:matrix` | Epic Games Launcher, dazu Visual Studio 2022 | Epic Games Launcher, dazu Xcode |

Unter Linux braucht Tauri zusätzlich `libwebkit2gtk-4.1-dev` und `librsvg2-dev`.

`pnpm check:cpp` nimmt den ersten Compiler, der eine kleine Probe mit der Standardbibliothek übersetzt, in der Reihenfolge Umgebungsvariable `CXX`, `g++`, `clang++`. g++ steht vorn, weil nur g++ mit `-Wshadow` wie MSVC (C4458) meldet, wenn eine lokale Variable einen geerbten Member verdeckt, z. B. `Padding` von `UUserWidget`. clang++ meldet nur Member der eigenen Klasse. Unter Windows benutzt clang++ die Standardbibliothek von Visual Studio, und die verlangt eine aktuelle Clang-Version. Passt ein Compiler nicht zu seiner Standardbibliothek, überspringt das Skript ihn mit einem Hinweis.

| Vergebene Namen | |
|---|---|
| **Liste** | `tests/cpp-stubs/EngineNames.h`: Member von `AActor`, `UWidget` und Co., auch geschützte und private |
| **Lokale Variable, Parameter** | die Stub-Klassen erben die Liste, g++ meldet `shadows a member` wie MSVC mit C4458 |
| **Property** | `scripts/lib/engine-names.mjs` meldet sie, Unreals Header-Tool würde sie ablehnen |
| **Build bricht trotzdem mit C4458 ab** | Name in der Liste ergänzen, dann im Baustein umbenennen |

Für den Alltag (App im Browser, Tests, Kommandozeile) reichen Node und pnpm.

### Windows-Hinweise

**`corepack` wird nicht gefunden.** Ab Node 25 ist Corepack nicht mehr dabei. Pnpm lässt sich stattdessen direkt installieren, danach in einer neuen Konsole prüfen:

```powershell
npm install -g pnpm
pnpm -v
```

Alternativ Corepack selbst nachinstallieren: `npm install -g corepack`, dann `corepack enable`. Mit Node 22 oder 24 LTS ist Corepack dabei und `corepack enable` genügt.

**„Die Ausführung von Skripts ist deaktiviert“ bei `npm` oder `pnpm`.** PowerShell blockiert die Skriptdateien `npm.ps1` und `pnpm.ps1`. Zwei Wege:

```powershell
# Dauerhaft für den eigenen Benutzer erlauben (braucht keine Administratorrechte)
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned

# Oder ohne Einstellung ändern: die .cmd-Dateien statt der .ps1 aufrufen
npm.cmd install -g pnpm
pnpm.cmd install
pnpm.cmd dev
```

Die klassische Eingabeaufforderung (`cmd`) hat das Problem nicht. Wird `pnpm` nach der Installation nicht gefunden, die Konsole einmal schließen und neu öffnen, damit der PATH neu geladen wird.

## Befehle

| Befehl | Was passiert |
|---|---|
| `pnpm install` | Abhängigkeiten installieren |
| `pnpm build:packages` | Generator, Protokoll und Mock-Plugin bauen. `typecheck`, `test` und `mock` rufen das selbst auf |
| `pnpm dev` | App im Browser auf `http://localhost:1420`, Offline-Modus mit Beispiel-Workspace |
| `pnpm mock` | Mock-Plugin starten: spielt den Editor und gibt einen Link aus, mit dem sich die App im Browser verbindet |
| `pnpm desktop` | App als Desktop-Fenster (`tauri dev`, braucht Rust). Nur hier gibt es „Bauen und Editor starten“ |
| `pnpm desktop:build` | Desktop-App bauen, mit Installern. Danach startet „App öffnen“ im Editor sie, wenn dort der Repo-Ordner eingetragen ist. Die Presets sind fest eingebaut: Nach neuen Presets neu bauen, das macht `update-tool.mjs` mit |
| `pnpm build` | Generator und App bauen |
| `pnpm test` | Unit- und Snapshot-Tests |
| `pnpm typecheck` | TypeScript prüfen |
| `pnpm validate:presets` | Presets gegen Schema und Regeln prüfen |
| `pnpm check:cpp` | Erst `check:unity`, dann alle Kombinationen der Testmatrix erzeugen und gegen die Stubs kompilieren, einzeln und zusätzlich zu Unity-Sammeldateien zusammengefasst wie in Unreal |
| `pnpm check:unity` | Plugin-Quellen ohne Compiler auf Unity-Build-Fallen prüfen: gleichnamige Hilfsfunktionen im anonymen Namespace oder mit `static` in mehreren .cpp-Dateien eines Moduls, und `Set...Field`-Aufrufe ohne Feldnamen. Läuft auch vor jedem `pnpm build:plugin` |
| `pnpm bcs <befehl>` | Kommandozeile, siehe unten |
| `pnpm world:map <befehl>` | Kartendaten: `setup`, `status`, `clean`, `download`, `build`, `install`, `info`, `base`. Das Plugin startet dasselbe Skript mit `--json`, `build:plugin` legt es ihm nach `Resources/WorldMap`. Siehe [Kartendaten](presets/world/details/kartendaten.md) |
| `pnpm world:water <revier>` | Wasserflächen von Flüssen und Häfen aus Overture Maps nach `world/waterways/` holen. Nur für neue Flüsse oder neuere Daten |
| `pnpm world:buildings <stadt> <ordner>` | Echte Häuser aus dem 3D-Gebäudemodell einer Stadt (CityGML LoD2) nach `plugin/BcsLivingWorld/Resources/cities/` umrechnen. Nur für neuere Daten oder weitere Städte. Hamburg: [Quelle](konzepte/lebendige-welt/echte-haeuser.md#woher-die-daten-kommen) entpacken, dann mit `NODE_OPTIONS=--max-old-space-size=12000`, dauert rund 30 Sekunden |
| `pnpm build:matrix` | Testmatrix mit echtem Unreal bauen, siehe unten |
| `pnpm build:plugin` | Unreal-Plugin bauen, in ein Projekt legen und testen, siehe unten |
| `pnpm unreal <befehl> [projekt]` | Unreal-Projekt bauen und starten: `info`, `projectfiles`, `build`, `start`, `stop`, `all`. Siehe unten |
| `pnpm unreal:volumes <befehl>` | Shader der Unreal-Installation anpassen, damit Volumen (VDB) weit weg vom Ursprung sauber aussehen: `status`, `apply`, `restore`. Siehe [Effekte](presets/_gemeinsam/effekte.md#volumen-weit-weg-vom-ursprung) |
| `pnpm living-world [projekt]` | Die [lebendige Welt](konzepte/lebendige-welt.md) ins Projekt legen, bauen und den Editor starten. `--remove` nimmt ihn wieder heraus |
| `pnpm blender [projekt]` | Das Blender-Plugin für [eigene Gebäude](konzepte/lebendige-welt/eigene-gebaeude.md) bauen und in Blender installieren. `--zip-only` baut nur die Zip-Datei |
| `pnpm kits [projekt]` | Das [Gebäude-Studio](konzepte/lebendige-welt/gebaeude-studio.md) starten, beim ersten Mal vorher bauen (braucht Rust). `pnpm kits:build` baut es neu, `pnpm --filter @bcs/kit-app dev` zeigt die Oberfläche im Browser |
| `node update-tool.mjs [branch] [projekt]` | Neuen Stand holen und testen: Branch wechseln (Standard `main`) und auf den Stand von GitHub bringen, `pnpm install`, `pnpm build:packages`, `pnpm build:plugin --install "<projekt>"`, Desktop-App neu bauen (ohne Installer, damit neue Presets darin auftauchen; ohne Rust übersprungen, abwählen mit `--no-desktop`). Liegt die lebendige Welt im Projekt, kommt auch ihr neuer Stand mit (abwählen mit `--no-living-world`, zum ersten Mal dazunehmen mit `--living-world`). Das Projekt wird gemerkt, beim nächsten Mal reicht der Branch. Hilfe mit `--help` |

`pnpm test` übersetzt mit `scripts/test/world-cpp.test.mjs` auch die Rechnung des Weltsystems (`BcsWorldMath` aus `ws_core`) mit dem C++-Compiler und vergleicht Orte, Kacheln und Land mit `packages/core/src/world`. Beide Seiten müssen dasselbe rechnen, sonst passt die Karte der App nicht zum Spiel.

Nach einer gewollten Änderung an einem Baustein: `pnpm --filter @bcs/core test:update` aktualisiert die Snapshots. Der Diff in `tests/snapshots/` zeigt im PR, was sich am erzeugten Code ändert.

### Wenn die App nicht startet: „Cannot find native binding“

Vite baut mit rolldown, und rolldown bringt für jedes Betriebssystem und jeden Prozessor ein eigenes natives Paket mit (ebenso lightningcss und die Tauri-CLI). pnpm installiert davon nur, was zum Rechner passt. Fehlt das passende Paket, bricht Vite beim Start ab.

Zwei Ursachen sind bekannt: pnpm lief bei der Installation unter einem anderen Prozessor als Node, zum Beispiel über Rosetta als x64 auf einem Mac mit Apple Silicon, oder die Installation wurde unterbrochen.

- **Vorbeugung:** `pnpm-workspace.yaml` legt mit `supportedArchitectures` fest, dass für das aktuelle Betriebssystem immer die Pakete für x64 und arm64 installiert werden. Damit ist egal, unter welchem Prozessor pnpm läuft.
- **Klare Meldung:** `pnpm dev` und der Build der App rufen zuerst `scripts/check-install.mjs` auf. Das Skript nennt statt eines Stacktrace die Ursache und die Lösung.
- **Beheben:** `pnpm install` ausführen. Hilft das nicht, den Ordner `node_modules` löschen und `pnpm install` erneut ausführen.

### Wenn die App den Editor nicht findet

„App öffnen“ startet die App mit `--project <Pfad der .uproject>`. Wo es hakt, zeigen diese Stellen:

| Wo | Was steht dort |
| --- | --- |
| `verbindung.log` der App (Windows: `%LOCALAPPDATA%\io.github.danceingold.bcs-studio\logs`, macOS: `~/Library/Logs/io.github.danceingold.bcs-studio`) | Kommandozeile, gelesene `session.json` mit Port, Ergebnis des Verbindungsversuchs. Die Fehlermeldung der App nennt den Pfad |
| Output Log, `LogBaseClassStudio` | Startbefehl der App, abgelehnte Origins |
| Konsole `bcs.Studio.Status` | Port, Sitzungsdatei (vorhanden oder nicht), verbundene Apps, Pfad der App |
| Konsole `bcs.Studio.Map` | Karteninstallation: Pfad von Skript und Node, Karte im Projekt, letzte Meldung |
| Konsole `bcs.Studio.Debug 1` | Jeden Verbindungsversuch mit Origin und Adresse protokollieren |

| Meldung der App | Bedeutung |
| --- | --- |
| „… läuft kein Editor … (session.json fehlt)“ | Falscher Projektordner oder Editor ohne Plugin |
| „… lehnt ab, dort lauscht kein Editor“ | `session.json` ist veraltet, der Editor läuft nicht mehr |
| „… hat die Verbindung abgelehnt (HTTP 403)“ | Origin abgelehnt, Grund im Output Log |

## Unreal-Plugin bauen und testen

Das Plugin liegt in `plugin/BaseClassStudio`. Es lässt sich nur mit Unreal Engine 5.8 bauen, in CI läuft das deshalb nicht mit.

```text
pnpm build:plugin                                       nur bauen, Ergebnis in out/plugin/BaseClassStudio
pnpm build:plugin --install "<Projekt>"                 bauen und nach <Projekt>/Plugins/BaseClassStudio kopieren
pnpm build:plugin --install "<Projekt>" --test          zusätzlich die Tests des Plugins im Editor ausführen
pnpm build:plugin --install "<Projekt>" --skip-build    nur die Quellen kopieren, Unreal baut beim nächsten Projekt-Build mit
```

`<Projekt>` ist der Projektordner oder die `.uproject`-Datei. Die Engine findet das Skript wie `pnpm build:matrix`: über `--engine "<Ordner>"`, die Umgebungsvariable `UE_ROOT` oder den Standardort des Epic Games Launchers. Der Editor muss beim Installieren geschlossen sein. Hat er das Projekt noch offen oder hält ein Programm Dateien im Plugin-Ordner fest, wartet das Skript im Terminal und versucht es nach Enter oder `y` erneut. Ohne Terminal (CI) bricht es ab. Der alte Stand wird dabei erst beiseitegelegt und nie halb gelöscht. Ausgaben stehen in `out/plugin/build.log` und `out/plugin/test.log`.

Gebaut wird mit `RunUAT BuildPlugin`, also ohne Projekt und nur gegen die Engine. So fällt auf, wenn dem Plugin eine Abhängigkeit fehlt, die ein bestimmtes Projekt zufällig mitbringt. Das gebaute Plugin läuft auch in Projekten ohne eigenen C++-Code.

**Ausprobieren im Editor:**

1. Projekt öffnen. Im Menü **Tools** steht der Eintrag **BaseClass Studio**. Das Fenster zeigt Port, Zahl der verbundenen Apps und den Pfad der Sitzungsdatei.
2. Desktop-App: „Verbinden“ wählen und den Projektordner angeben.
3. App im Browser (`pnpm dev`): im Fenster des Plugins den Entwicklermodus einschalten, „Link für den Browser kopieren“ wählen und den Link öffnen.
4. In der App erscheinen Projektname, Engine-Version und die Blueprints des Projekts. Schritt „Schreiben“ legt die Dateien in `Source/<Modul>/<Ordner>` an.

Nach dem Schreiben neuer Klassen muss das Projekt gebaut werden, bevor der Editor sie kennt. Das geht in der Desktop-App im Schritt „Schreiben“ mit **Bauen und Editor starten** oder im Terminal mit `pnpm unreal all`.

## Projekt bauen und starten (`pnpm unreal`)

```text
pnpm unreal info  "<Projekt>"      Projekt, Engine, Editor-Target, läuft der Editor?
pnpm unreal projectfiles           Projektdateien für die IDE (Visual Studio, Xcode)
pnpm unreal build                  <Projekt>Editor bauen, Log in out/unreal/<Projekt>-build.log
pnpm unreal start                  Editor öffnen, losgelöst vom Terminal
pnpm unreal stop                   Editor über das Plugin schließen und warten
pnpm unreal all                    stop, projectfiles, build, start
node update-tool.mjs <branch> "<Projekt>" --build --start    neuer Stand bis zum offenen Editor
```

Ohne Projekt nimmt das Skript das vom letzten Aufruf (dieselbe Merkdatei wie `update-tool.mjs`). Die Engine kommt aus `--engine`, `UE_ROOT` oder der `EngineAssociation` der `.uproject`: bei einer Version wie `5.8` aus der Liste des Epic Games Launchers, bei einer GUID (selbst gebaute Engine) aus der Registry (Windows) bzw. `Install.ini` (macOS).

| | Windows | macOS |
|---|---|---|
| Build-Skript | `Engine/Build/BatchFiles/Build.bat` | `Engine/Build/BatchFiles/Mac/Build.sh` |
| Projektdateien | `Build.bat -projectfiles -project=… -game` | `Build.sh -projectfiles -project=… -game` (Xcode) |
| Editor | `Engine/Binaries/Win64/UnrealEditor.exe` | `Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor` |
| Voraussetzung | Visual Studio 2022 oder Build Tools | Xcode mit Kommandozeilen-Werkzeugen |

Am Ende eines fehlgeschlagenen Builds fasst das Skript die Compiler-Fehler zusammen (MSVC- und Clang-Format, Parser in `packages/core/src/buildlog.ts`). Die Desktop-App macht dasselbe in Rust (`app/src-tauri/src/unreal.rs`), damit sie ohne Node läuft. Wer Pfade oder Argumente ändert, ändert beide.

Die Tests des Plugins (`BaseClassStudio.*` im Session Frontend unter Automation) prüfen mit denselben Erwartungswerten wie `packages/core`, dass Plugin und App die Prüfsumme gleich berechnen und dass kein Pfad aus dem Projekt herausführt.

## Kommandozeile

```text
pnpm bcs validate                                   Katalog prüfen
pnpm bcs list                                       Presets und Bausteine auflisten
pnpm bcs new detection ShipDetectionComponent --out ship.bcsproj   Arbeitsstand mit einer Klasse anlegen
pnpm bcs generate ship.bcsproj                      Code auf die Konsole
pnpm bcs generate ship.bcsproj --out Source/MyGame/Systems   Dateien schreiben
pnpm bcs generate ship.bcsproj --zip out/ship.zip   als ZIP
pnpm bcs matrix --out tests/matrix/Source/BcsMatrix/Matrix   Testmatrix erzeugen
```

`generate --out` überschreibt nur Dateien, die dem Tool gehören (`Generated/…`). Eigene Klassen werden übersprungen, wenn sie schon existieren. Erzeugte Dateien, die jemand von Hand geändert hat, bleiben ebenfalls, bis `--overwrite-edited` gesetzt ist. Rückgabewert 1 bei Fehlern, damit Skripte und CI abbrechen.

## Formate

### Arbeitsstand `.bcsproj`

Ist die App mit dem Editor verbunden, speichert und öffnet sie ihn als `<Projektname>.bcsproj` neben der `.uproject` (FR-P11). Das Plugin schreibt die Datei, der Schritt „Schreiben“ speichert sie auf Wunsch gleich mit. Liegt beim Verbinden schon ein Arbeitsstand im Projekt, lädt die App ihn, solange sie noch das unveränderte Beispiel zeigt, und weist sonst nur darauf hin. Ohne Verbindung bleibt der Weg über eine Datei: „Speichern“ lädt sie herunter, „Öffnen“ liest sie ein. Parameter, die fehlen, nehmen den Standard des Bausteins. So bleibt die Datei klein und Diffs zeigen nur echte Änderungen. Das optionale Feld `folder` nennt den Unterordner im Modul, in den geschrieben wird (z. B. `"folder": "Systems"`).

```json
{
  "format": "bcsproj",
  "version": 1,
  "module": "SpaceGame",
  "classes": [
    {
      "name": "TurretComponent",
      "preset": "turret",
      "baseType": "SceneComponent",
      "features": {
        "sys_state": {},
        "tu_core": { "restDelay": 3 },
        "tu_fire": { "fireRate": 4 },
        "tu_ammo": { "maxAmmo": 60 },
        "consume": { "source": "gen:ShipDetectionComponent", "find": "owner", "fields": ["HostileCount"] },
        "decide": { "value": "in:HostileCount", "op": ">", "threshold": 0 }
      }
    }
  ]
}
```

| Feld | Bedeutung |
|---|---|
| `module` | Unreal-Modul, daraus das Export-Makro (`SPACEGAME_API`) |
| `classes[].name` | Klassenname ohne Präfix. Das Tool ergänzt `A` oder `U` |
| `classes[].preset` | ID des Themen-Presets |
| `classes[].baseType` | `Actor`, `ActorComponent`, `SceneComponent` oder `UserWidget` |
| `classes[].features` | aktive Bausteine, jeweils mit geänderten Parametern |
| `classes[].placement.blueprints` | optional: Paketpfade der Blueprints, in denen die Klasse verwendet werden soll (Schritt „Platzierung“). Ändert den erzeugten Code nicht |
| `classes[].replaces` | optional: C++-Name einer vorhandenen Klasse, die diese ersetzt, z. B. `UShipMover` ([Vorhandene Klasse ersetzen](05-code-generierung.md#vorhandene-klasse-ersetzen)) |
| `folder` | optional: Unterordner im Modul, in den geschrieben wird |
| `consume.source` | `gen:<Klasse>` für eine generierte Klasse, `cpp:<C++-Klasse>` für vorhandenes C++ |
| `consume.find` | wie die Quelle gefunden wird: `owner`, `tag`, `class` oder `reference` ([06 Schnittstellen](06-schnittstellen.md#quelle-finden)) |
| `decide.value` | `own:<Ausgabe>` für einen eigenen Wert, `in:<Feld>` für einen gelesenen |

### Workspace-Schnappschuss

In M1 kommt er aus einer Datei (Beispiel: `examples/spacegame/workspace.json`), ab M2 vom Plugin über `workspace.getSnapshot`. Das Format ist bewusst identisch, damit die App nicht unterscheiden muss.

```mermaid
classDiagram
    class Workspace {
        format = "bcs-workspace"
        version = 1
        project : string
        engineVersion : string
        modules : string[]
        levels : string[]
    }
    class Blueprint {
        name, path, parent
        levels : string[]
        tags : string[]
        variables : string[]
    }
    class Component {
        name, class
        parent?
    }
    class Widget {
        name, path, parent
    }
    class CppClass {
        name
        kind : Actor | Pawn | Character | ActorComponent | SceneComponent | Object
        include : string
        module : string
        header? : string
        bcsOwned? : boolean
    }
    class Property {
        type, name
    }
    Workspace *-- Blueprint
    Workspace *-- Widget
    Workspace *-- CppClass
    Blueprint *-- Component
    CppClass *-- Property
```

M1 nutzt daraus die Tags (Vorschläge und Warnung bei unbekanntem Tag), die C++-Klassen als Quellen für „Werte lesen von …“ und deren Namen für die Kollisionsprüfung. `header` (Pfad relativ zum Projekt) braucht das Ersetzen, `bcsOwned` markiert eigene Klassen, die das Tool einmal angelegt hat: Sie gelten beim Neu-Generieren nicht als Namenskonflikt. Blueprints und Level werden ab M3 für die Platzierung gebraucht.

## Wie die Prüfungen zusammenspielen

```mermaid
flowchart TD
    E[Änderung an Preset, Baustein oder Generator] --> V[validate:presets<br/>Schema, Verweise, Zyklen, Templates,<br/>bekannte UHT-Regeln]
    V --> T[test<br/>Regeln, Determinismus, Snapshots,<br/>300 Kombinationen ohne Fehler, nur ASCII]
    T --> S[check:cpp<br/>jede Kombination kompiliert<br/>gegen Unreal-Stubs]
    S --> CI{{CI auf jedem PR:<br/>Windows, macOS, Linux}}
    CI --> M[build:matrix<br/>echter UE-5.8-Build,<br/>lokal oder eigener Runner]
    M --> OK([NFR-01 erfüllt])
```

Die Stufen sind nach Kosten sortiert. Die ersten drei laufen in Sekunden auf jedem Rechner und in CI. Die Stubs prüfen Syntax, Signaturen, Overrides und Member, aber nicht UHT, Makros und echte Include-Pfade. Das kann nur der Build mit Unreal ([ADR 0005](adr/0005-zweistufige-pruefung.md)).

Was das Header-Tool von Unreal (UHT) ablehnt, sehen die Stubs nicht. Scheitert ein echter Build an einer solchen Regel, kommt sie als Prüfung nach `packages/core/src/uht.ts`, zusammen mit einem Test. Die Prüfung läuft dann in den ersten drei Stufen mit. Bisher bekannt:

| Regel | Erlaubt | Stattdessen |
|---|---|---|
| Einheiten in `meta=(Units="…")` und `ForceUnits` | `cm`, `cm/s`, `deg`, `deg/s`, `s` (von einem Build mit UE 5.8 angenommen) | Einheit in den `ToolTip` schreiben, z. B. `ToolTip="Power draw in kW"` |

Eine weitere Einheit kommt erst in die Liste, wenn `pnpm build:matrix` mit ihr durchgelaufen ist.

### Kartenrechnung geändert

Das Kartenskript nimmt fertige Kacheln wieder, solange `LAND_VERSION` (`tiler.ts`) und `HEIGHTS_VERSION` (`heights.ts`) gleich bleiben. Ergibt eine Änderung andere Kacheln, schlägt `packages/core/test/world-parts.test.ts` fehl: Version hochzählen, neue Prüfsumme eintragen. Für Flüsse und Häfen gilt `WATER_VERSION` (`waterways.ts`).

## Testmatrix mit Unreal bauen

```text
pnpm build:matrix                                   Engine am Standardort des Epic Games Launchers
pnpm build:matrix --engine "<Ordner der Engine>"    Engine an anderem Ort
pnpm build:matrix --generate-only                   nur Dateien erzeugen, ohne Unreal
```

| System | Standardort, an dem das Skript sucht | Gebaut wird mit |
|---|---|---|
| Windows | `C:\Program Files\Epic Games\UE_5.8` | `Engine/Build/BatchFiles/Build.bat`, Ziel `Win64` |
| macOS | `/Users/Shared/Epic Games/UE_5.8` | `Engine/Build/BatchFiles/Mac/Build.sh`, Ziel `Mac` |
| Linux | keiner, bitte `--engine` oder `UE_ROOT` | `Engine/Build/BatchFiles/Linux/Build.sh`, Ziel `Linux` |

Statt `--engine` geht auch die Umgebungsvariable `UE_ROOT`. Das Skript erzeugt rund 300 Klassen nach `tests/matrix/Source/BcsMatrix/Matrix`, baut `BcsMatrixEditor` und schlägt fehl, wenn der Compiler Fehler meldet oder Warnungen aus den erzeugten Dateien kommen. Die vollständige Ausgabe steht danach in `tests/matrix/build.log`.

```mermaid
flowchart LR
    A[pnpm build:matrix] --> B[Generator bauen]
    B --> C[300 Klassen erzeugen]
    C --> D{Betriebssystem}
    D -- Windows --> W[Build.bat · Win64 · MSVC]
    D -- macOS --> M[Mac/Build.sh · Mac · Xcode]
    D -- Linux --> L[Linux/Build.sh · Linux · clang]
    W & M & L --> E{Fehler oder Warnung<br/>im erzeugten Code?}
    E -- ja --> F[Abbruch, Zeilen im Terminal,<br/>alles in build.log]
    E -- nein --> G[Alle Kombinationen bauen]
```

## Ein neues Preset hinzufügen

1. Bausteine als `presets/bausteine/<id>.baustein.json` anlegen. Format und Platzhalter: [Preset-System](04-preset-system.md#dateiformat).
2. Preset als `presets/themes/<id>.preset.json` anlegen, Themen-Bausteine in `funktionen` auflisten.
3. `pnpm validate:presets`, dann `pnpm test` (legt Snapshots für das neue Preset an) und `pnpm check:cpp`.
4. Einmal `pnpm build:matrix` mit Unreal laufen lassen.
5. Doku anlegen: Ordner `docs/presets/<id>/` aus der [Vorlage](presets/_vorlage/README.md) mit `README.md` und `details/`, Zeile in der [Übersicht](presets/README.md). `pnpm test` prüft das (`scripts/test/preset-docs.test.mjs`). Regeln: [CONTRIBUTING › Doku für Presets](../CONTRIBUTING.md#doku-für-presets).

In der App lassen sich eigene Preset- und Baustein-Dateien ohne Neubau über „Presets hinzufügen“ laden (FR-P12). Bei gleicher ID gewinnt die geladene Datei.
