# 08 Protokoll App ↔ Plugin

App und Plugin sind getrennte Prozesse und sprechen über eine lokale WebSocket-Verbindung mit JSON-RPC 2.0. Entscheidung und Alternativen: [ADR 0001](adr/0001-plugin-plus-app.md).

## Verbindung

```mermaid
sequenceDiagram
    autonumber
    participant P as Plugin
    participant F as Saved/BaseClassStudio/session.json
    participant A as App
    P->>P: Port wählen (Standard 38510, sonst nächster freier)
    P->>P: Zufälliges Token erzeugen
    P->>F: Port, Token, Projekt, PID schreiben
    A->>F: lesen (App kennt Projektordner)
    A->>P: WebSocket ws://127.0.0.1:Port
    A->>P: session.hello {token, appVersion, protocolVersion}
    alt Token falsch oder Protokoll inkompatibel
        P-->>A: Fehler, Verbindung schließen
    else ok
        P-->>A: {project, engineVersion, modules, pluginVersion, capabilities}
    end
    loop alle 5 s
        A->>P: session.ping
        P-->>A: pong
    end
```

- Inhalt der `session.json`: `protocolVersion`, `port`, `token`, `project`, `projectDir`, `pid`, `pluginVersion`. Die Desktop-App liest sie vor jedem Verbindungsversuch neu, weil das Token bei jedem Start des Editors wechselt. Im Browser (`pnpm dev`) gibt man Port und Token von Hand ein oder öffnet den Link, den das Mock-Plugin ausgibt und den das Plugin im Entwicklermodus in die Zwischenablage legt.
- Startet das Plugin die App über sein Editor-Fenster („App öffnen“), übergibt es den Pfad der `.uproject` als `--project`. Die App liest daraus die `session.json` und verbindet sich.
- In der Desktop-App öffnet die Rust-Hülle den WebSocket (`bridge_open`, `bridge_send`, `bridge_close`), nicht die WebView. WebView2 unter Windows sperrt sonst `ws://127.0.0.1` aus `http://tauri.localhost` heraus (Local Network Access ab Chromium 147), WebKit unter macOS nicht. Der Socket aus Rust schickt keinen `Origin`, das Plugin lässt ihn als Programm zu. Im Browser (`pnpm dev`) bleibt es beim WebSocket des Browsers.
- Wird der Editor neu gestartet (z. B. nach einem Build), verbindet sich die App automatisch neu und schickt `session.hello` erneut.
- Mehrere Editoren gleichzeitig: Jeder schreibt seine eigene `session.json` in seinen Projektordner. Die App fragt, welches Projekt.

## Nachrichtenformat

Jede Nachricht ist ein JSON-Text in UTF-8. Der Client nimmt Text-Frames und Binär-Frames an, weil der WebSocket-Server in Unreal Binär-Frames schickt.

Anfrage der App:

```json
{ "jsonrpc": "2.0", "id": 7, "method": "workspace.getBlueprint", "params": { "path": "/Game/Ships/BP_PlayerShip" } }
```

Antwort des Plugins:

```json
{ "jsonrpc": "2.0", "id": 7, "result": { "name": "BP_PlayerShip", "parent": "AShipPawn", "components": [ { "name": "RadarMast", "class": "SceneComponent", "parent": "Hull" } ] } }
```

Event vom Plugin (ohne `id`):

```json
{ "jsonrpc": "2.0", "method": "workspace.changed", "params": { "changed": ["/Game/Ships/BP_PlayerShip"] } }
```

## Methoden

