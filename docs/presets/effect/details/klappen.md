# Effekt-Komponente · Klappen und bewegte Teile

← [Effekt-Komponente](../README.md) · [Alle Presets](../../README.md)

Jeder Eintrag unter `Motions` einer Gruppe bewegt ein eigenes Mesh. Es muss unter dem Mesh hängen, an dem auch die Komponente hängt.

```mermaid
flowchart LR
    A[Auslöser] -- StartDelay --> O["öffnet<br/>OpenTime"] --> H["offen, solange<br/>die Gruppe aktiv ist"] -- HoldTime --> C["schließt<br/>CloseTime"]
    C -. neuer Auslöser .-> O
```

| Feld | Standard | Wirkung |
|---|---|---|
| `Socket` | leer | Drehpunkt bzw. Richtung, ein Socket des Meshes |
| `MovingPart` | leer | Mesh, das sich bewegt |
| `Type` | Hinge | Hinge dreht, Slide verschiebt |
| `Axis` | Auto | Hinge um rechts, Slide nach vorn, nach `SocketAxes` |
| `OpenAngle`, `SlideDistance` | 90°, 100 cm | negativ = andere Richtung |
| `StartDelay` | 0 s | Pause nach dem Auslöser |
| `OpenTime`, `HoldTime`, `CloseTime` | je 1 s | öffnen, offen halten, schließen |
| `Ease` | 2 | 1 = gleichmäßig, höher = weicher |
| `bCloseAgain` | an | aus: bleibt offen bis `CloseMotions` |

| Thema | |
|---|---|
| Zwei Gruppen, eine Klappe | geht, solange beide denselben `Socket` nennen. Sie bleibt offen, bis keine der Gruppen mehr aktiv ist |
| Physik | `bPhysicsNeutralParts` (an): Klappen schieben das Schiff nie an, Figuren stehen trotzdem darauf |
| Neue Einträge zur Laufzeit | `Motions` wird bei *Begin Play* gelesen |
| Prüfen | `bcs.Effect.List` zeigt jedes Teil mit Öffnung in Prozent, `bcs.Effect.Debug 1` die Drehachse |
