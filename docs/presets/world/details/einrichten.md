# 🌍 Weltsystem · Einrichten und testen

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** ein Projekt mit fahrbarem Schiff, z. B. aus dem [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md), und das installierte Editor-Plugin.

## 1. Karte ins Projekt legen

Im Repo-Ordner des Tools, unter Windows und macOS gleich:

```text
pnpm world:map install "<Projekt>" --map world/world-base.bcsmap
```

Das ist die mitgelieferte grobe Weltkarte (3,9 MB). Für genaue Küsten danach ein [Revier bauen](kartendaten.md).

## 2. Klasse erzeugen und bauen

| Schritt | Wo |
|---|---|
| Klasse aus dem Preset *Weltsystem* anlegen, alles eingeschaltet lassen, ins Projekt schreiben | App |
| `ProceduralMeshComponent` und `Json` in die `.Build.cs` | IDE |
| Bauen, Konfiguration *Development Editor* | App oder IDE |

## 3. Level

| Einstellung | Wert | Warum |
|---|---|---|
| Neues Level *Open World* | World Partition an | handgebaute Häfen werden gestreamt |
| *World Settings › Runtime Settings › Cell Size* | 61150 | gleiches Raster wie die Karte |
| Blueprint aus `WorldSystemActor` | **ein** Mal ins Level, Position egal | rechnet mit Weltkoordinaten |
| Water Body Ocean, Water Zone | wie in [Ozean und Buoyancy](ozean-buoyancy.md) | Wasser unter dem Schiff |
| Landscape am Ursprung aus der Vorlage | löschen | Breite 0°, Länge 0° ist Meer im Golf von Guinea |
| `LandMaterial` | Material mit *World Aligned Texture* | das Land hat keine passenden UVs für Kacheln |

## 4. Prüfliste

| Schritt | Erwartung |
|---|---|
| Spielen, `bcs.WorldSystem.List` | Position, *map … loaded*, Kacheln und Zonen im Log |
| `bcs.WorldSystem.Goto 54.0 8.2` | Schiff in der Deutschen Bucht, Küste baut sich um das Schiff auf |
| `bcs.WorldSystem.Debug 1` | Kacheln und Zellen als Rahmen |
| mit voller Fahrt an der Küste entlang, `stat unit` | keine sichtbaren Ruckler, wenn neue Küste kommt |
| `bcs.WorldSystem.Goto -17 179.9`, nach Osten über 180° | kein Sprung im Bild, Fahrt und Wellengang laufen weiter |
| `bcs.WorldSystem.Edge 500` | wie oben, genau vor der Stelle des Versatzes |
| dasselbe mit einem zweiten Schiff in Sichtweite | bleibt im gleichen Abstand |
| `bcs.WorldSystem.Goto 79.5 0`, nach Norden | Packeiskante, das Schiff kommt nicht durch |

### Rechengenauigkeit am Weltrand

Bei 180° ist das Schiff rund 20.000 km vom Ursprung entfernt. Ob in dieser Entfernung alles ruhig bleibt, lässt sich **nur in Unreal** prüfen:

| Prüfen bei `Goto -17 179.5` | Worauf achten |
|---|---|
| Rumpf aus der Nähe, Schrauben, Geländer | zittert nicht |
| Buoyancy, `stat physics` | Schiff liegt so ruhig wie am Ursprung |
| Wasser aus der Nähe | keine Stufen oder Streifen in den Wellen |
| Schatten, Partikel, Decals | bleiben am Objekt |
| Terminals und Kamerasicht | flackern nicht |

Fällt hier etwas auf, ist `CellSize` der schnelle Ausweg: `6115` macht die Erde zehnmal kleiner und den Rand zehnmal näher. `CoastRadius` dann auch auf ein Zehntel setzen, sonst baut er sehr viele kleine Kacheln.

## 5. Fertiges Spiel

*Project Settings › Packaging › Additional Non-Asset Directories to Package*: `WorldMap` eintragen, sonst fehlen Karte und Zonen im gepackten Spiel.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| keine Küste | `bcs.WorldSystem.List`: steht dort *NOT LOADED*, fehlt `Content/WorldMap/World.bcsmap` (Schritt 1) |
| Küste sehr eckig | die Grundkarte reicht nur bis Stufe 6. [Revier bauen](kartendaten.md) |
| Schiff hängt an Land | `bcs.WorldSystem.Goto <Breite> <Länge>` auf See |
| Land steckt unter Wasser oder schwebt | `SeaLevel` auf die Höhe des Water Body Ocean setzen |
| falsches oder kein Schiff | `ShipActor` am Actor im Level setzen oder `SetShip` aufrufen |
| handgebauter Hafen fehlt in der Nähe von 180° | am Rand springt die Position des Schiffs. Handgebaute Orte mindestens 100 km von 180° entfernt bauen |
| Fehler *unresolved external* bei `UProceduralMeshComponent` | `ProceduralMeshComponent` fehlt in der `.Build.cs` |
