# 🌍 Weltsystem · Einrichten und testen

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** ein Projekt mit fahrbarem Schiff, z. B. aus dem [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md), und das installierte Editor-Plugin.

## 1. Karte ins Projekt legen

Im Editor **Tools › Weltkarte installieren** öffnen, eine Karte wählen, **Installieren**. Zum Anfangen reicht *Grobe Weltkarte*, für genaue Küsten *Deutsche Bucht* dazu.

Alle Karten, Größen und die Fehlersuche: [Kartendaten](kartendaten.md).

## 2. Klasse erzeugen und bauen

| Schritt | Wo |
|---|---|
| Klasse aus dem Preset *Weltsystem* anlegen, alles eingeschaltet lassen, ins Projekt schreiben | App |
| `ProceduralMeshComponent`, `Json`, `Slate`, `SlateCore` und `InputCore` in die `.Build.cs`, soweit sie noch fehlen | IDE |
| Bauen, Konfiguration *Development Editor* | App oder IDE |

## 3. Level aufsetzen

```mermaid
flowchart LR
    A[1 Leeres Level<br/>Empty Open World] --> B[2 Licht und Himmel]
    B --> C[3 Ozean]
    C --> D[4 Weltsystem]
    D --> E[5 Schiff und Figur]
    E --> F[6 immer geladen]

    classDef p fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D,E,F p
```

### 3.1 Leeres Level

1. *File › New Level* (`Strg+N`, macOS `Cmd+N`), Vorlage **Empty Open World**, *Create*.
2. Speichern, z. B. als `Content/Maps/L_World`.

> ⚠️ Nicht *Open World* nehmen: Diese Vorlage bringt ein Landscape von 2 × 2 km mit, das aus vielen Teilen besteht und sich schlecht löschen lässt. Das Weltsystem baut das Land selbst.

> Zusammengestellt aus der Unreal-Dokumentation und Erfahrungen aus dem Forum, noch nicht in UE 5.8 durchgespielt. Heißt ein Feld bei dir anders, bitte melden.

Das neue Level ist schwarz, weil es noch kein Licht hat. Das ist richtig so.

### 3.2 Licht und Himmel

*Window › Env. Light Mixer* öffnen und oben nacheinander alle fünf Knöpfe zum Anlegen drücken:

| Anlegen | Wofür |
|---|---|
| **Atmospheric Light** | Sonne |
| **Sky Atmosphere** | Himmel. Bei allem anderen Standard lassen, das Weltsystem nimmt ihn beim Spielen mit |
| **Sky Light** | Licht aus dem Himmel, *Real Time Capture* an, sonst Standard. Das Weltsystem nimmt es beim Spielen mit |
| **Volumetric Cloud** | Wolken |
| **Height Fog** | Dunst am Horizont. *Fog Density* von 0.02 auf **0.001**, sonst verschwindet die Küste schon nach wenigen Kilometern |

### 3.3 Ozean

Das **Water**-Plugin muss an sein (*Edit › Plugins*, danach neu starten).

| # | Schritt | Wert |
|:-:|---|---|
| 1 | *Place Actors* › nach **Water Body Ocean** suchen, ins Level ziehen, *Location* | 0, 0, 0 |
| 2 | Im Outliner nach **Water Zone** sehen. Fehlt sie, ebenfalls ins Level ziehen, *Location* | 0, 0, 0 |
| 3 | Water Body Ocean, *Affects Landscape* | **aus**, sonst verlangt er ein Landscape |
| 4 | Water Zone, *Zone Extent* | 4000000 × 4000000 |
| 5 | Water Zone, *Local Tessellation* | an |
| 6 | Water Body Ocean, Knopf **Fill Water Zone With Ocean** | – |
| 7 | Water Body Ocean, *Collision Extents* | 2000000, 2000000, 10000. Nur darin schwimmt das Schiff |
| 8 | Die Spline-Punkte des Ozeans zu einem kleinen Ring zusammenziehen | etwa 5 m um die Mitte. Der Ring ist eine **Insel ohne Wasser** |

