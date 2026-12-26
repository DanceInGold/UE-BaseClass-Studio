# Schiff im Wasser

[Übersicht](README.md) · zurück: [Meer](meer.md) · weiter: [Orte und Häfen](orte-und-haefen.md)

> **Die Idee:** Vier Teile bauen aufeinander auf. Erst wird der Rumpf gemessen, dann macht er Wellen, dann bewegt er das Wasser, dann entsteht daraus Schaum.

![Rumpf, Wellenfeld, FluidNinja und Schaum von oben](bilder/schiff-von-oben.svg)

```mermaid
flowchart LR
    SCHIFF[Schiff] --> RUMPF[1 Rumpf<br/>Form am Wasser]
    SCHIFF --> NINJA[3 FluidNinja<br/>Strömung, Dichte, Druck]
    RUMPF --> WELLEN[2 Bug- und<br/>Heckwellen]
    RUMPF --> SCHAUM[4 Schaum]
    WELLEN -->|Spur, hohe Kämme| SCHAUM
    NINJA -->|Dichte, Strömung| SCHAUM
    WELLEN --> MEER[Meer im Bild]
    NINJA -->|Unruhe, zieht<br/>kleine Wellen mit| MEER
    SCHAUM --> MEER
    NINJA -->|schiebt zur Seite| NEBEL[Nebelschwaden]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class SCHIFF e
    class RUMPF,WELLEN,SCHAUM s
    class MEER,NEBEL a
    class NINJA n
```

## 1. Rumpf

![Wie die Form des Rumpfs gemessen wird](bilder/rumpf.svg)

Eine Collision braucht das Schiff dafür nicht. Die Kamera sieht nur, was man auch sieht, versteckte Teile zählen nicht.

```mermaid
flowchart LR
    W[Warten, bis das<br/>Schiff ruhig schwimmt] --> F[Foto<br/>von unten]
    F -->|Rumpf zu sehen| T[Form liegt als<br/>Textur bereit]
    F -->|nichts zu sehen| C[Ersatz: Strahlen<br/>auf die Collision]
    C --> T
    C -->|keine Collision| G[Notlösung: nur<br/>aus der Größe]
    G --> T

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class W e
    class F,C,G s
    class T a
```

Gewartet wird eine Sekunde Ruhe, höchstens 30 s. Neu gemessen wird bei einem anderen Schiff, anderer Größe oder 1,9 m mehr oder weniger Tiefgang.

## 2. Bug- und Heckwellen

Ein Feld aus Zellen fährt mit dem Schiff mit, jede Zelle kennt ihre Wasserhöhe. Alles nach dem ersten Schritt ergibt sich von selbst, auch die Kurven und das V.

| Schritt | Was passiert |
|---|---|
| Verdrängen | Wo der Rumpf neu hinkommt, hebt sich das Wasser. Wo er weggeht, bleibt eine Mulde |
| Ausbreiten | Jede Zelle gibt ihre Höhe an die Nachbarn weiter, bis zu 45-mal pro Sekunde |
| Abklingen | Wellen verlieren langsam Kraft und laufen am Rand des Felds aus |
| Spur | Hinter den Schrauben bleibt das Wasser glatt und voller Blasen |

| Tempo | Höhe am Bug |
|---|---|
| 15 kn | 0,75 m |
| 30 kn | 1,7 m |
| breite Schiffe | höchstens 2 m |
| schmale Boote | höchstens ⅛ der Breite |

Das Feld ist gut viermal so lang wie das Schiff, mindestens 220 und höchstens 700 m, mit 512 bis 1536 Zellen je Seite ([Qualitätsstufen](technik.md#qualitätsstufen)). Es rückt in ganzen Zellen weiter, darum bleiben die Wellen im Wasser stehen und kleben nicht am Schiff.

## 3. FluidNinja LIVE

FluidNinja rechnet Strömung, keine Wellen. Es liest die Form des Schiffs selbst aus den Distance Fields seiner sichtbaren Teile.

| Es liefert | Daraus wird |
|---|---|
| Strömung | Kleine Wellen, Schaum und Nebelschwaden werden mitgezogen |
| Dichte | Wo der Schaum dicht ist |
| Druck | Das Wasser am Rumpf wird unruhig |

| Eigenschaft | Wert |
|---|---|
| Größe | 3,5-mal die Länge des Schiffs, mindestens 60 und höchstens 400 m (`SimulationSize`) |
| Zellen je Seite | 768, 1024 oder 2048 nach Qualität, bei 0 ist es aus (`SimulationResolution`) |
| Ohne FluidNinja | Wellen und Schaum bleiben, nur Strömung und Unruhe fehlen |

## 4. Schaum

```mermaid
flowchart LR
    A[Dichte aus<br/>FluidNinja] --> D[Wie viel Schaum<br/>ist hier? 0 bis 1]
    B[Spur der<br/>Schrauben] --> D
    C[Bugwelle ab 60 cm,<br/>voll ab 1,7 m] --> D
    R[Rand am<br/>gemessenen Rumpf] --> D
    D --> F[Fäden aus einer<br/>Schaumtextur]
    T[Strömung] -->|zieht die Fäden| F
    F --> G[Schaum, der aufreißt<br/>statt zu verblassen]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class B,C,R,D,F s
    class A,T n
    class G a
```

- **Breite am Rumpf:** 15 bis 70 cm im Stand, je nach Wind, bis 3 m in Fahrt.
- **Kein Kachelmuster:** Zwei Bilder derselben Textur wechseln sich ab, eins davon gedreht.
- **Im Schiff nie:** Innerhalb der gemessenen Form entsteht kein Schaum.

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Hull` | Zeichnet die gemessene Wasserlinie 15 Sekunden lang ein |
| `bcs.LivingWorld.Wake 0` und `1` | Mit und ohne eigene Wellen |
| `bcs.LivingWorld.Simulation 0` und `1` | Was FluidNinja beiträgt |
| `bcs.LivingWorld.ShipFoam 0` und `1` | Was der Schaum beiträgt |

**Im Code:** `LivingHull.cpp`, `LivingWake.cpp`, `LivingNinja.cpp`, Shader `hull.hlsl`, `wake.hlsl`, `ocean.hlsl`.
