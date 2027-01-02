# 🧍 Spielfigur · Setup im ShipTest

← [Spielfigur](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** Level mit `BP_Ship` aus [Schiffsbewegung › Setup](../../ship_movement/details/setup-shiptest.md).

## 1. Figur und GameMode

| # | Was | Einstellung |
|:-:|---|---|
| 1 | *Blueprint Class* mit Elternklasse **CrewCharacter** | Name `BP_CrewCharacter`, nichts ändern |
| 2 | *Blueprint Class* **Game Mode Base** | Name `BP_ShipGameMode`, *Default Pawn Class* = `BP_CrewCharacter` |
| 3 | **World Settings** des Levels | *GameMode Override* = `BP_ShipGameMode` |
| 4 | `BP_Ship`, begehbare Meshes | *Component Tags* `CrewCollision`, siehe [Kollision](kollision.md) |
| 5 | **Player Start** | auf das Deck, etwa 1 m über dem Boden |

## 2. Tasten

| Taste | Wirkung |
|---|---|
| W A S D | laufen |
| Maus | umsehen |
| Leertaste | springen |
| Shift | sprinten |
| E | Platz übernehmen, wenn du darauf schaust |
| V | Drohne starten |

## 3. Testen

*Play* (*Selected Viewport*). Konsole mit `^` bzw. `` ` ``.

| Schritt | Erwartung |
|---|---|
| über das Deck laufen | stabil, kein Rutschen |
| `bcs.ShipMovement.Throttle 1`, `bcs.ShipMovement.Rudder 20` | Figur fährt mit, dreht mit, Kamera neigt sich leicht mit dem Deck |
| auf die Konsole schauen | Hinweis *[Interact] HELM* |
| `bcs.Crew.Debug 1` | Blickstrahl und Untergrund mit Geschwindigkeit |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Figur läuft nicht, `bcs.Crew.Input` zeigt keine Gruppe | GameMode nicht gesetzt, oder Enhanced Input nicht Standard (Project Settings › Input) |
| Figur fällt durch das Deck | Dem Mesh fehlt der Tag `CrewCollision`, oder es blockt keine Pawns. `bcs.Crew.Collision` zeigt es |
| Figur rutscht über das Deck | Deck zu schräg oder nicht Teil von `BP_Ship`. `bcs.Crew.Debug 1` zeigt den Untergrund |
| Figur schubst das Schiff weg | `bPushPhysicsObjects` ist an. Aus lassen |
| Schiff verliert nach einem Ruckler die Fahrt | Kapsel der Figur steht in der Physik. `bcs.Crew.List` muss *queries only* zeigen, sonst `bPushPhysicsObjects` aus |
| keine Tasten, Warnung *input assets … are missing* | nur ein Hinweis, Ersatz-Assets laufen. `bcs.Crew.CreateInput` |
