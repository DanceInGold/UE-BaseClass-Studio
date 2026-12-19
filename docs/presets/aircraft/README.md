# ✈️ Flugzeug

> Flugzeug, das sichtbar von einem Flughafen zum anderen fliegt: Start, Steigflug, Reiseflug, Anflug, Landung.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `aircraft` | Actor | `Aircraft` | `Aircraft` | 🟡 | – |

🟡 Der Flug läuft auf dem Server, Clients sehen die replizierte Position. Phase und Flugplan werden nicht repliziert.

## Was es macht

- **Sieben Etappen:** Startlauf, Anfangssteigflug geradeaus, Steigflug, Reiseflug, Sinkflug, Endanflug, Ausrollen.
- **Flugprofil als Graph:** Länge, Höhe und Geschwindigkeit jeder Etappe stellst du in der App im Graphen ein. Die Werte werden die Standardwerte der Klasse, Feinheiten im Details-Panel.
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
    Takeoff --> InitialClimb: TakeoffRoll
    InitialClimb --> Climb: InitialClimbDistance
    Climb --> Cruise: ClimbDistance
    Climb --> Approach: kurze Strecke
    Cruise --> Approach: DescentDistance vor dem Endanflug
    Cruise --> Departed: ohne Ziel, ExitDistance
    Approach --> Landing: Beginn Endanflug
    Landing --> Approach: zu weit daneben
    Landing --> Rollout: Aufsetzen
    Rollout --> Landed: steht
    Landed --> [*]
    Departed --> [*]
```

```mermaid
flowchart LR
    S[Startlauf] --> I[Anfangssteigflug<br/>geradeaus] --> C[Steigflug] --> R[Reiseflug<br/>Rest der Strecke] --> D[Sinkflug] --> F[Endanflug<br/>auf der Bahnachse] --> O[Ausrollen]
```

Der Anfangssteigflug folgt dem Kurs beim Abheben, unabhängig von Bahn und Ziel. Alles kinematisch ohne Physik, Details in [Flugprofil](details/flugprofil.md).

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
| **Flugzeug: Flugphasen** `ac_core` | ✓ | Graph *Flugprofil* in der App, `FlightRoot`, Schalter, *Profile*, *Limits*, *Route*, `StartFlight`, `FlyFromTo`, `StartConfiguredFlight`, `AbortFlight`, `GetFlightPhase`, `PickRunway`, Events `OnFlightPhaseChanged`, `OnFlightFinished`, Ausgaben `Speed`, `Altitude`, `Phase` |
| **Flugzeug: Debug und Konsolenbefehle** `ac_debug` | ✓ | Phase, Steuerpunkt und Anflug im Viewport, `LogAircraft()`, Befehle unten, CVar `bcs.Aircraft.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| direkt zum Ziel-Actor statt auf die Bahn | `bAlignToRunway` aus | *Aircraft › Switches* |
| in der Luft starten (Warenimport) | `bNeedsStartAirport` aus | *Aircraft › Switches* |
| wegfliegen ohne Landung (Warenexport) | `bNeedsDestination` aus, `ExitDistance` (2000000 cm) | *Aircraft › Switches*, *› Route* |
| Etappen, Höhen und Tempo auf einen Blick | Graph *Flugprofil* in der App, Schritt *Funktionen* | App |
| Startlauf | `TakeoffRoll` (80000 cm), `TakeoffSpeed` (4000 cm/s) | *Aircraft › Profile* |
| geradeaus steigen nach dem Abheben | `InitialClimbDistance` (150000 cm), `InitialClimbHeight` (10000 cm) | *Aircraft › Profile* |
| Steigflug | `ClimbDistance` (800000 cm), `ClimbSpeed` (9000 cm/s) | *Aircraft › Profile* |
| höher oder schneller reisen | `CruiseAltitude` (120000 cm über der höheren Bahn), `CruiseSpeed` (15000 cm/s) | *Aircraft › Profile* |
| früher oder später sinken | `DescentDistance` (1000000 cm) | *Aircraft › Profile* |
| längerer gerader Endanflug | `FinalApproachDistance` (300000 cm), `FinalApproachHeight` (15000 cm), `ApproachSpeed` (7000 cm/s) | *Aircraft › Profile* |
| Landung und Ausrollen | `LandingSpeed` (4500 cm/s), `RolloutDistance` (100000 cm) | *Aircraft › Profile* |
| Grenzen beim Steigen und Sinken | `ClimbRate` (3000), `DescentRate` (2500) cm/s, `AirAcceleration` (1500 cm/s²) | *Aircraft › Limits* |
| engere Kurven | `TurnRate` (20 °/s), Schräglage `MaxBankAngle` (30°) | *Aircraft › Limits* |
| Flugzeug steht zu tief auf der Bahn | `GroundOffset` (0 cm) | *Aircraft › Limits* |
| Durchstarten | `TouchdownTolerance` (3000 cm), `MaxGoArounds` (2) | *Aircraft › Limits* |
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
| [Flugprofil im Graphen](details/flugprofil.md) | Etappen, Pins, Standardwerte übernehmen |
| [Flugphasen im Detail](details/flugphasen.md) | wann welche Phase beginnt, Durchstarten, Flugplan aus Blueprints, Fehlersuche |
| [Basen und Landebahnen einrichten](../airport/details/einrichtung.md) | Sockets, Namen, Achse |
| [Tower-Terminal](../terminal_content/details/tower.md) | Flüge planen und nacheinander starten |

<details>
<summary>💡 Ideen für später</summary>

- Warteschleife, wenn die Zielbahn belegt ist
- Phase und Flugplan replizieren

</details>
