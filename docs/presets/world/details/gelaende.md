# 🌍 Weltsystem · Gelände

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Berge, Strände und Klippen entstehen im Spiel aus drei Zahlen je Punkt der Karte: **Höhe**, **Rauheit** und **Steilheit der Küste**. Die feinen Formen dazwischen rechnet das Weltsystem selbst, überall gleich bei jedem Start.

```mermaid
flowchart LR
    K[("Höhen der Karte<br/>alle 150 m bis 10 km")] --> M
    L[("Küstenlinie")] --> M[⛰️ ein Stück Land<br/>64 × 64 Zellen]
    R[Rauschen] --> M
    M -- sichtbar --> N[Netz mit Farben]
    M -- unsichtbar --> B[Blöcke für die<br/>Physik der Schiffe]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class M self
    class K,L,R,N,B s
```

## Strand oder Klippe

| | Strand | Klippe |
|---|---|---|
| Wann | Land hinter der Küste steigt flach an | Land steigt steil an |
| Über Wasser | läuft über `BeachWidth` (6000 cm) flach aus | steigt auf höchstens etwa `CliffHeight` (8000 cm) |
| Unter Wasser | wird langsam tiefer | fällt gleich steil ab |

Dazwischen geht es fließend über. Mit `CliffBias` lässt sich die ganze Welt verschieben: `-1` nur Strände, `0` wie in der Karte, `1` nur Klippen.

### Flussufer und Kai

Flüsse und Häfen aus `world/waterways` haben ein eigenes Ufer, damit große Schiffe auch in schmalen Becken fahren.

| | Fluss, z. B. Elbe | Hafen und Kanäle |
|---|---|---|
| Über Wasser | wie ein Strand oder eine Klippe | Kaimauer, 4 m hoch, dahinter flach |
| 20 m vor dem Ufer | gut 3 m tief | 30 m tief (`CoastDepth`) |
| 50 m vor dem Ufer | knapp 12 m tief | 30 m tief |

### Tiefes Wasser für Häfen

An einem Strand ist das Meer 100 m vor dem Ufer erst gut 4 m tief. Wer dort ein Schiff braucht, meldet eine Fläche an, und das Weltsystem senkt den Meeresboden.

```mermaid
flowchart LR
    ORTE[Lebendige Welt:<br/>Kai und Zufahrt] -->|SetDeepWater| FL[Fläche mit Name,<br/>Größe, Tiefe]
    EIGEN[Eigenes Dock,<br/>Zone, Auftrag] -->|SetDeepWater| FL
    FL --> BODEN[Boden sinkt nur dort,<br/>rundum steigt er 1:2 an]
    BODEN --> NEU[Betroffene Stücke<br/>werden neu gerechnet]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class ORTE,EIGEN e
    class FL,BODEN,NEU s
```

| Funktion | Was sie tut |
|---|---|
| `SetDeepWater(Source, Location, Yaw, HalfLength, HalfWidth, Depth)` | Rechteck auf See, mindestens so tief. Maße in cm, halbe Länge und Breite, höchstens `CoastDepth` tief |
| `RemoveDeepWater(Source)` | Boden wieder wie in der Karte |

