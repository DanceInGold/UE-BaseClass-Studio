# Effekt-Komponente · Klappen und bewegte Teile

← [Effekt-Komponente](../README.md) · [Alle Presets](../../README.md)

Das Mesh steht einmal in `Motions` an der Komponente. Jede Gruppe nennt unter `MotionSockets`, wo es sitzt, und bekommt dort beim Start des Spiels ihre eigene Klappe.

```mermaid
flowchart LR
    M["Motions, nur einmal:<br/>SM_Flap, 80°, 1 s"] -.-> A(("Hinge_West")) & B(("Hinge_East")) & C(("Hinge_East_2"))
    W[Gruppe West] --> A
    O[Gruppe Ost] --> B & C
```

## Ablauf

```mermaid
flowchart LR
    A[Auslöser] -- StartDelay --> O["öffnet<br/>OpenTime"] --> H["offen, solange<br/>die Gruppe aktiv ist"] -- HoldTime --> C["schließt<br/>CloseTime"]
    C -. neuer Auslöser .-> O
```

## Felder eines Eintrags

| Feld | Standard | Wirkung |
|---|---|---|
| `Mesh` | leer | Static Mesh, das an jedem Bewegungs-Socket sitzt. Sein Ursprung ist das Scharnier, X zeigt nach vorn, Z nach oben, nach `SocketAxes` |
| `MeshOffset` | keine Änderung | Lage, Drehung und Größe am Socket korrigieren |
| `MovingPart` | leer | statt `Mesh`: Komponente, die schon unter dem Mesh hängt |
| `SocketFilter` | leer = alle | nur Sockets, deren Name den Text enthält |
| `Type` | Hinge | Hinge dreht, Slide verschiebt |
| `Axis` | Auto | Hinge um rechts, Slide nach vorn, nach `SocketAxes` |
| `OpenAngle`, `SlideDistance` | 90°, 100 cm | negativ = andere Richtung |
| `StartDelay` | 0 s | Pause nach dem Auslöser |
| `OpenTime`, `HoldTime`, `CloseTime` | je 1 s | öffnen, offen halten, schließen |
| `Ease` | 2 | 1 = gleichmäßig, höher = weicher |
| `bCloseAgain` | an | aus: bleibt offen bis `CloseMotions` |

## Eine Klappe je Landebahn

Mit `bMotionAtCrossing` reicht **ein** Scharnier-Socket für alle Bahnen der Gruppe. Jede Bahn bekommt ihre Klappe dort, wo sich ihre Linie mit der Scharnier-Linie kreuzt.

```mermaid
flowchart LR
    H["Hinge_West<br/>Linie nach rechts (Y)"] --- K1(("Klappe<br/>Runway_09")) --- K2(("Klappe<br/>Runway_10"))
    R1["Runway_09<br/>Linie nach vorn (X)"] --- K1
    R2["Runway_10<br/>Linie nach vorn (X)"] --- K2
```

| Feld der Gruppe | Standard | Wirkung |
|---|---|---|
| `bMotionAtCrossing` | aus | aus: Klappe sitzt am Socket. An: eine Klappe je Bahn an der Kreuzung |
| `bMotionPerRunway` | aus | aus: alle Klappen der Gruppe zusammen. An: nur die der ausgelösten Bahn |
| `MotionHeightOffset` | 0 cm | hebt die Klappe an, negativ senkt sie. Gilt auch ohne Kreuzung |
| `RunwayLineAxis` | Auto | Achse des Bahn-Sockets. Auto = nach vorn, nach `SocketAxes` |
| `MotionLineAxis` | Auto | Achse des Scharnier-Sockets. Auto = nach rechts, nach `SocketAxes` |

Bei Unreal-Achsen ist nach vorn X und nach rechts Y. Höhe und Drehung der Klappe kommen vom Scharnier-Socket.

| Gut zu wissen | |
|---|---|
| Effekte | spielen weiter für die ganze Gruppe an `EffectSockets` |
| `Runway_09` und `Runway_27` auf derselben Bahn | teilen sich eine Klappe (Kreuzungen näher als 10 cm) |
| Auslöser ohne Bahn (Wert, `TriggerGroup`, kein Auslöser) | bewegt alle Klappen der Gruppe |
| `RetriggerPause` | gilt für die Gruppe. Mit `bMotionPerRunway` folgt die Klappe trotzdem ihrer Bahn |
| Testen | `bcs.Effect.Runway Runway_10` öffnet nur diese Klappe, `bcs.Effect.Debug 1` zeichnet die Linien gelb |
| Klappe fehlt | Log-Warnung *parallel*: Achsen zeigen in dieselbe Richtung, `RunwayLineAxis` oder `MotionLineAxis` ändern |

## Besondere Fälle

| Thema | |
|---|---|
| Doppeltür | zwei Einträge in `Motions`: `SocketFilter` `_L` mit 90°, `_R` mit -90°. Sockets `Door_L`, `Door_R` in jede Gruppe |
| Eine Gruppe mit anderer Klappe | `bOwnMotions` an, eigene Liste `Motions` in der Gruppe |
| Schon platziertes Teil, Skeletal Mesh | `Mesh` leer lassen, `MovingPart` wählen. Es bleibt, wo es ist, und gibt es nur einmal: ein Socket |
| Eigene Materialien | im Static Mesh einstellen, oder `MovingPart` nutzen |
| Zwei Gruppen, eine Klappe | beide nennen denselben Socket. Sie bleibt offen, bis keine der Gruppen mehr aktiv ist |
| Physik | `bPhysicsNeutralParts` (an): Klappen schieben das Schiff nie an, Figuren stehen trotzdem darauf |
| Neue Einträge zur Laufzeit | `Motions` und `MotionSockets` werden bei *Begin Play* gelesen |
| Prüfen | `bcs.Effect.List` zeigt jedes Teil mit Öffnung in Prozent, `bcs.Effect.Debug 1` die Drehachse |
