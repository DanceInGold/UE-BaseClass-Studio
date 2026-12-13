# 📦 Leer · Beispiel Verteidigungsturm

← [Leer](../README.md)

Eine Station, die sich zu Gegnern dreht, sobald welche in Reichweite sind. Nur allgemeine Bausteine, kein eigenes Preset nötig.

```mermaid
flowchart LR
    A[📦 Leer<br/>Grundtyp Actor] --> B[+ Zustand und Event]
    B --> C[+ Ziele finden<br/>Tag: Enemy]
    C --> D[+ Auf Ziel ausrichten]
    D --> E[+ Entscheidung<br/>Kontakte > 0 → aktiv]
    E --> F[+ Debug]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D,E,F s
```

| # | Baustein | Einstellung |
|:-:|---|---|
| 1 | *Zustand und Event* `sys_state` | Standard |
| 2 | *Ziele finden* `finder` | *Nach Tag filtern*, Ziel-Tag `Enemy`, Radius 8000 |
| 3 | *Auf Ziel ausrichten* `rotate` | Ziel = eigene Zielsuche, `TurnSpeed` 90 |
| 4 | *Entscheidung nach Werten* `decide` | Wert = Anzahl Ziele, `> 0` → aktiv |
| 5 | *Debug* `debug` | Standard |

**Testen:** Actor mit Tag `Enemy` ins Level, spielen, `bcs.CustomActor.Debug 1` zeigt Radius und Linie zum Ziel, `bcs.CustomActor.List` den Modus.

Läuft das gut, lohnt sich ein eigenes Preset: [Vorlage für neue Presets](../../_vorlage/README.md).
