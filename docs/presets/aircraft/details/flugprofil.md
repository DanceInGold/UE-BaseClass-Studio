# Flugprofil im Graphen

[← Flugzeug](../README.md)

Im Schritt *Funktionen* zeigt die App beim Baustein *Flugzeug: Flugphasen* den Graphen **Flugprofil**. Er ersetzt die vielen Einzelwerte, die Felder im Details-Panel bleiben für Feinheiten.

## Aufbau

| Bereich | Was du ziehst | Wert |
|---|---|---|
| unten: Balken | Pin rechts (vor dem Reiseflug) oder links (danach) | Länge der Etappe |
| Mitte: Tempo | Punkt hoch oder runter | Geschwindigkeit am Etappenwechsel |
| oben: Höhe | Punkt hoch oder runter | Höhe am Etappenwechsel |
| Tabelle darunter | Zahl eintippen | genaue Werte in m und m/s, daneben Steig- und Sinkwinkel |

```mermaid
flowchart LR
    S[Start<br/>TakeoffRoll] --> I[Anfangssteigflug<br/>InitialClimbDistance] --> C[Steigflug<br/>ClimbDistance] --> R[Reiseflug<br/>Rest] --> D[Sinkflug<br/>DescentDistance] --> F[Endanflug<br/>FinalApproachDistance] --> O[Ausrollen<br/>RolloutDistance]
```

Der Reiseflug hat keine feste Länge: Er füllt die Strecke zwischen Steigflug und Sinkflug. Zwischen zwei Punkten ändern sich Höhe und Tempo gleichmäßig.

## Werte auf 0

Jeder Wert darf 0 sein, im Graphen und im Details-Panel. Das Flugzeug macht dann genau das, auch wenn es seltsam aussieht.

| Wert 0 | Folge |
|---|---|
| Länge einer Etappe | Etappe fällt weg, Höhe springt so schnell, wie `ClimbRate` bzw. `DescentRate` erlauben |
| `TakeoffRoll` | hebt sofort mit `TakeoffSpeed` ab |
| `RolloutDistance` | steht beim Aufsetzen sofort |
| eine Geschwindigkeit | bleibt in dieser Etappe stehen, auch in der Luft |
| `ClimbRate`, `DescentRate` | steigt bzw. sinkt nicht |
| `TurnRate` | dreht nicht |
| `AirAcceleration` | keine Grenze, Tempo wechselt sofort |

## Werte in bestehende Klassen übernehmen

| Schritt | Wo |
|---|---|
| 1. Werte im Graphen einstellen | App, *Funktionen* |
| 2. Klasse neu schreiben, Projekt kompilieren | App, *Schreiben* |
| 3. Im Blueprint des Flugzeugs bei *Aircraft › Profile* den gelben Pfeil **Reset to default** klicken | Details-Panel |

Werte, die im Blueprint geändert sind, überschreiben den Graphen. Nach dem Zurücksetzen gilt wieder der Graph.

## Fehlersuche

| Problem | Prüfen |
|---|---|
| Blueprint fliegt nicht wie der Graph | Werte unter *Aircraft › Profile* auf Standard zurücksetzen |
| Reiseflug-Balken lässt sich nicht kleiner ziehen | Mindestbreite: erst eine andere Etappe kürzen |
| Kurve flacher als im Graphen | `ClimbRate` oder `DescentRate` begrenzt, unter *Aircraft › Limits* erhöhen |
