# 🛬 Flughafen

> Component für eine Basis: erkennt ihre Flughäfen per Namensmuster und liest die Landebahnen aus Sockets, für [Flugzeuge](../aircraft/README.md) und das [Tower-Terminal](../terminal_content/details/tower.md).

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `airport` | Actor Component | `AirportComponent` | `Airport` | 🟢 | – |

🟢 Liest nur Sockets, das läuft auf Server und Clients gleich.

## Was es macht

- **Flughäfen erkennen:** Unter allen Static Meshes des Actors zählt jedes als Flughafen, dessen Component-, Asset- oder Actor-Name zum Muster passt (Standard `*Airport*`).
- **Landebahnen lesen:** Jeder Socket mit passendem Namen (Standard `Runway*`) ist eine Bahn. Mehrere Sockets = mehrere Bahnen.
- **Bahnrichtung:** entlang der Socket-X-Achse, umstellbar für Exporte aus Blender.
- **Senkrechte Landeplätze:** Zeigt die gewählte Achse nach oben oder unten, ist der Socket ein Platz für senkrechten Start und Landung, z. B. für Helikopter.
- **Hauptbasis:** `bMainBase` markiert die Flughäfen, von denen das Tower-Terminal startet.
- **Gewählte Bahnen:** merkt sich, welche Bahnen im Tower-Terminal für einen Start gewählt sind, für die [Effekt-Komponente](../effect/README.md). Der Start hebt die Auswahl auf.
- **Cooldown pro Bahn:** Nach einem Start ist die Bahn für `RunwayCooldown` gesperrt. Das Tower-Terminal wartet, bis sie frei ist.
- **Auto-Erkennung:** liest optional laufend neu ein, wenn der Spieler ausbaut oder neue Flughäfen baut.
- **Zufällige Flüge:** Von einer Nebenbasis fliegen von selbst Flugzeuge oder Helikopter zur Hauptbasis, solange dein Schiff in der Nähe ist. Siehe [Zufällige Flüge](details/zufaellige-fluege.md).

- **Auslöser bei Landung:** Landet ein Flugzeug, ruft der Flughafen Funktionen anderer Klassen auf, z. B. Reparieren. Siehe [Auslöser bei Landung](details/landung.md).

## So funktioniert es

```mermaid
flowchart LR
    A[Manager-Actor der Basis<br/>oder Flughafen-Actor] --> M{Static Mesh<br/>Name passt zu<br/>AirportNamePattern?}
    M -- ja --> S[Sockets mit<br/>RunwaySocketPattern]
    M -- nein --> X[ignoriert]
    S --> R[(Runways<br/>Ort + Richtung)]
    R --> F[✈️ Flugzeug]
    R --> T[🗼 Tower-Terminal]
    T -- Start --> C[Cooldown<br/>Bahn gesperrt] -- abgelaufen --> T
    Auto[ap_auto<br/>alle 2 s] -. neu einlesen .-> M
```

| Basis | Aufbau | Component sitzt an |
|---|---|---|
| Hauptbasis | mehrere Flughäfen als Static Meshes zwischen anderen Gebäuden, je mehrere Bahn-Sockets | dem Manager-Actor der Basis, `bMainBase` an |
| andere Basis | genau ein Flughafen-Actor mit genau einer Bahn | dem Flughafen-Actor (oder Manager-Actor), `bMainBase` aus |

## Kompatible Presets

