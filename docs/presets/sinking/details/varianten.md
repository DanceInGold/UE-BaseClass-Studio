# 🌊 Sinken · Varianten

← [Sinken](../README.md) · [Alle Presets](../../README.md)

Jede Variante ist ein Eintrag in `Variants` (*Sinking › Variants*). Alle Anteile gelten für die ganze `SinkDuration`, eine kürzere Dauer spielt dasselbe nur schneller ab.

## Mitgeliefert

| `Name` | Was man sieht | `Weight` | `Roll` | `Pitch` | `SinkFrom` |
|---|---|:-:|:-:|:-:|:-:|
| `Capsize` | dreht sich kieloben, treibt kurz so und sinkt dann | 2 | 180° | −6° | 0,55 |
| `BowFirst` | Bug taucht ein, das Heck hebt sich aus dem Wasser | 1 | 14° | −50° | 0,45 |
| `SternFirst` | Heck taucht ein, der Bug steht steil nach oben | 1 | 10° | 60° | 0,45 |
| `OnSide` | legt sich auf die Seite und sinkt so | 1 | 88° | 12° | 0,5 |
| `Upright` | sackt fast gerade mit leichter Schlagseite weg | 1 | 7° | −4° | 0,25 |

`Capsize` kommt mit den Standardwerten also in 2 von 6 Fällen.

## Ablauf

```mermaid
flowchart LR
    A["0<br/>Treffer"] --> B["bis SinkFrom<br/>sackt nur leicht ab,<br/>schaukelt, läuft aus"]
    B --> C["ab SinkFrom<br/>sinkt immer schneller"]
    C --> D["1<br/>höchster Punkt liegt<br/>SunkDepth unter Wasser"]
    R["RollFrom bis RollTo:<br/>kippt zur Seite"] -.-> B
    P["PitchFrom bis PitchTo:<br/>Bug oder Heck taucht ein"] -.-> C

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D,R,P s
```

Das Schiff dreht sich um seine Wasserlinie mittschiffs. Wie tief es muss, rechnet die Komponente aus der Größe aller Meshes aus.

## Eigene Variante

| Feld | Bedeutung |
|---|---|
| `Name` | für `FixedVariant`, `StartSinking` und die Konsole |
| `Weight` | wie oft im Vergleich zu den anderen, 0 = nie zufällig |
| `Roll` | Rollwinkel am Ende, 90° = auf der Seite, 180° = kieloben. Die Seite ist immer Zufall |
| `RollFrom`, `RollTo` | Anteil der Zeit, in dem es rollt |
| `Pitch` | unter 0 Bug voraus, über 0 Heck voraus |
| `PitchFrom`, `PitchTo` | Anteil der Zeit, in dem es kippt |
| `SinkFrom` | bis dahin schwimmt es fast noch |

Zum Einstellen: `bcs.Sinking.Start <Name> 20`, ansehen, `bcs.Sinking.Refloat`, ändern.
