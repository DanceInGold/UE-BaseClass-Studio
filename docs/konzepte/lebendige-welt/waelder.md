# Wälder

[Übersicht](README.md) · zurück: [Orte und Häfen](orte-und-haefen.md) · weiter: [Tiere](tiere.md)

> **Die Idee:** Jeder Platz auf der Erde hat eine feste Zufallszahl. Sie entscheidet, ob dort ein Baum steht, darum sieht dieselbe Küste jedes Mal gleich aus.

![Vier Stufen des Waldes nach Entfernung](bilder/wald-entfernung.svg)

Die Entfernungen gelten für den Standard von 10 km (`ForestRadius`). Die Stufen wachsen mit: 12 % und 36 % davon.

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

## Für später geprüft

| Technik in UE 5.8 | Stand | Einschätzung |
|---|---|---|
| [Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage) | experimentell | Der richtige Weg für sehr dichte Wälder mit Wind, sobald er stabil ist |
| [Quixel Megaplants, Procedural Vegetation Editor](https://www.unrealengine.com/en-US/news/unreal-engine-5-8-is-now-available) | kostenlos auf Fab, Editor experimentell | Könnte die berechneten Bäume 1:1 ersetzen, das Setzen bleibt gleich |

**Im Code:** `PlantsOf` und `ScatterPlants` in `TownPlanner.h`, `LivingLand.cpp`, Shader `foliage.hlsl` und `foliage_wind.hlsl`, Bäume aus `scripts/living-world/trees.mjs`.
