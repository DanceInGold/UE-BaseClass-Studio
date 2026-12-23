# Konzept: Weltsystem, Seekarte und Erfassungssystem

> **Status:** umgesetzt, in Unreal noch nicht getestet. Grundlage ist das Anforderungsdokument „Weltsystem, Seekarte und Radar“ vom 22.12.2026. Für Nutzer: [Preset Weltsystem](../presets/world/README.md), [Seekarte](../presets/terminal_content/details/seekarte.md). Entscheidung: [ADR 0009](../adr/0009-weltsystem-kacheln-zur-laufzeit.md).

## Überblick

```mermaid
flowchart TB
    subgraph Tool["Tool, offline"]
        RAW[(Natural Earth,<br/>OpenStreetMap)] --> PIPE[world-map.mjs]
        PIPE --> PACK[("World.bcsmap")]
        APP[App › Weltkarte] --> ZONES[("WorldZones.json")]
    end
    subgraph Spiel
        WS[🌍 Weltsystem<br/>ws_*]
        WS --> COAST[Küste und Packeis<br/>als Mesh]
        WS --> CHART[Seekarte tc_chart]
        WS --> EV[Zonen-Events]
        WP[World Partition] --> PORT[handgebaute Orte]
    end
    PACK --> WS
    ZONES --> WS
    PACK -. Grundkarte .-> APP

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class RAW,PIPE,PACK,APP,ZONES,WS,COAST,CHART,EV,WP,PORT s
```

Karte, Küste und Echos kommen aus **denselben Kacheln**. Was der Schirm zeigt, steht also auch draußen.

## Maße

| Größe | Wert |
|---|---|
| Projektion | Mercator auf der Kugel, winkeltreu |
| Achsen | Norden = +X, Osten = +Y, Yaw = Kurs, Ursprung bei 0° N 0° E |
| Weltbreite W | 65.536 × 611,5 m = 40.075,264 km, der Äquator |
| Zelle | 611,5 m, eine Kachel der Stufe 16 und eine Zelle von World Partition |
| Seemeile | 185.200 cm der Ebene, wahlweise echte Meilen |
| Weltposition | `double`, einzige Wahrheit. Breite und Länge werden immer daraus berechnet |
| Genauigkeit | Hin und zurück unter 1 cm, geprüft in `packages/core/test/world.test.ts` und `scripts/test/world-cpp.test.mjs` |

Kartenmeilen sind nur am Äquator echte Meilen. Bei 54° misst 1 Karten-sm in echt 0,59 sm, bei 80° nur 0,17 sm.

## Naht bei 180°

```mermaid
flowchart LR
    A["… 179° E"] --- N{{180°}} --- B["179° W …"]
    B -. "50 km dahinter:<br/>alles Bewegliche − W" .-> C["… 179° W<br/>am Westrand"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,N,B,C s
```

Jede Entfernung geht über `WrapEast` und nimmt damit den kürzeren Weg. Kacheln werden modulo gerechnet, die Küste hinter der Naht steht schon da, bevor das Schiff sie erreicht. Der Versatz passiert erst 50 km dahinter, damit er beim Kreuzen auf der Linie nicht ständig auslöst.

## Kachelpaket `.bcsmap`

Zahlen in Little Endian. Lesen und schreiben: `packages/core/src/world/format.ts`, im Spiel `ws_tiles`.

| Teil | Inhalt |
|---|---|
| Kopf, 64 Byte | `BCSMAP01`, Version, Anzahl der Einträge, Lage von Verzeichnis und Beschreibung |
| Kacheln | je Kachel Ebenen mit Kennung (1 Land, 4 Höhen, 2 Tiefe und 3 Seezeichen reserviert) |
| Beschreibung, JSON | Name, Quellen mit Lizenz, weltweite Stufe, Reviere |
| Verzeichnis, 24 Byte je Eintrag | sortiert nach Stufe, Zeile, Spalte. Zustand der vier Kinder: Wasser, Land, eigener Eintrag, gröbere gilt |
| Höhen, 24 Byte je Eintrag | zweites Verzeichnis, Ort und Anzahl im Kopf ab Byte 40. Steht dort 0, hat das Paket keine Höhen |

Ganz Wasser und ganz Land stehen nur im Verzeichnis. Darum braucht der größte Teil der Erde keinen Platz.

Landflächen sind fertig in Dreiecke zerlegt, Punkte mit 16 Bit je Achse (Stufe 15: 2 cm). Das Spiel muss nichts mehr triangulieren.

Die Stücke der Küste stehen nach Ufer sortiert: erst Meer, dann Fluss, dann Kai. Dazwischen steht je ein Trenner, ein Stück mit zweimal demselben Punkt. Kacheln ohne Fluss und Hafen haben keine Trenner.

### Höhenkachel

69 × 69 Punkte: 64 Zellen und zwei Punkte Rand, damit jede Kachel ohne Nachbarn auskommt. Je Punkt drei Werte, als Unterschied zum Nachbarn gespeichert und mit zlib gepackt.

| Wert | Bits | Bedeutung |
|---|:-:|---|
| Höhe | 16 | Wurzel der Höhe, also am Meer genau und im Gebirge gröber. Nur Land gemittelt |
| Rauheit | 8 | mittlere Abweichung zwischen den Punkten, daraus wird im Spiel Rauschen |
| Steilheit | 8 | 0 Strand, 1 Klippe |

