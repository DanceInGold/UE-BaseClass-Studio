# Konzept: Lebendige Welt

> **Status:** Prototyp zum Ausprobieren, in Unreal 5.8 unter Windows getestet. Alles liegt in einem eigenen Plugin (`plugin/BcsLivingWorld`). Presets und erzeugte Klassen ändert es nicht.

Tag und Nacht, Wetter, Meer, Häfen, Wälder und Tiere rund um das Schiff, passend zu dem Ort auf der Erde, an dem es gerade fährt.

## Ausprobieren

```text
pnpm install
pnpm living-world "<Projekt>"
```

| Schritt | Was passiert |
|---|---|
| 1. Befehl | Rechnet Modelle und Texturen aus, schließt den Editor, kopiert das Plugin, baut das Projekt und startet den Editor |
| 2. Warten | Beim ersten Start baut der Editor Texturen, Materialien und Modelle, ein Fortschrittsbalken zeigt es an |
| 3. Play | Die lebendige Welt startet von selbst in jedem Level mit Weltsystem oder Ozean |
| 4. **F10** | Testfenster für Uhrzeit, Wetter, Meer, Orte, Tiere und Qualität. Fängt der Editor die Taste ab: `bcs.LivingWorld.Menu` in der Konsole |

- **Projekt:** Hat `update-tool.mjs` oder `pnpm living-world` es schon einmal benutzt, reicht `pnpm living-world`.
- **Ohne FluidNinja:** `pnpm living-world --no-ninja`, siehe [FluidNinja LIVE](#fluidninja-live).
- **Vergleichen:** *Alles aus / an* im Testfenster oder `bcs.LivingWorld.Enable 0`.
- **Entfernen:** `pnpm living-world --remove`. Das Projekt ist danach wie vorher.
- **Neu aufbauen:** Im Editor *Tools › Lebendige Welt neu aufbauen*.

## Was hängt wovon ab

```mermaid
flowchart LR
    ORT[Breite und Länge<br/>des Schiffs] --> SONNE[Sonne, Mond, Sterne]
    ZEIT[Datum und Uhrzeit] --> SONNE
    ORT --> KLIMA[Landschaft<br/>12 Arten]
    KLIMA --> WETTER[Wetter]
    ZEIT --> WETTER
    WETTER --> WOLKEN[Wolken, Regen,<br/>Blitz, Nebel]
    WETTER --> MEER[Wellen, Farbe]
    ORT --> KUESTE[Abstand zur Küste<br/>im Wind] --> MEER
    SONNE --> STIMMUNG[Licht und<br/>Farbstimmung]
    WETTER --> STIMMUNG
    KLIMA --> STIMMUNG
    KLIMA --> WALD[Wälder]
    ORT --> STADT[Orte, Häfen,<br/>Baustil]
    ORT --> TIERE[Vögel, Delfine, Wale]
    WETTER --> TIERE
    MEER --> SCHIFF[Auftrieb des Schiffs]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class ORT,ZEIT,SONNE,KLIMA,WETTER,WOLKEN,MEER,KUESTE,STIMMUNG,WALD,STADT,TIERE,SCHIFF s
```

Das Plugin fragt das [Weltsystem](../presets/world/README.md) nach Ort, Küste und Boden. Ohne Weltsystem gilt der Ort aus *Default Latitude* und *Default Longitude*, dann ohne Städte und Wälder.

## Teile

| Teil | Wie es entsteht |
|---|---|
| Sonne, Mond | Nach Datum, Uhrzeit, Breite und Länge berechnet. Mit Mitternachtssonne, Polarnacht und Mondphasen |
| Sterne | Echte Positionen aus dem Bright Star Catalogue |
| Wetter | 11 Arten, zieht als Feld über die Erde und passt zu Klima und Jahreszeit. Regen wird bei Frost zu Schnee |
| Wolken | Volumetrisch, Menge, Dicke und Höhe nach Wetter, Schatten ziehen über Meer und Land |
| Meer | Eigene Oberfläche mit Wellen aus Wind und freier Wasserstrecke, Regen und Küste. Schaumkronen sind vorerst aus. Dieselben Wellen gehen an das Water-Plugin, damit das Schiff darauf schwimmt |
| Farbstimmung | Post-Processing nach Wetter, Landschaft und Sonnenstand |
| Städte | 7.342 echte Orte (Natural Earth), dazwischen kleine Dörfer. Straßen, Häuser, Wahrzeichen und Hafen entstehen auf dem Gelände |
| Baustile | Nordeuropa, England, Mittelmeer, Skandinavien, Ostasien, Orient, Tropen, Amerika, modern. Jeweils aus Teilen für Erdgeschoss, Stockwerk und Dach |
| Hafen | Kaimauer, Stege, Kräne, Container, Lagerhäuser, liegende Boote auf den Wellen |
| Wälder | 32 Pflanzen und Steine, gesetzt nach Landschaft, Hang, Höhe und Abstand zur Küste |
| Tiere | Möwen, Seeschwalben, Fregattvögel, Albatrosse. Delfinfamilien mit Kälbern, ein Wal mit Blas, Fluke und Sprung |

## FluidNinja LIVE

Liegt [FluidNinja LIVE 2](https://www.fab.com/listings/80fcf53e-49f7-4635-a71c-ba81280c6618) in einem Projekt neben dem Spiel, bringt `pnpm living-world` die nötigen Dateien mit. Ohne FluidNinja läuft alles andere genauso.

```mermaid
flowchart LR
    SCHIFF[Rumpf des Schiffs] --> SIM[Simulation von FluidNinja<br/>fährt mit dem Schiff mit]
    SCHIFF -->|Form an der Wasserlinie| WELLEN[Bug- und Heckwellen<br/>eigene Rechnung]
    SCHIFF -->|Form an der Wasserlinie| SCHAUM[Schaum am Schiff]
    WELLEN -->|Spur hinter dem Heck| SCHAUM
    SIM -->|Dichte, Strömung| SCHAUM
    SIM -->|Druck| MEER[Unruhe am Rumpf]
    SIM -->|Strömung| KLEIN[Kleine Wellen<br/>werden mitgezogen]
    SIM -->|Strömung, Dichte| NEBEL[Nebel weicht<br/>dem Schiff aus]
    WETTER[Wetter und Wind] --> NEBEL
    WETTER --> REGEN[Dichter Regen von FluidNinja<br/>nur unter freiem Himmel]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class SCHIFF,MEER,KLEIN,NEBEL,WETTER,WELLEN,SCHAUM s
    class SIM,REGEN n
```

Bug- und Heckwellen kommen nicht von FluidNinja: Es rechnet Strömung, keine Wellen. Dafür hat die lebendige Welt eine eigene kleine Wellenrechnung ums Schiff (`WakeStrength`).

| Am Schiff | Wie es entsteht |
|---|---|
| Form des Rumpfs | Einmal pro Schiff von unten fotografiert, 128 Stellen und 16 Höhen um die Wasserlinie. Braucht keine Collision, `bcs.LivingWorld.Hull` zeichnet das Ergebnis ein |
| Schaum | Die Simulation sagt, wie dicht er ist und wohin er treibt. Eine Schaumtextur macht daraus Fäden, die aufreißen. Direkt am Rumpf zählt dessen Form, hinter dem Heck die Spur der Schrauben |
| Ohne FluidNinja | Schaum am Rumpf und hinter dem Heck bleiben, mit eigener Textur und ohne Strömung |

| Frage | Antwort |
|---|---|
| Wo sucht der Befehl? | In den Nachbarordnern des Spielprojekts nach `Content/FluidNinjaLive`. Bei mehreren gewinnt die neuere Engine, dann der höhere Name. Anders: `--ninja "<Projekt>"` |
| Was kopiert er? | Nur die Dateien, auf die die benutzten Assets verweisen, etwa 90 MB nach `Content/FluidNinjaLive`. `--remove` nimmt genau diese wieder weg |
| Liegt FluidNinja schon im Spiel? | Dann benutzt die lebendige Welt diese Fassung und ändert nichts daran |
| Voraussetzung | *Generate Mesh Distance Fields* in den Projekteinstellungen, daraus liest die Simulation die Form des Schiffs |

FluidNinja ist ein gekauftes Produkt. Seine Dateien gehören nicht in dieses Repo.

## Dichte Wälder ohne hohe Last

| Entfernung (Standard) | Was dort steht |
|---|---|
| bis 450 m | dazu Gras, Schilf und Strandhafer |
| bis 1,2 km | einzelne Bäume mit Wind und Schatten |
| bis 3,6 km | einzelne Bäume ohne Wind, mit Schatten |
| bis 10 km | Baumgruppen als ein Modell |

Alle Pflanzen sind Nanite-Modelle mit echten Blättern statt durchsichtiger Bilder, als Instanzen gesammelt. Gerechnet wird in Hintergrund-Threads, pro Bild erscheint höchstens ein Waldstück.

**Für später geprüft**

| Technik in UE 5.8 | Stand | Einschätzung |
|---|---|---|
| [Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage) | experimentell | Der richtige Weg für sehr dichte Wälder mit Wind, sobald er stabil ist |
| [Quixel Megaplants, Procedural Vegetation Editor](https://www.unrealengine.com/en-US/news/unreal-engine-5-8-is-now-available) | kostenlos auf Fab, Editor experimentell | Könnte die berechneten Bäume 1:1 ersetzen, das Setzen bleibt gleich |

## Einstellungen

Die Klasse heißt `BcsLivingWorldActor`. Zum Einstellen einen davon ins Level ziehen, sonst erzeugt das Plugin ihn beim Start.

| Kategorie | Property | Standard | Wirkung |
|---|---|---|---|
| *Living World › Time* | `TimeSpeed` | 40 | Spielsekunden pro Sekunde, ein Tag dauert 36 Minuten |
| | `StartHour` | 9.5 | Uhrzeit nach der Sonne am Ort |
| | `StartDay` | 0 | Tag im Jahr, 0 = heute |
| *Living World › Weather* | `WeatherBlendTime` | 7 s | So schnell wechselt das Wetter |
| | `GradingStrength` | 1 | Stärke der Farbstimmung |
| | `SeaMist` | 1 | Nebel, der auf dem Wasser liegt: morgens, bei Nebel, starkem Regen und Sturm |
| *Living World › Sea* | `bReplaceOcean` | an | Zeichnet das eigene Meer statt des Ozeans im Level |
| | `WaveScale` | 1 | Alle Wellen größer oder kleiner |
| | `FoamAmount` | 0 | Schaumkronen und Brandung, 1 = so viel, wie der Wind macht |
| | `WakeStrength` | 1 | Bug- und Heckwellen des eigenen Schiffs und die glatte Spur dahinter |
| *Living World › FluidNinja* | `bUseFluidNinja` | an | Benutzt FluidNinja LIVE, wenn es im Projekt liegt |
| | `SimulationStrength` | 1 | Wie deutlich die Simulation am Meer zu sehen ist, 0 = aus |
| | `ShipFoam` | 1 | Schaum am Rumpf und hinter dem Heck, 0 = aus |
| | `SimulationSize` | 0 | Kantenlänge in m, 0 = passend zum Schiff |
| | `SimulationResolution` | 0 | Zellen je Kante, 0 = nach Qualität (512 bis 2048) |
| | `NinjaRainAmount` | 1 | Dichter Regen vor der Kamera |
| *Living World › Land* | `ForestRadius` | 10 km | Reichweite der Wälder |
| | `TownRadius` | 9 km | Ab hier entstehen Orte |
| | `PlantDensity` | 1 | Dichte der Pflanzen |
| *Living World › Animals* | `bAnimalsVisit` | an | Tiere kommen von selbst |
| | `SplashEffect` | leer | Eigener Blueprint-Actor statt der eingebauten Gischt |
| | `SplashEffectLifeSpan` | 6 s | Laufzeit dieses Actors |

## Konsolenbefehle

Jeder Befehl nimmt als letztes einen `[ActorFilter]`. `LogLivingWorld()` schreibt denselben Text wie `List` ins Log.

| Befehl | Wirkung |
|---|---|
| `bcs.LivingWorld.Menu` | Testfenster öffnen oder schließen (auch F10) |
| `bcs.LivingWorld.Time <0-24>` | Uhrzeit setzen |
| `bcs.LivingWorld.TimeSpeed <Zahl>` | Tempo der Zeit, 0 hält sie an |
| `bcs.LivingWorld.Weather <Name>` | `Auto`, `Clear`, `Fair`, `Cloudy`, `Overcast`, `Drizzle`, `Rain`, `Thunder`, `Storm`, `Fog`, `Snow`, `Dust` |
| `bcs.LivingWorld.Region <Name>` | Schiff an einen von 18 Orten versetzen, ohne Namen kommt die Liste |
| `bcs.LivingWorld.Birds`, `.Dolphins`, `.Whale [0\|1]` | Tiere rufen, 1 = der Wal springt |
| `bcs.LivingWorld.Lightning` | Blitz beim Schiff |
| `bcs.LivingWorld.Quality <0-3>` | Dichte und Reichweite der Pflanzen, Feinheit der Wolken. 0 schaltet auch FluidNinja und den Nebel mit Form ab |
| `bcs.LivingWorld.WaveScale <0-3>` | Wellen größer oder kleiner |
| `bcs.LivingWorld.Foam <0-1>` | Schaumkronen und Brandung, aus ist 0 |
| `bcs.LivingWorld.ShipFoam <0-2>` | Schaum am Schiff, 0 = aus. Weitere Zahlen ändern sein Aussehen: Breite am Rumpf und Größe des Musters in cm, Stärke, Schwelle, Kontrast, Strömung |
| `bcs.LivingWorld.Hull` | Zeichnet 15 Sekunden lang ein, wo der Rumpf das Wasser berührt, und schreibt die Breiten ins Log |
| `bcs.LivingWorld.Wake <0-3>` | Bug- und Heckwellen des Schiffs, 0 = aus |
| `bcs.LivingWorld.Simulation <0-3>` | Stärke der Simulation von FluidNinja, 0 = aus. Schreibt auch ihre Werte ins Log |
| `bcs.LivingWorld.SeaCheck` | Vergleicht die gezeichneten Wellen mit denen, auf denen das Schiff schwimmt |
| `bcs.LivingWorld.Shots <Ordner> [turn] [quit]` | Bilder bei zwölf Lichtstimmungen und zwei Runden um das Schiff speichern, zum Vergleichen vor und nach einer Änderung |
| `bcs.LivingWorld.Rebuild` | Wälder und Orte neu bauen |
| `bcs.LivingWorld.Enable <0\|1>` | Alles aus oder an |
| `bcs.LivingWorld.List` | Zustand ins Log |
| `bcs.LivingWorld.Cost` | Rechenzeit jedes Teils seit dem letzten Aufruf ins Log |
| `bcs.LivingWorld.Debug 1` | Zeit, Wetter, Meer und Orte auf dem Bildschirm |
| `bcs.LivingWorld.AutoSpawn 0` | Startet nur noch, wenn der Actor im Level steht |

## Wenn etwas nicht stimmt

| Problem | Lösung |
|---|---|
| Nichts zu sehen | `bcs.LivingWorld.List`. Fehlen dort Modelle oder Materialien, im Editor *Tools › Lebendige Welt neu aufbauen* |
| Fenster *Nicht alles konnte gebaut werden* | Text kopieren und an Claude schicken. Er steht auch im Output Log unter `BCS Living World`, der Rest wird trotzdem gebaut |
| Zu wenig Bilder pro Sekunde | Im Testfenster *Niedrig* oder *Mittel* wählen |
| Schiff schwimmt neben den Wellen | `bcs.LivingWorld.SeaCheck` und die Ausgabe aufheben |
| Schiff flackert zwischen hell und dunkel | `r.VolumetricCloud.ShadowMap.SnapToPixelGrid` muss 0 sein. Das Plugin setzt es beim Start, sonst springen die Wolkenschatten weit weg vom Ursprung der Welt |
| Helle Blöcke im Meer am Horizont bei Dämmerung oder Nacht | `r.Water.SingleLayer.Reflection` muss dann 3 sein. Das Plugin stellt es von Sonnenuntergang bis Sonnenaufgang um, mit Lumen (1) spiegeln sich die Wolken dann in groben Blöcken |
| Orte fehlen an einer Küste | Das Land braucht einige Sekunden. `bcs.LivingWorld.List` zeigt, worauf ein Ort wartet |

## Bekannte Grenzen

- **Stand der Tests:** In Unreal 5.8 unter Windows gebaut und angesehen. Unter macOS geprüft sind Rechnung, C++ gegen Stubs und Installation, nicht das Bild.
- **Wasser im Rumpf:** Das eigene Meer kennt keine Aussparung für offene Schiffsrümpfe.
- **Fertiges Spiel:** `Content/Generated` entsteht im Editor und muss für ein verpacktes Spiel mit in den Cook.
- **Häuser und Bäume** haben keine Kollision, sie sind für den Blick vom Schiff gemacht.
- **Effekte:** Regen, Blitz und Gischt sind eingebaut statt eigene [Blueprint-Actors](../presets/_gemeinsam/effekte.md). Das ist nur für den Prototyp so.
- **Ton** gibt es keinen.

## Wenn es bleiben soll

```mermaid
flowchart LR
    P[Prototyp<br/>BcsLivingWorld] --> A[Himmel und Wetter]
    P --> B[Meer]
    P --> C[Orte und Häfen]
    P --> D[Vegetation]
    P --> E[Tiere]
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class P,A,B,C,D,E s
```

Jeder Teil wird dann ein eigenes Preset mit eigenen Bausteinen, Regeln und Doku. Die Dateien im Plugin sind schon so getrennt.

## Aufbau des Plugins

| Ordner | Inhalt |
|---|---|
| `scripts/living-world/` | Erzeugt Modelle und Texturen: Bäume, Häuser, Hafen, Tiere, Rauschen |
| `plugin/BcsLivingWorld/Source/BcsLivingWorld/` | `LivingSky`, `LivingOcean`, `LivingHull`, `LivingWake`, `LivingNinja`, `LivingLand`, `LivingAnimals`, `LivingDebug`, `LivingShots`, dazu `LivingMath`, `TownPlanner` und weitere Rechnung ohne Unreal |
| `plugin/BcsLivingWorld/Source/BcsLivingWorldEditor/` | Macht aus den Dateien Unreal-Assets |
| `plugin/BcsLivingWorld/Content/Python/` | Baut die Materialien, Shader in `hlsl/` |
| `scripts/test/living-world.test.mjs` | Prüft Sonne, Mond, Wetter, Wellen, Orte, Modelle und Skript |
| `scripts/check-living-world-cpp.mjs` | Übersetzt das Laufzeit-Modul gegen Stubs, Teil von `pnpm check:cpp` |

Daten: Orte und Häfen aus [Natural Earth](https://www.naturalearthdata.com/) (gemeinfrei), Sterne aus dem Bright Star Catalogue.
