# Konzept: Lebendige Welt

> **Status:** Neun einzelne Systeme. Der Prototyp davor ist in Unreal 5.8 unter Windows getestet, die Trennung in Systeme dort noch nicht ganz. Alles liegt in einem eigenen Plugin (`plugin/BcsLivingWorld`). Presets und erzeugte Klassen ändert es nicht.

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

### Auf einen neuen Stand bringen

```text
git switch main
git pull
node update-tool.mjs --build --start
```

Der eine Befehl holt den neuen Stand, schließt den Editor, erneuert Tool, Plugin und lebendige Welt, baut das Projekt und öffnet den Editor. `git pull` davor braucht es nur, wenn das Skript selbst neu ist.

| Was schon eingestellt ist | Was damit passiert |
|---|---|
| Weltsystem, Karte, eigene Blueprints | Bleibt, wie es ist. Nichts neu einrichten |
| *Wave Scale*, *Foam Amount* und *Replace Ocean* an einem platzierten Actor | Wandert beim Laden von selbst an die Komponente **Sea**. Im Output Log steht, bei welchem Actor. Danach einmal speichern |
| Schiffswellen, Schaum, Spur und FluidNinja an einem platzierten Actor, z. B. *Ship Foam* | Wandert genauso an die Komponente **ShipWater** |
| Zeit, Wetterwechsel, Farbstimmung, *Sea Mist* und *Ninja Rain Amount* an einem platzierten Actor | Wandert genauso an **Sky**, **Weather** und **Air** |
| *Forest Radius*, *Town Radius*, *Plant Density*, *Animals Visit* und *Splash Effect* an einem platzierten Actor | Wandert genauso an **Forests**, **Towns** und **Animals**, die Entfernungen jetzt in km |
| Modelle und Materialien | Baut der Editor beim Start neu, wenn sie sich geändert haben |
| Eigene Blueprints, die diese Werte per Node setzen | Node durch den Wert an der Komponente ersetzen, z. B. *Get Sea*, *Get Ship Water*, *Get Sky System* |

- **Lebendige Welt noch nicht im Projekt:** `--living-world` anhängen.
- **Ihren Stand lassen:** `--no-living-world` anhängen.

### Als Testbuild packen

> Aus dem Code abgeleitet, in Unreal noch nicht ausprobiert.

Das Spiel lädt Modelle, Materialien und FluidNinja erst zur Laufzeit über ihren Namen. Unreal packt sie deshalb nur mit ein, wenn ihre Ordner in den Einstellungen stehen.

| Schritt | Was zu tun ist |
|---|---|
| 1. Bauen lassen | `pnpm living-world`, warten bis der Fortschrittsbalken fertig ist, einmal Play drücken, dann den Editor schließen |
| 2. Ordner eintragen | Den Block unten ans Ende von `Config/DefaultGame.ini` im Projekt setzen, nur beim ersten Mal |
| 3. Startkarte | *Project Settings › Maps & Modes › Game Default Map*: die Karte mit Schiff und Weltsystem |
| 4. Packen | *Platforms › Windows* (oder *Mac*), *Binary Configuration* **Development**, dann *Package Project* und einen leeren Ordner wählen |

```ini
[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/BcsLivingWorld/Generated")
+DirectoriesToAlwaysCook=(Path="/Game/FluidNinjaLive")
+DirectoriesToAlwaysCook=(Path="/Game/BuildingKits")
+DirectoriesToAlwaysStageAsUFS=(Path="WorldMap")
```

| Gut zu wissen | |
|---|---|
| **Development** | Behält F10, die Konsole und alle `bcs.`-Befehle. In *Shipping* fehlen sie |
| Ohne FluidNinja | Die Zeile mit `FluidNinjaLive` weglassen |
| Ohne [eigene Gebäude](lebendige-welt/eigene-gebaeude.md) | Die Zeile mit `BuildingKits` weglassen |
| Nach `--remove` | Die Zeilen wieder löschen |

## Die Systeme

[![Die acht Systeme der lebendigen Welt in einem Bild](lebendige-welt/bilder/landkarte.svg)](lebendige-welt/README.md)

Wie jedes davon funktioniert, steht auf einer eigenen Seite mit Diagrammen. Einstieg: **[So funktionieren die Systeme](lebendige-welt/README.md)**.

