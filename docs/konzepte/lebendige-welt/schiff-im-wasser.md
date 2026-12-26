# Schiff im Wasser

[Übersicht](README.md) · zurück: [Meer](meer.md) · weiter: [Orte und Häfen](orte-und-haefen.md)

> **Die Idee:** Alles beginnt mit der gemessenen Form des Rumpfs. Aus ihr entstehen die Wellen und, getrennt davon, zwei Arten von Schaum.

![Rumpf, Wellenfeld, FluidNinja und Schaum von oben](bilder/schiff-von-oben.svg)

```mermaid
flowchart LR
    SCHIFF[Schiff] --> RUMPF[1 Rumpf<br/>Form am Wasser]
    SCHIFF --> NINJA[3 FluidNinja<br/>Strömung, Druck]
    RUMPF --> WELLEN[2 Bug- und<br/>Heckwellen]
    RUMPF --> SCHAUM[4 Schaum<br/>am Rumpf und Spur]
    WELLEN -->|hohe Bugwelle bricht| SCHAUM
    NINJA -->|kleine Wirbel| SCHAUM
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
| Verdrängen | Am Bug drückt der Rumpf das Wasser hoch. Zum Heck hin lässt er es nach und nach zurück, an der Heckkante fehlt nur noch ein Zehntel |
| Ausbreiten | Jede Zelle gibt ihre Höhe an die Nachbarn weiter, bis zu 45-mal pro Sekunde |
| Abklingen | Wellen verlieren langsam Kraft und laufen am Rand des Felds aus |
| Spur | Hinter den Schrauben bleibt das Wasser glatt und voller Blasen |

| Tempo | Höhe am Bug | Tiefste Stelle |
|---|---|---|
| 15 kn | 0,75 m | 0,2 m unter dem Spiegel |
| 30 kn | 1,7 m | 0,4 m, in einer engen Kurve rund 1 m |
| breite Schiffe | höchstens 2 m | |
| schmale Boote | höchstens ⅛ der Breite | |

Hoch und tief lassen sich einzeln einstellen, auch im Testfenster (F10): `WakeStrength` für alles über dem Wasserspiegel, `WakeDepth` für alles darunter.

Das Feld ist gut viermal so lang wie das Schiff, mindestens 220 und höchstens 700 m, mit 512 bis 1536 Zellen je Seite ([Qualitätsstufen](technik.md#qualitätsstufen)). Es rückt in ganzen Zellen weiter, darum bleiben die Wellen im Wasser stehen und kleben nicht am Schiff.

## 3. FluidNinja LIVE

FluidNinja rechnet Strömung, keine Wellen. Es liest die Form des Schiffs selbst aus den Distance Fields seiner sichtbaren Teile.

| Es liefert | Daraus wird |
|---|---|
| Strömung | Kleine Wellen und Nebelschwaden werden mitgezogen, ihre Wirbel verziehen die Fäden im Schaum |
| Dichte | Nebelschwaden weichen dem Schiff aus |
| Druck | Das Wasser am Rumpf wird unruhig |

| Eigenschaft | Wert |
|---|---|
| Größe | 3,5-mal die Länge des Schiffs, mindestens 60 und höchstens 400 m (`SimulationSize`) |
| Zellen je Seite | 768, 1024 oder 2048 nach Qualität, bei 0 ist es aus (`SimulationResolution`) |
| Anstoß durch den Rumpf | -0,01 bei 15 kn und 60 Bildern pro Sekunde, bei mehr Tempo schwächer (`VeloFromBrushMotion`). Stärker angestoßen läuft die Strömung schräg zum Schiff |
| Ohne FluidNinja | Wellen und Schaum bleiben, nur Strömung und Unruhe fehlen |

## 4. Schaum

Zwei Systeme, die nichts voneinander wissen. Jedes malt seinen Schaum in ein eigenes Bild, und das Meer zeigt an jeder Stelle den stärkeren.

![Zwei Systeme für den Schaum: am Rumpf und hinter dem Heck](bilder/schaum.svg)

| | Rumpfschaum | Spur |
|---|---|---|
| Wo er entsteht | neben dem Rumpf, zum Heck hin breiter | direkt hinter dem Heck |
| Wie lange er bleibt | etwa 10 s | 80 s bei ruhigem Meer (`TrailTime`), im Sturm etwa ein Drittel kürzer |
| Größe des Bilds | 2,5-mal die Länge des Schiffs, 60 bis 600 m | 8-mal die Länge des Schiffs, 200 bis 1400 m |
| Stärke | `ShipFoam` | `TrailFoam` |
| Im Stand | kein neuer | kein neuer |

Beide Systeme rechnen in jedem Bild dieselben vier Schritte (`foam.hlsl`).

```mermaid
flowchart LR
    A[Bild von<br/>eben] --> B[Nachrücken in<br/>ganzen Zellen]
    B --> C[Ränder laufen<br/>nach außen]
    C --> D[Alter Schaum<br/>wird weniger,<br/>Löcher gehen auf]
    X[Wellen, Wind,<br/>Regen] --> D
    D --> E[Neuer Schaum<br/>am Rumpf]
    R[Gemessener Rumpf,<br/>Tempo] --> E
    E --> M[Meer]
    E -.->|nächstes Bild| A

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class A,R,X e
    class B,C,D,E s
    class M a
