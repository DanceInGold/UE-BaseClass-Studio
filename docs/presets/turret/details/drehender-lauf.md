# 🗼 Turmsystem · Drehender Lauf

← [Turmsystem](../README.md)

Ein Socket vom Typ *Spinning barrel* dreht sein Mesh, sobald das Turmsystem auslöst, und lässt es danach auslaufen.

```mermaid
flowchart LR
    S["Auslösen"] --> U["fährt hoch<br/>SpinAcceleration"] --> D["volles Tempo<br/>SpinSpeed"]
    D -- "SpinHoldTime ohne<br/>Auslösen" --> L["läuft aus<br/>SpinDeceleration"] --> R([steht])
    S2["weiteres Auslösen"] -. "Haltezeit neu" .-> D

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class U,D,L s
    class S,S2 go
```

| Einstellung (*Turret › Sockets*) | Standard | Wirkung |
|---|---|---|
| `MovingPart` | leer | das Mesh, das sich dreht |
| `Axis` | Auto | Drehachse des Sockets, *Auto* = nach vorn. Mit −X, −Y, −Z dreht er andersherum |
| `SpinSpeed` | 1800 °/s | Höchsttempo, 360 °/s = 1 Umdrehung pro Sekunde |
| `SpinAcceleration` | 3600 °/s² | Hochfahren, hier 0,5 s bis zum vollen Tempo. 0 = sofort |
| `SpinDeceleration` | 900 °/s² | Auslaufen, hier 2 s. 0 = steht sofort |
| `SpinHoldTime` | 1 s | dreht nach dem letzten Auslösen so lange weiter. Länger als der Abstand zweier Auslösungen einstellen |
| `MotorSound` | leer | Sound in Schleife, solange er dreht |

Das Turmsystem wartet nicht auf das volle Tempo, der erste Schuss kommt sofort.

## Aufbau

```mermaid
flowchart TD
    Cradle["SM_Wiege<br/>SOCKET_Spin, SOCKET_Muzzle"] --> Barrel["SM_Laufbuendel<br/>dreht sich"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Cradle,Barrel s
```

| Regel | |
|---|---|
| `SOCKET_Spin` | genau auf der Mittelachse des Laufbündels |
| `SOCKET_Muzzle` | auf die **Wiege**, nicht auf das Laufbündel. Sonst kreist die Mündung mit |
| mit Rückstoß | zwei Einträge mit demselben `MovingPart`, einer *Spinning barrel*, einer *Recoil slide*. Beide Bewegungen überlagern sich |
| mehrere Läufe | drehen bei jedem Auslösen alle, auch bei *abwechselnd* |

## Testen

`bcs.Turret.Spin all 5` dreht 5 s ohne auszulösen, `bcs.Turret.Spin all 0` lässt auslaufen, ohne Sekunden wie ein Schuss. `bcs.Turret.Sockets` zeigt `spin` mit aktuellem und höchstem Tempo. Aus Blueprints: `SpinBarrels(Socket, Seconds)`, `GetSpinSpeed()`.

| Problem | Abhilfe |
|---|---|
| Lauf eiert | Socket liegt nicht auf der Mittelachse, oder falsche `Axis` |
| Lauf wird zwischen den Schüssen langsamer | `SpinHoldTime` erhöhen |
| Lauf scheint zu stehen oder rückwärts zu drehen | Tempo passt zur Bildrate, `SpinSpeed` leicht ändern oder Motion Blur nutzen |
| Lauf bleibt abrupt stehen | Turm wurde mit `SetComponentEnabled` abgeschaltet, dann bewegt sich nichts mehr |
