# Wolken und Luft

[Übersicht](README.md) · zurück: [Wetter](wetter.md) · weiter: [Meer](meer.md)

> **Die Idee:** Das Wetter liefert nur ein paar Zahlen. Hier werden sie sichtbar, jede an ihrer Höhe über dem Wasser.

![Wolken, Dunst, Nebel, Regen und Blitz nach Höhe](bilder/luft.svg)

## Wolken

```mermaid
flowchart LR
    W1[Wolken 0 bis 1] --> KARTE[Karte, 64 km:<br/>Wo sind Wolken?]
    W2[Art 0 bis 1:<br/>flach, Haufen, Turm] --> HOEHE[Dicke der Schicht<br/>2,6 bis 9 km]
    KARTE --> FORM[Form, 8,2 km:<br/>grobe Ballen]
    HOEHE --> FORM
    FORM --> FRANSEN[Feinheiten, 1,2 km:<br/>unten zerfranst,<br/>oben Blumenkohl]
    FRANSEN --> BILD[Volumetrische Wolke<br/>mit Schatten]
    WIND[Wind verschiebt<br/>alle drei Muster] --> KARTE
    BLITZ[Blitz leuchtet<br/>von innen] --> BILD

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class W1,W2,WIND,BLITZ e
    class KARTE,HOEHE,FORM,FRANSEN s
    class BILD a
```

- **Geschlossene Decke:** Ab etwa 90 % Wolken gibt es dicke und dünne Stellen, aber keine Löcher mehr.
- **Schatten:** Einzelne Wolken lassen Licht durch (72 % Schatten), eine geschlossene Decke fast keines (97 %).

## Dunst und Nebel

| Schicht | Wo | Wovon sie abhängt |
|---|---|---|
| **Weiter Dunst** | Überall, alle 900 m Höhe halb so dicht | Sicht 75 km bei klarer, 14 km bei staubiger Luft. Starker Regen drückt sie auf 7,5 km, Schnee auf 2 km |
| **Nebel auf dem Wasser** | Unten, alle 20 bis 77 m Höhe halb so dicht | Sicht nur noch 170 m bei dichtem Nebel |
| **Nebelschwaden** | 400 m um die Kamera | Ruhige Morgen, Nebel, Gischt bei starkem Regen und Sturm |

```mermaid
flowchart LR
    MORGEN[Ruhiger Morgen] --> SCHWADEN[Schwaden treiben<br/>mit dem Wind]
    NEBEL[Nebel] --> SCHWADEN
    GISCHT[Starker Regen, Sturm] --> SCHWADEN
    NINJA[Strömung am Schiff<br/>aus FluidNinja] -->|schiebt zur Seite| SCHWADEN
    SCHWADEN --> BILD[Volumetrischer Nebel]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class MORGEN,NEBEL,GISCHT e
    class SCHWADEN s
    class BILD a
    class NINJA n
```

## Regen und Schnee

Um die Kamera hängt ein Kasten von 20 m mit 9.000 Tropfen. Er wiederholt sich nahtlos, darum fällt jeder Tropfen an seinem Platz in der Welt, auch wenn die Kamera sich bewegt.

```mermaid
flowchart LR
    REGEN[Regen oder Schnee] --> KASTEN[Kasten mit Tropfen<br/>um die Kamera]
    WIND[Wind] -->|weht schräg| KASTEN
    DACH[Dachkarte 36 × 36 m<br/>fährt mit dem Schiff mit] -->|hier trocken| KASTEN
    KASTEN --> TROPFEN[Tropfen und Flocken]
    REGEN --> DICHT[Dichter Regen<br/>aus FluidNinja]
    DACH2[Etwas über der Kamera?] -->|dann aus| DICHT

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class REGEN,WIND e
    class KASTEN,DACH,DACH2 s
    class TROPFEN a
    class DICHT n
```

Die **Dachkarte** tastet von oben ab, wo Decks und Dächer sind: 24 × 24 Felder, drei Reihen pro Bild. Unter der Brücke bleibt es trocken.

