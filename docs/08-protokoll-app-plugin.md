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

- Startet das Plugin die App über sein Editor-Fenster, übergibt es Port und Token als Startargumente.
- Wird der Editor neu gestartet (z. B. nach einem Build), verbindet sich die App automatisch neu und schickt `session.hello` erneut.
- Mehrere Editoren gleichzeitig: Jeder schreibt seine eigene `session.json` in seinen Projektordner. Die App fragt, welches Projekt.

## Nachrichtenformat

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
| `editor.liveCoding` | App → Plugin | Live Coding auslösen, wenn kein voller Build nötig ist | FR-E02 |
| `editor.focusAsset` | App → Plugin | Asset im Content Browser zeigen oder Blueprint öffnen | |
| `workspace.changed` | Plugin → App | Event: Teile des Workspace haben sich geändert | FR-W07 |
| `workspace.scanProgress` | Plugin → App | Event: Fortschritt des tiefen Scans | FR-W07 |
| `actions.completed` | Plugin → App | Event: ausstehende Aktionen nach Neustart erledigt | FR-E03 |
| `editor.closing` | Plugin → App | Event: Editor beendet sich | |

Das Schema aller Nachrichten liegt in `packages/protocol` als JSON Schema. Daraus werden TypeScript-Typen für die App und C++-Structs (`USTRUCT` mit `FJsonObjectConverter`) für das Plugin erzeugt, damit beide Seiten nicht auseinanderlaufen.

## Plan und Ausführung

`generate.plan` ändert nichts. Es antwortet mit einer Liste, die die App dem Nutzer zur Bestätigung zeigt:

```json
{
  "actions": [
    { "kind": "createFile", "path": "Source/SpaceGame/Systems/Generated/RadarComponentBase.h" },
    { "kind": "overwriteFile", "path": "Source/SpaceGame/Systems/Generated/BCS_SharedTypes.h", "handEdited": false },
    { "kind": "createFile", "path": "Source/SpaceGame/Systems/RadarComponent.h" },
    { "kind": "skipFile", "path": "Source/SpaceGame/Systems/TurretComponent.h", "reason": "gehört dem Nutzer" },
    { "kind": "attachComponent", "blueprint": "/Game/Ships/BP_PlayerShip", "class": "URadarComponent", "parent": "RadarMast", "afterBuild": true }
  ],
  "needsFullBuild": true,
  "planId": "c41e…"
}
```

`generate.apply` nimmt nur die `planId` entgegen. So kann zwischen Bestätigung und Ausführung nichts anderes untergeschoben werden. Aktionen mit `afterBuild: true` landen in `Saved/BaseClassStudio/pending.json` und werden nach dem Neustart ausgeführt.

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
- Das Plugin prüft den `Origin`-Header und lehnt Verbindungen aus Browsern ab. Sonst könnte eine Webseite den lokalen Port ansprechen.
- Schreiben nur unterhalb des Projektordners, Pfade werden normalisiert (kein `..`).
- Keine Methode führt beliebige Befehle oder Python im Editor aus.

## Mock für die App-Entwicklung

`packages/mock-plugin` ist ein kleiner Node-Server mit demselben Protokoll. Er liefert einen Beispiel-Workspace (Schiff mit Radar-Mast und Geschütz-Mounts, Gegner, Station, Asteroid, wie in der Preview) und simuliert Plan, Apply und Neustart mit Verzögerungen. Er dient

- der Entwicklung der Oberfläche ohne Unreal,
- automatischen End-to-End-Tests der App in CI,
- als Referenz: Was der Mock tut, muss das Plugin auch tun.