| Methode | Richtung | Zweck | Anforderung |
|---|---|---|---|
| `session.hello` | App → Plugin | Anmelden, Versionen abgleichen | FR-A01, FR-A03 |
| `session.ping` | App → Plugin | Verbindung prüfen | FR-A03 |
| `workspace.getSnapshot` | App → Plugin | Kompletter Schnappschuss (schneller Teil sofort, tiefer Teil soweit vorhanden) | FR-W01, FR-W02, FR-W06 |
| `workspace.getBlueprint` | App → Plugin | Details eines Blueprints, rückt ihn in der Scan-Warteschlange nach vorn | FR-W03 |
| `workspace.getLevel` | App → Plugin | Actors und Tags eines Levels | FR-W04, FR-W05 |
| `workspace.validate` | App → Plugin | Klassen-Beschreibung gegen Projekt prüfen | FR-W08 |
| `generate.plan` | App → Plugin | Dateien und Platzierung übergeben, Aktionsliste zurück | FR-E05 |
| `generate.apply` | App → Plugin | Bestätigten Plan ausführen | FR-E01 |
| `editor.requestRestart` | App → Plugin | Editor speichern und schließen, damit die App bauen kann | FR-E02 |
| `project.load` | App → Plugin | Arbeitsstand `<Projektname>.bcsproj` neben der `.uproject` lesen. `content` ist `null`, solange es ihn nicht gibt | FR-P11 |
| `project.save` | App → Plugin | Arbeitsstand dorthin schreiben. Der Pfad steht fest, die App schickt nur den Inhalt | FR-P11 |
| `world.loadZones` | App → Plugin | Zonen der Weltkarte aus `Content/WorldMap/WorldZones.json` lesen. `content` ist `null`, solange es die Datei nicht gibt. `map`: liegt dort ein Kartenpaket? | |
| `world.saveZones` | App → Plugin | Zonen dorthin schreiben, legt den Ordner an. Der Pfad steht fest | |
| `world.readMap` | App → Plugin | Ausschnitte des Kartenpakets `Content/WorldMap/World.bcsmap` lesen (`ranges` in Byte, Antwort in Base64). `size` ist 0, wenn es keins gibt | |
| `editor.liveCoding` | App → Plugin | Live Coding auslösen, wenn kein voller Build nötig ist | FR-E02 |
| `editor.focusAsset` | App → Plugin | Asset im Content Browser zeigen oder Blueprint öffnen | |
| `workspace.changed` | Plugin → App | Event: Teile des Workspace haben sich geändert | FR-W07 |
| `workspace.scanProgress` | Plugin → App | Event: Fortschritt des tiefen Scans | FR-W07 |
| `actions.completed` | Plugin → App | Event: ausstehende Aktionen nach Neustart erledigt | FR-E03 |
| `editor.closing` | Plugin → App | Event: Editor beendet sich | |

Das Schema aller Nachrichten liegt in `packages/protocol/schema/protocol.schema.json`. Die TypeScript-Typen daneben (`src/types.ts`) sind von Hand geschrieben. Ein Test prüft, dass Schema und Typen dieselben Methoden kennen und dass jede Antwort des Mock-Plugins zum Schema passt. Das Plugin richtet seine C++-Structs nach demselben Schema.

### Stand der Umsetzung

Protokollversion 1 enthält, was Meilenstein 2 braucht:

| Methode oder Event | Umgesetzt in | Hinweis |
|---|---|---|
| `session.hello`, `session.ping` | Client, Mock, Plugin | |
| `workspace.getSnapshot` | Client, Mock, Plugin | Antwort: `workspace` und `deepScan` (`done`, `total`). Das Plugin liefert den schnellen Scan: Blueprints mit Elternklasse, Widgets, Level, C++-Klassen. Component-Bäume, Variablen und Tags bleiben leer, bis der tiefe Scan kommt (M3) |
| `generate.plan`, `generate.apply` | Client, Mock, Plugin | siehe unten |
| `editor.requestRestart` | Client, Mock, Plugin | der Mock ist kurz weg und kommt mit neuem Token wieder. Das Plugin schließt den Editor auf dem normalen Weg, mit Nachfrage bei ungespeicherten Änderungen, und lehnt mit `EditorBusy` ab, solange Play in Editor läuft. Die Desktop-App ruft es vor dem Build auf („Bauen und starten“), `pnpm unreal stop` ebenso |
| `editor.liveCoding` | Client, Mock, Plugin | Plugin nur, wo Unreal Live Coding mitbaut (Windows), dann mit Fähigkeit `liveCoding`. Startet das Kompilieren und antwortet sofort mit `started: true`, das Ergebnis zeigt der Editor. Ist Live Coding aus oder läuft schon, kommt `EditorBusy` |
| `workspace.changed`, `editor.closing` | Client, Mock, Plugin | `editor.closing` trägt `restart: true`, wenn der Editor gleich wiederkommt. Das Plugin meldet `workspace.changed` höchstens alle zwei Sekunden und ohne Liste der geänderten Teile, die App lädt dann den Schnappschuss neu |
| `project.load`, `project.save` | Client, Mock, Plugin | nachträglich zu Protokollversion 1 hinzugekommen. Ein Plugin, das sie kann, meldet die Fähigkeit `project.store`. Gespeichert wird nur, was gültiges JSON mit `format: "bcsproj"` ist |
| `world.loadZones`, `world.saveZones` | Client, Mock, Plugin | nachträglich zu Protokollversion 1 hinzugekommen, Fähigkeit `world.zones`. Gespeichert wird nur gültiges JSON mit `format: "bcs-zones"` ([Zonen](presets/world/details/zonen.md)) |
| `world.readMap` | Client, Mock, Plugin | nachträglich zu Protokollversion 1 hinzugekommen, Fähigkeit `world.map`. Höchstens 4 MB je Anfrage. Die App liest erst das Verzeichnis, dann nur die Kacheln im Bild |
| `workspace.scanProgress` | Client, Mock | im Plugin mit dem tiefen Scan (M3) |
| `workspace.getBlueprint`, `workspace.getLevel`, `workspace.validate`, `editor.focusAsset`, `actions.completed` | noch nicht | kommen mit Meilenstein 3 |

