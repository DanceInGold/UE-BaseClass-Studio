# Technik

[Übersicht](README.md) · zurück: [Tiere](tiere.md)

> **Die Idee:** Alles wird berechnet, nichts wird fertig mitgeliefert. Im Repo liegen nur Skripte, Shader, zwei Datenlisten und die Häuser von Hamburg.

## Grundlage und Systeme

```mermaid
flowchart LR
    ACTOR[Grundlage: BcsLivingWorldActor<br/>Ort, Uhr, Schiff, Kamera,<br/>Küste, Boden, Modelle] --> MEER[Komponenten Sky, Weather,<br/>Air, Sea, ShipWater,<br/>Towns, Forests, Animals]
    TEXT[Resources/settings/*.json<br/>Namen, Grenzen, Texte] --> UNREAL[Hinweise in Unreal,<br/>F10 und Log]
    TEXT --> APP[Seite in der App]
    TEXT --> DOKU[Tabellen der Anleitung]
    MEER --- TEXT

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class TEXT e
    class ACTOR,MEER s
    class UNREAL,APP,DOKU a
```

| Ein System | Wie |
|---|---|
| Klasse | Erbt von `UBcsLivingSystem`: Schalter, `LogSystem()`, Werte über ihren Namen, Hinweise |
| Werte | Eine Datei unter `Resources/settings/`, höchstens vier wichtige, der Rest sind Feinheiten |
| Nach einer Änderung | `pnpm living-world:settings` schreibt Header, F10-Texte und Anleitung neu. `pnpm test` meldet, wenn das fehlt |

## Vom Skript zum Asset

```mermaid
flowchart TB
    subgraph PC["pnpm living-world"]
        direction LR
        JS[Node-Skripte rechnen<br/>194 Modelle, 6 Texturen] --> DATEI[models.bin<br/>textures.bin]
        DATEI --> KOPIE[Plugin ins Projekt<br/>kopieren und bauen]
    end
    subgraph EDITOR["Editor beim Start"]
        direction LR
        PY[Python prüft:<br/>Was ist neu?] --> MAT[Baut 12 Materialien<br/>aus HLSL]
        PY --> MOD[Baut Texturen<br/>und Nanite-Modelle]
        MAT --> FERTIG[Content/Generated<br/>bereit für Play]
        MOD --> FERTIG
    end
    style PC fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    style EDITOR fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    PC --> EDITOR

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class JS,DATEI,KOPIE,PY,MAT,MOD s
    class FERTIG a
```

- **Nur was neu ist:** Der Editor merkt sich Prüfsummen, ein normaler Start kostet nichts.
- **Materialien mit Plan B:** Meldet Unreal einen Fehler, wird das Material einmal auf anderem Weg gebaut. Klappt auch das nicht, erscheint ein Fenster mit dem Grund.

## Weit weg vom Ursprung

Grafikkarten rechnen mit etwa sieben Stellen. Tausende Kilometer vom Ursprung der Welt bleiben davon nur Dezimeter bis Meter übrig, dann zittert alles und Muster werden zu Pixeln.

```mermaid
flowchart LR
    WELT[Ort in der Welt<br/>Millionen Meter] --> CPU[Prozessor rechnet<br/>doppelt genau]
    CPU --> NULL[Eigener Nullpunkt nahe der Kamera<br/>Raster 1.024 m]
    CPU --> REST[Von Mustern nur den Rest<br/>innerhalb einer Kachel]
    NULL --> GPU[Grafikkarte bekommt<br/>nur kleine Zahlen]
    REST --> GPU

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class WELT e
    class CPU,NULL,REST s
    class GPU a
```

Die großen Wellen passen außerdem ganzzahlig in die 21 km großen Kacheln der Engine. Darum stimmen gezeichnetes Meer und Auftrieb überall überein.

## Qualitätsstufen

| Stufe | 0 | 1 | 2 (Standard) | 3 |
|---|---|---|---|---|
| Feinheit der Wolken | 45 % | 70 % | 100 % | 160 % |
| Dichte der Pflanzen | 40 % | 70 % | 100 % | 150 % |
| Reichweite der Wälder | 3,5 km | 6 km | 10 km | 14 km |
| Gras | nein | ja | ja | ja |
| Nebelschwaden | nein | ja | ja | ja |
| Zellen der Schiffswellen | 512 | 768 | 1024 | 1536 |
| Zellen von FluidNinja | aus | 768 | 1024 | 2048 |
| Gischt am Bug in Fahrt | 40 % | 70 % | 100 % | 100 % |

Umschalten mit `bcs.LivingWorld.Quality <0-3>` oder im Testfenster. Dichte und Reichweite der Pflanzen gelten bei Standardwerten, die Stufe rechnet immer auf die eingestellten Werte.

## Verbindung zum Weltsystem

Das Plugin kennt die erzeugten Klassen nicht. Es sucht im Level nach einem Actor mit den passenden Funktionen und ruft sie über ihren Namen auf.

