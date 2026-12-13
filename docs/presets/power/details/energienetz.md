# ⚡ Energie · Energienetz

← [Energie](../README.md)

## Beispiel

```mermaid
flowchart LR
    Core[⚡ Energiekern<br/>MaxOutput 500 kW]
    R[📡 Erfassungssystem<br/>PowerDraw 25] -. RegisterLoad +25 .-> Core
    W[🗼 Turmsystem<br/>PowerDraw 80] -. RegisterLoad +80 .-> Core
    D[🚀 Antrieb<br/>PowerDraw 200] -. RegisterLoad +200 .-> Core
    Core -- "AvailablePower 195" --> UI[Anzeige]

    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Core core
    class R,W,D,UI s
```

| Last | Grenze (`500 × 1,1`) | Ergebnis |
|---|---|---|
| 305 kW | 550 kW | normal, 195 kW frei |
| 560 kW | 550 kW | Überlast, Kern geht offline |

## Im Spiel testen

```text
bcs.PowerCore.Debug 1
bcs.PowerCore.Load 300        Last +300 kW
bcs.PowerCore.Load 300        über der Grenze: Überlast (mit p_over)
bcs.PowerCore.ResetLoad
bcs.PowerCore.State Online
bcs.PowerCore.List
```

Die Systeme melden ihre Last selbst, wenn du im Blueprint `RegisterLoad(PowerDraw)` beim Einschalten und `RegisterLoad(-PowerDraw)` beim Ausschalten aufrufst.