Mehr dazu und Fehlersuche: [Ozean und Buoyancy](ozean-buoyancy.md).

### 3.4 Weltsystem

1. Im Content Browser *Blueprint Class* › Elternklasse **WorldSystemActor**, Name `BP_WorldSystem`.
2. **Ein** Mal ins Level ziehen, Position egal.
3. `LandMaterial` setzen: ein Material mit **Vertex Color** auf *Base Color*, siehe [Rezept](gelaende.md#material). Zum Testen im Editor geht es auch ohne.

### 3.5 Schiff und Figur

| Was | Wo |
|---|---|
| `BP_Ship` | X 200000, Y 200000, knapp über dem Wasser. Nicht auf 0, 0, dort liegt der Ring aus 3.3 |
| **Player Start** | auf das Deck, etwa 1 m über dem Boden |
| *World Settings › GameMode Override* | dein GameMode, im ShipTest `BP_ShipGameMode` |

Breite 0°, Länge 0° ist offenes Meer im Golf von Guinea. Du siehst dort also **nur Wasser**. Zur Küste geht es mit `bcs.WorldSystem.Goto`, siehe [Prüfliste](#4-prüfliste).

### 3.6 Alles immer geladen lassen

World Partition entlädt einen Actor, sobald du weit von seinem Platz **im Editor** weg bist, auch wenn er inzwischen mitgefahren ist.

Darum im Outliner diese Actors zusammen markieren und *World Partition › Is Spatially Loaded* **ausschalten**: `BP_Ship`, Player Start, Water Body Ocean, Water Zone und die fünf aus 3.2. Ist der Haken bei einem ausgegraut, ist er schon richtig. Das Weltsystem macht es selbst.

Am `BP_Ship` geht es dauerhaft im Blueprint: *Class Defaults* › *Is Spatially Loaded* aus. Ein Actor, der beim Spielen im Outliner **ausgegraut** ist, wurde entladen.

### Später: handgebaute Häfen

Erst wenn du eigene Orte ins Level baust, in den *World Settings* unter *World Partition Setup*:

| Einstellung | Wert | Warum |
|---|---|---|
| *Enable Streaming* | an | ist bei *Empty Open World* zuerst aus |
| *Runtime Settings › Runtime Partitions › Cell Size* | 61150 | gleiches Raster wie die Karte |
| *Runtime Settings › Runtime Partitions › Loading Range* | 122300 oder mehr | sonst taucht der Hafen erst kurz vor dem Bug auf |

Bei den Hafen-Actors bleibt *Is Spatially Loaded* **an**.

## 4. Prüfliste

| Schritt | Erwartung |
|---|---|
| Spielen, `bcs.WorldSystem.List` | Position, *map … loaded* und Kacheln im Log. *0 zones* ist richtig, solange du in der App noch keine [Zonen](zonen.md) gespeichert hast |
| `bcs.WorldSystem.Goto 36.0 -5.6`, **aus Sicht der Figur** (nicht mit `F8` gelöst) | Im Log steht der Name deines Schiffs. Schiff in der Straße von Gibraltar, die Küste Spaniens baut sich 1,5 km nördlich auf. dahinter Berge. Land entsteht nur im Umkreis von `CoastRadius` (60 km), auf offener See ist nichts zu sehen |
| `bcs.WorldSystem.Map` | [Testkarte](testkarte.md): Ort anklicken statt Koordinaten tippen |
| `bcs.WorldSystem.Goto 53.885 8.7` | vor Cuxhaven, die Küste ist 1,2 km südlich. Mit dem Revier `deutsche-bucht` deutlich feiner als mit der Grundkarte |
| `bcs.WorldSystem.Goto 54.165 7.89` | Helgoland, 700 m nördlich. Gibt es **nur** mit dem Revier `deutsche-bucht` oder `--osm-world` |
| `bcs.WorldSystem.Terrain 0`, dann `1`, mit `stat unit` | zeigt, wie viel Bildzeit das Land kostet. Zu viel: [Leistung](gelaende.md#leistung) |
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
| Level bleibt schwarz | Licht fehlt, Schritt 3.2 |
| riesiges Landscape im Level | Vorlage *Open World* erwischt. Neues Level mit *Empty Open World* ist am schnellsten. Sonst im Outliner erst alle *LandscapeStreamingProxy* löschen, dann das *Landscape* |
| Schiff, Wasser oder Licht verschwinden nach `Goto` | *Is Spatially Loaded* ausschalten, Schritt 3.6 |
| Schatten weit weg vom Start schwarz, Wasser ohne Spiegelung | `bcs.WorldSystem.List` zeigt *sky light 1*? Bei 0 ist *Real Time Capture* am Sky Light aus, oder die Klasse ist noch der alte Stand |
| Himmel wird weit weg vom Start schwarz | `bFollowWithSky` ist aus, oder die Klasse ist noch der alte Stand: in der App aktualisieren und bauen. `bcs.WorldSystem.List` zeigt *sky 1* |
| 1 km große Platte am Weltursprung | alte Grundkarte mit der erfundenen *Null Island*. Repo aktualisieren, Schritt 1 wiederholen |
| *Ensure condition failed* in `CollisionResolution.cpp` oder `ParticlePairMidPhase.cpp` | zwei Dreiecksnetze berühren sich, die Physik kann das nicht. Weltsystem aktualisieren. Kommt es weiter: am Mesh des Rumpfs *Collision Complexity* nicht auf *Use Complex Collision As Simple*, dafür einfache Formen anlegen |
| Wasser verschwindet beim Umlauf bei 180° | die Klasse ist noch der alte Stand: neu erzeugen und bauen |
| nach `Goto` weder Wasser noch Küste, das Schiff schwebt am Start | statt des Schiffs wurde die Figur versetzt. Weltsystem in der App aktualisieren und bauen, oder `ShipActor` auf das Schiff setzen |
| nach `Goto` ist alles leer, auch das Schiff fehlt | die mit `F8` gelöste Kamera bleibt am alten Ort. `F8` drücken, oder das Schiff im Outliner doppelklicken |
| keine Küste | `bcs.WorldSystem.List`: steht dort *NOT LOADED*, fehlt `Content/WorldMap/World.bcsmap` (Schritt 1) |
| Küste gebaut, aber nicht zu sehen | `bcs.WorldSystem.List`, Zeile *nearest coast*. *TOO FAR TO SEE*: Flaches Land ist aus einigen Kilometern nur ein dünner Strich. `bcs.WorldSystem.Coast` setzt dich davor |
| Küste verschwindet im Dunst | *Fog Density* am Height Fog auf 0.001, Schritt 3.2 |
| Land überall 15 m hoch, keine Berge | die Karte im Projekt ist noch die alte ohne Höhen. Schritt 1 wiederholen |
| Küste sehr eckig | die Grundkarte reicht nur bis Stufe 6. [Revier installieren](kartendaten.md) |
| Schiff zittert nur weit weg vom Ursprung | *Project Settings › Physics › Tick Physics Async* ausschalten, das Water-Plugin rechnet die Wellen dort sonst ungenau. Messen mit [`bcs.DroneCamera.Shake`](../../drone_camera/details/setup-shiptest.md#bild-zittert) |
| Schiff hängt an Land | `bcs.WorldSystem.Goto <Breite> <Länge>` auf See |
| Land steckt unter Wasser oder schwebt | `SeaLevel` auf die Höhe des Water Body Ocean setzen |
| falsches oder kein Schiff | `bcs.WorldSystem.List` zeigt den Namen. `ShipActor` am Actor im Level setzen oder `SetShip` aufrufen |
| handgebauter Hafen fehlt in der Nähe von 180° | am Rand springt die Position des Schiffs. Handgebaute Orte mindestens 100 km von 180° entfernt bauen |
| Fehler *unresolved external* bei `UProceduralMeshComponent` | `ProceduralMeshComponent` fehlt in der `.Build.cs` |
