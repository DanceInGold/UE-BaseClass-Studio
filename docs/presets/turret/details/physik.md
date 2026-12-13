# 🗼 Turmsystem · Physik

← [Turmsystem](../README.md)

Die Turmteile drehen sich, das Schiff darunter darf davon nichts merken. Deshalb sind sie standardmäßig **physikneutral**.

```mermaid
flowchart LR
    BP["BeginPlay"] --> N{"bPhysicsNeutralParts"}
    N -- "an (Standard)" --> A["jedes Mesh unter<br/>der TurretComponent"]
    A --> W["nicht welden<br/>keine Masse am Schiff"]
    A --> S["Simulate Physics aus"]
    A --> C["Kollision: Query Only<br/>(oder keine)"]
    N -- aus --> E["Einstellungen der<br/>Meshes gelten"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class BP,A,W,S,C,E s
    class N go
```

## Warum

| Ursache | Wirkung auf das Schiff |
|---|---|
| Mesh ist an den simulierenden Rumpf **geweldet** (Unreal-Standard *Auto Weld*) | Masse und Form des Turms gehören zum Rumpf, jede Drehung verschiebt Schwerpunkt und Trägheit |
| Mesh hat Kollision **Query and Physics** | das drehende Teil schiebt den Rumpf, auf dem es sitzt |
| Mesh simuliert selbst | fällt oder zerrt am Schiff |

## Einstellungen (*Turret › Physics*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `bPhysicsNeutralParts` | an | Turmteile werden entweldet, simulieren nicht, tragen keine Masse bei |
| `PartCollision` | Query only | Traces, Treffer von Projektilen und Overlaps finden die Teile weiter. *No collision*: gar keine Kollision |
| `ApplyPartPhysics()` | | noch einmal anwenden, z. B. nach Meshes, die zur Laufzeit dazukommen |

In der App: Baustein `tu_core`, **Turmteile physikneutral** und **Kollision der physikneutralen Teile**.

## Im Editor (ohne neuen Code)

Für ältere Klassen, pro Mesh unter der `TurretComponent` im Details-Panel:

| Abschnitt | Einstellung |
|---|---|
| *Physics* | `Simulate Physics` aus |
| *Physics* (erweitert, Pfeil aufklappen) | `Auto Weld` aus |
| *Collision* | `Collision Presets` = *Custom*, `Collision Enabled` = *Query Only (No Physics Collision)*, oder Preset *NoCollision* |

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.Physics` | pro Turm-Mesh: welded, simuliert, Kollision, Hinweis `can move the actor`. Dazu Masse der Wurzel |
| `bcs.Turret.Physics neutral` | sofort physikneutral machen, dann loggen |
| `LogPartPhysics()` | dasselbe aus Blueprints |

Masse der Wurzel vor und nach `neutral` vergleichen: sinkt sie, hing der Turm vorher am Rumpf.
