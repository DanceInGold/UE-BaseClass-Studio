# 🪑 Terminal-Platz · Setup im ShipTest

← [Terminal-Platz](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** `BP_Ship` mit `Console` aus dem [Beispielprojekt](../../_gemeinsam/beispielprojekt-shiptest.md), [Schiffsbewegung](../../ship_movement/details/setup-shiptest.md) eingebaut.

## 1. Platz HELM anlegen

1. *Add* > `TerminalStationComponent`, unter `Console` hängen, in `HELM` umbenennen.
2. **Lage = Kameraposition:** dort, wo die Augen des Steuermanns sind, etwa 60 cm hinter dem Pult und 170 cm über dem Boden. Roter Pfeil (X) nach vorn aus dem Fenster.
3. Details-Panel:

| Einstellung | Wert | Warum |
|---|---|---|
| `StationName` | `HELM` | erscheint im Hinweis *[Interact] HELM* |
| `bPossessable` | an | |
| `InteractionRadius` | 200 | so nah musst du mit dem Blick an die Kameraposition |
| `TransitionTime` | 0,8 s | Kamerafahrt in den Platz |
| `ControlFilter` | `ShipMovement` | leer geht auch: dann bekommt jede steuerbare Komponente die Tasten |
| `ExitOffset` | (-80, 0, -70) | bevorzugte Stelle beim Aussteigen, relativ zur Kamera |

## 2. Testen

Die Spielfigur muss schon stehen: [Spielfigur › Setup](../../crew_character/details/setup-shiptest.md).

| Schritt | Erwartung |
|---|---|
| zur Brücke gehen, auf die Konsole schauen | Hinweis *[Interact] HELM* oben links |
| **E** | Kamera fährt in 0,8 s an HELM, die Figur verschwindet |
| Maus | umsehen, 70° zur Seite, 45° hoch und runter |
| **W** halten, **D** antippen | Schiff nimmt Fahrt auf und dreht, Kamera dreht und neigt sich mit |
| **Alt** | Kamera steht, Mauszeiger in der Bildmitte. Nochmal Alt: zurück |
| **E** bei voller Fahrt | Figur steht hinter dem Pult auf dem Boden, nicht in der Wand |
| **X** | Alle Maschinen stopp |

| Taste an HELM | Wirkung |
|---|---|
| W / S | Fahrhebel vor / zurück |
| D / A | Ruder steuerbord / backbord |
| R | Ruder mittschiffs |
| X | Alle Maschinen stopp |
| Alt (links) | Mauszeiger an oder aus |
| Mausrad | Sicht zoomen ([mehr](zoom.md)) |
| F | Kamera oder Turm mit der Maus steuern ([mehr](maussteuerung.md)) |
| E | aussteigen |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| kein Hinweis *[Interact] HELM* | Blick nicht nah genug an der Kameraposition: `bcs.TerminalStation.Debug 1` zeigt die Kugel. `InteractionRadius` größer oder Komponente näher ans Pult. Oder `bPossessable` aus |
| an HELM bewegt sich das Schiff nicht | `ControlFilter` passt nicht zum Komponentennamen. Leer lassen. `bcs.ShipMovement.List` zeigt, ob gesteuert wird |
| Figur steht nach dem Aussteigen woanders | `bcs.TerminalStation.ExitTest HELM` mit `Debug 1` zeigt die Stelle. `ExitOffset` auf eine freie Stelle hinter dem Pult |
| Alt tut nichts | [Mauszeiger › Fehlersuche](mauszeiger.md#wenn-etwas-nicht-klappt) |
