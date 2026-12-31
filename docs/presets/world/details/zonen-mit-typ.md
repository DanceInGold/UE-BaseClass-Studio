# 🌍 Weltsystem · Zonen mit Typ

← [Weltsystem](../README.md) · [Zonen](zonen.md) · [Alle Presets](../../README.md)

Jede Zone der Weltkarte hat eine **Art**. Zone in der App wählen, oben *Gebiet*, *Wetter*, *Spawnen* oder *Bauen* drücken, darunter einstellen, im Projekt speichern.

```mermaid
flowchart LR
    A[App › Weltkarte] --> F[("WorldZones.json")] --> W[🌍 Weltsystem<br/>ws_zones]
    W -- Gebiet --> G[Seite, Events,<br/>Patrouillen]
    W -- Wetter --> L1[🌦️ Lebendige Welt<br/>Wetter]
    W -- Spawnen --> S[🎯 Spawner]
    W -- Bauen --> L2[🏘️ Lebendige Welt<br/>Orte und Häfen]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class W self
    class A,F,G,L1,S,L2 s
```

| Art | Einstellungen | Braucht im Level |
|---|---|---|
| **Gebiet** | Seite. Alle bisherigen Zonen sind Gebiete | nichts |
| **Wetter** | eine von 11 Arten, *Übergang am Rand* (5 sm) | `BcsLivingWorldActor` |
| **Spawnen** | Inhalt, Seite, Schwierigkeit 1 bis 5 | einen [Spawner](../../spawner/README.md), dessen `ZoneContent` dem Inhalt entspricht |
| **Bauen** | was entsteht, bei Hafenstadt und Dock die [Anordnung](#neu-würfeln) | `BcsLivingWorldActor` |

## Wenn Zonen übereinander liegen

| Fall | Was gilt |
|---|---|
| verschiedene Arten | alle zugleich. Sturm über der Nordsee ändert nichts daran, wem sie gehört |
| zwei Gebiete | das kleinere |
| zwei Wetterzonen | beide mischen sich, die kleinere hat das letzte Wort |
| zwei Spawnzonen mit gleichem Inhalt | die kleinere |

**Auf der Seekarte im Spiel** erscheinen neue Wetter-, Spawn- und Bauzonen erst, wenn *Auf den Karten im Spiel zeigen* an ist. Gebiete sind immer zu sehen, bis du sie ausblendest. Die [Testkarte](testkarte.md) zeigt alle.

## Wetter

Am Rand beginnt das Wetter unmerklich, nach dem *Übergang* ist es ganz da. In kleinen Zonen ist der Übergang höchstens 30 % der kürzeren Seite, damit das Wetter in der Mitte ankommt.

Wie schnell Wolken und Meer dann folgen, steht unter [Wetter](../../../konzepte/lebendige-welt/wetter.md#was-wie-schnell-folgt).

## Spawnen

| Inhalt | Spawner |
|---|---|
| *Schiffe* `ships` | der Standard. Reagiert auf Spawnzonen und wie bisher auf Gebiete |
| *Beute* `loot`, *Ölbohrinseln* `rigs`, eigener Name | einen eigenen Spawner mit diesem `ZoneContent` und den passenden Klassen anlegen. Die Seite spielt dann keine Rolle |

Was die Schwierigkeit ändert, steht beim [Spawner](../../spawner/details/einrichten.md#schwierigkeit).

## Bauen

| Was entsteht | Ergebnis |
|---|---|
| *Ort* | Stadt ohne Hafen, so groß wie die Zone |
| *Hafenstadt* | Stadt mit Kai, Kränen und tiefer Zufahrt. Steht am Ufer schon eine Kaimauer-Zone, nutzt der Hafen deren Mauer |
| *Dock mit Kran* | Kai am **ganzen Ufer** der Zone, mit Kränen, Containern, Hallen, Lampen und tiefer Zufahrt. Siehe [Dock mit Kran](#dock-mit-kran) |
| *Mole* | Anleger vom Ufer ins Meer, mit Lampen und tiefem Wasser auf beiden Seiten |
| *Kaimauer* | Mauer genau auf der Linie zwischen Land und Wasser, überall in der Zone. Kein Strand und kein Steilufer mehr, dahinter gepflasterter Boden. Aus Modulen, siehe [Kaimauern](../../../konzepte/lebendige-welt/kaimauern.md) |
| *Eigene Gebäude* | nichts von selbst. Freie Plätze liefert `FindBuildPlace` |

- **Ort:** Hafen und Mole suchen das Ufer, das der Mitte der Zone am nächsten liegt. Dock und Kaimauer stehen an allem Ufer in der Zone, die Kaimauer auch an Kanälen und Seen. Zieh die Zone immer über Land **und** Wasser.
- **Tiefe:** mindestens `HarbourDepth`, bei großem Tiefgang des Schiffs mehr (Tiefgang + 2 m).
- **Baustil:** passend zur Landschaft, zum Beispiel nordisch oder mediterran.
- **Warnung in der App:** kein Ufer in der Zone, oder von dort führt kein Wasser ins offene Meer.

> Mole, Kräne, Container und Hallen haben noch keine Kollision. Das Pflaster von Kaimauer und Dock trägt bis an die Kante.

### Dock mit Kran

```mermaid
flowchart LR
    Z[Zone: Dock mit Kran] --> U[alles Ufer in der Zone]
    U --> F{Kaimauer-Zone<br/>am selben Ufer?}
    F -- nein --> N[neue Mauer,<br/>30 m Pflaster]
    F -- ja --> V[vorhandene Mauer bleibt,<br/>nur mehr Pflaster dahinter]
    N --> A[Kräne, Container,<br/>Hallen, Lampen]
    V --> A

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Z,U,F,N,V,A s
```

| | So ist es |
|---|---|
| **Kräne** | in ungleichen Abständen am ganzen Ufer, manche zu zweit, auf jedem geraden Stück mindestens einer. In großen Zonen (ab etwa 600 m Durchmesser) meist große Containerkräne |
| **Container und Hallen** | Container in Blöcken mit Gassen, dahinter Hallen, Silos und in großen Zonen Tanks. Nur auf Land innerhalb der Zone, nichts steht ineinander. Hallen brauchen rund 55 m hinter der Kante, zieh die Zone also weit genug ins Land |
| **Aussehen der Mauer** | wie die Kaimauer-Zone am selben Ufer, sonst ein passender [Bausatz](../../../konzepte/lebendige-welt/kaimauern.md) |
| **Sichtweite** | wie Orte (`TownRange`, 9 km) |
| **Liegeplatz** | Schiffe finden wie an Hafenstädten einen Platz an der Mauer (`FindBerth`) |
| **Älteres Weltsystem ohne Kaimauern** | wie früher ein kleiner Kai mit Kran. Weltsystem neu erzeugen |

### Neu würfeln

Kräne, Hallen, Container und Lampen stehen in *Hafenstadt* und *Dock mit Kran* zufällig, jede Zone sieht anders aus. Gefällt dir eine Anordnung nicht, würfelst du sie neu.

```mermaid
flowchart LR
    A[App › Zone wählen<br/>Neu würfeln] --> N[Nummer der<br/>Anordnung] --> F[("WorldZones.json")] --> H[Kräne, Hallen und<br/>Container stehen anders]
    K[Im Spiel:<br/>bcs.LivingWorld.Shuffle] --> N2[Nummer im<br/>Output Log] -. in der App<br/>eintragen .-> N

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,N,F,H,K,N2 s
```

| | So ist es |
|---|---|
| **Gleiche Nummer** | immer dieselbe Anordnung, auf jedem Rechner. Eine alte Nummer bringt die alte Anordnung zurück |
| **Bleibt stehen** | Ufer, Kaimauer, Liegeplätze und alle Häuser der Hafenstadt |
| **Aus der App** | Zone wählen, *Neu würfeln*, im Projekt speichern, im Spiel `bcs.WorldSystem.Zone reload` |
| **Nur im Spiel** | gilt bis zum Ende des Levels |
| **Multiplayer** | `SetZoneArrangement` mit derselben Nummer auf jedem Rechner aufrufen. `ShuffleZone` würfelt nur für den eigenen |

## Aus Blueprints

| Funktion am Weltsystem | Wofür |
|---|---|
| `GetWeatherAt(Ort)` | Wetterzonen dort mit Gewicht 0 bis 1, die größte zuerst |
| `GetBuildZones(Ort, Umkreis)` | Bauzonen in der Nähe mit Verwendung, Mitte und Größe |
| `IsPlaceInZone(Id, Ort)` | liegt der Ort in dieser Zone? |
| `GetZoneName(Id)` | Name aus der App |
| `GetZoneArrangement(Id)` | Nummer der Anordnung aus der App, 0 ohne |
| `SetQuayZone(Id, Höhe)` | Ufer der Zone fällt steil ab, Boden dahinter flach in dieser Höhe über dem Meer. 0 beendet es |
| `GetCoastLines(Ort)` | Uferlinie der Kartenkachel dort, je zwei Punkte, Land links vom Weg |
| `FindBuildPlace(Id, …)` | ebener Platz für ein Gebäude, Vorderseite zum Ufer. Gleicher `Seed`, gleicher Platz |

| Funktion am `BcsLivingWorldActor` | Wofür |
|---|---|
| `ShuffleZone(Id)` | würfelt Hafen oder Dock neu und gibt die Nummer zurück, ohne Id alle rund um das Schiff |
| `SetZoneArrangement(Id, Nummer)` | stellt eine bestimmte Anordnung ein, unter 0 wieder die aus der App |
| `GetZoneArrangement(Id)` | Nummer, die gerade gilt |

## Konsole

| Befehl | Zeigt |
|---|---|
| `bcs.WorldSystem.Zone reload` | übernimmt den Stand aus der App |
| `bcs.WorldSystem.List` | alle Zonen mit Art und Einstellung |
| `bcs.WorldSystem.BuildPlace <Id> [Anzahl]` | Bauplätze in einer Zone |
| `bcs.WorldSystem.QuayZone <Id> [Meter]` | nur das Gelände einer Kaimauer, ohne die Mauer |
| `bcs.LivingWorld.Zones` | welches Wetter und welche Bauten gerade aus Zonen kommen, bei Kaimauern und Docks Bausatz, Zahl der Teile und Kräne |
| `bcs.LivingWorld.Zones <0\|1\|rebuild>` | aus, an, neu bauen |
| `bcs.LivingWorld.Shuffle [Id\|all]` | würfelt Häfen und Docks neu und nennt die Nummer |
| `bcs.LivingWorld.Shuffle <Id\|all> <Nummer\|app>` | eine bestimmte Anordnung, oder wieder die aus der App |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| kein Wetter, kein Hafen | `bcs.LivingWorld.Zones`. Kein `BcsLivingWorldActor` im Level, `bUseZones` aus oder Weltsystem nicht neu erzeugt |
| fest gewähltes Wetter gilt nicht | eine Wetterzone überlagert es. Zum Testen `bcs.LivingWorld.Zones 0` |
| Hafen erscheint spät | er entsteht, sobald das Land dort geladen und das Schiff nah genug ist (`TownRange`, 9 km) |
| Kaimauer fehlt | der Grund steht bei `bcs.LivingWorld.Zones`. Sie steht nur bis `QuayRange` (3 km) um das Schiff |
| Dock ohne Hallen oder Container | die Zone reicht nicht weit genug ins Land |
| *Neu würfeln* ändert im Spiel nichts | im Projekt gespeichert und `bcs.WorldSystem.Zone reload`? Das Weltsystem braucht Version 10, sonst neu erzeugen |
| Mole fehlt | auf der anderen Seite liegt Land zu nah, der Grund steht bei `bcs.LivingWorld.Zones` |
| nichts spawnt | `bcs.Spawner.List`: *asks for* muss dem Inhalt der Zone entsprechen |