| System | Was man sieht |
|---|---|
| 1 [Himmel](lebendige-welt/himmel.md) | Sonne, Mond und echte Sterne nach Datum, Uhrzeit und Ort, mit Mitternachtssonne und Mondphasen |
| 2 [Wetter](lebendige-welt/wetter.md) | 11 Arten, zieht über die Erde und passt zu Klima und Jahreszeit |
| 3 [Wolken und Luft](lebendige-welt/wolken-und-luft.md) | Volumetrische Wolken, Dunst, Nebel, Regen, Schnee, Blitze, Farbstimmung |
| 4 [Meer](lebendige-welt/meer.md) | Wellen aus Wind und freier Wasserstrecke, das Schiff schwimmt auf denselben |
| 5 [Schiff im Wasser](lebendige-welt/schiff-im-wasser.md) | Bug- und Heckwellen, Strömung, Schaum am gemessenen Rumpf |
| 5b [Bugwelle](lebendige-welt/bugwelle.md) | Wasserband und Gischt am Bug, Einschläge in Wellen |
| 6 [Orte und Häfen](lebendige-welt/orte-und-haefen.md) | 7.342 echte Orte und Dörfer dazwischen, in 9 Baustilen |
| 7 [Wälder](lebendige-welt/waelder.md) | Pflanzen nach Landschaft, Hang, Höhe und Abstand zur Küste |
| 8 [Tiere](lebendige-welt/tiere.md) | Vögel, Delfinfamilien, ein Wal |
| [Technik](lebendige-welt/technik.md) | Erzeugung, Genauigkeit, Qualitätsstufen, Aufbau des Plugins |

Das Plugin fragt das [Weltsystem](../presets/world/README.md) nach Ort, Küste und Boden. Ohne Weltsystem gilt der Ort aus *Default Latitude* und *Default Longitude*, dann ohne Städte und Wälder.

## FluidNinja LIVE

