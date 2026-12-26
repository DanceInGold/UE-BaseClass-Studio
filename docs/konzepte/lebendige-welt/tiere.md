# Tiere

[Übersicht](README.md) · zurück: [Wälder](waelder.md) · weiter: [Technik](technik.md)

> **Die Idee:** Tiere leben nicht dauerhaft in der Welt. Sie kommen zu Besuch, wenn es passt, bleiben eine Weile beim Schiff und ziehen weiter.

## Wer kommt wann?

```mermaid
flowchart TD
    V([Alle 50 bis 140 s]) --> K{Küste näher<br/>als 7 km?}
    K -->|ja, hell und<br/>unter 21 m/s Wind| W{Warme Gegend?}
    W -->|ja| F[Fregattvögel und<br/>Seeschwalben]
    W -->|nein| M[Möwen, ab 48° Breite<br/>auch Seeschwalben]
    K -->|nein, hell und<br/>über 30° Breite| A[Jedes zweite Mal<br/>Albatrosse]
    S([Alle 100 bis 260 s]) --> R{Unter 17 m/s<br/>Wind?}
    R -->|weit draußen,<br/>jedes dritte Mal| WAL[Wal]
    R -->|sonst| D[Delfinfamilie]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class V,S e
    class K,W,R s
    class F,M,A,WAL,D a
```

Neue Gäste kommen erst, wenn die alten weg sind. Delfine und Wale brauchen außerdem eine Stelle ohne Land und flaches Wasser ringsum.

## Vögel

| Vogel | Anzahl | Ein Flügelschlag | Flugart |
|---|---|---|---|
| Möwe | 12 bis 26 | 0,5 s | Wechselt zwischen Schlagen und Gleiten |
| Seeschwalbe | 5 bis 16 | 0,36 s | Schlägt fast ständig |
| Fregattvogel | 3 bis 6 | 1,1 s | Segelt hoch über dem Mast |
| Albatros | 1 bis 3 | 1,6 s | Gleitet fast nur |

```mermaid
flowchart LR
    AN[Kommen aus<br/>450 m Entfernung] --> KREIS[Kreisen 70 bis 160 s,<br/>jeder auf eigener Bahn]
    KREIS --> AB[Ziehen wieder weg]
    FAHRT[Fahrt des Schiffs<br/>und Wind] -->|Richtung und<br/>Schräglage| KREIS

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class FAHRT e
    class AN,KREIS,AB a
```

## Delfine

| Was | Wie |
|---|---|
| Familie | 5 bis 9 Tiere, jedes dritte ein Kalb |
| Kalb | Schwimmt neben der Mutter und springt einen Moment nach ihr |
| Sprung | Alle 3,4 s, mal flach, mal 1,5 m hoch |
| Verhalten | Fährt das Schiff, schwimmen sie neben dem Bug mit |
| Besuch | 80 bis 130 s |

## Wal

![Ablauf eines Walbesuchs mit Blas, Fluke und Sprung](bilder/wal.svg)

Vier von zehn Walen springen. Die anderen verabschieden sich mit der Fluke.

## Bewegung und Gischt

| Teil | Wie |
|---|---|
| Flügel, Schwanz, Körper | Biegt das Material, es gibt keine Skelette. Darum kosten viele Tiere fast nichts |
| Höhe im Wasser | Aus denselben 32 Wellen wie das [Meer](meer.md) |
| Gischt | Beim Auftauchen, Eintauchen und Blasen. Mit `SplashEffect` durch einen eigenen Blueprint-Actor ersetzbar |

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Birds` | Vögel, passend zur Gegend |
| `bcs.LivingWorld.Dolphins` | Eine Delfinfamilie |
| `bcs.LivingWorld.Whale 1` | Ein Wal, der springt |

**Im Code:** `LivingAnimals.cpp`, Shader `animal.hlsl` und `animal_wpo.hlsl`, Modelle aus `scripts/living-world/animals.mjs`.