```

- **Links wie rechts:** Neuer Schaum hängt nur vom Abstand zum Rumpf ab, nicht von einer Strömung.
- **Nach einer Kurve:** Was im Wasser liegt, bleibt dort liegen. Neuer Schaum folgt sofort dem neuen Kurs.

### Das Meer zerreißt den Schaum

Manche Stellen im Wasser verlieren ihren Schaum schnell, andere behalten ihn lange. So bekommt die Spur Löcher, je älter sie wird, und zerfällt in Flecken und Fäden.

| Meer | Löcher | Form | Dauer der Spur |
|---|---|---|---|
| ruhig | erst im alten Teil | am Ende einzelne Fäden | 80 s |
| windig | ab der Mitte | fleckig, aber zusammenhängend | dazwischen |
| Sturm | kurz hinter dem Heck | Flecken und Fäden, leicht in Windrichtung gezogen, auf den Wellenkämmen dichter | etwa 55 s |

Wie rau das Meer ist, rechnet `BcsLiving::Tearing` aus Wellenhöhe, Wind und Regen, von 0 bis 1. `FoamTearing` macht es schwächer oder stärker.

### Im Meer dazu

Im Meer kommen zwei Dinge dazu, die kein Gedächtnis brauchen: ein Rand am Rumpf und Schaum auf hohen Bugwellen.

| Dazu im Meer | Wert |
|---|---|
| Rand am Rumpf | 15 bis 45 cm im Stand, je nach Wind, bis 1,7 m in Fahrt |
| Bugwelle bricht | ab 42 cm Höhe, voll ab 1,2 m |
| Aussehen | Fäden aus einer Schaumtextur. Dünner Schaum reißt auf, statt zu verblassen |
| Kein Kachelmuster | Zwei Bilder derselben Textur wechseln sich ab, eins davon gedreht |
| Im Schiff | nie Schaum |

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Hull` | Zeichnet die gemessene Wasserlinie 15 Sekunden lang ein |
| `bcs.LivingWorld.Wake 0` und `1` | Mit und ohne eigene Wellen |
| `bcs.LivingWorld.Wake 1 0` und `1 3` | Wasser sinkt gar nicht oder dreimal so tief, die Kämme bleiben gleich |
| `bcs.LivingWorld.Simulation 0` und `1` | Was FluidNinja beiträgt |
| `bcs.LivingWorld.ShipFoam 0` und `1` | Ohne und mit kräftigem Schaum am Rumpf (Standard 0,1) |
| `bcs.LivingWorld.TrailFoam 0` und `2` | Ohne Spur, dann wieder wie im Standard |
| `bcs.LivingWorld.TrailFoam 2 120` | Eine Spur, die bei ruhigem Meer 120 s lang zu sehen ist |
| `bcs.LivingWorld.TrailFoam 2 80 0` und `2 80 1` | Eine Spur wie bei ruhigem Meer, dann wieder nach Wetter |

Beide Schaumbefehle schreiben ins Log, wie viel Schaum links und rechts liegt und wie weit die Spur seitlich abweicht.

**Im Code:** `LivingHull.cpp`, `LivingWake.cpp`, `LivingFoam.cpp`, `LivingNinja.cpp`, Shader `hull.hlsl`, `wake.hlsl`, `foam.hlsl`, `ocean.hlsl`.