Weltweit gibt es nur Stufe 6 (alle 9,8 km ein Punkt), in Revieren zusätzlich Stufe 8 bis 12 (alle 150 m). Warum so: [ADR 0010](../adr/0010-gelaende-aus-groben-hoehen.md).

## Laden im Spiel

| Schritt | Verhalten |
|---|---|
| Bedarf | Küste ums Schiff, dazu der Ort in `LoadAheadTime` in Fahrtrichtung, dazu die Karte der offenen Terminals |
| Laden | bis zu `MaxTileLoads` Kacheln gleichzeitig, außerhalb des Game Threads |
| Lücke | nächste gröbere Kachel steht ein, die Basiskacheln bleiben immer geladen |
| Budget | über `TileBudgetMB` gehen die am längsten unbenutzten |
| Mesh | höchstens `CoastPatchesPerFrame` Stück Küste je Bild |

## Zonen `WorldZones.json`

```json
{
  "format": "bcs-zones",
  "version": 1,
  "zones": [
    { "id": "nordsee", "name": "Nordsee", "side": "enemy", "source": "sea:north-sea", "polygons": [[[[4, 51], [9, 54], [5, 60]]]] }
  ]
}
```

Punkte als Länge und Breite in Grad, erster Ring außen, weitere sind Löcher. Eine Zone über 180° zählt weiter (175 bis 185). Die 295 Seegebiete der App liegen in `world/sea-areas.json`.

## Vorläufige Entscheidungen

Getroffen ohne Rückfrage, alle an einer Stelle änderbar.

| Frage | Jetzt | Ändern |
|---|---|---|
| Engine und Streaming (E-1) | UE 5.8 mit World Partition | – |
| Maßstab (E-3) | 1:1 | `CellSize` |
| Seemeile (E-2) | 1852 m der Ebene | `bTrueNauticalMiles` |
| Umlauf (E-4) | alles im selben Bild versetzen, 50 km hinter 180° | `WrapMargin`, Baustein `ws_wrap` |
| Grenze im Norden und Süden (E-5) | Packeis bei 80° | `IceLatitude` |
| Feinheit (E-6) | im Repo grob bis Stufe 6, Reviere bis 15, weltweit 12. Das Weltpaket (930 MB) liegt nicht im Repo | *Tools › Weltkarte installieren* oder `pnpm world:map build` |
| Spieler (E-7) | Einzelspieler | – |
| Wassertiefen und Seezeichen (E-8) | später, im Format vorbereitet | neue Ebene in `format.ts` |
| Land (E-9) | echte Höhen, Details erzeugt. Weltweit grob, fein nur in Revieren | `bUseMapHeights`, `--heights` |
| Höhen auf der gedehnten Karte | wachsen mit, damit Hänge so steil sind wie in echt, höchstens 2,5-fach | `bKeepSlopes` |
| Umkreis und Feinheit des Landes | 60 km, am Schiff 9,5 m je Zelle | `CoastRadius`, `FinestCoastStage` |
| Küste der groben Karte | bekommt bis 200 m Buchten, die die Seekarte nicht zeigt | `CoastWiggle` |
| Größe der Grundkarte | 10 MB, weil Höhen für die ganze Erde drin sind | `BASE_HEIGHT_STAGE` in `scripts/world-map.mjs` |
| Bauen auf mehreren Kernen | 1024 unabhängige Zweige ab Stufe 5, unveränderte kommen aus dem zuletzt gebauten Paket | `FINEST_SPLIT` in `tiler.ts`, `scripts/lib/map-parts.mjs` |
| „Im Plugin“ interaktiv betrachten | in der App, mit Knopf im Editor-Plugin ([ADR 0001](../adr/0001-plugin-plus-app.md)) | – |
| Echte Seekarten-Zonen | Seegebiete aus Natural Earth | andere Quelle in `scripts/world-map.mjs` |
| Karte an oder aus | an, liegt immer unter den Echos | `bShowChart` |

## Abgleich mit den Anforderungen

| Gruppe | Wo umgesetzt | Offen |
|---|---|---|
| W Welt und Naht | `ws_core`, `ws_wrap`, `ws_ice` | Wellen springen am Versatz einmal in der Phase |
| K Koordinaten | `ws_core`, `packages/core/src/world/geo.ts` | – |
| D Kartendaten | `scripts/world-map.mjs`, `ws_tiles`, `ws_heights` | Tiefen und Seezeichen nur vorbereitet |
| R Anzeige | `tc_chart` | Dauer des Bereichswechsels in Unreal messen |
| U World Partition | `ws_coast`, `ws_ocean` | **Rechengenauigkeit bei 20.000 km und Ozean nur in Unreal prüfbar**, siehe [Prüfliste](../presets/world/details/einrichten.md#4-prüfliste) |
| N Leistung, Debug, Lizenzen | Budgets, `bcs.WorldSystem.Debug`, [Lizenzen](../presets/world/details/kartendaten.md#lizenzen) | Bildzeiten in Unreal messen |
| Zonen | App › Weltkarte, `ws_zones`, Preset [Spawner](../presets/spawner/README.md) | – |
