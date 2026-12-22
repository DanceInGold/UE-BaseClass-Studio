# Effekt-Komponente · Beispiel Flughafen

← [Effekt-Komponente](../README.md) · [Alle Presets](../../README.md)

**Ziel:** Beim Start öffnet sich eine Klappe, dann kommt Dampf, kurz darauf Wasser. Vier Landebahnen, zwei Orte, dieselben Effekte.

**Voraussetzung:** Flughafen mit Landebahnen und ein Flugzeug, siehe [Flugverkehr einrichten](../../../anleitungen/flugverkehr-einrichten.md).

```mermaid
flowchart LR
    R1[Runway_09] & R2[Runway_10] --> W[Gruppe West] --> SW(("FX_West"))
    R3[Runway_27] & R4[Runway_28] --> O[Gruppe Ost] --> SO(("FX_East"))
    E["Effects, nur einmal:<br/>BP_FX_Steam, BP_FX_Water"] -.-> SW & SO
```

## 1. Sockets am Flughafen-Mesh

| Socket | Wofür |
|---|---|
| `Runway_09`, `Runway_10`, `Runway_27`, `Runway_28` | Landebahnen, gibt es schon |
| `FX_West`, `FX_East` | Ort der Effekte, **neu** |
| `Hinge_West`, `Hinge_East` | Drehpunkt der Klappen, **neu**, nur mit Klappe |

In Blender als Empties `SOCKET_FX_West` usw. oder im Static Mesh Editor unter *Socket Manager*. Der Name darf nicht zu `Runway*` passen, sonst zählt der Socket als Landebahn.

## 2. Klasse erzeugen

| Klassenname | Preset | Bausteine |
|---|---|---|
| `EffectComponent` | Effekt-Komponente | alle fünf bleiben an |

**In Projekt schreiben**, Editor schließen, bauen.

## 3. Effekt-Blueprints

`BP_FX_Steam` und `BP_FX_Water` anlegen (Elternklasse *Actor*), Niagara oder VDB hinein. Anleitung: [Effekt-Actor anlegen](../../_gemeinsam/effekte.md#effekt-actor-anlegen).

## 4. Komponente einbauen

```text
BP_MainBase
 ├─ AirportComponent
 └─ SM_Airport_North          Mesh mit den Sockets
     └─ Effect                 EffectComponent, Kind des Meshes
```

Mehrere Flughafen-Meshes bekommen je eine eigene Komponente.

## 5. Auslöser und Effekte, nur einmal

Details-Panel › *Effects*:

| Liste | Eintrag |
|---|---|
| `Triggers` | `Type` **Runway**, `RunwayEvent` **Takeoff** |
| `Triggers`, wenn die Klappe schon bei der Auswahl im Terminal öffnen soll | zusätzlich `Type` **Runway**, `RunwayEvent` **Selected** |
| `Effects` [0] | `Name` Steam, `StartDelay` **1.0**, `EffectActor` `BP_FX_Steam`, `EffectActorLifeSpan` **0** (solange der Startlauf dauert) |
| `Effects` [1] | `Name` Water, `StartDelay` **2.5**, `EffectActor` `BP_FX_Water`, `EffectActorLifeSpan` **4** |

## 6. Gruppen

| `Groups` | `Name` | `Runways` | `EffectSockets` |
|---|---|---|---|
| [0] | West | `Runway_09`, `Runway_10` | `FX_West` |
| [1] | Ost | `Runway_27`, `Runway_28` | `FX_East` |

`bOwnTriggers`, `bOwnEffects` und `bOwnMotions` bleiben aus. Eine weitere Bahn ist nur ein weiterer Eintrag in `Runways`.

## 7. Klappe

Das Mesh nur einmal wählen, in *Effects › Motions*:

| `Motions` | Wert |
|---|---|
| `Name`, `Mesh` | Flap, `SM_Flap` |
| `Type`, `OpenAngle` | Hinge, 80 |
| `OpenTime`, `HoldTime`, `CloseTime` | 1, 2, 1.5 s |

Jede Gruppe nennt nur noch den Ort:

| `Groups` | `MotionSockets` |
|---|---|
| West | `Hinge_West` |
| Ost | `Hinge_East` |

Jede Bahn soll ihre eigene Klappe haben? `bMotionAtCrossing` und `bMotionPerRunway` an, der Socket bleibt derselbe: [Eine Klappe je Landebahn](klappen.md#eine-klappe-je-landebahn).

Die Klappen erscheinen beim Start des Spiels an ihren Sockets, im Blueprint-Editor sieht man sie nicht.

`StartDelay` des Dampfs ist gleich `OpenTime` der Klappe: Er kommt, sobald sie offen ist.

```mermaid
gantt
    title Startlauf, Zeiten ab dem Auslöser (Beispiel 6 s)
    dateFormat s
    axisFormat %S s
    section Bahn
    Startlauf           :0, 6s
    section Klappe
    öffnet              :0, 1s
    offen               :1, 7s
    schließt            :8, 1500ms
    section Effekte
    Dampf               :1, 5s
    Dampf klingt aus    :6, 2s
    Wasser              :2500ms, 4s
```

## 8. Testen

| Schritt | Erwartung |
|---|---|
| `bcs.Effect.Debug 1` | Pfeil an `FX_West` und `FX_East`, Linien von ihren Landebahnen |
| `bcs.Effect.Runway Runway_10` | Gruppe West: Klappe öffnet, Dampf und Wasser kommen. Ohne Startlauf hat der Dampf kein Ende, `bcs.Effect.StopEffects` stoppt ihn |
| `bcs.Effect.Hold Ost 1`, dann `0` | wie ein Startlauf von Hand: Dampf läuft bis zur `0`, danach schließt die Klappe |
| Flug am Tower von `Runway_27` starten | nur Gruppe Ost |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Auswahllisten leer | Komponente hängt nicht unter dem Mesh. `bcs.Effect.Sockets` nennt das Mesh |
| Landebahn fehlt in `Runways` | `RunwaySocketPattern` muss zu den Namen passen, wie `RunwaySocketPattern` am Flughafen |
| Konsole löst aus, Flugzeug nicht | Zeile *… starts from …* im Output Log nennt den Grund: [Das Flugzeug startet, aber nichts passiert](ausloeser.md#das-flugzeug-startet-aber-nichts-passiert) |
| Effekt zeigt zur Seite oder nach oben | `bcs.Effect.SocketAxes Unreal` testen, dann `SocketAxes` umstellen ([Socket-Achsen](../../_gemeinsam/socket-achsen.md)) |
| Klappe dreht falsch herum | `OpenAngle` negativ, oder `Axis` wählen |
| Klappe sitzt schief oder versetzt | Ursprung des Meshes gehört ans Scharnier, sonst mit `MeshOffset` ausgleichen |
| Klappe fehlt | `MotionSockets` der Gruppe leer, oder `SocketFilter` passt zu keinem Socket |
| nichts auf dem Client | Landebahnen lösen nur auf dem Server aus |
