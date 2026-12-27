# Meer

[Übersicht](README.md) · zurück: [Wolken und Luft](wolken-und-luft.md) · weiter: [Schiff im Wasser](schiff-im-wasser.md)

> **Die Idee:** Eine einzige Liste mit 32 Wellen. Das Bild zeichnet sie, das Water-Plugin lässt das Schiff darauf schwimmen, darum passt beides immer zusammen.

```mermaid
flowchart LR
    WIND[Wind] --> HOEHE[Höhe und Länge<br/>der Wellen]
    KUESTE[Freie Wasserstrecke<br/>im Wind] --> HOEHE
    DUENUNG[Dünung<br/>von weit her] --> HOEHE
    HOEHE --> LISTE{{Liste mit<br/>32 Wellen}}
    LISTE --> BILD[Material<br/>zeichnet das Meer]
    LISTE --> WATER[Water-Plugin<br/>rechnet den Auftrieb]
    LISTE --> BOOTE[Boote, Delfine, Wal<br/>folgen der Oberfläche]
    WATER --> SCHIFF[Schiff schwimmt]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class WIND,KUESTE,DUENUNG e
    class HOEHE,LISTE,WATER s
    class BILD,BOOTE,SCHIFF a
```

## 1. Wie hoch sind die Wellen?

![Wellenhöhe nach Wind für drei freie Wasserstrecken](bilder/wellenhoehe.svg)

Wellen brauchen Wind **und** Platz. Hinter einer Insel bleibt das Wasser auch im Sturm ruhig.

| Schritt | Wie |
|---|---|
| Freie Strecke messen | Alle 2 s drei Blicke in den Wind: geradeaus und je 26° daneben, von 400 m bis 400 km oder bis Land kommt |
| Wind folgen lassen | Das Meer hinkt dem Wind hinterher, damit es nicht schlagartig aufwacht |
| Dünung dazu | Auf offenem Wasser bis 1,1 m aus eigener Richtung, in Mittelmeer, Laubwald- und Wüstenregionen bis 0,35 m |
| Ganz nach Wunsch | `WaveScale` macht alles größer oder kleiner |

## 2. Aus Höhe werden Wellen

![Vier einzelne Wellen und die Summe aller 32](bilder/wellen-summe.svg)

```mermaid
flowchart LR
    K[90 feste Kandidaten<br/>12 bis 450 m lang,<br/>jede mit fester Richtung] --> E[Energie verteilen<br/>nach Wind und Dünung]
    E --> W[Die 32 sichtbarsten<br/>gewinnen]
    W --> S[Schwache blenden aus,<br/>bevor sie ersetzt werden]
    S --> F[Meer ohne Sprünge]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class K,E,W,S s
    class F a
```

Länge und Richtung einer Welle ändern sich nie, nur ihre Höhe. Darum kann das Wetter wechseln, ohne dass eine Welle springt.

## 3. Was man sieht

| Ebene | Größe | Wovon sie abhängt |
|---|---|---|
| Große Wellen | 12 bis 450 m | Liste oben. Die Kämme lehnen sich vor, aber nur so weit, dass sich die Fläche nie überschlägt |
| Kleine Wellen | Drei Muster von 6, 16 und 53 m | Windstärke, mit rauen und glatten Flecken durch Böen |
| Ringe von Tropfen | Wenige cm, nah an der Kamera | Regen |
| Wellen vom Schiff | bis 1,7 m hoch | [Schiff im Wasser](schiff-im-wasser.md) |
| Schaumkronen, Brandung | auf den Kämmen und am Ufer | `FoamAmount`, im Standard sehr wenig |

## 4. Die Farbe des Wassers

```mermaid
flowchart LR
    REGION[Landschaft<br/>Atoll türkis, Norden grün] --> FARBE[Wie viel Rot, Grün, Blau<br/>das Wasser schluckt]
    WEIT[25 bis 220 km<br/>freies Wasser] -->|tiefblau| FARBE
    WOLKEN[Geschlossene Decke,<br/>starker Regen] -->|grau, dunkler| FARBE
    SONNE[Sonne oder Mond,<br/>Wolken davor] --> LICHT[Licht im Wasser<br/>und Glitzern]
    FARBE --> LICHT
    LICHT --> BILD[Farbe im Bild]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class REGION,WEIT,WOLKEN,SONNE e
    class FARBE,LICHT s
    class BILD a
```

Das Meer schaut selbst nach, ob gerade eine Wolke vor der Sonne steht. So glitzert es nur dort, wo die Sonne wirklich hinkommt.

## Die Fläche

```mermaid
flowchart LR
    MITTE[Mitte unter der Kamera<br/>Netz alle 32 cm] --> AUSSEN[Nach außen immer gröber<br/>acht Stücke zu 45°]
    AUSSEN --> HORIZONT[bis 400 km,<br/>also über den Horizont]
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class MITTE,AUSSEN,HORIZONT s
```

Die Fläche des Water-Plugins wird nur unsichtbar. Auftrieb, Zonen und die Sicht unter Wasser bleiben, wie sie waren, und mit *Eingeschaltet* aus ist alles wie vorher.

## Einstellen

Das Meer ist ein eigenes System: die Komponente **Sea** am `BcsLivingWorldActor`. *System › Eingeschaltet* schaltet nur das Meer, aus zeigt das Level wieder sein eigenes Wasser.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt* | Regler mit lebendem Bild, je drei Bilder zum Vergleichen, Schnitt durch die Wellen |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Wellenhöhe** bei Sturm auf offener See:

![Drei Bilder: Wellenhöhe 0,4, 1 und 2](bilder/meer-wellenhoehe.jpg)

**Schaumkronen und Brandung** bei Sturm auf offener See:

