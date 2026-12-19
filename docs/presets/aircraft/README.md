# ✈️ Flugzeug

> Flugzeug, das sichtbar von einem Flughafen zum anderen fliegt: Start, Steigflug, Reiseflug, Anflug, Landung.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `aircraft` | Actor | `Aircraft` | `Aircraft` | 🟡 | – |

🟡 Der Flug läuft auf dem Server, Clients sehen die replizierte Position. Phase und Flugplan werden nicht repliziert.

## Was es macht

- **Fünf Phasen:** Start auf der Bahn, Steigflug auf Reiseflughöhe, Reiseflug, Anflug, Landung mit Ausrollen. Geschwindigkeiten und Höhen einstellbar.
- **Gerade aufsetzen:** liest vor dem Anflug die Ziellandebahn neu ein und lenkt auf die verlängerte Bahnachse ein. Zu weit daneben: Durchstarten.
- **Ziel generisch:** Der Zielflughafen ist ein beliebiger Actor. Mit [Flughafen](../airport/README.md)-Component landet es auf einer Bahn, sonst am Actor.
- **Warenimport und -export:** startet auf Wunsch in der Luft oder fliegt weg, ohne zu landen.
- **Drei Wege zu starten:** [Tower-Terminal](../terminal_content/details/tower.md), Blueprint (`FlyFromTo`, `StartFlight`) oder *Route* im Details-Panel mit `bStartOnBeginPlay`.

## So funktioniert es

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Takeoff: Startbahn
    [*] --> Cruise: ohne Startflughafen
    Takeoff --> Climb: TakeoffSpeed
    Climb --> Cruise: Reiseflughöhe
    Cruise --> Approach: Sinkflug lohnt sich
    Cruise --> Departed: ohne Ziel, ExitDistance
    Approach --> Landing: Beginn Endanflug
    Landing --> Approach: zu weit daneben
    Landing --> Rollout: Aufsetzen
    Rollout --> Landed: steht
    Landed --> [*]
    Departed --> [*]
```

Der Endanflug beginnt `FinalApproachDistance` vor der Bahn auf dem Gleitpfad `GlideSlope`. Den Sinkflug dorthin plant es mit `DescentAngle`, alles kinematisch ohne Physik.

## Kompatible Presets

```mermaid
flowchart LR
    me((✈️ Flugzeug))
    ap[🛬 Flughafen] -- Landebahnen --> me
    tw[🪟 Terminal-Inhalt<br/>Tower] -- "spawnt,<br/>Flugplan" --> me
    me -. "Speed, Altitude, Phase" .-> any[Werteliste, Anzeigen]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ap,tw partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🛬 Flughafen](../airport/README.md) | Start- und Zielbahnen über `IBcsAirport` am Actor | `StartAirport`, `DestinationAirport` |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) *Tower* | spawnt das Flugzeug auf der Startbahn und übergibt den Flugplan über `IBcsAircraft` | `AircraftClass` im Tower |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Flugzeug: Flugphasen** `ac_core` | ✓ | `FlightRoot`, Schalter, Geschwindigkeiten, Höhen, Anflug, *Route*, `StartFlight`, `FlyFromTo`, `StartConfiguredFlight`, `AbortFlight`, `GetFlightPhase`, `PickRunway`, Events `OnFlightPhaseChanged`, `OnFlightFinished`, Ausgaben `Speed`, `Altitude`, `Phase` |
| **Flugzeug: Debug und Konsolenbefehle** `ac_debug` | ✓ | Phase, Steuerpunkt und Anflug im Viewport, `LogAircraft()`, Befehle unten, CVar `bcs.Aircraft.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| direkt zum Ziel-Actor statt auf die Bahn | `bAlignToRunway` aus | *Aircraft › Switches* |
| in der Luft starten (Warenimport) | `bNeedsStartAirport` aus | *Aircraft › Switches* |
| wegfliegen ohne Landung (Warenexport) | `bNeedsDestination` aus, `ExitDistance` (2000000 cm) | *Aircraft › Switches*, *› Route* |
| schneller oder langsamer | `TakeoffSpeed` (4000), `ClimbSpeed` (9000), `CruiseSpeed` (15000), `ApproachSpeed` (8000), `LandingSpeed` (4500) cm/s | *Aircraft › Speeds* |
| höher fliegen | `CruiseAltitude` (120000 cm über der höheren Bahn) | *Aircraft › Altitude* |
| steiler steigen oder sinken | `ClimbRate` (1500), `DescentRate` (1200) cm/s | *Aircraft › Altitude* |
| engere Kurven | `TurnRate` (20 °/s), Schräglage `MaxBankAngle` (30°) | *Aircraft › Turning* |
| längerer gerader Endanflug | `FinalApproachDistance` (300000 cm), `GlideSlope` (3°) | *Aircraft › Approach* |
| Flugzeug steht zu tief auf der Bahn | `GroundOffset` (0 cm) | *Aircraft › Altitude* |
| ohne Tower testen | `StartAirport`, `DestinationAirport`, `bStartOnBeginPlay` an | *Aircraft › Route* |
| nach der Landung stehen lassen | `bDestroyWhenDone` aus | *Aircraft › Route* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Aircraft.List [Filter]` | Phase, Geschwindigkeit, Höhe, Schalter, Start, Ziel, Steuerpunkt |
| `bcs.Aircraft.Fly <Ziel\|none> [Filter]` | startet von `StartAirport` zum ersten Actor mit dem Text im Namen, `none` = ohne Ziel |
| `bcs.Aircraft.Abort [Filter]` | hält das Flugzeug an |
| `bcs.Aircraft.Debug 1` | Phase und Werte über dem Flugzeug, gelbe Linie zum Steuerpunkt, oranger Beginn des Endanflugs, Bahnachse cyan |

Pro Instanz `bDrawDebug`, aus Blueprints `LogAircraft()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Flugphasen im Detail](details/flugphasen.md) | wann welche Phase beginnt, Durchstarten, Flugplan aus Blueprints, Fehlersuche |
| [Basen und Landebahnen einrichten](../airport/details/einrichtung.md) | Sockets, Namen, Achse |
| [Tower-Terminal](../terminal_content/details/tower.md) | Flüge planen und nacheinander starten |

<details>
<summary>💡 Ideen für später</summary>

- Warteschleife, wenn die Zielbahn belegt ist
- Phase und Flugplan replizieren

</details>