- **Land bleibt**, auch wenn das Rechteck darüber liegt. Eine Zufahrt braucht also Wasser, wo sie liegt.
- Derselbe Name ändert die Fläche, das alte Stück Boden bleibt stehen, bis das neue fertig ist.
- Die Flächen gelten bis zum Ende des Spiels und werden nicht gespeichert. Wer sie braucht, meldet sie beim Start an.
- Die [Hafenstädte der lebendigen Welt](../../../konzepte/lebendige-welt/orte-und-haefen.md#tiefes-wasser-am-kai) machen das von selbst.


## Einstellen

| Ich will … | Einstellung | Wo |
|---|---|---|
| höhere oder flachere Berge | `HeightScale` (1.0) | *World › Terrain* |
| genaue Höhen in Metern statt echter Hangneigung | `bKeepSlopes` (an) aus. Die Karte dehnt das Land zu den Polen hin, bei 54° um das 1,7-Fache, die Höhen wachsen sonst bis zum 2,5-Fachen mit | *World › Terrain* |
| mehr oder weniger feine Formen | `TerrainDetail` (1.0), `0` ist glatt | *World › Terrain* |
| breitere Strände, höhere Klippen | `BeachWidth`, `CliffHeight`, `CliffWidth` (1200 cm) | *World › Terrain* |
| andere Farben | `GrassColor`, `ForestColor`, `DryColor`, `RockColor`, `SandColor`, `SnowColor` | *World › Terrain*, erweitert |
| die Küste genau wie in der groben Karte | `CoastWiggle` (20000 cm) auf `0`. Feine Karten verändert es nie | *World › Terrain*, erweitert |
| flaches Land wie früher | `bUseMapHeights` aus, `LandHeight` (1500 cm) | *World › Terrain* |

Danach `bcs.WorldSystem.Rebuild`.

## Material

Die Vertex-Farbe ist die **fertige Farbe** des Bodens. Das kleinste sinnvolle Material ist darum schnell gebaut:

1. Neues Material `M_Land`, Node **Vertex Color**, *RGB* auf *Base Color*.
2. *Roughness* `0.9`, *Specular* `0.2`.
3. Am `BP_WorldSystem` als `LandMaterial` eintragen.

Für Texturen aus der Nähe liefert das Netz alles Nötige mit, ohne teures *World Aligned Texture*:

| Kanal | Inhalt | Benutzen für |
|---|---|---|
| UV0 | Weltposition, eine Wiederholung je 10 m | Texturen von Gras, Sand, Fels |
| UV1 | Sand, Fels (0 bis 1) | mischen mit *Lerp* |
| UV2 | Schnee, Wald (0 bis 1) | mischen mit *Lerp* |
| UV3 | Abstand zum Wasser in Metern, Klippenanteil | nasser Sand, Brandung |

Ohne `LandMaterial` zeigt der Editor nur die Vertex-Farben. Für das fertige Spiel braucht es ein eigenes Material.

## Leistung

Gerechnet wird im Hintergrund, je Bild kommt höchstens ein Stück dazu. Außerhalb von Unreal gemessen: 25 bis 85 Stücke mit 65.000 bis 560.000 Dreiecken, 1 bis 5 ms je Stück.

| Reihenfolge | Einstellung | Wirkung |
|:-:|---|---|
| 1 | `FinestCoastStage` 16 → 15 | Boden halb so fein, viel weniger Stücke am Schiff |
| 2 | `CoastSplitDistance` 1.0 → 0.75 | feine Stücke nur dichter am Schiff |
| 3 | `ShadowCoastStage` 14 → 15 | weniger Land wirft Schatten |
| 4 | `CoastRadius` 60 km → 30 km | weniger fernes Land, bringt am wenigsten |

**Messen:** `stat unit` an, dann `bcs.WorldSystem.Terrain 0` und `1`. Der Unterschied ist alles, was das Sichtbare kostet.

## Prüfen

| Schritt | Erwartung |
|---|---|
| `bcs.WorldSystem.List` | Zeile mit Stücken, Dreiecken, Blöcken, Bauzeit und geladenen Höhen |
| `bcs.WorldSystem.Goto 36.0 -5.6` | Berge an beiden Seiten der Straße von Gibraltar, geht mit jeder Karte |
| `bcs.WorldSystem.Goto 51.13 1.42` | Klippen von Dover, mit *Ärmelkanal* und *Feine Höhen* |
| `bcs.WorldSystem.Goto 53.885 8.7` | flache Küste bei Cuxhaven, mit *Deutsche Bucht* und *Feine Höhen* |
| `bcs.WorldSystem.Goto 53.5437 9.955` | Elbe vor den Landungsbrücken mit Kaimauern, mit *Hamburg und Elbe* ([mehr Orte](hamburg.md#prüfen)) |
| `bcs.WorldSystem.DeepWater 15` nah am Strand, dann `.Ground` | Boden unter dem Schiff 15 m tief, `.DeepWater 0` stellt ihn zurück |
| `bcs.WorldSystem.Ground` | Boden an der Kamera und an der nächsten Küste: Höhe, Neigung, Abstand zum Wasser, Klippenanteil |

## Für eigene Klassen

`GetGroundAt` sagt an einer Stelle Höhe, Normale, Neigung, Abstand zum Wasser und Klippenanteil. Damit lassen sich später Bäume, Häfen oder Gebäude dort setzen, wo sie hinpassen.

## Grenzen

- Molen und Inseln schmaler als etwa 10 m fehlen, eine Zelle ist 9,5 m breit.
- Kommt man näher, tauscht ein Stück gegen feinere. Den Wechsel sieht man an Bergkanten.
- Becken schmaler als etwa 20 m werden nicht überall ganz tief, dafür sind die Zellen zu groß.
- Die grobe Weltkarte kennt nur alle 10 km eine Höhe. Berge stehen richtig, ihre Form ist erfunden.
- Kein Wasser an Land: Flüsse und Seen fehlen, außer der [Elbe bis Hamburg](hamburg.md).

## Fehlersuche

| Problem | Ursache und Abhilfe |
|---|---|
| Land überall 15 m hoch | Karte ohne Höhen. `List` zeigt *NOT IN THE MAP FILE*, dann die [Karte neu installieren](kartendaten.md) |
| Land schwarz oder einfarbig | `LandMaterial` benutzt die Vertex-Farbe nicht |
| Strand flimmert mit dem Wasser | `SeaLevel` muss die Höhe des Water Body Ocean sein |
| Schiff stößt an unsichtbares Land | Blöcke sind gröber als das Bild. `bcs.WorldSystem.Debug 1` zeigt die Stücke, `CoastCollisionRadius` auf `0` schaltet die Kollision ab |
