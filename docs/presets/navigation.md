# Preset: Navigation

Kurs, Wegpunkte und Warnungen. Bewegt das Schiff nicht selbst, sondern liefert die Information, die ein Antrieb oder eine KI braucht.

- **Standard-Grundtyp:** Actor Component
- **Multiplayer:** 🟢 ja. Wegpunkte, Kurs und Warnung werden auf dem Server berechnet und repliziert. Hinweis: `SetAutopilot` vom Client aus braucht einen Server-RPC.
- **Typische Leser:** Cockpit-Anzeige, Antrieb (Autopilot), KI

## Funktionen

| Baustein | Std. | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|
| **Wegpunkte** `n_way` | ✓ | `Waypoints` (Array), `AcceptRadius`, `CurrentWaypoint` | `AdvanceWaypoint`, `GetDistanceToWaypoint`, automatisches Weiterschalten bei Ankunft | `CurrentWaypoint`, `DistanceToWaypoint` |
| **Kurs** `n_head` | ✓ | | `GetHeading` (0 bis 360°) | `Heading` |
| **Autopilot** `n_auto` | | `bAutopilot` | `SetAutopilot`, Event `OnAutopilotChanged` | `bAutopilot` |
| **Kollisionswarnung** `n_warn` | | `WarnDistance`, `bCollisionWarning` | `CheckCollisionAhead` (Linetrace nach vorn) | `bCollisionWarning` |

## Zusammenspiel mit dem Antrieb

```mermaid
sequenceDiagram
    participant N as Navigation
    participant A as Antrieb
    participant D as Cockpit-Anzeige
    loop Tick
        N->>N: Distanz zum Wegpunkt
        alt Distanz < AcceptRadius
            N->>N: AdvanceWaypoint
        end
        N->>N: CheckCollisionAhead
        N-->>A: FNavigationData (Heading, Distance, Warnung)
        N-->>D: FNavigationData
        A->>A: Autopilot: Gashebel nach Distanz und Warnung
    end
```

## Ideen für später

- Wegpunkte als Actors im Level statt Vektoren (über Workspace-Analyse wählbar).
- Routen mit Schleifen, Hin und zurück, einmalig.
- Ankunftszeit (ETA) aus Geschwindigkeit des Antriebs.
- Mehrere Strahlen oder Sweep für die Kollisionswarnung, Ausweichrichtung vorschlagen.
- Sprungpunkte und Zonen (Sektor betreten, verlassen).
- Kompass- und Horizontdaten für Anzeigen (Pitch, Roll).