## Blitz

| Zeit | Was passiert |
|---|---|
| alle 3 bis 16 s | Ein Blitz, bei schwachem Gewitter seltener |
| 0 s | Erster Schlag, 2,5 bis 11 km entfernt |
| 0,16 und 0,33 s | Zwei schwächere Schläge hinterher |
| bis 0,7 s | Blitz, Licht auf Deck und Meer, Leuchten in der Wolke klingen ab |

## Farbstimmung

Drei Schichten übereinander, am Ende eine einzige Einstellung für das Bild (`GradingStrength`):

```mermaid
flowchart LR
    ORT[Landschaft<br/>Grundton] --> MISCH[Farbtemperatur, Sättigung,<br/>Kontrast, Belichtung]
    WETTER[Wetter<br/>grau, Sturm, Staub] --> MISCH
    SONNE[Sonnenstand<br/>golden, blau, Nacht] --> MISCH
    MISCH --> BILD[Fertiges Bild]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ORT,WETTER,SONNE e
    class MISCH s
    class BILD a
```

| Landschaft | Wärme | Sättigung | | Landschaft | Wärme | Sättigung |
|---|---|---|---|---|---|---|
| Polar | −420 K | 90 % | | Savanne | +330 K | 104 % |
| Tundra | −260 K | 92 % | | Regenwald | +80 K | 110 % |
| Nadelwald | −180 K | 96 % | | Atoll | +140 K | 113 % |
| Atlantikküste | −120 K | 95 % | | Ostasien | +60 K | 100 % |
| Laubwald | 0 K | 100 % | | Steppe | +160 K | 96 % |
| Mittelmeer | +260 K | 107 % | | Wüste | +480 K | 100 % |

## Einstellen

<!-- Werte air: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Sichtweite**<br/>`SightRange` | 1 (0,2 bis 3) | Wie weit man durch Dunst, Nebel, Regen und Schnee sieht. Höher heißt klarere Luft. | Dunst am Horizont<br/>Dichte des Nebels<br/>Ab wann man Küste und Schiffe sieht | Wetter, Wolken und Regen selbst<br/>Nebelschwaden dicht am Schiff |
| **Nebel auf dem Wasser**<br/>`SeaMist` | 1 (0 bis 3) | Schwaden, die an ruhigen Morgen, bei Nebel, starkem Regen und Sturm über das Wasser ziehen. | Nur die Schwaden rund 400 m um die Kamera | Sichtweite<br/>Dichter Nebel des Wetters |
| **Farbstimmung**<br/>`GradingStrength` | 1 (0 bis 1) | Wie stark Wetter, Landschaft und Tageszeit das Bild einfärben. 0 lässt die Farben der Kamera, wie sie sind. | Farbe, Kontrast und Helligkeit des ganzen Bilds | Licht, Wolken und Nebel in der Szene |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Dichter Regen mit FluidNinja**<br/>`NinjaRainAmount` | 1 (0 bis 2) | Zusätzlicher Regen vor der Kamera, wenn FluidNinja LIVE im Projekt liegt. | Wie dicht der Regen im Freien aussieht | Die normalen Tropfen<br/>Unter Dächern und Decks bleibt es trocken |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Nebel auf dem Wasser | Gerade gibt es keine Schwaden. Sie kommen morgens bei wenig Wind, bei Nebel, starkem Regen und Sturm. |
| Dichter Regen mit FluidNinja | Wirkt nicht: FluidNinja LIVE fehlt im Projekt, oder die Qualität ist niedrig. |

<!-- Ende Werte air -->

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Weather Fair` | Haufenwolken, danach `Overcast`, `Thunder`, `Fog` vergleichen |
| `bcs.LivingWorld.Lightning` | Ein Blitz beim Schiff |
| `bcs.LivingWorld.Quality 0` | Ohne Nebelschwaden, gröbere Wolken |

**Im Code:** `LivingSky.cpp`, Shader `cloud.hlsl`, `mist.hlsl`, `rain.hlsl`, `bolt.hlsl`.
