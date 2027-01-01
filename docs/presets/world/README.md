# 🌍 Weltsystem

> Die ganze Erde als Spielwelt in einem Level: echte Küsten und Berge rund um das Schiff, nahtlos einmal herum, mit Zonen für Freund und Feind.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `world` | Actor | `WorldSystemActor` | `WorldSystem` | 🟡 | `ProceduralMeshComponent`, `Json`, `Slate`, `SlateCore`, `InputCore` |

🟡 Für Einzelspieler gebaut. Der Umlauf bei 180° richtet sich nach einem Schiff.

## Was es macht

- **Koordinaten:** rechnet zwischen Weltposition und Breite/Länge um, misst Seemeilen und Peilung, immer auf dem kürzeren Weg.
- **Land:** lädt echte Karten im Hintergrund und baut Berge, flache Strände und steile Klippen um das Schiff, nah fein, fern grob ([mehr](details/gelaende.md)).
- **Einmal um die Erde:** hinter 180° geht es ohne Ladebildschirm auf der anderen Seite weiter, im Norden und Süden steht Packeis.
- **Zonen:** Seegebiete und eigene Zeichnungen aus der [Weltkarte der App](details/zonen.md): Gebiete für Freund und Feind, dazu [Wetter, Spawnen und Bauen](details/zonen-mit-typ.md).
- **Seekarte:** liefert die Karte für die [Kontaktkarte im Terminal](../terminal_content/details/seekarte.md).
- **Testkarte:** im laufenden Spiel einen Ort anklicken, schon steht das Schiff mit allen an Bord [dort](details/testkarte.md).

## So funktioniert es

```mermaid
flowchart LR
    P[("World.bcsmap<br/>Tools › Weltkarte installieren")] -- "Kacheln im<br/>Hintergrund" --> W[🌍 Weltsystem<br/>ws_core]
    Z[("WorldZones.json<br/>App › Weltkarte")] --> W
    S[🚢 Schiff] -- Position --> W
    W -- "baut" --> K[Gelände, Küste, Packeis]
    W -- "zieht mit" --> O[Ozean, Himmel]
    W -- "Zonen,<br/>freies Wasser" --> B[🎯 Spawner<br/>oder dein Blueprint]
    W -- "IBcsWorldService" --> T[🗺️ Seekarte]
    W -- "Wetter- und<br/>Bauzonen" --> L[🌦️ Lebendige Welt]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class W self
    class P,Z,S,K,O,B,T,L s
```

**Ein** Actor je Level. Norden ist +X, Osten ist +Y, der Yaw des Schiffs ist also der Kurs. Wie das im Ganzen zusammenhängt: [Konzept Weltsystem](../../konzepte/weltsystem.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((🌍 Weltsystem))
    sm[🚢 Schiffsbewegung] -- "Schiff" --> me
    me -- "Karte, Zonen" --> tc[🗺️ Terminal-Inhalt<br/>Kontaktkarte]
    me -- "Versatz am Weltrand" --> dc[🛸 Drohnenkamera]
    me -- "Versatz am Weltrand" --> nav[🧭 Navigation]
    me -- "Versatz am Weltrand" --> ac[✈️ Flugzeug]
    me -- "Zonen, freies Wasser" --> spa[🎯 Spawner]
    me -- "Wetter- und Bauzonen" --> lw[🌦️ Lebendige Welt]
    me -. "Zone betreten" .-> own[dein Blueprint]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class sm,tc,dc,nav,ac,spa,lw partner
    class own optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🚢 Schiffsbewegung](../ship_movement/README.md) | das Schiff ist, worauf der Spieler steht oder sitzt, sonst sein Pawn | nichts, sonst `ShipActor` |
