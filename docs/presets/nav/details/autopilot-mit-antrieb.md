# 🧭 Navigation · Autopilot mit Antrieb

← [Navigation](../README.md) · [Antrieb](../../drive/README.md)

Die Navigation rechnet, der [Antrieb](../../drive/README.md) fährt. Verbunden werden beide über den allgemeinen Baustein *Werte lesen von …* im Antrieb.

```mermaid
sequenceDiagram
    participant N as 🧭 Navigation
    participant A as 🚀 Antrieb
    participant D as 🪟 Anzeige
    loop Tick
        N->>N: Abstand zum Wegpunkt
        alt Abstand < AcceptRadius
            N->>N: AdvanceWaypoint
        end
        N->>N: CheckCollisionAhead
        N-->>A: Data (Heading, Distance, Warnung)
        N-->>D: Data
        A->>A: Autopilot: Gashebel nach Abstand und Warnung
    end
```

## So verbindest du beide

| # | Schritt |
|:-:|---|
| 1 | Navigation mit *Autopilot* und *Kollisionswarnung* erzeugen |
| 2 | Antrieb mit *Werte lesen von …*, Quelle Navigation, Felder `DistanceToWaypoint`, `bAutopilot`, `bCollisionWarning` |
| 3 | im Blueprint des Antriebs bei `On<Quelle>DataReceived`: ist `bAutopilot` an, `SetThrottle` nach Abstand, bei Warnung 0 |
| 4 | testen: `bcs.Navigation.Add 100000 0 0`, `bcs.Navigation.Autopilot 1`, `bcs.Drive.List` |