Was ein Plugin kann, meldet es in `capabilities` bei `session.hello` (`workspace.fast`, `workspace.deep`, `generate`, `restart`, `liveCoding`, `blueprint.attach`, `project.store`, `generate.replace`, `world.zones`, `world.map`). Die App zeigt nur an, was das Plugin kann. Ohne `generate.replace` schickt die App keine Ersetzungen und sagt, dass das Plugin aktualisiert werden muss.

## Plan und Ausführung

`generate.plan` ändert nichts. Die App schickt das Ziel und alle Dateien:

```json
{
  "target": { "module": "SpaceGame", "folder": "Systems" },
  "files": [ { "path": "Generated/RadarComponentBase.h", "content": "…", "owner": "tool" } ],
  "handEdited": "keep"
}
```

`handEdited` ist `keep` (Standard) oder `overwrite`. Optional kommt `replacements` dazu, vorhandene Klassen, die ersetzt werden ([Code-Generierung](05-code-generierung.md#vorhandene-klasse-ersetzen)):

```json
"replacements": [
  { "className": "ShipMovementComponent", "newClass": "UShipMovementComponent", "newModule": "SpaceGame",
    "oldClass": "UShipMover", "oldModule": "SpaceGame", "oldHeader": "Source/SpaceGame/Public/Ship/ShipMover.h" }
]
```

Das Plugin antwortet mit einer Liste, die die App dem Nutzer zur Bestätigung zeigt:

```json
{
  "actions": [
    { "kind": "createFile", "path": "Source/SpaceGame/Systems/Generated/RadarComponentBase.h" },
    { "kind": "overwriteFile", "path": "Source/SpaceGame/Systems/Generated/BCS_SharedTypes.h", "handEdited": false },
    { "kind": "createFile", "path": "Source/SpaceGame/Systems/RadarComponent.h" },
    { "kind": "skipFile", "path": "Source/SpaceGame/Systems/TurretComponent.h", "reason": "userOwned" },
    { "kind": "addRedirect", "path": "Config/DefaultEngine.ini", "from": "/Script/SpaceGame.ShipMover", "to": "/Script/SpaceGame.ShipMovementComponent" }
  ],
  "needsFullBuild": true,
  "targetDir": "Source/SpaceGame/Systems",
  "planId": "c41e…"
}
```

| `reason` bei `skipFile` | Bedeutung |
|---|---|
| `userOwned` | eigene Klasse des Nutzers, existiert schon |
| `unchanged` | Inhalt ist schon aktuell |
| `handEdited` | erzeugte Datei wurde von Hand geändert und `handEdited` ist `keep` |
| `foreign` | am Zielort liegt eine Datei, die nicht vom Tool stammt |

Mit `replacements` stehen am Anfang `removeFile`-Aktionen (`{ "kind": "removeFile", "path": "…", "backup": "Saved/BaseClassStudio/Replaced/…" }`) und am Ende `addRedirect`-Aktionen. In dieser Reihenfolge führt das Plugin sie aus: verschieben, schreiben, Redirects. `generate.apply` meldet die verschobenen Pfade in `removed`. Eine Ersetzung, die sich nicht sicher ausführen lässt (Datei außerhalb des Moduls, weitere Typen im Header, mehrdeutige `.cpp`), lehnt `generate.plan` mit `-32021` und einer Erklärung ab.

`needsFullBuild` ist wahr, sobald eine Datei neu ist, sich ein Header ändert oder etwas ersetzt wird. Ändern sich nur vorhandene `.cpp`-Dateien, reicht Live Coding. Aktionen an Blueprints (`attachComponent`) kommen mit Meilenstein 3 dazu. Die Regeln im Einzelnen: [Code-Generierung](05-code-generierung.md#was-beim-schreiben-mit-vorhandenen-dateien-passiert-fr-g06-fr-e01).

`generate.apply` nimmt nur die `planId` entgegen. So kann zwischen Bestätigung und Ausführung nichts anderes untergeschoben werden. Es gilt immer nur der jüngste Plan, und jeder Plan lässt sich genau einmal ausführen. Hat sich eine der Zieldateien seit dem Plan geändert, antwortet das Plugin mit `-32020` und schreibt nichts. Aktionen mit `afterBuild: true` landen ab Meilenstein 3 in `Saved/BaseClassStudio/pending.json` und werden nach dem Neustart ausgeführt.

## Fehler

| Code | Bedeutung |
|---|---|
| `-32001` | Nicht angemeldet (kein `session.hello`) |
| `-32002` | Protokollversion inkompatibel |
| `-32010` | Asset nicht gefunden |
| `-32020` | Plan veraltet (Projekt hat sich seit `generate.plan` geändert) |
| `-32021` | Pfad außerhalb des Projektordners |
| `-32030` | Editor beschäftigt (PIE läuft, Speichern offen) |

## Sicherheit

- Der Server lauscht nur auf `127.0.0.1`, nie auf allen Schnittstellen.
- Ohne gültiges Token wird die Verbindung nach `session.hello` geschlossen. Das Token wechselt bei jedem Editor-Start.
- Das Plugin prüft den `Origin`-Header. Erlaubt sind Verbindungen ohne Origin (Programme) und die Origins der Desktop-App (`tauri://localhost`, `http://tauri.localhost`, `https://tauri.localhost`). Alles andere wird abgelehnt, sonst könnte eine Webseite den lokalen Port ansprechen. Für die Entwicklung an der App gibt es eine Ausnahme: `http://localhost:1420` und `http://127.0.0.1:1420`, die Adresse von `pnpm dev`. Der Mock lässt sie immer zu, das Plugin nur, wenn im Fenster **Tools > BaseClass Studio** der Entwicklermodus eingeschaltet ist. Das Token braucht es in jedem Fall.
- Schreiben nur unterhalb des Projektordners. Modul und Ordner dürfen nur aus einfachen Namen bestehen, `..`, absolute Pfade und Laufwerksbuchstaben werden mit `-32021` abgelehnt. Das Modul muss im Projekt existieren.
- Keine Methode führt beliebige Befehle oder Python im Editor aus.

## Mock für die App-Entwicklung

`packages/mock-plugin` ist ein kleiner Node-Server mit demselben Protokoll. Er liefert einen Beispiel-Workspace (Schiff mit Radar-Mast und Geschütz-Mounts, Gegner, Station, Asteroid, wie in der Preview), schreibt bei `generate.apply` echte Dateien in einen Ordner und simuliert den Neustart des Editors.

```text
pnpm mock                              Projektordner im Temp-Verzeichnis, Port 38510
pnpm mock --project <ordner>           eigener Ordner, der das Unreal-Projekt spielt
pnpm mock --workspace <datei>          anderer Workspace-Schnappschuss
```

Der Mock gibt einen Link aus (`http://localhost:1420/#connect=<port>:<token>`, mit `&view=world` am Ende gleich an der Weltkarte). Läuft daneben `pnpm dev`, verbindet sich die App im Browser beim Öffnen des Links. Er dient

- der Entwicklung der Oberfläche ohne Unreal,
- automatischen End-to-End-Tests der App in CI,
- als Referenz: Was der Mock tut, muss das Plugin auch tun.
