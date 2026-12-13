# 🚀 Antrieb · Bewegen im Blueprint

← [Antrieb](../README.md)

Der Antrieb rechnet nur `CurrentSpeed` aus. Wer bewegt, entscheidest du.

| Weg | So | Gut für |
|---|---|---|
| **Actor direkt** | im Tick des Besitzers *Add Actor World Offset* mit `Forward × CurrentSpeed × DeltaSeconds` | Prototypen, Fahrzeuge ohne Kollision |
| **Floating Pawn Movement** | im Tick *Add Movement Input* in Blickrichtung mit `CurrentSpeed / MaxSpeed` | Pawns mit einfacher Kollision |
| **eigene Movement Component** | `CurrentSpeed` als Zielwert lesen | Multiplayer mit Vorhersage |

```mermaid
flowchart LR
    K[Taste / Autopilot] --> S[SetThrottle]
    S --> D[🚀 Antrieb<br/>CurrentSpeed]
    D --> B[Blueprint des Besitzers<br/>Tick]
    B --> M[Bewegung]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class K,S,D,B,M s
```

**Testen ohne Tasten:** `bcs.Drive.Throttle 1`, `bcs.Drive.Debug 1`. Die grüne Linie zeigt die Fahrt, auch wenn der Besitzer sich (noch) nicht bewegt.
