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
| Gischt | Beim Auftauchen, Eintauchen und Blasen. Ein eigener Actor je Spritzer, siehe [Gischt als Blueprint](#gischt-als-blueprint) |

## Einstellen

Ein eigenes System: die Komponente **Animals** am `BcsLivingWorldActor`. *System › Eingeschaltet* schickt alle Tiere sofort weg.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Tiere* | Möwen und Delfine oder ein Wal am Schiff, und ein Zeitstrahl der Besuche |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Wie oft Tiere kommen**, Beispiel für 20 Minuten:

![Drei Bilder: Häufigkeit 0,2, 1 und 5](bilder/tiere-haeufigkeit.jpg)

**Größe der Schwärme**:

![Drei Bilder: Schwarm 0, 1 und 3](bilder/tiere-schwarm.jpg)

**Größe der Delfinfamilie**, alle springen gerade:

![Drei Bilder: Familie 0,4, 1 und 2](bilder/tiere-delfine.jpg)

**Anteil der Wale** auf offener See:

![Drei Bilder: Anteil 0, 0,35 und 1](bilder/tiere-wale.jpg)

> Die Bilder zeigt die Vorschau der App. In Unreal sind Modelle, Licht und Wasser feiner.

<!-- Werte animals: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Kommen von selbst**<br/>`bAnimalsVisit` | an | Aus: Tiere kommen nur noch auf Befehl oder aus einem Blueprint. | Besuche ohne Befehl | Tiere, die schon da sind<br/>CallBirds, CallDolphins und CallWhale |
| **Wie oft Tiere kommen**<br/>`VisitRate` | 1 (0,2 bis 5) | Teilt die Pause zwischen zwei Besuchen. Bei 2 kommen Tiere doppelt so oft. | Pause bis zu den nächsten Vögeln, Delfinen oder Walen | Wie lange sie bleiben<br/>Wie viele es sind |
| **Größe der Schwärme**<br/>`BirdAmount` | 1 (0 bis 3) | Vervielfacht die Zahl der Vögel in einem Schwarm. | Vögel am Schiff | Wie oft sie kommen<br/>Delfine und Wale |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Größe der Delfinfamilie**<br/>`PodSize` | 1 (0,4 bis 2) | Vervielfacht die Zahl der Delfine in einer Familie. | Delfine neben dem Schiff | Größe eines Delfins<br/>Wale kommen immer allein |
| **Anteil der Wale**<br/>`WhaleShare` | 0,35 (0 bis 1) | Wie oft auf offener See ein Wal statt einer Delfinfamilie kommt. | Wal oder Delfine beim nächsten Besuch | Wie oft überhaupt Tiere kommen |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Wie oft Tiere kommen | Wirkt nicht, solange Kommen von selbst aus ist. |
| Größe der Schwärme | Bei Sturm bleiben die Vögel an Land. |
| Größe der Delfinfamilie | Ab 17 m/s Wind kommen keine Delfine und Wale. |
| Anteil der Wale | Wale kommen nur auf offener See, mit mindestens 25 km Wasser nach Luv. |

<!-- Ende Werte animals -->

## Verbinden mit anderen Systemen

```mermaid
flowchart LR
    WETTER[Wetter] -->|Wind| TIERE[Tiere]
    MEER[Meer] -->|Wellen, offene See| TIERE
    AUFTRAG[Auftrag, Zone,<br/>eigene Klasse] -->|CallBirds, CallDolphins,<br/>CallWhale| TIERE
    TIERE --> GISCHT[Gischt als<br/>Blueprint-Actor]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class WETTER,MEER,AUFTRAG e
    class TIERE s
    class GISCHT a
```

| Funktion | Wofür |
|---|---|
| `CallBirds()` | Ein Schwarm, passend zur Gegend, höchstens vier zugleich |
| `CallDolphins()` | Eine Familie neben dem Schiff, wenn dort offenes Wasser ist |
| `CallWhale(bWithBreach)` | Ein Wal, mit Sprung oder ohne |
| `bAnimalsVisit` aus | Es kommen nur noch gerufene Tiere |

### Gischt als Blueprint

| Schritt | Was zu tun ist |
|---|---|
| 1. Blueprint anlegen | Eltern-Klasse `BcsLivingSplash`, dann bleibt die eingebaute Gischt und Klang oder Partikel kommen dazu. Ein ganz eigener Actor geht auch |
| 2. Eintragen | Komponente **Animals**, *Gischt und Blas › Effect Actor* |
| 3. Dauer | *Effect Actor Life Span* 4 s, danach *Effect Linger Time* 2 s zum Ausklingen, auch wenn das Tier schon weg ist |

Bei einem eigenen Actor ist die Skalierung die Breite des Spritzers. Mit `BcsLivingSplash` als Eltern sagt `bBreath`, ob es der Atem eines Wals ist. Mehr dazu: [Effekte](../../presets/_gemeinsam/effekte.md).

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.Animals.Birds` | Vögel, passend zur Gegend |
| `bcs.Animals.Dolphins` | Eine Delfinfamilie |
| `bcs.Animals.Whale 1` | Ein Wal, der springt |
| `bcs.Animals.Enable <0\|1>` | Nur dieses System aus oder an |
| `bcs.Animals.Set <Name> <Zahl>` | Einen Wert setzen, ohne Namen kommt die Liste |
| `bcs.Animals.List` | Zustand, alle Werte und Hinweise ins Log, wie `LogSystem()` |
| `bcs.Animals.Debug 1` | Dasselbe laufend auf dem Bildschirm |

**Im Code:** `BcsLivingAnimals.cpp`, `BcsLivingSplash.cpp`, Shader `animal.hlsl` und `animal_wpo.hlsl`, Modelle aus `scripts/living-world/animals.mjs`.
