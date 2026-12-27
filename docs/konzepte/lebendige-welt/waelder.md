# Wälder

[Übersicht](README.md) · zurück: [Orte und Häfen](orte-und-haefen.md) · weiter: [Tiere](tiere.md)

> **Die Idee:** Jeder Platz auf der Erde hat eine feste Zufallszahl. Sie entscheidet, ob dort ein Baum steht, darum sieht dieselbe Küste jedes Mal gleich aus.

![Vier Stufen des Waldes nach Entfernung](bilder/wald-entfernung.svg)

Die Entfernungen gelten für den Standard von 10 km (`ForestRange`). Die Stufen wachsen mit: 12 % und 36 % davon.

## Vom Boden zum Baum

```mermaid
flowchart LR
    LAND[Landstück des<br/>Weltsystems] --> PLATZ[Raster von Plätzen<br/>7 m nah, 10 m mittel, 42 m fern]
    PLATZ --> FRAGE{Darf hier<br/>etwas wachsen?}
    ORT[Belegt von<br/>einem Ort?] --> FRAGE
    FRAGE -->|nein| LEER[Bleibt frei]
    FRAGE -->|ja| ART[Welche Pflanze?<br/>nach Landschaft und Hain]
    ART --> WALD[Baum mit Größe<br/>und Drehung]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class LAND,ORT e
    class PLATZ,FRAGE,ART,LEER s
    class WALD a
```

| Was zählt | Wirkung |
|---|---|
| Waldkarte des Weltsystems | Wo überhaupt Wald ist, dazu eigene Haine und Lichtungen von etwa 200 m |
| Hang | Ab etwa 30° wird es licht, ab etwa 47° steht nichts mehr |
| Abstand zum Ufer | Erst ab 9 bis 26 m, Palmen stehen näher am Strand. Am Wasser bleiben Bäume niedriger |
| Höhe | Oberhalb der Baumgrenze steht nichts, je nach Landschaft bei 250 bis 2.600 m |
| Fels und Schnee | Machen den Wald dünner |

## Was wo wächst

| Landschaft | Bäume | Dazu | Dichte | Baumgrenze |
|---|---|---|---|---|
| Polar | keine | Steine | 0 % | |
| Tundra | kleine Birken | Büsche | 15 % | 250 m |
| Nadelwald | Fichten, Kiefern, Birken | Büsche | 95 % | 900 m |
| Atlantikküste | Eichen, Buchen, Kiefern | Ginster | 50 % | 500 m |
| Laubwald | Buchen, Eichen, Birken, Ahorn | Büsche | 80 % | 1.600 m |
| Mittelmeer | Oliven, Pinien, Zypressen | Büsche, Ginster | 55 % | 1.700 m |
| Wüste | Dattelpalmen, Akazien | Steine | 5 % | 900 m |
| Savanne | Akazien, einzelne Palmen | Büsche | 40 % | 1.800 m |
| Regenwald | Tropenbäume, Kokospalmen, Bambus | Büsche | 100 % | 2.600 m |
| Atoll | Kokospalmen | Büsche | 80 % | 1.500 m |
| Ostasien | Kiefern, Ahorn, Bambus, Buchen | Büsche | 90 % | 2.000 m |
| Steppe | Birken, Eichen | Büsche | 15 % | 1.500 m |

Gras steht überall außer in Polargebieten und Wüsten, dort liegen Steine.

## Warum es flüssig bleibt

```mermaid
flowchart LR
    A[Alle 0,2 s: Welche<br/>Landstücke fehlen?] --> B[Bis zu 3 Stücke<br/>im Hintergrund rechnen]
    B --> C[Höchstens 1 Stück<br/>pro Bild einsetzen]
    C --> D[Gleiche Bäume<br/>gemeinsam zeichnen]
    D --> E[Nanite zeigt nur so viele<br/>Dreiecke wie nötig]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class A,B,C,D s
    class E a
```

| Kniff | Warum |
|---|---|
| Etwas Spiel an den Grenzen | An einer Grenze baut sich der Wald nicht ständig um |
| Alter Wald bleibt 2,5 s stehen | Wird das Land feiner, blinkt nichts |
| Schatten bleiben gespeichert | Wind zeichnet sie nicht jedes Mal neu |
| Wind nur bis 600 m | Weiter weg sieht ihn niemand |

## Jahreszeit und Wetter

Alles im Material, kein Baum wird dafür getauscht: Herbstfarben von Mitte September bis Dezember (im Süden ein halbes Jahr später, erst ab 32° Breite), nasse Blätter, Schnee, Wind.

## Einstellen

Ein eigenes System: die Komponente **Forests** am `BcsLivingWorldActor`. *System › Eingeschaltet* räumt alle Pflanzen ab.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Wälder* | Eine bewaldete Küste nach denselben Regeln, im Sommer und im Herbst, und Karten von oben |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Wald bis Entfernung**, dunkel einzelne Bäume, hell ganze Haine:

![Drei Bilder: Wald bis 3, 10 und 20 km](bilder/wald-reichweite.jpg)

**Dichte**:

![Drei Bilder: Dichte 0,25, 1 und 2](bilder/wald-dichte.jpg)

**Waldanteil**:

![Drei Bilder: Waldanteil 0, 1 und 2](bilder/wald-anteil.jpg)

