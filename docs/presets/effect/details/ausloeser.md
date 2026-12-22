# Effekt-Komponente · Auslöser

← [Effekt-Komponente](../README.md) · [Alle Presets](../../README.md)

Ein Auslöser in `Triggers` genügt, um eine Gruppe zu starten. Mit `bOwnTriggers` hat eine Gruppe ihre eigenen.

## Landebahn (`Type` Runway)

| `RunwayEvent` | Wann | Welche Bahn |
|---|---|---|
| Takeoff | Startlauf | Startbahn |
| Climb | abgehoben, Steigflug | Startbahn |
| Cruise | Reiseflug | Startbahn |
| Approach | Anflug | Landebahn |
| Landing | Endanflug auf der Bahnachse | Landebahn |
| Rollout | aufgesetzt, rollt aus | Landebahn |
| Landed | steht | Landebahn |
| Cooldown | Bahn nach einem Start gesperrt | gesperrte Bahn |

**Mehrere Phasen am Stück:** `UntilEvent` nennt die letzte Phase, z. B. `RunwayEvent` Landing und `UntilEvent` Rollout. Liegt sie vor `RunwayEvent`, zählt nur die eine Phase.

## Wert (`Type` Value)

| Feld | Bedeutung |
|---|---|
| `Value` | Ausgabe aus der Liste aller erzeugten Klassen |
| `Source` | nur Components, deren Name diesen Text enthält, z. B. `Front` |
| `SourceActorTag` | leer = eigener Actor, sonst der erste Actor mit diesem Tag |
| `Condition` | siehe unten |
| `CompareTo`, `CompareText` | Zahl, bei *Equals* wahlweise Text wie `Online` |

| `Condition` | Dauer |
|---|---|
| IsTrue, IsFalse, Above, Below, Equals | solange es zutrifft |
| Changes, Increases, Decreases | ein Moment |

| Beispiel | `Value` | `Condition` |
|---|---|---|
| Rauch, solange der Turm heiß ist | `Heat` | Above 0.8 |
| Effekt bei jedem Auslösen | `Ammo` | Decreases |
| Feuer nach dem Ausfall | `bDead` | IsTrue |

Klassen veröffentlichen ihre Werte alle 0,1 s (`DataInterval`). Mehrere Änderungen in dieser Zeit zählen als eine.

## Von Hand

| Aufruf | Wirkung |
|---|---|
| `TriggerGroup(Name)` | einmal auslösen |
| `StartGroup(Name)`, `EndGroup(Name)` | aktiv halten und beenden |
| `TriggerRunway(Socket)` | alle Gruppen dieser Landebahn |

Name leer (*None*) = alle Gruppen.
