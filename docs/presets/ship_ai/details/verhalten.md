# 🧠 Schiffs-KI · Verhalten

← [KI für Schiffe](../README.md) · [Alle Presets](../../README.md)

## Die vier Profile

`Profile` wählen füllt die Werte unter `Behavior`. Wer danach einen Wert ändert, hat *Custom*, die übrigen bleiben stehen.

| Wert | Attacker | Cautious | Timid | Patrol |
|---|--:|--:|--:|--:|
| | *Angreifer* | *Vorsichtig* | *Ängstlich* | *Patrouille* |
| `NoticeDistance`: bemerkt ab | 8 km | 8 km | 8 km | 2 km |
| `CombatDistance`: kommt so nah | 800 m | 2,5 km | 4,5 km | 1 km |
| `FleeBelowHealth`: flieht unter | 15 % | 50 % | 90 % | 35 % |
| `FleeDistance`: fühlt sich sicher ab | 10 km | 10 km | 15 km | 10 km |
| `PatrolSpeed`: Fahrt auf Patrouille | 50 % | 50 % | 50 % | 40 % |
| `ApproachSpeed`: beim Annähern | 100 % | 100 % | 100 % | 80 % |
| `CombatSpeed`: am Ziel | 70 % | 70 % | 90 % | 70 % |

Im Details-Panel stehen Entfernungen in cm: 1 km = 100.000.

## Eigene Gegnerklassen

Pro Gegnerart ein Blueprint, jeder mit eigenen Werten. Ein [Spawner](../../spawner/README.md) mischt sie über `Weight`.

| Beispiel | Profil | Geändert |
|---|---|---|
| Schnellboot | Attacker | `CombatDistance` 40.000, an der Schiffsbewegung `MaxSpeedKnots` 45 und `TurningCircleDiameter` 300 |
| Schweres Schiff | Attacker | `FleeBelowHealth` 0 |
| Aufklärer | Timid | `NoticeDistance` 1.200.000 |
| Handelsschiff | Patrol | `TargetSource` *None* |

## Mit Turm

Hat das Schiff einen Turm mit `bUsedByAI`, kommt es bis auf drei Viertel von dessen Reichweite heran, wenn `CombatDistance` weiter draußen liegt.

| Reichweite des Turms | Attacker | Cautious | Patrol | Timid |
|---|--:|--:|--:|--:|
| 800 m (`AIMinRange`) | 600 m | 600 m | 600 m | 4,5 km |
| 2 km | 800 m | 1,5 km | 1 km | 4,5 km |
| unbegrenzt | 800 m | 2,5 km | 1 km | 4,5 km |

*Timid* bleibt immer fern und löst nur aus, wenn du ihm nahe kommst. Mit `bCloseInToTurretRange` aus gilt für alle nur `CombatDistance`.

## Im Einzelnen

| Lage | Was die KI tut |
|---|---|
| Treffer | bemerkt Ziele 60 s lang dreimal so weit |
| Ziel fährt weg | gibt auf, wenn es ein Drittel weiter weg ist als `NoticeDistance` |
| Flucht geschafft | der sichere Ort ist das neue Zuhause. Zurück in den Kampf erst mit 10 % mehr Leben |
| Ziel an Land oder unerreichbar | fährt so nah heran, wie es geht |
| Spieler übernimmt das Schiff | die KI pausiert ohne Ziel, bis er es wieder loslässt. Ihre Türme lösen so lange nicht aus und gehen in Ruhelage |
| KI abgeschaltet (`SetComponentEnabled`, `bcs.ShipAI.Enable 0`) | Maschine stopp, kein Ziel, Türme wie oben |
| Schiff zerstört (`bDead`) | Maschine stopp, kein Ziel mehr. Türme mit `bUsedByAI` bleiben stehen und lösen nicht mehr aus. Nach einer Reparatur geht alles weiter |

## Woher das Ziel kommt

| `TargetSource` | Ziel |
|---|---|
| *Automatic* | Auswahl des Erfassungssystems am selben Actor. Ist sie leer oder selbst ein Schiff der KI, das Schiff des Spielers |
| *Player ship* | Schiff des Spielers, wie das Weltsystem es kennt |
| *Detection* | nur die Auswahl des Erfassungssystems, auch andere Schiffe der KI |
| *None* | keines, außer über `SetTarget` |

## Befehle aus Blueprints

| Ich will … | Knoten |
|---|---|
| es irgendwo hinschicken | `MoveTo`, danach `OnArrived` |
| ein Gebiet bewachen lassen | `SetHome` |
| es auf einen bestimmten Actor hetzen | `SetTarget`, zurück mit `ClearTarget` |
| auf den Wechsel reagieren, z. B. mit einem Funkspruch | `OnAIStateChanged` |
| es nach einer Weile mutiger machen | `SetProfile` |

## Was sie sieht und was nicht

```mermaid
flowchart LR
    K["Seekarte<br/>96 × 96 Felder je 100 m"] --> W{Gerader Weg<br/>frei?}
    W -- ja --> S[Kurs halten]
    W -- nein --> U["Weg um Land<br/>höchstens alle 5 s"] --> S
    S --> N{Zu nah für<br/>Drehkreis und Bremsweg?}
    N -- nein --> S
    N -- ja --> R["Hart abdrehen,<br/>volle Kraft zurück"] --> S

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class K,W,S,U,N,R s
```

| Grenze | Bedeutung |
|---|---|
| keine Wassertiefen | Die Karte kennt nur Küsten. Darum hält die KI Abstand, statt Untiefen zu kennen |
| Durchfahrten unter etwa 300 m | gelten als geschlossen. Mit kleinerer `ChartRange` werden schmalere gesehen |
| selbst gebaute Inseln und Molen | stehen nicht auf der Karte, die KI sieht sie nicht |
| Gebiete mit grober Karte | das Gelände kann bis etwa 200 m von der Karte abweichen, dort `ShoreDistance` höher |
| mit voller Fahrt dicht vor Land gesetzt | Mit den Standardwerten der Schiffsbewegung reichen etwa 600 m zum Abdrehen, aus dem Stand 300 m |