![Drei Bilder: Schaumkronen 0,1, 0,5 und 1](bilder/meer-schaum.jpg)

> Die Bilder zeigt die Vorschau der App. Wellen und ihre Höhe sind gerechnet wie im Plugin, Licht und Schaummuster sind einfacher als in Unreal.

<!-- Werte sea: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Wellenhöhe**<br/>`WaveScale` | 2 (0 bis 3) | Macht alle Wellen höher oder flacher. Bei 1 so hoch, wie der Wind sie in Wirklichkeit macht. Wie viel Wind weht, bestimmt weiter das Wetter. | Wie stark dein Schiff schaukelt<br/>Boote am Kai, Delfine und Wal<br/>Die Schaumspur zerreißt bei hohen Wellen schneller | Bug- und Heckwelle (Schiff im Wasser)<br/>Wind, Regen und Wolken (Wetter) |
| **Schaumkronen und Brandung**<br/>`FoamAmount` | 0,1 (0 bis 1) | Wie viel Weiß auf den Wellen und am Strand liegt. Bei 1 so viel, wie der Wind in Wirklichkeit macht. | Nur das Bild des Wassers | Schaum am Rumpf und hinter dem Heck (Schiff im Wasser)<br/>Höhe der Wellen und Auftrieb |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Wind vom Wetter**<br/>`bWindFromWeather` | an | An: Der Wind des Wetters macht die Wellen. Aus: Es gelten die zwei Werte darunter, so läuft das Meer auch ohne Wetter. | Höhe und Richtung der Wellen | Wolken, Regen und der Wind für alles andere |
| **Eigener Wind**<br/>`OwnWindSpeed` | 8 m/s (0 bis 30) | Windstärke nur für das Meer. 3 ist fast ruhig, 8 eine frische Brise, 25 Sturm. | Höhe und Länge der Wellen<br/>Schaumkronen<br/>Wie rau die kleinen Wellen sind | Wolken, Regen und der Wind für alles andere |
| **Eigene Windrichtung**<br/>`OwnWindFrom` | 270 ° (0 bis 360) | Woher der Wind für das Meer kommt: 0 Norden, 90 Osten, 180 Süden, 270 Westen. | Wohin die Wellen laufen<br/>Welche Küste Schutz gibt | Die Dünung, sie kommt von weit her aus eigener Richtung |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Wellenhöhe | Der Wert wirkt hier schwächer, weil Wellen ab einer bestimmten Steilheit nicht weiter wachsen. |
| Schaumkronen und Brandung | Bei so wenig Wind gibt es keine Schaumkronen. Der Wert ist dann nur am Strand zu sehen. |
| Eigener Wind | Wirkt nicht, solange „Wind vom Wetter“ an ist. |
| Eigene Windrichtung | Wirkt nicht, solange „Wind vom Wetter“ an ist. |

<!-- Ende Werte sea -->

## Verbinden mit anderen Systemen

```mermaid
flowchart LR
    ZONE[Zone, Mission,<br/>eigener Blueprint] -->|SetSeaOverride| MEER[Meer]
    WETTER[Wetter] -->|Wind| MEER
    MEER -->|GetSeaHeight,<br/>GetWaveHeight| ANDERE[Boote, Tiere,<br/>eigene Klassen]
    MEER <-->|GetSeaState,<br/>SetSeaState| STAND[Spielstand]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ZONE,WETTER,STAND e
    class MEER s
    class ANDERE a
```

| Funktion | Wofür |
|---|---|
| `SetSeaOverride(Source, Override)` | Wellen, Schaum oder Wind von außen vorgeben. Nur was angehakt ist, zählt |
| `ClearSeaOverride(Source)` | Vorgabe wieder wegnehmen |
| `GetSeaHeight(Location)` | Höhe des Wassers an einem Ort in cm |
| `GetSeaState()`, `SetSeaState(State)` | Wind am Wasser und freie Strecke speichern und nach dem Laden sofort wiederherstellen |
| `LogSystem()` | Zustand, alle Werte und Hinweise ins Log |

**Mehrere Vorgaben:** `Weight` mischt von 0 bis 1, z. B. am Rand einer Zone. Bei Überschneidung liegt die höhere `Priority` oben, bei gleicher die spätere.

## Selbst ansehen

Jeder Befehl nimmt als letztes einen `[ActorFilter]`.

| Befehl | Zeigt |
|---|---|
| `bcs.Weather.Kind Storm` | Hohe Wellen auf offener See, vor der Küste deutlich weniger |
| `bcs.Sea.Enable <0\|1>` | Nur das Meer aus oder an |
| `bcs.Sea.WaveScale <0-3>` | Wellen größer oder kleiner, 0 ist spiegelglatt bis auf die kleinen Wellen |
| `bcs.Sea.Foam <0-1>` | Schaumkronen und Brandung |
| `bcs.Sea.Wind <0-30> [0-360]` | Eigener Wind und woher er kommt. Ohne Zahl gilt wieder das Wetter |
| `bcs.Sea.Override <0-1> <0-3> [0-1] [0-30]` | Probiert eine Zone aus: Gewicht, Wellen, Schaum, Wind. Ohne Zahlen endet sie |
| `bcs.Sea.Check` | Vergleicht gezeichnete Wellen und Auftrieb an acht Stellen, in cm |
| `bcs.Sea.List` | Zustand, Werte und Hinweise ins Log |
| `bcs.Sea.Debug 1` | Zustand auf dem Bildschirm, Punkte auf den Wellen, Pfeil mit dem Wind |

**Im Code:** `BcsLivingSea`, `ComputeWaves` in `LivingMath.h`, Shader `ocean_wpo.hlsl` (Form) und `ocean.hlsl` (Aussehen). Texte und Grenzen der Werte: `Resources/settings/sea.json`, danach `pnpm living-world:settings`.
