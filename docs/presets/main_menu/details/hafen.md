# ⚓ Hauptmenü · Im Hafen anlegen

← [Hauptmenü und Speichern](../README.md) · [Alle Presets](../../README.md)

Entschieden wird **beim Speichern**. Im laufenden Spiel bewegt sich dabei nichts, erst der nächste Start findet das Schiff am Pier.

```mermaid
flowchart LR
    S[Speichern] --> V{"höchstens 6 kn?"}
    V -- nein --> O[Schiff bleibt,<br/>wo es ist]
    V -- ja --> T{"Actor mit Tag<br/>BcsBerth näher<br/>als 1000 m?"}
    T -- ja --> P[steht dort]
    T -- nein --> K{"Hafenstadt der<br/>lebendigen Welt?"}
    K -- ja --> Q[steht am Kai]
    K -- nein --> O

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,V,T,K,O,P,Q s
```

## Kai der Hafenstädte

Docks aus [Bauzonen](../../world/details/zonen-mit-typ.md#dock-mit-kran) zählen genauso.

| Frage | Antwort |
|---|---|
| Wo genau? | längs am Kai, 1,5 m Abstand, so nah wie möglich am Schiff |
| Welche Richtung? | der Bug zeigt zu der Seite, zu der er schon zeigte |
| Schiff länger als der Kai? | es liegt mittig davor. Ist es neben dem Kai zu flach, rückt es bis zu 30 m am Kai entlang oder bis zu 12 m weiter hinaus. Geht auch das nicht, bleibt es, wo es war |
| Boote am Kai? | verschwinden, solange das Schiff dort liegt |

## Eigener Liegeplatz

1. *Target Point* an die Mole, das Dock oder den Pier setzen, dorthin, wo die **Mitte des Schiffs** liegen soll.
2. Drehen: Der Pfeil zeigt zum Bug. Die Höhe ist egal.
3. Details › Actor › *Tags*: `BcsBerth`.

Der nächste zählt, und er geht vor dem Kai der Städte.

## Flaches Wasser am Kai

Die Hafenstädte machen Kai und Zufahrt von selbst [tief genug](../../../konzepte/lebendige-welt/orte-und-haefen.md#tiefes-wasser-am-kai). Das Folgende hilft nur noch an eigenen Liegeplätzen und mit einem älteren Weltsystem: Ein Schiff, das das Menü dorthin setzt, fährt über flachen Grund hinweg, bis es wieder tiefes Wasser hat.

| Frage | Antwort |
|---|---|
| Ab wann? | nach dem Laden am Liegeplatz und nach `DockShipNow` |
| Bis wann? | mehr als eine halbe Schiffslänge entfernt und nirgends mehr Grund unter dem Kiel |
| Und Land über Wasser? | hält das Schiff an. Rückwärts kommt es wieder weg |
| Was, wenn es beim Hinfahren aufläuft? | Das gehört zum Spiel. Gespeichert wird trotzdem die Höhe, in der es sonst schwimmt |

## Testen

| Befehl | Erwartung |
|---|---|
| `bcs.MainMenu.Debug 1` | grüne Kugel am nächsten Liegeplatz, Linie zum Bug |
| `bcs.MainMenu.List` | *berth found*, Entfernung, und ob Speichern das Schiff dorthin setzt |
| `bcs.MainMenu.Dock` | Schiff steht am Liegeplatz, alle an Bord kommen mit |

**Grenze:** An einem eigenen Liegeplatz prüft niemand die Wassertiefe. Ist es dort zu flach, hilft [`SetDeepWater`](../../world/details/gelaende.md#tiefes-wasser-für-häfen) des Weltsystems.
