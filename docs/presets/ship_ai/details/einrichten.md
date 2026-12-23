# 🧠 Schiffs-KI · Einrichten und testen

← [KI für Schiffe](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** ein Level mit [Weltsystem](../../world/details/einrichten.md) und dem eigenen Schiff.

## 1. Klassen erzeugen

| Schritt | Wo |
|---|---|
| Klasse mit Preset **KI für Schiffe** anlegen, Name `ShipAIComponent` | App |
| Alle Klassen schreiben, auch die **Schiffsbewegung**. Die KI braucht deren neuen Stand | App bei laufendem Editor. Baut das Projekt nicht, `pnpm bcs generate <projekt>.bcsproj` |
| Bauen, Editor öffnen | IDE |

## 2. Gegner bauen

Am schnellsten: den Blueprint des eigenen Schiffs duplizieren und alles entfernen, was der Gegner nicht braucht (Plätze, Terminals, Spielfigur).

| Komponente | Wofür | Muss |
|---|---|:-:|
| Rumpf als Root, Bug nach +X, *Simulate Physics* an | schwimmt | ✓ |
| [Buoyancy](../../world/details/ozean-buoyancy.md) mit Pontoons | hält das Schiff im Wasser | ✓ |
| `ShipMovementComponent` | fährt | ✓ |
| `ShipAIComponent` | entscheidet | ✓ |
| `HealthComponent` | Flucht und Zerstörung | – |

Name im Folgenden: `BP_Enemy`.

## 3. Verhalten wählen

An der `ShipAIComponent` unter *AI › Behavior* ein `Profile` wählen. Für weitere Gegnerarten `BP_Enemy` als Elternklasse nehmen und nur diese Werte ändern, siehe [Verhalten](verhalten.md).

## 4. Prüfliste

`BP_Enemy` in den `SpawnClasses` von `BP_Spawner` eintragen, dann auf offener See spielen.

| Schritt | Erwartung |
|---|---|
| `bcs.Spawner.Spawn 1`, `bcs.ShipAI.Debug 1` | ein Schiff, darüber Zustand, Ziel und Kurs |
| warten | *Approach*: es kommt näher |
| bei 800 m | *Engage*: es umkreist das Ziel mit der Breitseite |
| `bcs.ShipAI.Health 0.1` | *Flee*: es dreht ab |
| `bcs.ShipAI.Health Auto` | kommt nach der Flucht zurück, sobald es das Schiff bemerkt |
| `bcs.ShipAI.Profile Timid` | bleibt etwa 4,5 km entfernt |
| `bcs.ShipAI.Profile Attacker`, dann `bcs.Spawner.Spawn 4` | mehrere umkreisen das Ziel, ohne sich zu rammen |
| `bcs.WorldSystem.Goto 36.12 -5.32` (Gibraltar), `bcs.Spawner.Spawn 3`, `bcs.ShipAI.Debug 2` | Küste als rote und orange Punkte, keines läuft auf Grund |
| dort `bcs.ShipAI.GoTo 36.12 -5.40` | fährt um die Landspitze herum |
| `bcs.WorldSystem.Goto -17 179.99`, `bcs.Spawner.Spawn 2` | kommen auch über 180° den kurzen Weg |
| `stat unit` mit 1 und mit 5 Gegnern | `Game` steigt vor allem durch Physik und Buoyancy, die KI rechnet höchstens ein Schiff pro Bild gründlich |

## 5. Gegner sollen auslösen

1. Das [Turmsystem](../../turret/README.md) mit seinen Meshes aus dem eigenen Schiff in den Blueprint des Gegners kopieren.
2. Dort `bUsedByAI` unter *Turret › AI* **an**. Alle anderen Einstellungen bleiben.
3. An den Lebenspunkten des Gegners `bBelongsToAI` unter *Health › AI* **an**, damit deine Treffer ihn Lebenspunkte kosten.

Ein Erfassungssystem, Tags oder Reichweiten sind nicht mehr nötig. Treffer kosten dein Schiff [Lebenspunkte](../../health/README.md), Einzelheiten in [Turm für die KI](../../turret/details/ki.md).

## Wenn etwas nicht klappt

`bcs.ShipAI.List` nennt fast immer den Grund.

| Problem | Ursache und Abhilfe |
|---|---|
| fährt gar nicht | keine Schiffsbewegung am selben Actor oder ihr alter Stand: Klasse neu schreiben und bauen |
| fährt an Land | kein Weltsystem im Level, oder die Insel ist selbst gebaut und steht nicht auf der Karte |
| bleibt auf *Patrol* | Ziel weiter weg als `NoticeDistance`, `TargetSource` auf *None*, oder auf *Detection* ohne passenden Tag und Reichweite |
| flieht nie | keine Lebenspunkte am Actor oder `FleeBelowHealth` ist 0. Mit `bcs.ShipAI.Health 0.1` prüfen |
| flieht sofort | `FleeBelowHealth` ist 1 |
| löst nicht aus | `bcs.Turret.List` nennt den Grund, siehe [Turm für die KI](../../turret/details/ki.md#wenn-etwas-nicht-klappt) |
| fährt große Umwege | enges Gewässer: `ShoreDistance` kleiner. `bcs.ShipAI.Debug 2` zeigt, was die KI für Land hält |
| pendelt oder schlingert | Schiff dreht viel träger als `TurningCircleDiameter` sagt, siehe [Fahrmodell](../../ship_movement/details/fahrmodell.md) |
| verschwindet auf der Flucht | der Spawner räumt ab `RemoveDistance` (30 km) oder nach dem Verlassen der Zone auf |
