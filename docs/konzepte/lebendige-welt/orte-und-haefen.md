# Orte und Häfen

[Übersicht](README.md) · zurück: [Bugwelle](bugwelle.md) · weiter: [Wälder](waelder.md)

> **Die Idee:** Kein Ort ist fertig gespeichert. Gespeichert ist nur, wo er liegt, wie groß er ist und wie dort gebaut wird. Den Rest plant das Spiel beim Näherkommen auf dem echten Gelände.

![Plan eines Hafenortes, vom Planer des Plugins gesetzt](bilder/stadtplan.svg)

So setzt der Planer einen skandinavischen Hafenort mit 30.000 Einwohnern an eine Beispielküste. Alle Häuser, Boote und Bäume im Bild kommen aus seiner Rechnung.

## Woher die Orte kommen

```mermaid
flowchart LR
    LISTE[7.342 echte Orte<br/>Name, Lage, Einwohner, Stil, Hafen] --> NAH{Näher als<br/>TownRange, 9 km?}
    DORF[Dörfer ohne Namen<br/>Raster von 6,4 km] --> NAH
    KLIMA[Landschaft] -->|bestimmt, wie oft| DORF
    NAH -->|ja, der nächste zuerst| BAU[Ort wird gebaut]
    NAH -->|weiter als 12 km| WEG[Ort verschwindet]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class LISTE,KLIMA e
    class DORF,NAH,WEG s
    class BAU a
```