**Größe der Bäume**:

![Drei Bilder: Größe 0,5, 1 und 1,5](bilder/wald-baumgroesse.jpg)

**Gras bis Entfernung**, das Schiff liegt 200 m vor dem Ufer:

![Drei Bilder: Gras bis 0, 450 und 1000 m](bilder/wald-gras.jpg)

**Herbstfarben** Ende Oktober:

![Drei Bilder: Herbstfarben 0, 0,5 und 1](bilder/wald-herbst.jpg)

> Die Bilder zeigt die Vorschau der App. In Unreal sind Modelle, Licht und Wasser feiner.

<!-- Werte forests: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Wald bis Entfernung**<br/>`ForestRange` | 10 km (1 bis 20) | So weit um das Schiff stehen Bäume. Weiter kostet mehr Leistung. | Ab wann eine Küste bewaldet aussieht<br/>Wie weit einzelne Bäume statt ganzer Haine stehen | Dichte und Größe der Bäume<br/>Gras |
| **Dichte**<br/>`PlantDensity` | 1 (0,25 bis 2) | Wie eng Bäume, Büsche und Gras stehen. Höher kostet mehr Leistung. | Abstand zwischen den Pflanzen | Wo Wald ist und wo Wiese<br/>Größe der Bäume |
| **Waldanteil**<br/>`ForestAmount` | 1 (0 bis 2) | Wie viel vom Land Wald ist. 0 lässt nur Büsche und Gras, 2 schließt fast alle Lichtungen. | Größe der Wälder und Lichtungen | Abstand der Bäume im Wald<br/>Fels, Schnee und Baumgrenze bleiben frei |
| **Größe der Bäume**<br/>`TreeSize` | 1 (0,5 bis 1,5) | Vervielfacht die Höhe aller Bäume. | Höhe und Breite der Bäume | Zahl und Platz der Bäume<br/>Büsche und Gras |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Gras bis Entfernung**<br/>`GrassRange` | 450 m (0 bis 1000) | So weit um das Schiff stehen Gras, Schilf und Steine. | Wiesen dicht am Ufer | Bäume und Büsche |
| **Herbstfarben**<br/>`AutumnColors` | 1 (0 bis 1) | Wie stark sich Laub im Herbst färbt. | Farbe der Laubbäume von Mitte September bis Dezember | Nadelbäume und Palmen<br/>Die anderen Jahreszeiten |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Wald bis Entfernung | Wirkt nicht: Im Level fehlt ein Weltsystem mit Land. |
| Gras bis Entfernung | In niedriger Qualität gibt es kein Gras. |
| Herbstfarben | Gerade ist kein Herbst. Er kommt nur ab 32° Breite, im Süden ein halbes Jahr später. |

<!-- Ende Werte forests -->

Die Qualitätsstufe rechnet noch einmal darauf, siehe [Technik](technik.md#qualitätsstufen). Die eigenen Werte bleiben dabei, wie sie sind.

## Verbinden mit anderen Systemen

```mermaid
flowchart LR
    ORTE[Orte und Häfen] -->|belegter Platz| WALD[Wälder]
    ZONE[Zone, eigene Basis] -->|KeepFree an<br/>Orte und Häfen| ORTE
    WETTER[Wetter] -->|Wind, Nässe, Schnee| WALD
    HIMMEL[Himmel] -->|Datum für den Herbst| WALD
    WALD --> BILD[Küste im Bild]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ORTE,ZONE,WETTER,HIMMEL e
    class WALD s
    class BILD a
```

| Funktion | Wofür |
|---|---|
| `KeepFree`, `ReleaseArea` an *Towns* | Eine Fläche ohne Häuser und Bäume: [Orte und Häfen](orte-und-haefen.md#verbinden-mit-anderen-systemen) |
| `Replant()` | Alles neu pflanzen, z. B. wenn sich das Land geändert hat. Die alten Bäume bleiben, bis die neuen fertig sind |
| `GetPlantCount()` | Wie viele Pflanzen gerade stehen |

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.Forests.Rebuild` | Pflanzt alles neu, der Wald sieht danach gleich aus |
| `bcs.Forests.Enable <0\|1>` | Nur dieses System aus oder an |
| `bcs.Forests.Set <Name> <Zahl>` | Einen Wert setzen, ohne Namen kommt die Liste |
| `bcs.Forests.List` | Zustand, alle Werte und Hinweise ins Log, wie `LogSystem()` |
| `bcs.Forests.Debug 1` | Dasselbe laufend auf dem Bildschirm |

## Für später geprüft

| Technik in UE 5.8 | Stand | Einschätzung |
|---|---|---|
| [Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage) | experimentell | Der richtige Weg für sehr dichte Wälder mit Wind, sobald er stabil ist |
| [Quixel Megaplants, Procedural Vegetation Editor](https://www.unrealengine.com/en-US/news/unreal-engine-5-8-is-now-available) | kostenlos auf Fab, Editor experimentell | Könnte die berechneten Bäume 1:1 ersetzen, das Setzen bleibt gleich |

**Im Code:** `PlantsOf` und `ScatterPlants` in `TownPlanner.h`, `BcsLivingForests.cpp`, Shader `foliage.hlsl` und `foliage_wind.hlsl`, Bäume aus `scripts/living-world/trees.mjs`.
