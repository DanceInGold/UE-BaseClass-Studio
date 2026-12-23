# 🌍 Weltsystem · Kartendaten

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Das Spiel braucht kein Internet. Alle Küsten und Höhen stehen in **einer Datei** `Content/WorldMap/World.bcsmap`. Das Editor-Plugin lädt, baut und installiert sie.

```mermaid
flowchart LR
    NE[(Natural Earth<br/>grob, weltweit)] --> B
    OSM[(OpenStreetMap<br/>fein)] --> B[Tools › Weltkarte installieren]
    AWS[(Terrain Tiles<br/>Höhen)] --> B
    B --> P[("World.bcsmap<br/>im Projekt")]
    P --> W[🌍 Weltsystem]
    P -. "Genauere Karte" .-> A[App › Weltkarte]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class B self
    class NE,OSM,AWS,P,W,A s
```

## Im Editor installieren

1. **Tools › Weltkarte installieren** öffnen, oder den Knopf im Fenster **BaseClass Studio**.
2. Eine Weltkarte wählen, dazu beliebig viele Reviere und für diese **Feine Höhen**.
3. **Installieren**. Der Editor bleibt benutzbar, das Fenster darf zu.

| Karte | Größe | Küste | Bauen dauert etwa |
|---|---|---|---|
| Grobe Weltkarte | 10 MB | grob, bis Stufe 6 | nichts, liegt bei |
| Ganze Welt genau | 930 MB | überall bis Stufe 12 | 2 min, 4 GB Arbeitsspeicher |
| + Deutsche Bucht, empfohlen zum Entwickeln | 16 MB | dort bis Stufe 15 | 10 s |
| + Ärmelkanal | 32 MB | dort bis Stufe 15 | 10 s |
| + Mittelmeer | 133 MB | dort bis Stufe 15 | 20 s |
| + Nordsee | 173 MB | dort bis Stufe 15 | 20 s |
| + Ostsee | 397 MB | dort bis Stufe 15 | 40 s |

| + Feine Höhen | je Revier, siehe unten | unverändert, Berge und Klippen genauer | siehe unten |

Zeiten von einem Rechner mit 4 Kernen. Vor der ersten genauen Karte lädt das Plugin **einmalig 930 MB**, danach geht alles ohne Internet.

| Gut zu wissen | |
|---|---|
| **Abbrechen** | die Karte im Projekt bleibt, ein halber Download geht beim nächsten Mal weiter |
| Zwischenspeicher | etwa 1,3 GB Rohdaten plus die zuletzt gebaute Karte, für alle Projekte gemeinsam. Mit Repo in `out/world`, sonst im Cache-Ordner des Benutzers |
| **Leeren** | löscht den Zwischenspeicher. Die nächste Karte lädt den neuesten Stand von OpenStreetMap |
| Voraussetzung | [Node.js](https://nodejs.org) 22 oder neuer. Das Plugin merkt sich beim Installieren, wo es liegt |
| Git | Karten über 100 MB nimmt GitHub nicht an. `Content/WorldMap/World.bcsmap` in die `.gitignore` oder nach Git LFS |

### Höhen

| | Punkt alle | Karte größer um | Einmalig laden | Bauen |
|---|---|---|---|---|
| grob, immer dabei | 9,8 km | 6 MB | nichts | nichts |
| fein: Deutsche Bucht | 150 m | 2 MB | 45 MB | 10 s |
| fein: Ärmelkanal | 150 m | 30 MB | 180 MB | 2 min |
| fein: Nordsee, Ostsee | 150 m | 200 bis 350 MB | 1 bis 1,7 GB | 10 bis 15 min |
| fein: Mittelmeer | 150 m | 550 MB | 3 GB | 25 min |

Außer für die Deutsche Bucht sind die Werte geschätzt. Was die Höhen im Spiel tun: [Gelände](gelaende.md).

### Konsole

| Befehl | Wirkung |
|---|---|
| `bcs.Studio.Map` | Zustand, Pfad zu Skript und Node, ids der Karten |
| `bcs.Studio.Map install osm-world,deutsche-bucht` | installieren ohne Fenster |
| `bcs.Studio.Map cancel` | abbrechen |
| `bcs.Studio.Map clean` | Zwischenspeicher leeren |

### Wenn etwas nicht klappt

| Meldung | Abhilfe |
|---|---|
| *Node.js fehlt* | installieren und **Neu einlesen**, oder den Pfad in das Feld darunter eintragen |
| *Dem Plugin fehlt das Kartenskript* | Plugin mit `pnpm build:plugin --install` oder `update-tool.mjs` neu installieren |
| *lässt sich nicht ersetzen* | das Spiel im Editor beenden, noch einmal klicken. Gebaut wird dabei nicht neu |
| *unerwartet beendet* | meist zu wenig Arbeitsspeicher. Andere Programme schließen oder nur Reviere wählen |

### Eine Karte ergänzen

Die Auswahl steht in [`world/map-packages.json`](../../../../world/map-packages.json), der Code des Plugins kennt keine einzelne Karte. Eine neue Option braucht nur `args` für `pnpm world:map build`.

## Im Terminal bauen

Für eigene Reviere und Stufen, im Repo-Ordner des Tools:

```text
pnpm world:map setup "<Projekt>" --select deutsche-bucht     dasselbe wie das Fenster
pnpm world:map download natural-earth osm                    oder einzeln: laden,
pnpm world:map build --region "Fidschi:176,-20,180,-15:14"   bauen,
pnpm world:map install "<Projekt>"                           installieren
```

| Option für `build` | Wirkung |
|---|---|
| `--region <Name>[:Stufe]` | fertige Namen: `deutsche-bucht`, `nordsee`, `ostsee`, `aermelkanal`, `mittelmeer`. Mehrfach möglich |
| `--region "Fidschi:176,-20,180,-15:14"` | eigenes Revier: Westen, Süden, Osten, Norden in Grad, dann die Stufe. Über 180° hinweg zwei Reviere |
| `--osm-world` | ganze Welt aus OpenStreetMap |
| `--heights base` | grobe Höhen aus der Grundkarte (Standard), `none` ohne |
| `--heights 12` | feine Höhen in den Revieren, 10 bis 14. Eine Stufe mehr: doppelt so fein, viermal so groß |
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

| [Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) (Höhen) | je Quelle frei, auch kommerziell, [mit Nennung](https://github.com/tilezen/joerd/blob/master/docs/attribution.md) | **Im Spiel nennen**. Den fertigen Text zeigt `pnpm world:map info`, feine Höhen haben einen längeren |

Die Quellen stehen auch im Paket selbst, `pnpm world:map info` zeigt sie.
