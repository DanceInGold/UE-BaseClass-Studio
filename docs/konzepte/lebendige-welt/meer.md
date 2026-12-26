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

Die Fläche des Water-Plugins wird nur unsichtbar. Auftrieb, Zonen und die Sicht unter Wasser bleiben, wie sie waren, und mit `bReplaceOcean` aus ist alles wie vorher.

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Weather Storm` | Hohe Wellen auf offener See, vor der Küste deutlich weniger |
| `bcs.LivingWorld.SeaCheck` | Vergleicht gezeichnete Wellen und Auftrieb an acht Stellen, in cm |
| `bcs.LivingWorld.WaveScale 0` | Spiegelglatt bis auf die kleinen Wellen |

**Im Code:** `ComputeWaves` in `LivingMath.h`, `LivingOcean.cpp`, Shader `ocean_wpo.hlsl` (Form) und `ocean.hlsl` (Aussehen).