Liegt [FluidNinja LIVE 2](https://www.fab.com/listings/80fcf53e-49f7-4635-a71c-ba81280c6618) in einem Projekt neben dem Spiel, bringt `pnpm living-world` die nötigen Dateien mit. Ohne FluidNinja läuft alles andere genauso.

Es bringt Strömung und Unruhe ins Wasser und lässt Nebel ausweichen: [Schiff im Wasser](lebendige-welt/schiff-im-wasser.md). Bug- und Heckwellen (`WakeStrength`, `WakeDepth`) und den Schaum am Schiff rechnet die lebendige Welt selbst.

| Frage | Antwort |
|---|---|
| Wo sucht der Befehl? | In den Nachbarordnern des Spielprojekts nach `Content/FluidNinjaLive`. Bei mehreren gewinnt die neuere Engine, dann der höhere Name. Anders: `--ninja "<Projekt>"` |
| Was kopiert er? | Nur die Dateien, auf die die benutzten Assets verweisen, etwa 90 MB nach `Content/FluidNinjaLive`. `--remove` nimmt genau diese wieder weg |
| Liegt FluidNinja schon im Spiel? | Dann benutzt die lebendige Welt diese Fassung und ändert nichts daran |
| Voraussetzung | *Generate Mesh Distance Fields* in den Projekteinstellungen, daraus liest die Simulation die Form des Schiffs |

FluidNinja ist ein gekauftes Produkt. Seine Dateien gehören nicht in dieses Repo.

## Einstellungen

Neun Systeme, jedes eine eigene Komponente mit eigenem Schalter, wenigen wichtigen Werten und Bildern dazu. In der App zeigt *Lebendige Welt* links in der Liste sofort, was ein Wert verändert.

Die Klasse heißt `BcsLivingWorldActor`. Ohne ihn im Level erzeugt das Plugin ihn beim Start mit den Standardwerten.

| Ich will Werte … | So geht es |
|---|---|
| dauerhaft einstellen | Im Editor *Tools › Lebendige Welt im Level einstellen*. Der Actor kommt ins Level und ist ausgewählt, Komponente anklicken, Wert ändern, Level speichern |
| im laufenden Spiel ausprobieren | **F10** oder `bcs.<System>.Set <Name> <Zahl>`, gilt bis zum Beenden |
| aus einem Blueprint ändern | Komponente am `BcsLivingWorldActor` holen, jede Property ist lesbar und schreibbar |
| vorher ansehen | App, links *Lebendige Welt* |

| Kategorie | Property | Standard | Wirkung |
|---|---|---|---|
| Komponente **Sky** | | | Eigenes System mit Schalter, Tempo der Zeit, Uhrzeit und Licht in der Nacht: [Himmel einstellen](lebendige-welt/himmel.md#einstellen) |
| Komponente **Weather** | | | Eigenes System mit Schalter, Art des Wetters, Wolken, Regen, Wind und Nebel: [Wetter einstellen](lebendige-welt/wetter.md#einstellen) |
| Komponente **Air** | | | Eigenes System mit Schalter, Sichtweite, Nebel auf dem Wasser, Farbstimmung, Regen- und Blitz-Actor: [Wolken und Luft einstellen](lebendige-welt/wolken-und-luft.md#einstellen) |
| Komponente **Sea** | | | Eigenes System mit Schalter, Wellenhöhe, Schaum und Wind: [Meer einstellen](lebendige-welt/meer.md#einstellen) |
| Komponente **ShipWater** | | | Eigenes System mit Schalter, Schiffswellen, Schaum, Spur und Strömung: [Schiff im Wasser einstellen](lebendige-welt/schiff-im-wasser.md#einstellen) |
| Komponente **BowWave** | | | Eigenes System mit Schalter, Höhe, Schaum, Gischt und Einschlägen: [Bugwelle einstellen](lebendige-welt/bugwelle.md#einstellen) |
| Komponente **Towns** | | | Eigenes System mit Schalter, Reichweite, Größe der Orte, Dörfer, Licht in den Fenstern, Wassertiefe im Hafen und eigene Gebäude-Module: [Orte und Häfen einstellen](lebendige-welt/orte-und-haefen.md#einstellen) |
| Komponente **Forests** | | | Eigenes System mit Schalter, Reichweite, Dichte, Waldanteil und Größe der Bäume: [Wälder einstellen](lebendige-welt/waelder.md#einstellen) |
| Komponente **Animals** | | | Eigenes System mit Schalter, Häufigkeit der Besuche, Schwärme und Gischt-Actor: [Tiere einstellen](lebendige-welt/tiere.md#einstellen) |
| *Living World › Time* | `DefaultLatitude`, `DefaultLongitude` | 53,9 und 8,7 | Ort auf der Erde ohne Weltsystem |

## Konsolenbefehle

Jeder Befehl nimmt als letztes einen `[ActorFilter]`. `LogLivingWorld()` schreibt denselben Text wie `List` ins Log.

| Befehl | Wirkung |
|---|---|
| `bcs.LivingWorld.Menu` | Testfenster öffnen oder schließen (auch F10) |
| `bcs.LivingWorld.Time <0-24>` | Uhrzeit setzen, wie `bcs.Sky.Time` |
| `bcs.LivingWorld.TimeSpeed <Zahl>` | Tempo der Zeit, 0 hält sie an, wie `bcs.Sky.Speed` |
| `bcs.LivingWorld.Weather <Name>` | Wie `bcs.Weather.Kind`: `Auto`, `Clear`, `Fair`, `Cloudy`, `Overcast`, `Drizzle`, `Rain`, `Thunder`, `Storm`, `Fog`, `Snow`, `Dust` |
| `bcs.LivingWorld.Region <Name>` | Schiff an einen von 18 Orten versetzen, ohne Namen kommt die Liste |
| `bcs.LivingWorld.Birds`, `.Dolphins`, `.Whale [0\|1]` | Tiere rufen, 1 = der Wal springt, wie `bcs.Animals.Birds`, `.Dolphins`, `.Whale` |
| `bcs.LivingWorld.Lightning` | Blitz beim Schiff, wie `bcs.Air.Lightning` |
| `bcs.LivingWorld.Quality <0-3>` | Dichte und Reichweite der Pflanzen, Feinheit der Wolken. 0 schaltet auch FluidNinja und den Nebel mit Form ab |
| `bcs.Sky.…`, `bcs.Weather.…`, `bcs.Air.…` | Alles zu [Himmel](lebendige-welt/himmel.md#selbst-ansehen), [Wetter](lebendige-welt/wetter.md#selbst-ansehen), [Wolken und Luft](lebendige-welt/wolken-und-luft.md#selbst-ansehen), z. B. `bcs.Air.Enable 0` |
| `bcs.Sea.…` | Alles zum Meer, z. B. `bcs.Sea.WaveScale 2`: [Befehle des Meers](lebendige-welt/meer.md#selbst-ansehen) |
| `bcs.ShipWater.…` | Alles zum Schiff im Wasser, z. B. `bcs.ShipWater.Waves 2`: [Befehle](lebendige-welt/schiff-im-wasser.md#selbst-ansehen) |
| `bcs.BowWave.…` | Alles zur Bugwelle, z. B. `bcs.BowWave.Impact 1`: [Befehle](lebendige-welt/bugwelle.md#selbst-ansehen) |
| `bcs.Towns.…`, `bcs.Forests.…`, `bcs.Animals.…` | Alles zu [Orten](lebendige-welt/orte-und-haefen.md#selbst-ansehen), [Wäldern](lebendige-welt/waelder.md#selbst-ansehen), [Tieren](lebendige-welt/tiere.md#selbst-ansehen), z. B. `bcs.Towns.Set TownSize 2` |
| `bcs.LivingWorld.Shots <Ordner> [turn] [quit]` | Bilder bei zwölf Lichtstimmungen und zwei Runden um das Schiff speichern, zum Vergleichen vor und nach einer Änderung |
| `bcs.LivingWorld.Solids [0\|1]` | Gebäude halten die Spielfigur auf oder nicht, ohne Zahl nur der Zustand |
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
| Schiff schwimmt neben den Wellen | `bcs.Sea.Check` und die Ausgabe aufheben |
| Schiff flackert zwischen hell und dunkel | `r.VolumetricCloud.ShadowMap.SnapToPixelGrid` muss 0 sein. Das Plugin setzt es beim Start, sonst springen die Wolkenschatten weit weg vom Ursprung der Welt |
| Helle Blöcke im Meer am Horizont bei Dämmerung oder Nacht | `r.Water.SingleLayer.Reflection` muss dann 3 sein. Das Plugin stellt es von Sonnenuntergang bis Sonnenaufgang um, mit Lumen (1) spiegeln sich die Wolken dann in groben Blöcken |
| Orte fehlen an einer Küste | Das Land braucht einige Sekunden. `bcs.LivingWorld.List` zeigt, worauf ein Ort wartet |

## Speichern

Das [Hauptmenü](../presets/main_menu/README.md) speichert und lädt die lebendige Welt von selbst. Ohne dieses Preset gehen dieselben Funktionen aus jedem Blueprint.

| Funktion | Was sie tut |
|---|---|
| `GetSaveState` | Datum, Uhrzeit, Wetter, Seegang, Nässe und Schnee als ein Text |
| `RestoreSaveState` | stellt das alles sofort wieder her. Das Schiff muss dafür schon an seinem Ort sein |
| `FindBerth` | Platz für ein Schiff dieser Größe am Kai der nächsten Hafenstadt, wo es genug Wasser unter dem Kiel hat |

## Bekannte Grenzen

- **Stand der Tests:** In Unreal 5.8 unter Windows gebaut und angesehen. Unter macOS geprüft sind Rechnung, C++ gegen Stubs und Installation, nicht das Bild.
- **Wasser im Rumpf:** Das eigene Meer kennt keine Aussparung für offene Schiffsrümpfe.
- **Fertiges Spiel:** `Content/Generated` entsteht im Editor und muss für ein verpacktes Spiel in den Einstellungen stehen, siehe [Als Testbuild packen](#als-testbuild-packen).
- **Kollision:** Häuser, Hallen, Kräne, Container und Molen halten nur die [Spielfigur](../presets/crew_character/details/kollision.md) auf, im Umkreis von 35 m um sie. Schiffe und Geschosse gehen hindurch, Bäume und Boote sind für alle durchlässig.
- **Kollision im fertigen Spiel:** Modelle ohne *Allow CPU Access* zählen dort als Kasten, unter einem Kran kommt man dann nicht durch.
- **Effekte:** Regen, Blitz und Gischt sind [Blueprint-Actors](../presets/_gemeinsam/effekte.md) und lassen sich austauschen. Bug- und Heckwellen gehören zum Wasser und sind keine Effekte.
- **Ton** gibt es keinen.
