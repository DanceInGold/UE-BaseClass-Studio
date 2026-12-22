# 🌍 Weltsystem · Kartendaten

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Das Spiel braucht kein Internet. Alle Küsten stehen in **einer Datei** `Content/WorldMap/World.bcsmap`, die ein Skript des Tools baut.

```mermaid
flowchart LR
    NE[(Natural Earth<br/>grob, weltweit)] --> B
    OSM[(OpenStreetMap<br/>fein)] --> B[pnpm world:map build]
    B --> P[("World.bcsmap")]
    P -- install --> U[Unreal-Projekt]
    P -. "Genauere Karte" .-> A[App › Weltkarte]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class B self
    class NE,OSM,P,U,A s
```

## Welches Paket

| Paket | Bauen | Größe | Küste |
|---|---|---|---|
| Grundkarte, liegt im Repo | nichts | 3,9 MB | grob, bis Stufe 6 |
| **ein Revier genau**, empfohlen zum Entwickeln | siehe unten | 54 MB mit Nordsee und Deutscher Bucht | dort bis Stufe 15 |
| ganze Welt | `--osm-world` | etwa 930 MB | überall bis Stufe 12 |

## Ein Revier bauen

```text
pnpm world:map download                            einmal, etwa 930 MB
pnpm world:map build --region deutsche-bucht
pnpm world:map install "<Projekt>"
```

| Option | Wirkung |
|---|---|
| `--region <Name>[:Stufe]` | fertige Namen: `deutsche-bucht`, `nordsee`, `ostsee`, `aermelkanal`, `mittelmeer`. Mehrfach möglich |
| `--region "Fidschi:176,-20,180,-15:14"` | eigenes Revier: Westen, Süden, Osten, Norden in Grad, dann die Stufe. Über 180° hinweg zwei Reviere |
| `--osm-world` | ganze Welt aus OpenStreetMap, braucht etwa 8 GB Arbeitsspeicher |
| `--out <Datei>` | anderer Ort, Standard `out/world/World.bcsmap` |

`pnpm world:map info` zeigt Stufen, Größen und Quellen eines Pakets. Alle Optionen: `pnpm world:map --help`.

## Stufen

Jede Stufe halbiert die Kante einer Kachel. Angaben am Äquator bei `CellSize` 61150.

| Stufe | Kachel | Wofür |
|:-:|---|---|
| 0 | ganze Welt | Übersicht |
| 6 | 626 km | Ende der Grundkarte |
| 9 | 78 km | Messbereich 48 sm |
| 11 | 19,6 km | Küste in der Ferne |
| 15 | 1,2 km | Küste direkt am Schiff, Häfen |
| 16 | 611,5 m | eine Zelle von World Partition |

Fehlt eine feine Kachel, gilt die gröbere darüber. Löcher gibt es nicht.

## Lizenzen

| Quelle | Lizenz | Pflicht |
|---|---|---|
| [Natural Earth](https://www.naturalearthdata.com/) | gemeinfrei | keine |
| [OpenStreetMap](https://www.openstreetmap.org/copyright), Küsten von [osmdata.openstreetmap.de](https://osmdata.openstreetmap.de/) | ODbL 1.0 | **Im Spiel nennen**, z. B. im Abspann: *© OpenStreetMap contributors*. Wer die Kartendatei weitergibt, gibt sie unter ODbL weiter |

Die Quellen stehen auch im Paket selbst, `pnpm world:map info` zeigt sie.
