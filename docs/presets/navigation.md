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
| **Debug und Konsolenbefehle** `n_debug` | ✓ | `bDrawDebug` | `LogNavigation`, Konsolenbefehle `bcs.<Kurzname>.*` | ersetzt die allgemeine Debug-Anzeige. Nicht in Shipping-Builds |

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

## Debuggen und Testen zur Laufzeit

Mit `n_debug` (Standard an) lässt sich die Navigation im laufenden Spiel über die Konsole prüfen. Bei `NavigationComponent` ist der Kurzname `Navigation`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.Navigation.List [Filter]` | schreibt den Zustand ins Output Log: Systemzustand, alle Wegpunkte mit dem aktuellen, Abstand, Kurs, Autopilot, Kollisionswarnung |
| `bcs.Navigation.Next [Filter]` | schaltet zum nächsten Wegpunkt (mit *Wegpunkte*) |
| `bcs.Navigation.Add <X> <Y> <Z> [Filter]` | hängt einen Wegpunkt in Weltkoordinaten (cm) an (mit *Wegpunkte*) |
| `bcs.Navigation.Clear [Filter]` | löscht alle Wegpunkte (mit *Wegpunkte*) |
| `bcs.Navigation.Autopilot <0\|1> [Filter]` | schaltet den Autopilot (mit *Autopilot*) |
| `bcs.Navigation.State <Offline\|Online\|Damaged> [Filter]` | setzt den Systemzustand (mit *Zustand und Event*) |
| `bcs.Navigation.Debug 1` | zeichnet für alle die Wegpunkte (aktueller grün) mit Verbindungslinien, die Linie zum aktuellen Wegpunkt, den Kollisionsstrahl (rot bei Warnung) und darüber Kurs und Autopilot. `0` schaltet ab |

Pro Instanz gibt es die Anzeige über `bDrawDebug` und das Loggen aus Blueprints über `LogNavigation`. Nicht in Shipping-Builds. Befehle wirken dort, wo die Wegpunkte gerechnet werden (Server bzw. Standalone).

## Ideen für später

- Wegpunkte als Actors im Level statt Vektoren (über Workspace-Analyse wählbar).
- Routen mit Schleifen, Hin und zurück, einmalig.
- Ankunftszeit (ETA) aus Geschwindigkeit des Antriebs.
- Mehrere Strahlen oder Sweep für die Kollisionswarnung, Ausweichrichtung vorschlagen.
- Sprungpunkte und Zonen (Sektor betreten, verlassen).
- Kompass- und Horizontdaten für Anzeigen (Pitch, Roll).
