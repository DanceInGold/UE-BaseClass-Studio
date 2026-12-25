# 🗼 Turmsystem · Reichweite

← [Turmsystem](../README.md)

Baustein **Reichweite** `tu_range`, standardmäßig an. Alles ist danach in Unreal unter *Turret › Range* einstellbar, das Tool setzt nur die Startwerte.

## Was passiert

```mermaid
flowchart LR
    Z["Ziel aus dem<br/>Erfassungssystem"] --> D{"Entfernung<br/>≤ MaxRange?"}
    D -- ja --> E{RangeElevation}
    E -- Ballistic --> B["Nickachse hebt sich<br/>für den Bogen"]
    E -- Direct --> G[Nickachse zielt direkt]
    D -- nein --> O{OutOfRangeMode}
    O -- Ignore --> R["wie kein Ziel:<br/>nach ReturnToRestDelay Ruhelage"]
    O -- Track --> T["verfolgt weiter,<br/>löst nicht aus"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef no fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class Z,D,E,O s
    class B,G go
    class R,T no
```

Gemessen wird vom Turm-Component zum Actor-Ursprung des Ziels. Ein von `SetAimTarget` übergebenes Ziel außer Reichweite wird übergangen, dann zählt die Auswahl des Erfassungssystems.

## Einstellungen

| Einstellung | Standard | Wirkung |
|---|---|---|
| `MaxRange` | 10000 cm | weiteste Entfernung, auf die das Turmsystem ausrichtet und auslöst. 0 = unbegrenzt |
| `RangeElevation` | Ballistic | *Ballistic*: Nickachse hebt sich mit der Entfernung. *Direct*: zielt geradlinig wie bisher |
| `OutOfRangeMode` | Ignore | *Ignore*: Ziel zählt nicht, Ruhelage. *Track*: dreht mit, `Fire` meldet `out of range` |

Benutzt die KI den Turm (`bUsedByAI`), reicht er mindestens `AIMinRange` weit, siehe [Turm für die KI](ki.md).

## Nickachse im Bogen

Der Bogen ist der eines Schusses, der auf ebener Fläche bei 45° genau `MaxRange` weit fliegt. Näher heißt flacher, Höhe des Ziels zählt mit.

| Ziel (bei `MaxRange` 100 m) | Nickachse |
|---|---|
| 50 m, gleiche Höhe | 15° |
| 50 m, 20 m höher | 39° |
| 100 m, gleiche Höhe | 45° (Reichweitengrenze) |
| 100 m, 5 m höher | außer Reichweite, der Bogen erreicht es nicht |

Damit die Geschosse dort landen, braucht das Projektil die Mündungsgeschwindigkeit `GetLaunchSpeed()` (aus `MaxRange` und der Schwerkraft der Welt). Im Projektil-Blueprint z. B. als *Initial Speed* des Projectile Movement setzen. Ohne Schwerkraft (Weltraum) `RangeElevation` auf *Direct*.

Die Grenzen der Nickachse (`MinAngle`, `MaxAngle`) und Sperrzonen gelten weiter.

## Blueprint

| Funktion | Rückgabe |
|---|---|
| `IsInRange(Actor)` | in Reichweite und, im Bogen, erreichbar |
| `IsTargetInRange()` | aktuelles Ziel in Reichweite, ohne Ziel `false` |
| `GetRangeTo(Actor)` | Entfernung in cm, −1 ohne Actor |
| `GetElevationLift(Punkt)` | Grad, um die die Nickachse über die direkte Linie hebt |
| `GetLaunchSpeed()` | Mündungsgeschwindigkeit in cm/s |
| `LogRange()` | alles unten im Log |

Ausgaben für die Werteliste: *Ziel in Reichweite*, *Maximale Reichweite*.

## Testen

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.Range` | Reichweite, Modus, Mündungsgeschwindigkeit, für jeden erfassten Actor Entfernung, in Reichweite, Winkel direkt und im Bogen |
| `bcs.Turret.Range 5000` | `MaxRange` auf 50 m setzen, 0 = unbegrenzt |
| `bcs.Turret.Range arc` / `direct` | Nickachse im Bogen / direkt |
| `bcs.Turret.Range ignore` / `track` | Ziel außer Reichweite ignorieren / verfolgen |
| `bcs.Turret.Debug 1` | Kreis mit `MaxRange` (grün, rot bei Ziel außer Reichweite), magenta Linie zum übergangenen Ziel, gelber Flugbogen zum Ziel |

Jeder Befehl nimmt am Ende `[Filter]`. `bcs.Turret.List` zeigt Reichweite und übergangenes Ziel mit an.