| [🪟 Terminal-Inhalt](../terminal_content/details/seekarte.md) | Seekarte unter den Kontakten | Baustein *Seekarte in der Kontaktkarte* |
| [🎯 Spawner](../spawner/README.md) | startet in Zonen, fragt nach freiem Wasser | nichts |
| [🌦️ Lebendige Welt](../../konzepte/lebendige-welt/README.md) | Wetter und Bauten aus [Zonen mit Typ](details/zonen-mit-typ.md) | `bUseZones` (an) am `BcsLivingWorldActor` |
| [🧠 KI für Schiffe](../ship_ai/README.md) | Küsten, Packeis, Zonen, Schiff des Spielers | nichts |
| [🛸 Drohnenkamera](../drone_camera/README.md), [🧭 Navigation](../nav/README.md), [✈️ Flugzeug](../aircraft/README.md) | ihre gemerkten Orte wandern am Weltrand mit | nichts |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Koordinaten und Schiff** `ws_core` | ✓ | `LatLonToWorld`, `WorldToLatLon`, `GetDistanceNm`, `GetBearing`, `GetPositionText`, `GetShortestOffset`, `GetNearestLocation`, `SetShip`, `MoveShipTo`, Ausgaben `Latitude`, `Longitude` |
| **Umlauf bei 180 Grad** `ws_wrap` | ✓ | versetzt Schiff und bewegliche Objekte im selben Bild, `ShiftActor`, Event `OnWorldWrapped` ([mehr](details/umlauf.md)) |
| **Kartendaten laden** `ws_tiles` | ✓ | `IsLandAt`, `IsMapLoaded`, für jedes Schiff `CheckSeaPlace` und `CheckSeaWay` ([mehr](../spawner/details/eigene-logik.md#freies-wasser-prüfen)), Ausgaben `bMapLoaded`, `bOverLand` ([mehr](details/kartendaten.md)) |
| **Gelände und Küsten bauen** `ws_coast` | ✓ | Berge, Strände, Klippen, Kollision aus einfachen Blöcken, `GetGroundAt`, `RebuildCoast`, `SetCoastVisible`, `FindNearestCoast`, `GetCoastPatchCount`, `GetCoastLines` ([mehr](details/gelaende.md)). `SetDeepWater`, `RemoveDeepWater` machen Häfen tief ([mehr](details/gelaende.md#tiefes-wasser-für-häfen)) |
| **Höhendaten laden** `ws_heights` | ✓ | Höhen aus dem Kartenpaket, `HasMapHeights`. Ohne ihn ist das Land überall etwa gleich hoch |
| **Packeis im Norden und Süden** `ws_ice` | ✓ | sichtbare Grenze mit Kollision, `GetIceEdgeAt` |
| **Ozean und Himmel mitnehmen** `ws_ocean` | ✓ | hält Water Body Ocean, Water Zone, Sky Atmosphere und Sky Light unter dem Schiff, `FindOceanActors` ([mehr](details/ozean-buoyancy.md)) |
| **Zonen (Freund und Feind)** `ws_zones` | ✓ | Events `OnZoneEntered`, `OnZoneLeft`, `GetZonesAt`, `GetSideAt`, `SetZoneSide`, `FindPlaceInZone`, `WatchActor`, Ausgaben `Zone`, `ZoneSide` ([mehr](details/zonen.md)). `GetWeatherAt`, `GetBuildZones`, `FindBuildPlace`, `IsPlaceInZone`, `GetZoneName`, `GetZoneArrangement`, `SetQuayZone` für [Zonen mit Typ](details/zonen-mit-typ.md), `SetQuayPlaces` für [Kaimauern in Städten](../../konzepte/lebendige-welt/kaimauern.md#von-selbst-in-städten) |
| **Testkarte zum Teleportieren** `ws_map` | ✓ | Weltkarte über dem Bild, Klick versetzt das Schiff. `ToggleWorldMap`, `IsWorldMapOpen` ([mehr](details/testkarte.md)) |
| **Debug und Konsolenbefehle** `ws_debug` | ✓ | `LogWorldSystem()`, Befehle unten, CVar `bcs.WorldSystem.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| eine kleinere Erde | `CellSize` (61150 cm = Maßstab 1:1), halber Wert = halbe Erde | *World* |
| echte Seemeilen statt Kartenmeilen | `bTrueNauticalMiles` (aus) | *World* |
| ein anderes Schiff verfolgen | `ShipActor`, zur Laufzeit `SetShip` | *World* |
| ein anderes Kartenpaket | `MapFile` (`WorldMap/World.bcsmap`) | *World › Map* |
| mehr oder weniger Speicher für Karten | `TileBudgetMB` (64), `MaxTileLoads` (4), `LoadAheadTime` (120 s) | *World › Map* |
| Küste weiter sehen | `CoastRadius` (6.000.000 cm = 60 km), `CoastStage` (10), `FinestCoastStage` (16) | *World › Coast* |
| Aussehen des Landes | `LandMaterial` ([Rezept](details/gelaende.md#material)), `CoastDepth` (3000 cm) | *World › Coast* |
| höhere Berge, breitere Strände, mehr Klippen | `HeightScale` (1.0), `BeachWidth` (6000 cm), `CliffHeight` (8000 cm), `CliffBias` (0.0) | *World › Terrain* |
| mehr Bilder pro Sekunde | `FinestCoastStage` auf 15, `CoastSplitDistance` (1.0) auf 0.75 ([Reihenfolge](details/gelaende.md#leistung)) | *World › Coast* |
| Küste passend zur Höhe des Meeres | `SeaLevel` (0 cm), `IceSeaLevel` (0 cm) | *World › Coast*, *World › Ice* |
| Kollision weiter weg oder aus | `CoastCollisionRadius` (500.000 cm = 5 km), `0` aus | *World › Coast* |
| Packeis früher oder später | `IceLatitude` (80°), `IceRoughness` (400.000 cm) | *World › Ice* |
| einen Actor am Weltrand nie versetzen | Actor-Tag `BcsWorldFixed` (`FixedActorTag`) | *World › Around the World* |
| eigene Orte auf der Testkarte | `MapPlaces` (Name, Breite, Länge), `bCloseMapAfterJump` (an) | *World › Test Map* |
| den Ozean oder den Himmel selbst platzieren | `bFollowWithOcean` aus, `bFollowWithSky` aus | *World › Ocean* |
| andere Zonendatei, Takt der Prüfung | `ZoneFile` (`WorldMap/WorldZones.json`), `ZoneCheckInterval` (0,5 s) | *World › Zones* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.WorldSystem.List [Filter]` | Position, Karte, Speicher, nächste Küste mit Entfernung und Richtung, Zonen ins Output Log |
| `bcs.WorldSystem.Goto <Breite> <Länge> [Filter]` | Schiff dorthin setzen, z. B. `53.885 8.7` vor Cuxhaven. Norden und Osten positiv |
| `bcs.WorldSystem.Map [Filter]` | [Testkarte](details/testkarte.md) auf und zu, Ort anklicken zum Teleportieren |
| `bcs.WorldSystem.Coast [Meter] [Filter]` | Schiff vor die nächste Küste im Umkreis von `CoastRadius` setzen (Standard 1500 m davor) |
| `bcs.WorldSystem.Edge [Meter] [Filter]` | Schiff kurz vor den Weltrand setzen (Standard 2000 m), dann nach Osten fahren |
| `bcs.WorldSystem.Zone <Id> <enemy\|friendly\|neutral> [Filter]` | Seite einer Zone ändern |
| `bcs.WorldSystem.Zone reload` | Zonendatei neu lesen, nach dem Speichern in der App |
| `bcs.WorldSystem.BuildPlace <Id> [Anzahl] [Filter]` | Bauplätze von 20 × 20 m in einer Zone suchen (Standard 5), Log und orange Linien |
| `bcs.WorldSystem.QuayZone <Id> [Meter] [Filter]` | Gelände einer Zone für eine [Kaimauer](details/zonen-mit-typ.md#bauen) vorbereiten (Standard 3 m hoch), `0` beendet es |
| `bcs.WorldSystem.Sea [Meter] [Küstenabstand] [Filter]` | Ist hier und in acht Richtungen (Standard 5000 m) Platz für ein Schiff mit Abstand zur Küste (500 m), und ist der Weg frei? Log und Linien: grün frei, rot nicht, gelb lädt noch |
| `bcs.WorldSystem.Rebuild [Filter]` | Land neu bauen |
| `bcs.WorldSystem.Ground [Filter]` | Boden an der Kamera und an der nächsten Küste: Höhe, Neigung, Abstand zum Wasser, Strand oder Klippe |
| `bcs.WorldSystem.DeepWater [Tiefe] [Umkreis] [Filter]` | Meer um das Schiff mindestens so tief machen (Standard 15 m tief, 200 m zu jeder Seite), `0` beendet es |
| `bcs.WorldSystem.Terrain <0\|1> [Filter]` | Land aus- und einblenden, um mit `stat unit` zu messen, was es kostet |
| `bcs.WorldSystem.Debug 1` | Zellen von World Partition gelb, Küstenkacheln grün und orange mit Stufe, tiefes Wasser blau, Zonen in ihrer Farbe |

Pro Instanz `bDrawDebug`, aus Blueprints `LogWorldSystem()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Einrichten und testen](details/einrichten.md) | Level, Karte, Ozean und Schiff Schritt für Schritt, Prüfliste, Fehlersuche |
| [Gelände](details/gelaende.md) | Berge, Strände, Klippen, tiefe Häfen, Material, Leistung |
| [Kartendaten](details/kartendaten.md) | Pakete bauen: Reviere, ganze Welt, Größen, Lizenzen |
| [Hamburg und Elbe](details/hamburg.md) | Revier mit Fluss, Hafen und Kanälen: Orte, Engstellen, Grenzen |
| [Testkarte](details/testkarte.md) | im Spiel einen Ort anklicken und dorthin teleportieren |
| [Zonen](details/zonen.md) | Weltkarte in der App, Schiffe in Zonen spawnen |
| [Zonen mit Typ](details/zonen-mit-typ.md) | Wetter, Spawnen und Bauen auf der Karte festlegen |
| [Umlauf bei 180°](details/umlauf.md) | was versetzt wird, eigene Klassen anschließen, Grenzen |
| [Ozean und Buoyancy](details/ozean-buoyancy.md) | Water-Plugin einstellen |
| [Seekarte im Terminal](../terminal_content/details/seekarte.md) | Karte und Echos auf der Kontaktkarte |
| [Konzept Weltsystem](../../konzepte/weltsystem.md) | Maße, Kacheln, Dateiformat, Abgleich mit den Anforderungen |

<details>
<summary>💡 Ideen für später</summary>

- Wassertiefen (GEBCO) und Seezeichen (OpenSeaMap) als weitere Ebenen, das Format hat dafür Platz
- Häfen, Orte und Bäume automatisch dort, wo sie hinpassen. `GetGroundAt` liefert dafür Neigung und Abstand zum Wasser
- Weitere Flüsse und Seen, bisher gibt es die [Elbe bis Hamburg](details/hamburg.md)

</details>
