# 🛸 Drohnenkamera

> Kamera, die vom Schiff aufsteigt und es umkreist, mit Zoom oder im freien Flug in einem Bereich.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `drone_camera` | Scene Component | `DroneCameraComponent` | `DroneCamera` | ⚪ | `InputCore`, `EnhancedInput`, `AssetRegistry` |

⚪ Läuft nur auf dem eigenen Rechner.

## Was es macht

- **Start:** Bogen vom Startpunkt nach oben und hinten.
- **Orbit:** kreist um das Schiff, Zoom per Mausrad, dreht auf Wunsch mit dem Schiff.
- **Ruhiges Bild:** die Drohne folgt Kurs und Fahrt weich. Wackeln und Wellen des Schiffs kommen nicht im Bild an.
- **Freier Flug:** frei in drei Richtungen, begrenzt auf einen Quader relativ zum Schiff.
- **Überall startbar:** V geht zu Fuß, am Platz und aus einem Terminal (HELM-Knopf).

## So funktioniert es

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Off
    Off --> Launching: V / ToggleDrone
    Launching --> Orbit: nach LaunchTime
    Orbit --> Free: Tab
    Free --> Orbit: Tab
    Orbit --> Off: V
    Free --> Off: V
```

Die Lage der Komponente ist der Startpunkt. `DroneState` (Off, Launching, Orbit, Free) steht in den Ausgaben, HELM zeigt ihn an.

## Kompatible Presets

```mermaid
flowchart LR
    me((🛸 Drohnenkamera))
    me -- DroneState --> helm[🪟 Terminal-Inhalt<br/>HELM]
    helm -- "ToggleDrone, SwitchDroneMode" --> me
    crew[🧍 Spielfigur] -- V --> me
    sm[🚢 Schiffsbewegung] -. "am selben Schiff,<br/>Orbit folgt dem Kurs" .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class helm,crew partner
    class sm optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | HELM zeigt den Zustand und startet die Drohne per Knopf | nichts |
| [🧍 Spielfigur](../crew_character/README.md) | Kamera kehrt beim Landen zur Figur zurück | – |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | Orbit dreht mit dem Kurs | `bFollowShipYaw` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Start, Flug und Orbit** `dc_core` | ✓ | Startflug, Orbit mit Zoom, folgt dem Schiff geglättet. Gruppen *DroneToggle* (0, V) und *Drone* (4: Maus, Mausrad, Tab). Mit einem [Weltsystem](../world/README.md) wandern gemerkte Orte am Weltrand mit (`IBcsWorldShift`) |
| **Freier Modus** `dc_free` | ✓ | Fliegen im Quader. Gruppe *DroneFree* (5: WASD, Leertaste, Strg, Shift) |
| **Debug und Konsolenbefehle** `dc_debug` | ✓ | Startpunkt, Orbit, Bereich im Viewport. Misst Zittern. `LogDroneCamera`, `MeasureShake` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Startpunkt | Lage der Komponente | Viewport |
| Startflug länger | `LaunchTime` (3 s) | *Drone* |
| Mittelpunkt des Orbits | `OrbitPivotOffset` (0, 0, 1000) | *Drone › Orbit* |
| Abstand und Zoomgrenzen | `OrbitDistance` (12000), `MinDistance` (3000), `MaxDistance` (40000), `ZoomStep` | *Drone › Orbit* |
| Orbit dreht nicht mit | `bFollowShipYaw` aus | *Drone › Orbit* |
| nicht zu tief | `MinHeightAboveShip` (300 cm) | *Drone › Orbit* |
| Kurs weicher oder härter folgen | `FollowSmoothing` (0,5 s, 0 = dreht starr mit). Der Fahrt folgt die Drohne immer sofort | *Drone › Follow* |
| Auf und Ab der Wellen mehr oder weniger mitmachen | `HeightSmoothing` (2 s, 0 = starr am Schiff) | *Drone › Follow* |
| Bereich im freien Flug | `FreeAreaCenter` (0, 0, 4000), `FreeAreaExtent` (20000, 10000, 6000) | *Drone › Free* |
| schneller fliegen | `FreeSpeed` (3000 cm/s), `FreeBoostFactor` (3) | *Drone › Free* |
| V auch weit weg vom Schiff | `ActivationRange` (50000 cm, 0 = immer) | *Drone* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.DroneCamera.List` | Zustand, Abstand, Winkel |
| `bcs.DroneCamera.Toggle` | starten oder zurückholen |
| `bcs.DroneCamera.Mode` | Orbit oder frei |
| `bcs.DroneCamera.Zoom <Meter>` | Abstand im Orbit |
| `bcs.DroneCamera.Shake [Sekunden]` | misst, ob Schiff, Kamera oder Bildrate zittert ([auswerten](details/setup-shiptest.md#bild-zittert)) |
| `bcs.DroneCamera.Enable <0\|1>` | aus: Kamera kehrt zur Figur zurück |
| `bcs.DroneCamera.Input` / `.CreateInput` | aktive Gruppen / Assets anlegen |
| `bcs.DroneCamera.Debug 1` | Startpunkt, Orbit-Mittelpunkt und -Kreis, freier Bereich als Kasten |

Pro Instanz `bDrawDebug`, aus Blueprints `LogDroneCamera()` und `MeasureShake()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | Startpunkt am Heck, Tasten, Testablauf, Fehlersuche |

<details>
<summary>💡 Ideen für später</summary>

- Kollisionsprüfung im Orbit und im freien Flug.

</details>