Ab 100.000 Einwohnern wird daraus eine **[große Stadt](#große-städte)** mit Vierteln und Straßen. In Hamburg stehen darin [einzelne echte Gebäude](echte-haeuser.md).

Dörfer haben 120 bis 1.620 Einwohner und den Stil des nächsten echten Ortes. In Polargebieten gibt es keine, an gemäßigten Küsten steht in zwei von drei Feldern eins.

## Wie ein Ort entsteht

```mermaid
stateDiagram-v2
    direction LR
    Ufer: Ufer suchen<br/>bis 7 km um die Mitte
    Boden: Boden abtasten<br/>1,5 ms pro Bild
    Plan: Planen<br/>im Hintergrund
    Bauen: Aufstellen<br/>4.000 Teile pro Bild
    Fertig: Fertig
    Warten: Land fehlt noch<br/>später noch einmal
    [*] --> Ufer
    Ufer --> Boden
    Ufer --> Warten
    Warten --> Ufer: nach 6 bis 10 s
    Boden --> Plan
    Plan --> Bauen
    Bauen --> Fertig
    Fertig --> Ufer: Gelände hat sich verändert
```

Immer nur ein Ort zur Zeit, darum ruckelt nichts. Das alte Dorf bleibt stehen, bis das neue fertig ist.

## Was der Planer der Reihe nach setzt

| | Schritt | Regel |
|---|---|---|
| 1 | **Hafen** | Nur bei Orten mit Hafen oder ab 9.000 Einwohnern. Gerader Kai vor flachem Land. Das Wasser davor wird [tief genug](#tiefes-wasser-am-kai) gemacht |
| 2 | **Wahrzeichen** | Eins, ab 40.000 Einwohnern zwei, ab 400.000 drei |
| 3 | **Häuserreihen** | Folgen der Küste. Je zwei Reihen Rücken an Rücken, dann eine Straße. In alten Ortskernen Wand an Wand, in einer Linie oder wie eine Treppe versetzt. Nur wo es trocken, frei und nicht zu steil ist |
| 4 | **Hochhäuser** | Ab 700.000 Einwohnern in der Mitte, mehr als 80 m vom Ufer |
| 5 | **Ufer** | Laternen, bis zu 5 Stege, Boote |

| Einwohner | Länge am Ufer | Tiefe ins Land | Häuser etwa | Kai, falls Hafen |
|---|---|---|---|---|
| 1.500 | 290 m | 110 m | 30 | 70 m |
| 5.000 | 460 m | 150 m | 50 | 100 m |
| 30.000 | 900 m | 240 m | 200 | 140 m |
| 500.000 | 2,6 km | 520 m | 1.500 | 370 m |

Kleine Häfen haben kleine Kräne. Ab 120.000 Einwohnern kommen [große Kräne](../../presets/world/details/zonen-mit-typ.md#große-kräne), volle Containerreihen und Tanks dazu.

## Große Städte

Ab 100.000 Einwohnern baut der Planer oben nur noch den Hafen. Die Häuser kommen aus einem zweiten Plan, der die ganze Stadt in Viertel teilt.

```mermaid
flowchart LR
    LAGE[Mitte und<br/>Einwohner] --> VIERTEL[Viertel<br/>etwa 720 m groß]
    VIERTEL --> BLOCK[Straßen<br/>und Blöcke]
    BLOCK --> HAUS[Grundstücke<br/>und Häuser]
    HAUS --> NAH[Nah: Module]
    HAUS --> FERN[Fern: Form mit<br/>gemalten Fenstern]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class LAGE e
    class VIERTEL,BLOCK,HAUS s
    class NAH,FERN a
```

| Viertel | Bebauung |
|---|---|
| Zentrum | Dichte, hohe Blöcke, je nach Stil Hochhäuser ab 700.000 Einwohnern |
| Geschlossen | Blockrand mit Hof, in Nordeuropa, England und am Mittelmeer |
| Offen | Einzelne Häuser mit Abstand, dazwischen Schulen und Märkte |
| Wohnen | Punkthäuser, Wohnhöfe, Terrassenhäuser, Zeilen, einzelne Hochhäuser |
| Gärten | Einfamilienhäuser, Winkelhäuser, Bungalows, Doppelhäuser, Villen, Garagen |
| Speicher | Alte Speicherreihen am Wasser, jeder mit eigenem Giebel |
| Werke | Fabriken, siehe unten. Meist am Wasser, einige am Stadtrand |
| Park | Frei, dort wächst Wald |

**Werke:** Halle mit Sheddach, Kesselhaus und Schornstein, alte Fabrik mit Hof, Lager mit Laderampe und Büro, Hallenschiffe, Tanks und Silos.

![Fabriken mit Sheddach, Lager mit Laderampe, Tanks und Silos](bilder/viertel-werke.jpg)

**Gärten:**

![Einfamilienhäuser, Winkelhäuser, Bungalows und Villen](bilder/viertel-gaerten.jpg)

**Wohnen:**

![Punkthäuser, Terrassenhäuser, Zeilen und Hochhäuser](bilder/viertel-wohnen.jpg)

> Die drei Bilder sind in Blender aus dem Plan und den Teilen des Spiels gerendert, ohne dessen Material und Bäume.

Jedes Haus steht bei jedem Besuch wieder am selben Platz und hat eine feste Kennung. Darum lässt sich auch ein erfundenes Haus [durch ein eigenes Modell ersetzen](echte-haeuser.md#durch-eigene-modelle-ersetzen).

## Wo der Kai steht

| Ufer | Was der Ort macht |
| --- | --- |
| Gerade | Der Kai wird so lang, wie es zur Einwohnerzahl passt |
| Biegt weg | Der Kai endet dort, statt ins offene Wasser zu ragen: höchstens 20 m Unterschied auf ganzer Länge |
| Schmale Sandbank oder Mole | Der ganze Ort mit Hafen zieht ans nächste Ufer mit Land dahinter |
| Echte Kaimauer | Der Ort nutzt sie und baut keinen eigenen Kai |
| Gerades Hafenufer in einer echten Stadt | Wird [von selbst zur Kaimauer](kaimauern.md#von-selbst-in-städten), mit eigenen Häfen |

## Tiefes Wasser am Kai

Damit das Schiff anlegen kann, bestellt jeder Hafen beim [Weltsystem](../../presets/world/details/gelaende.md#tiefes-wasser-für-häfen) tiefes Wasser: ein Becken vor dem Kai und eine Fahrrinne, wo es auf dem Weg hinaus flach ist.

```mermaid
flowchart LR
    SCHIFF[Schiff: Länge, Breite,<br/>gemessener Tiefgang] --> TIEFE[Tiefe: HarbourDepth, 12 m,<br/>oder Tiefgang + 2 m]
    KAI[Kai steht fest] --> BECKEN[Becken vor dem Kai,<br/>mindestens 80 m breit]
    BECKEN --> WEG[Kürzester guter Weg<br/>zum Rand des Ortes]
    TIEFE --> WEG
    WEG --> RINNE[Rinne nur dort,<br/>wo es zu flach ist]
    RINNE --> WELT[Weltsystem senkt<br/>den Meeresboden]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class SCHIFF,KAI e
    class TIEFE,BECKEN,WEG,RINNE s
    class WELT a
```

| Frage | Antwort |
|---|---|
| Wie weit reicht die Rinne? | Bis zum Rand des Ortes, je nach Größe 0,3 bis 2,3 km. Dahinter gilt der Boden der Karte |
| Und in einem engen Meeresarm? | Der Weg bleibt in der Mitte und lässt an beiden Seiten eine halbe Schiffsbreite und 5 m Luft. Passt das nirgends, wird nur das Becken tief |
| Größeres Schiff? | Der Hafen wird nach einigen Sekunden neu geplant |
| Von weitem geplant? | Dort ist das Gelände noch grob. Kommt beim Näherkommen das feine und liegt die Küste anders, wird der Ort mit seinem Hafen neu geplant |
| Älteres Weltsystem im Projekt? | Klasse in der App neu erzeugen, sonst bleiben Häfen flach. F10 zeigt dann einen Hinweis |

## Ein Haus aus Teilen

![Ein Haus aus einzelnen Teilen, auseinander und zusammengesetzt](bilder/haus-baukasten.svg)

Gleiche Teile aller Häuser eines Ortes werden gemeinsam gezeichnet. So bleiben auch zehntausende Teile bezahlbar.

## Neun Baustile

![Welcher Baustil in welchem Teil der Welt steht](bilder/baustile.svg)

| Stil | Wände | Dach | Wahrzeichen |
|---|---|---|---|
| Nordeuropa (`North`) | Backstein, Treppengiebel | Steile Ziegel | Backsteinkirche mit spitzem Turm |
| England (`British`) | Backstein, Erker | Schiefer, viele Schornsteine | Steinkirche mit Zinnen |
| Mittelmeer (`Med`) | Putz, Fensterläden, Balkone | Flach geneigte Ziegel | Kirche mit Kuppel und Glockenturm |
| Skandinavien (`Nordic`) | Holz, weiße Ecken, Vordach | Ziegel | Kleine Holzkirche |
| Ostasien (`Asia`) | Putz mit Holzbalken, Papierfenster | Geschwungen, glasiert | Pagode mit fünf Dächern |
| Orient (`Orient`) | Putz, Bogenfenster | Flach, mit Windturm | Kuppelbau mit zwei Türmen |
| Tropen (`Tropic`) | Holz, Fensterläden, Vordach | Blech, weit überstehend | Helle Kirche mit Blechdach |
| Amerika (`America`) | Holz, Fensterläden, Vordach | Schiefer | Weiße Holzkirche |
| Modern (`Modern`) | Beton, große Fenster | Flach | Jedes dritte Haus ab 300.000 Einwohnern |

## Leben im Ort

| Was | Wie |
|---|---|
| Licht in den Fenstern | Geht in der Dämmerung an, ab 1,5° Sonnenhöhe. Ab 21:30 Uhr wird ein Fenster nach dem anderen dunkel |
| Nässe und Schnee | Kommen vom [Wetter](wetter.md), dieselben Werte wie bei den Bäumen |
| Boote | Bis zu 60 (`MostBoats`), jedes liest vorn, hinten, rechts und links die Höhe des [Meers](meer.md) |
| Bäume | Machen Platz: Belegte Felder von 5 m meldet der Ort an die [Wälder](waelder.md) |

## Einstellen

Ein eigenes System: die Komponente **Towns** am `BcsLivingWorldActor`. *System › Eingeschaltet* räumt alle Orte und Boote ab, dort wächst dann Wald.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Orte und Häfen* | Ein Hafenort, den der Planer des Plugins gesetzt hat, und Karten von oben |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Bauen ab Entfernung**, Quadrate sind echte Orte, Punkte Dörfer:

![Drei Bilder: Bauen ab 3, 9 und 15 km](bilder/orte-entfernung.jpg)

**Größe der Orte**:

![Drei Bilder: Größe 0,3, 1 und 3](bilder/orte-groesse.jpg)

**Dörfer dazwischen**:

![Drei Bilder: Dörfer 0, 1 und 2](bilder/orte-doerfer.jpg)

**Licht in den Fenstern** um 21 Uhr:

![Drei Bilder: Licht 0, 1 und 1,5](bilder/orte-fenster.jpg)

**Boote höchstens**:

![Drei Bilder: 0, 60 und 120 Boote](bilder/orte-boote.jpg)

**Wassertiefe im Hafen**, Schnitt vom Kai aufs Meer:

![Drei Bilder: Hafen 0, 12 und 25 m tief](bilder/orte-hafentiefe.jpg)

> Die Bilder zeigt die Vorschau der App. In Unreal sind Modelle, Licht und Wasser feiner.

<!-- Werte towns: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Bauen ab Entfernung**<br/>`TownRange` | 9 km (2 bis 15) | So nah muss ein Ort dem Schiff sein, damit er gebaut wird. Weiter kostet mehr Leistung. | Wie früh ein Ort am Horizont auftaucht<br/>Wie viele Orte gleichzeitig stehen | Größe und Aussehen der Orte<br/>Wälder |
| **Größe der Orte**<br/>`TownSize` | 1 (0,3 bis 3) | Vervielfacht die Einwohner jedes Ortes. Danach richten sich Länge, Tiefe, Hafen und Hochhäuser. | Zahl der Häuser<br/>Länge am Ufer und Tiefe ins Land<br/>Hafen, Kräne und Hochhäuser | Größe eines Hauses<br/>Lage und Baustil |
| **Dörfer dazwischen**<br/>`HamletAmount` | 1 (0 bis 2) | Wie oft zwischen den echten Orten ein Dorf ohne Namen an der Küste steht. | Zahl der Dörfer an der Küste | Die 7.342 echten Orte |
| **Licht in den Fenstern**<br/>`WindowLight` | 1 (0 bis 1,5) | Wie viele Fenster bei Nacht leuchten. Spät am Abend werden es von selbst weniger. | Zahl der hellen Fenster in der Nacht | Helligkeit eines Fensters<br/>Aussehen bei Tag |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Boote höchstens**<br/>`MostBoats` | 60 (0 bis 120) | So viele Boote liegen höchstens in allen Häfen zusammen. Jedes schwimmt einzeln auf den Wellen und kostet Leistung. | Boote an Kai und Stegen | Häuser, Kräne und Stege |
| **Wassertiefe im Hafen**<br/>`HarbourDepth` | 12 m (0 bis 25) | So tief ist das Wasser am Kai und auf dem Weg ins offene Meer mindestens. Braucht das Schiff mehr, wird es von selbst tiefer. 0 lässt den Meeresboden, wie er ist. | Meeresboden vor dem Kai und in der Zufahrt | Land, Kai und Häuser<br/>Meeresboden überall sonst |
| **Versatz der Reihenhäuser**<br/>`RowStep` | 1 m (-3 bis 3) | So weit steht in einer versetzten Reihe jedes Haus vor dem links daneben, immer in dieselbe Richtung wie bei einer Treppe. Nach fünf Häusern beginnt die Reihe neu. Unter 0 geht es andersherum, 0 stellt alle in eine Linie. Eigene Bausätze bringen ihren Versatz selbst mit. | Lage der Häuser in geschlossenen Reihen | Freistehende Häuser<br/>Straßenblöcke großer Städte |
| **Anteil versetzter Reihen**<br/>`RowStepShare` | 0,35 (0 bis 1) | Wie viele der geschlossenen Reihen versetzt stehen. Die anderen stehen in einer Linie. | Zahl der versetzten Reihen | Wie weit ein Haus vorsteht<br/>Eigene Bausätze |
| **Große Städte mit Straßen**<br/>`bCityBlocks` | an | Baut Städte ab 100.000 Einwohnern aus Vierteln mit Straßen und Blöcken, bis weit ins Land. Ohne stehen dort nur Reihen am Ufer. | Häuser und Straßen in großen Städten<br/>Leistung in der Nähe großer Städte | Kleine Orte und Dörfer<br/>Hafen, Kai und Boote |
| **Einzelne echte Häuser**<br/>`bRealHouses` | an | Stellt bekannte Gebäude und Häuser mit eigenem Modell an ihren echten Platz, zurzeit in Hamburg. Alles andere bleibt erfunden. | Bekannte Gebäude in Hamburg<br/>Eigene Modelle für echte Häuser | Erfundene Häuser rundherum<br/>Alle anderen Orte |
| **Alle echten Häuser**<br/>`bAllRealHouses` | aus | Zeigt alle echten Häuser statt der erfundenen, zurzeit 150.898 in Hamburg. Praktisch, um eines auszusuchen und durch ein eigenes Modell zu ersetzen. | Alle Häuser in Hamburg: erfunden oder echt | Alle anderen Orte<br/>Hafen, Kai und Boote |
| **Große Städte bis**<br/>`RealHouseRange` | 5 km (1 bis 12) | So weit um das Schiff stehen die Häuser großer Städte. Weiter kostet Speicher und Leistung. | Wie weit die Stadt am Horizont reicht | Aussehen der Häuser<br/>Kleine Orte und Dörfer |
| **Module in großen Städten bis**<br/>`RealHouseDetail` | 350 m (0 bis 1500) | So nah an der Kamera bekommen Häuser in großen Städten richtige Fenster, Türen und deine Module. Weiter weg sind die Fenster nur gemalt. | Ab wann Module zu sehen sind<br/>Zahl der Bauteile und damit die Leistung | Grundriss, Höhe und Dach<br/>Eigene Modelle für einzelne Häuser, die stehen immer |
| **Höhe der echten Häuser**<br/>`RealHouseHeight` | 1 (0,5 bis 3) | Vervielfacht die echte Höhe. Die Spielwelt ist in Hamburg 1,68-mal so breit wie die Erde, die Höhen sind echt. Mit 1,7 stimmen die Verhältnisse wieder. | Höhe und Zahl der Stockwerke | Grundriss und Lage<br/>Eigene Modelle für einzelne Häuser |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Bauen ab Entfernung | Wirkt nicht: Im Level fehlt ein Weltsystem mit Land. |
| Licht in den Fenstern | Bei Tag leuchten keine Fenster. |
| Wassertiefe im Hafen | Wirkt nicht: Das Weltsystem fehlt oder ist älter. Die Klasse in der App neu erzeugen. |
| Große Städte mit Straßen | Wirkt nicht: In der Nähe des Schiffs liegt keine große Stadt. |
| Einzelne echte Häuser | Wirkt nicht: In der Nähe des Schiffs liegt keine Stadt mit echten Häusern. |
| Alle echten Häuser | Wirkt nicht: In der Nähe des Schiffs liegt keine Stadt mit echten Häusern. |
| Große Städte bis | Wirkt nicht: In der Nähe des Schiffs liegt keine große Stadt. |
| Module in großen Städten bis | Wirkt nicht: In der Nähe des Schiffs liegt keine große Stadt. |
| Höhe der echten Häuser | Wirkt nicht: In der Nähe des Schiffs liegt keine Stadt mit echten Häusern. |

<!-- Ende Werte towns -->

## Verbinden mit anderen Systemen

Zonen, Aufträge und eigene Klassen bestellen einen Ort oder halten eine Fläche frei. Jeder Auftrag hat einen Namen, mit demselben Namen wird er geändert oder beendet.

```mermaid
flowchart LR
    ZONE[Zone mit Typ,<br/>z. B. Hafen] -->|BuildTown| ORTE[Orte und Häfen]
    BASIS[Eigene Basis,<br/>Auftrag] -->|KeepFree| ORTE
    MODUL[Bausatz<br/>aus Blender] -->|/Game/BuildingKits| ORTE
    BAUPLATZ[Bauplatz<br/>einer Zone] -->|PlaceBuilding| ORTE
    ORTE -->|belegter Platz| WALD[Wälder]
    ORTE -->|Häuser und Boote| BILD[Küste im Bild]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ZONE,BASIS,MODUL,BAUPLATZ e
    class ORTE s
    class WALD,BILD a
```

| Funktion | Wofür |
|---|---|
| `BuildTown(Source, Order)` | Ort mit Name, Lage, Einwohnern, Baustil und Hafen. Er sucht sich das nächste Ufer, bis 7 km um die Lage |
| `RemoveTown(Source)` | Nimmt diesen Ort wieder weg |
| `PlaceBuilding(Source, Order)`, `RemoveBuilding(Source)` | Ein einzelnes Haus an einem festen Platz, aus einem Bausatz oder den eingebauten Teilen |
| `GetBuildingHalfSize(Source, Order)` | Halbe Fläche dieses Hauses in cm, um vorher einen Platz zu suchen |
| `GetBuildingKits()`, `ReloadBuildingKits()` | Die eigenen Bausätze, neu einlesen |
| `KeepFree(Source, Location, Radius)` | In diesem Kreis stehen weder Häuser noch Bäume, was dort stand, wird neu geplant |
| `ReleaseArea(Source)` | Gibt die Fläche wieder frei |
| `SetOwnPart(Part, Mesh)` | Eigenes Modell für ein Teil. Ohne Modell kommt das eingebaute zurück |
| `GetTownCount()`, `GetHouseCount()` | Was gerade in der Nähe steht |

### Eigene Gebäude-Module

Ganze Häuser aus eigenen Teilen kommen als Bausatz aus Blender: **[Eigene Gebäude aus Blender](eigene-gebaeude.md)**. Nur andere Oberflächen: **[Eigene Texturen](texturen.md)**. Hafen, Kräne, Wahrzeichen, Hochhäuser und Boote: **[Gebäude-Studio](gebaeude-studio.md#hafen-und-bauwerke-bearbeiten)**. Nur ein eingebautes Teil austauschen geht auch direkt:

| Schritt | Was zu tun ist |
|---|---|
| 1. Maße holen | `bcs.Towns.Parts` nennt alle Teile des nächsten Ortes mit Anzahl und Größe, z. B. `North_Window` |
| 2. Modell bauen | Gleiche Breite und Höhe, gleicher Nullpunkt. Außen zeigt nach +X |
| 3. Eintragen | Komponente **Towns**, *Eigene Teile*: links der Name, rechts das Modell |

Das eigene Modell behält seine Materialien. Licht in den Fenstern, Nässe und Schnee zeigen darum nur Materialien, die sie selbst eingebaut haben.

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Region` | 18 Orte mit verschiedenen Stilen zum Hinspringen |
| `bcs.LivingWorld.List` | In welchem Schritt jeder Ort gerade ist |
| `bcs.LivingWorld.Rebuild` | Alles neu bauen, die Orte sehen danach gleich aus |
| `bcs.Towns.Build <Einwohner> <Stil 0-8> <Hafen 0\|1>` | Probeort an der Küste beim Schiff, ohne Zahlen verschwindet er |
| `bcs.Towns.Free <Meter>` | Fläche rund um das Schiff frei halten, 0 beendet es |
| `bcs.Towns.Parts` | Teile des nächsten Ortes mit Anzahl und Größe |
| `bcs.Towns.Kits` | Eigene Bausätze neu einlesen, mit Modulen und Problemen |
| `bcs.Towns.House <Bausatz oder -> [breit] [tief] [Stockwerke] [Art 0-5]` | Ein Probehaus vor der Kamera, ohne Angaben verschwindet es |
| `bcs.Towns.Cities`, `Which`, `Template`, `Replace`, `Restore` | Jedes Haus ansehen und [durch eigene Modelle ersetzen](echte-haeuser.md#aus-blueprint-und-zum-testen) |
| `bcs.Towns.Textures [0\|1]` | Zahl der [eigenen Texturen](texturen.md), aus- und einschalten |
| `bcs.Towns.Set HarbourDepth 20` | Häfen 20 m tief. `bcs.LivingWorld.List` nennt bei jedem Ort Tiefe und Rinne, `bcs.WorldSystem.Debug 1` zeigt sie blau |
| `bcs.Towns.Enable <0\|1>` | Nur dieses System aus oder an |
| `bcs.Towns.Set <Name> <Zahl>` | Einen Wert setzen, ohne Namen kommt die Liste |
| `bcs.Towns.List` | Zustand, alle Werte und Hinweise ins Log, wie `LogSystem()` |
| `bcs.Towns.Debug 1` | Dasselbe laufend auf dem Bildschirm |

**Im Code:** `BcsLivingTowns.cpp`, `FTownPlanner` in `TownPlanner.h`, große Städte in `BcsLivingCities.cpp` und `FCityPlanner` in `CityPlanner.h`, Teile aus `scripts/living-world/buildings.mjs` und `harbor.mjs`, Ortsliste in `Resources/settlements.json`.
