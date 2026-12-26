# Wetter

[Übersicht](README.md) · zurück: [Himmel](himmel.md) · weiter: [Wolken und Luft](wolken-und-luft.md)

> **Die Idee:** Das Wetter ist kein Zufall pro Minute, sondern eine Karte, die über die Erde zieht. Das Schiff fährt in ein Tief hinein und wieder heraus.

![Drei Rauschfelder ergeben Wolken und Regen](bilder/wetterfelder.svg)

Alles zieht mit 35 km/h nach Osten, in den Tropen (bis 25° Breite) mit 22 km/h nach Westen. Gleicher Ort und gleiche Zeit ergeben immer dasselbe Wetter.

## Von der Karte zu Zahlen

```mermaid
flowchart LR
    FELDER[Drei Felder<br/>Hochs, Bänder, Schauer] --> WOLKEN[Wolken<br/>0 bis 1]
    KLIMA[Klima der<br/>Landschaft] --> WOLKEN
    ZEIT[Jahreszeit,<br/>Uhrzeit, Breite] --> TEMP[Temperatur]
    FELDER --> WIND[Wind<br/>0,6 bis 30 m/s]
    KLIMA --> WIND
    WOLKEN -->|dicht genug| NASS{Niederschlag}
    TEMP --> NASS
    NASS -->|über 2,5 °C| REGEN[Regen]
    NASS -->|unter −0,5 °C| SCHNEE[Schnee]
    TEMP -->|warm und feucht| GEWITTER[Gewitter]
    WIND -->|schwach, morgens| NEBEL[Nebel]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class KLIMA,ZEIT e
    class FELDER,NASS s
    class WOLKEN,TEMP,WIND,REGEN,SCHNEE,GEWITTER,NEBEL a
```

| Regel aus der Natur | Umsetzung |
|---|---|
| Passatwinde und stürmische Westwinde | Mehr Wind um 14° und 52° Breite, am meisten zwischen 38° und 62° Süd |
| Wärmegewitter am Nachmittag | Hitze zählt ab 14 °C, am stärksten gegen 14:30 Uhr |
| Nebel braucht Ruhe | Nur unter 9 m/s Wind, am dichtesten gegen 6 Uhr |
| Schnee statt Regen | Dazwischen, von 2,5 bis −0,5 °C, fällt beides |

## Zwölf Landschaften

![Weltkarte der zwölf Landschaften](bilder/landschaften.svg)

Jede Landschaft verschiebt die Zahlen. 0 bei Wolken heißt weltweiter Durchschnitt, die anderen Werte sind Faktoren.

| Landschaft | Wolken | Regen | Nebel | Dunst | Wind | Gewitter |
|---|---|---|---|---|---|---|
| Polar | +0,05 | 0,4 | 0,5 | 0 | 1,0 | 0 |
| Tundra | +0,12 | 0,6 | 0,5 | 0,02 | 1,15 | 0,05 |
| Nadelwald (`Boreal`) | +0,08 | 0,7 | 0,55 | 0,03 | 0,95 | 0,25 |
| Atlantikküste (`Atlantic`) | +0,14 | 0,95 | 0,6 | 0,08 | 1,2 | 0,25 |
| Laubwald (`Temperate`) | +0,05 | 0,75 | 0,55 | 0,12 | 0,95 | 0,5 |
| Mittelmeer (`Mediterranean`) | −0,18 | 0,4 | 0,2 | 0,18 | 0,8 | 0,45 |
| Wüste (`Desert`) | −0,36 | 0,08 | 0,25 | 0,6 | 0,85 | 0,1 |
| Savanne (`Savanna`) | −0,1 | 0,55 | 0,15 | 0,35 | 0,75 | 0,8 |
| Regenwald (`Rainforest`) | +0,1 | 1,0 | 0,3 | 0,3 | 0,65 | 1,0 |
| Atoll | −0,08 | 0,7 | 0,05 | 0,1 | 0,9 | 0,7 |
| Ostasien (`EastAsia`) | +0,02 | 0,8 | 0,45 | 0,35 | 0,9 | 0,6 |
| Steppe | −0,12 | 0,35 | 0,3 | 0,2 | 1,05 | 0,4 |

## Automatisch oder fest

```mermaid
stateDiagram-v2
    direction LR
    Auto: Auto<br/>Wetter am Ort des Schiffs
    Fest: Feste Art<br/>zum Testen
    [*] --> Auto
    Auto --> Fest: bcs.LivingWorld.Weather Storm
    Fest --> Auto: bcs.LivingWorld.Weather Auto
```

| Feste Art | Wolken | Wind | Dazu |
|---|---|---|---|
| `Clear` | 4 % | 3,5 m/s | klare Luft |
| `Fair` | 34 % | 6,5 m/s | einzelne Haufenwolken |
| `Cloudy` | 62 % | 9 m/s | |
| `Overcast` | 96 % | 8 m/s | flache, geschlossene Decke |
| `Drizzle` | 95 % | 7 m/s | leichter Regen, etwas Nebel |
| `Rain` | 98 % | 11 m/s | Regen |
| `Thunder` | 86 % | 14 m/s | Gewittertürme, starker Regen, viele Blitze |
| `Storm` | 100 % | 25 m/s | stärkster Regen, einzelne Blitze |
| `Fog` | 50 % | 1,8 m/s | dichter Nebel |
| `Snow` | 97 % | 6 m/s | Schnee, höchstens −3 °C |
| `Dust` | 15 % | 13 m/s | Staub in der Luft |

## Was wie schnell folgt

Das Wetter springt nie. Jeder Teil hat sein eigenes Tempo:

| Teil | Dauer |
|---|---|
| Wolken, Licht, Regen | etwa 7 s (`WeatherBlendTime`) |
| Meer | etwa 25 s bei fester Art, gut eine Minute bei `Auto` |
| Nasses Deck und Land | 17 s bei stärkstem Regen, trocknet in gut 2 Minuten |
| Schneedecke | unter 1 Minute, taut über 1 °C ähnlich schnell |

**Im Code:** `BiomeAt`, `ClimateOf`, `ComputeWeather`, `PresetWeather` in `LivingMath.h`, `UpdateWeather` in `LivingSky.cpp`.