| Frage | Funktion im Weltsystem |
|---|---|
| Wo auf der Erde ist das? | `WorldToLatLon`, `LatLonToWorld`, `GetNearestLocation` |
| Was ist hier für Boden? | `GetGroundAt`, `IsLandAt`, `FindNearestCoast` |
| Welche Zonen gibt es hier? | `GetWeatherAt`, `GetBuildZones` |
| Wo steht eine Kaimauer? | `SetQuayZone`, `SetQuayPlaces`, `IsPlaceInZone`, `GetZoneName`, `GetCoastLines` |
| Wie ist ein Hafen angeordnet? | `GetZoneArrangement` |
| Welches Schiff? | `GetShip`, sonst das, worauf der Spieler steht |

Fehlt eine Funktion, fällt nur dieser Teil weg. Ohne Weltsystem gelten `DefaultLatitude` und `DefaultLongitude`, dann ohne Orte und Wälder.

## Wo was liegt

| Ordner | Inhalt |
|---|---|
| `scripts/living-world/` | Rechnet Modelle und Texturen: Bäume, Häuser, Hafen, Tiere, Rauschen |
| `plugin/BcsLivingWorld/Source/BcsLivingWorld/` | Eine Datei pro System: `BcsLivingSky`, `BcsLivingWeather`, `BcsLivingAir`, `BcsLivingSea`, `BcsLivingShipWater` (dazu `LivingHull`, `LivingWake`, `LivingFoam`, `LivingNinja`), `BcsLivingBowWave`, `BcsLivingTowns`, `BcsLivingForests`, `BcsLivingAnimals`. Effekte: `BcsLivingRain`, `BcsLivingBolt`, `BcsLivingSplash`, `BcsBowSpray`. Dazu `LivingZones` (Wetter- und Bauzonen der Weltkarte), `LivingHarbours` (mehrere Häfen je Zone), `LivingFoundQuays` ([Kaimauern in Städten](kaimauern.md#von-selbst-in-städten)), `LivingDebug`, `LivingShots` |
| dort: `LivingMath.h`, `LivingBow.h`, `TownPlanner.h`, `CityPlanner.h`, `HouseLayout.h`, `QuayLayout.h`, `DockLayout.h`, `HarbourSites.h`, `QuayFinder.h`, `RealHouses.h` | Reine Rechnung ohne Unreal: Sonne, Wetter, Wellen, Bugwelle, Hafenorte, große Städte, Wald, Häuser aus Modulen, Häuser auf festem Grundriss |
| `plugin/BcsLivingWorld/Resources/cities/` | `<stadt>.bcscity`: echte Häuser, geschrieben von `pnpm world:buildings`. `<stadt>.json`: welche davon im Spiel stehen |
| `plugin/BcsLivingWorld/Source/BcsLivingWorldEditor/` | Macht aus den Dateien Unreal-Assets |
| `plugin/BcsLivingWorld/Content/Python/` | Baut die Materialien, Shader in `hlsl/`. Liest Bausätze (`kits.py`) und eigene Texturen (`textures.py`) ein |

## Was geprüft wird

| Prüfung | Ohne Unreal |
|---|---|
| `scripts/test/living-world.test.mjs` | Sonne, Mond, Wetter, Wellen, Orte, Modelle, Installation |
| `scripts/test/city-buildings.test.mjs` | Echte Häuser: Umrechner, Datei, Wände, Dächer und Module |
| `scripts/test/city-plan.test.mjs` | Große Städte: Viertel, Straßen, Baulücken, gleiche Häuser aus der Nähe und von fern |
| `scripts/test/quay-finder.test.mjs` | Kaimauern in Städten an echten Küsten: Häfen ja, Strand nein |
| `scripts/check-living-world-cpp.mjs` | Übersetzt das Laufzeit-Modul gegen Stubs, Teil von `pnpm check:cpp` |

| Im Spiel | Zeigt |
|---|---|
| `bcs.LivingWorld.Debug 1` | Zeit, Wetter, Meer und Orte auf dem Bildschirm |
| `bcs.LivingWorld.List` | Zustand jedes Teils im Log |
| `bcs.LivingWorld.Zones` | Wetter und Bauten aus Zonen der Weltkarte |
| `bcs.LivingWorld.Shuffle [Id\|all] [Nummer\|app]` | Kräne, Hallen und Container in Häfen und Docks [neu würfeln](../../presets/world/details/zonen-mit-typ.md#neu-würfeln) |
| `bcs.LivingWorld.Harbours [Id\|all]` | Wo die Häfen jeder [Hafenstadt](../../presets/world/details/zonen-mit-typ.md#hafenstadt) stehen, mit Befehl zum Hinfahren |
| `bcs.LivingWorld.FindQuays [0\|1\|rebuild]` | [Von selbst gefundene Kaimauern](kaimauern.md#von-selbst-in-städten) mit Stadt, Länge und Häfen |
| `bcs.LivingWorld.Cost` | Rechenzeit jedes Teils |
| `bcs.LivingWorld.Shots <Ordner>` | Bilder bei zwölf Lichtstimmungen zum Vergleichen |

**Daten:** Orte und Häfen aus [Natural Earth](https://www.naturalearthdata.com/) (gemeinfrei), Städte am Wasser aus [Overture Maps](https://docs.overturemaps.org/attribution/) und OpenStreetMap (ODbL, [Nennung nötig](../../presets/world/details/kartendaten.md#lizenzen)), Sterne aus dem Bright Star Catalogue. Häuser in Hamburg von der [Stadt Hamburg](echte-haeuser.md#woher-die-daten-kommen) (dl-de/by-2-0, Namensnennung nötig).
