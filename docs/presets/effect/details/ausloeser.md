# Effekt-Komponente · Auslöser

← [Effekt-Komponente](../README.md) · [Alle Presets](../../README.md)

Ein Auslöser in `Triggers` genügt, um eine Gruppe zu starten. Mit `bOwnTriggers` hat eine Gruppe ihre eigenen.

## Kein Auslöser

| Einstellung | Wirkung |
|---|---|
| `Triggers` leer | alle Gruppen ohne eigene Auslöser starten bei *Begin Play* und bleiben aktiv, solange der Actor existiert |
| `Triggers` und `Groups` leer | die Effekte spielen an der Komponente selbst, auch ohne Mesh |
| nur eine Gruppe soll sofort starten | in der Gruppe `bOwnTriggers` an, Liste leer lassen |
| `Type` **Manual** | startet **nicht** von selbst, nur per Funktion oder Konsole |

`StartDelay` zählt ab *Begin Play*. Ein Effekt mit Laufzeit 0 läuft durch, einer mit eigener Laufzeit spielt einmal. Klappen öffnen sich und bleiben offen.

## Landebahn (`Type` Runway)

| `RunwayEvent` | Wann | Welche Bahn |
|---|---|---|
| Selected | im Terminal gewählt, wartet auf den Start | gewählte Bahn |
| Takeoff | Start: Startlauf, ohne Startlauf die erste Etappe | Startbahn |
| Climb | abgehoben, Steigflug | Startbahn |
| Cruise | Reiseflug | Startbahn |
| Approach | Anflug | Landebahn |
| Landing | Endanflug auf der Bahnachse | Landebahn |
| Rollout | aufgesetzt, rollt aus | Landebahn |
| Landed | steht | Landebahn |
| Cooldown | Bahn nach einem Start gesperrt | gesperrte Bahn |

### Schon vor dem Start (`Selected`)

```mermaid
flowchart LR
    K["Klick auf die Bahn<br/>im Tower-Raster"] --> S["Selected<br/>aktiv"] -- Flugzeug startet --> T["Takeoff<br/>aktiv"]
    S -- "zweiter Klick" --> E["vorbei, Klappe schließt"]
```

| Aufbau | Einstellung |
|---|---|
| Klappe von der Auswahl bis zum Ende des Startlaufs offen | zwei Auslöser: *Selected* und *Takeoff*. Die Gruppe bleibt dazwischen aktiv |
| Ende von *Selected* | sofort beim Start oder beim Abwählen. Danach hält nur noch *Takeoff* bis `UntilEvent` die Klappe offen, dann `HoldTime` und Schließen |
| Dampf nur bei der Auswahl | Gruppe mit `bOwnTriggers`, nur *Selected* |
| Bahn zählt als gewählt | im Raster angeklickt oder mit wartendem Flug in der Warteschlange, auch in der Ansicht *Full*. Endet mit dem Start, egal wer das Flugzeug startet |
| ohne Terminal | `SelectRunway(Airport, Socket, bSelect)` an der Flughafen-Komponente, Konsole `bcs.Airport.Select Runway_10 1` |

Mit beiden Auslösern spielen Effekte mit eigener Laufzeit zweimal: bei der Auswahl und beim Start.

### Das Flugzeug startet, aber nichts passiert

Bei jedem Start steht eine Zeile im Output Log, auch ohne Debug:

| Ende der Zeile *… starts from …* | Abhilfe |
|---|---|
| `groups Ost` | ausgelöst. Effekt oder Klappe prüfen: `bcs.Effect.List` |
| `Ost (has NO Takeoff trigger)` | in `Triggers` einen Eintrag *Runway*, *Takeoff* anlegen. Bei `bOwnTriggers` in der Gruppe |
| `no group has this runway` | Bahn in `Runways` einer Gruppe aufnehmen |
| `not a runway of this mesh, it lies on …` | Komponente unter das genannte Mesh hängen |
| `it reports no start runway` | Flugzeug startet ohne Bahn, `bNeedsStartAirport` und Flugplan prüfen |
| keine Zeile | Flugzeug-Klasse ist nicht aus dem Preset, oder es startet auf dem Server und du siehst einen Client |

### Mehrere Phasen am Stück

`UntilEvent` nennt die letzte Phase, z. B. `RunwayEvent` Landing und `UntilEvent` Rollout. Liegt sie vor `RunwayEvent`, zählt nur die eine Phase.

## Wert (`Type` Value)

| Feld | Bedeutung |
|---|---|
| `Value` | Ausgabe aus der Liste aller erzeugten Klassen |
| `Source` | nur Components, deren Name diesen Text enthält, z. B. `Front` |
| `SourceActorTag` | leer = eigener Actor, sonst die Actors mit diesem Tag: der eigene zuerst, dann nach Name. Der erste mit dem Wert zählt |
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
| `TriggerGroup(Name)` | einmal auslösen. Damit die Gruppe nicht schon mit dem Actor startet: ein Auslöser mit `Type` Manual |
| `StartGroup(Name)`, `EndGroup(Name)` | aktiv halten und beenden |
| `TriggerRunway(Socket)` | alle Gruppen dieser Landebahn |

Name leer (*None*) = alle Gruppen.