```mermaid
flowchart LR
    me((🛬 Flughafen))
    me -- "Landebahnen,<br/>zufällige Flüge" --> ac[✈️ Flugzeug]
    wo[🌍 Weltsystem] -. "Schiff des Spielers" .-> me
    me -- "Landebahnen,<br/>Hauptbasis" --> tw[🪟 Terminal-Inhalt<br/>Tower]
    me -- "Cooldown, Auswahl,<br/>Bahn-Sockets" --> fx[✨ Effekt-Komponente]
    me -. "Landung" .-> hp[jede erzeugte Klasse,<br/>z. B. ❤️ Lebenspunkte]
    me -. RunwayCount .-> any[Werteliste, Anzeigen]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ac,tw,fx partner
    class any,wo,hp optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [✈️ Flugzeug](../aircraft/README.md) | findet die Bahnen am Ziel-Actor über die Schnittstelle `IBcsAirport` | `DestinationAirport` oder Flugplan |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) *Tower* | sucht alle Flughäfen der Welt, startet von denen mit `bMainBase`, sperrt die Bahn nach dem Start und wartet auf ihren Cooldown | `bMainBase`, `RunwayCooldown` |
| [✨ Effekt-Komponente](../effect/README.md) | Effekte und Klappen je Landebahn-Gruppe, hängt am Flughafen-Mesh | `Runways`, `EffectSockets` ([Beispiel](../effect/details/beispiel-flughafen.md)) |
| jede erzeugte Klasse, z. B. [❤️ Lebenspunkte](../health/README.md), [🗼 Turmsystem](../turret/README.md) | der Flughafen ruft bei einer Landung ihre Funktionen auf | `LandingActions` ([mehr](details/landung.md)) |
| [🌍 Weltsystem](../world/README.md) | kennt das Schiff des Spielers für die zufälligen Flüge | nichts. Ohne Weltsystem zählt der Pawn des ersten Spielers |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Flughafen: Landebahnen aus Sockets** `ap_core` | ✓ | `AirportNamePattern`, `RunwaySocketPattern`, `RunwayAxis`, `RunwayLength`, `bMainBase`, `RunwayCooldown`, `RunwayCooldowns`, `RescanRunways`, `GetRunways`, `FindRunway`, `GetAirportNames`, `GetRunwayCooldownLeft`, `StartRunwayCooldown`, `ResetRunwayCooldowns`, `IsRunwaySelected`, `SelectRunway`, Event `OnRunwaysChanged`, Ausgabe `RunwayCount` |
| **Flughafen: Auto-Erkennung** `ap_auto` | ✓ | `bAutoRescan`, `RescanInterval`, `SetAutoRescan` |
| **Flughafen: Zufällige Flüge zur Hauptbasis** `ap_flights` | ✓ | `FlightClass`, Entfernung, Pause und Anzahl je mit Min und Max, `StartRandomFlight`, `GetRandomFlightCount`, `GetFlightShipDistance`, `LogRandomFlights`, Event `OnRandomFlightStarted`, Ausgaben `RandomFlightCount`, `bShipInFlightRange` |
| **Flughafen: Auslöser bei Landung** `ap_landing` | ✓ | `LandingActions`, `TriggerLanding`, `GetLandingCount`, `LogLandings`, Event `OnAircraftLanded`, Ausgabe `LandingCount` |
| **Flughafen: Debug und Konsolenbefehle** `ap_debug` | ✓ | Pfeil pro Bahn, `LogAirport()`, Befehle unten, CVar `bcs.Airport.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Flughäfen an ihrem Namen erkennen | `AirportNamePattern` (`*Airport*`, mit `*` und `?`, leer = jedes Mesh mit Bahn-Sockets) | *Airport* |
| Bahn-Sockets anders benennen | `RunwaySocketPattern` (`Runway*`) | *Airport* |
| Bahn zeigt in die falsche Richtung | `RunwayAxis` (X) auf Y, Z, -X, -Y oder -Z | *Airport* |
| Landeplatz für senkrechten Start (Helikopter) | `RunwayAxis` auf die Achse, die nach oben zeigt, meist Z | *Airport* |
| Länge für Anzeige und Ausrollen | `RunwayLength` (200000 cm) | *Airport* |
| Tower startet von dieser Basis | `bMainBase` (aus) | *Airport* |
| Pause einer Bahn nach jedem Start | `RunwayCooldown` (30 s, 0 = keine) | *Airport › Cooldown* |
| eine Bahn mit eigener Pause | `RunwayCooldowns`: Schlüssel Socket-Name, z. B. `Runway_09` = 60, oder `Flughafen/Socket`, wenn mehrere Flughäfen denselben Socket-Namen haben | *Airport › Cooldown* |
| Bahn ohne Terminal für einen Start wählen | `SelectRunway(Airport, Socket, bSelect)` aus dem Blueprint | – |
| Start eines eigenen Flugzeugs sperrt die Bahn und hebt ihre Auswahl auf | Flugzeuge aus dem [Flugzeug-Preset](../aircraft/README.md) melden ihn selbst, sonst `StartRunwayCooldown(Airport, Socket)` | – |
| nur einmal einlesen | `bAutoRescan` aus | *Airport › Auto Detection* |
| schneller oder seltener neu einlesen | `RescanInterval` (2 s) | *Airport › Auto Detection* |
| Helikopter von einer Nebenbasis zur Hauptbasis fliegen lassen | `FlightClass` = Blueprint des Helikopters | *Airport › Random Flights* |
| nur, wenn mein Schiff so nah ist | `FlightShipDistanceMin` (0 cm), `FlightShipDistanceMax` (1000000 cm) | *Airport › Random Flights* |
| wie oft und wie viele | `FirstFlightDelay` (10 s), `FlightIntervalMin` (60 s), `FlightIntervalMax` (180 s), `FlightCountMin` (1), `FlightCountMax` (1), `MaxRandomFlights` (3) | *Airport › Random Flights* |
| etwas auslösen, wenn ein Flugzeug landet | `LandingActions`: `Function` und `Target`, oder Event `OnAircraftLanded` | *Airport › Landing* |
| nach dem Bauen sofort neu einlesen | `RescanRunways()` aus dem Blueprint | – |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Airport.List [Filter]` | Muster, jedes Static Mesh mit „airport“ oder „no airport“, alle Bahnen mit Ort, Richtung, Cooldown, Restzeit, *SELECTED by* mit dem Bildschirm und Zahl der Starts |
| `bcs.Airport.Rescan [Filter]` | Flughäfen und Bahnen sofort neu einlesen |
| `bcs.Airport.Select <Socket> <0\|1> [Filter]` | Bahn für einen Start wählen oder abwählen, wie das Terminal |
| `bcs.Airport.Free [Filter]` | Cooldown aller Bahnen sofort beenden |
| `bcs.Airport.Flights [Filter]` | Entfernung des Schiffs, Pause, nächster Start, Flüge in der Luft, letztes Problem |
| `bcs.Airport.Fly [Filter]` | an jeder Nebenbasis sofort einen Flug zur Hauptbasis starten |
| `bcs.Airport.Landings [Filter]` | Zahl der Landungen und was jeder Eintrag in `LandingActions` aufrufen würde |
| `bcs.Airport.Land [Filter]` | an jedem Flughafen sofort auslösen, was eine Landung auslöst |
| `bcs.Airport.Enable <0\|1\|toggle> [Filter]` | Component aus- und einschalten |
| `bcs.Airport.Debug 1` | jede Bahn als Pfeil in Bahnrichtung mit Namen, Hauptbasis cyan, andere grün, Name orange mit Restzeit während des Cooldowns. Senkrechte Plätze: Pfeil entlang der Socket-Achse nach oben, Kreis am Boden, kurzer magenta Pfeil für die Ausrichtung |

Pro Instanz `bDrawDebug`, aus Blueprints `LogAirport()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Basen und Landebahnen einrichten](details/einrichtung.md) | Sockets in Blender und Unreal, Namen, Achse prüfen, Fehlersuche |
| [Zufällige Flüge](details/zufaellige-fluege.md) | Helikopter von Nebenbasen, Entfernung, Pause, Anzahl, Prüfliste |
| [Auslöser bei Landung](details/landung.md) | Funktionen anderer Klassen aufrufen, Ziele, Beispiele, Fehlersuche |
| [Flugzeug](../aircraft/README.md) | Flugphasen und Schalter |
| [Tower-Terminal](../terminal_content/details/tower.md) | Flüge planen und starten |

<details>
<summary>💡 Ideen für später</summary>

- Landung sperrt die Bahn ebenfalls, damit Start und Landung sich nicht kreuzen
- Länge pro Bahn aus einem zweiten Socket am Bahnende

</details>
