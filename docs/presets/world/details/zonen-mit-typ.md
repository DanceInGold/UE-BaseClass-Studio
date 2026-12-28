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
| **Bauen** | was entsteht | `BcsLivingWorldActor` |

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
| *Hafenstadt* | Stadt mit Kai, Kränen und tiefer Zufahrt |
| *Dock mit Kran* | kleiner Kai mit Kran und wenigen Häusern |
| *Mole* | Anleger vom Ufer ins Meer, mit Lampen und tiefem Wasser auf beiden Seiten |
| *Kaimauer* | Mauer genau auf der Linie zwischen Land und Wasser, überall in der Zone. Kein Strand und kein Steilufer mehr, dahinter gepflasterter Boden. Aus Modulen, siehe [Kaimauern](../../../konzepte/lebendige-welt/kaimauern.md) |
| *Eigene Gebäude* | nichts von selbst. Freie Plätze liefert `FindBuildPlace` |

- **Ort:** Hafen, Dock und Mole suchen das Ufer, das der Mitte der Zone am nächsten liegt. Zieh die Zone also über Land **und** Wasser. Eine Kaimauer braucht nur Ufer, auch an Kanälen und Seen.
- **Tiefe:** mindestens `HarbourDepth`, bei großem Tiefgang des Schiffs mehr (Tiefgang + 2 m).
- **Baustil:** passend zur Landschaft, zum Beispiel nordisch oder mediterran.
- **Warnung in der App:** kein Ufer in der Zone, oder von dort führt kein Wasser ins offene Meer.

> Mole und Kai haben wie die Häfen der Orte noch keine Kollision. Auf einer Kaimauer trägt das Gelände, es liegt 12 cm unter dem Pflaster.

## Aus Blueprints

| Funktion am Weltsystem | Wofür |
|---|---|
| `GetWeatherAt(Ort)` | Wetterzonen dort mit Gewicht 0 bis 1, die größte zuerst |
| `GetBuildZones(Ort, Umkreis)` | Bauzonen in der Nähe mit Verwendung, Mitte und Größe |
| `IsPlaceInZone(Id, Ort)` | liegt der Ort in dieser Zone? |
| `GetZoneName(Id)` | Name aus der App |
| `SetQuayZone(Id, Höhe)` | Ufer der Zone fällt steil ab, Boden dahinter flach in dieser Höhe über dem Meer. 0 beendet es |
| `GetCoastLines(Ort)` | Uferlinie der Kartenkachel dort, je zwei Punkte, Land links vom Weg |
| `FindBuildPlace(Id, …)` | ebener Platz für ein Gebäude, Vorderseite zum Ufer. Gleicher `Seed`, gleicher Platz |

## Konsole

| Befehl | Zeigt |
|---|---|
| `bcs.WorldSystem.Zone reload` | übernimmt den Stand aus der App |
| `bcs.WorldSystem.List` | alle Zonen mit Art und Einstellung |
| `bcs.WorldSystem.BuildPlace <Id> [Anzahl]` | Bauplätze in einer Zone |
| `bcs.WorldSystem.QuayZone <Id> [Meter]` | nur das Gelände einer Kaimauer, ohne die Mauer |
| `bcs.LivingWorld.Zones` | welches Wetter und welche Bauten gerade aus Zonen kommen, bei Kaimauern Bausatz und Zahl der Teile |
| `bcs.LivingWorld.Zones <0\|1\|rebuild>` | aus, an, neu bauen |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| kein Wetter, kein Hafen | `bcs.LivingWorld.Zones`. Kein `BcsLivingWorldActor` im Level, `bUseZones` aus oder Weltsystem nicht neu erzeugt |
| fest gewähltes Wetter gilt nicht | eine Wetterzone überlagert es. Zum Testen `bcs.LivingWorld.Zones 0` |
| Hafen erscheint spät | er entsteht, sobald das Land dort geladen und das Schiff nah genug ist (`TownRange`, 9 km) |
| Kaimauer fehlt | der Grund steht bei `bcs.LivingWorld.Zones`. Sie steht nur bis `QuayRange` (3 km) um das Schiff |
| Mole fehlt | auf der anderen Seite liegt Land zu nah, der Grund steht bei `bcs.LivingWorld.Zones` |
| nichts spawnt | `bcs.Spawner.List`: *asks for* muss dem Inhalt der Zone entsprechen |
