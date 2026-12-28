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
    Auto --> Fest: bcs.Weather.Kind Storm
    Fest --> Auto: bcs.Weather.Kind Auto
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

## Einstellen

Ein eigenes System: die Komponente **Weather** am `BcsLivingWorldActor`. *System › Eingeschaltet* friert nichts ein, sondern gibt ruhiges, trockenes Wetter mit wenig Wolken.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Wetter* | Acht Arten von Wetter zu vier Tageszeiten, je drei Bilder zum Vergleichen, dazu Wind und Wellenhöhe in Zahlen |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Mehr oder weniger Wolken** bei wolkigem Wetter:

![Drei Bilder: Wolken -0,5, 0 und 0,5](bilder/wetter-wolken.jpg)

**Regen und Schnee** bei Regen:

![Drei Bilder: Regen 0,2, 1 und 2](bilder/wetter-regen.jpg)

**Wind** bei wolkigem Wetter:

![Drei Bilder: Wind 0,4, 1 und 1,8](bilder/wetter-wind.jpg)

**Nebel** bei Nebel:

![Drei Bilder: Nebel 0,2, 0,6 und 1](bilder/wetter-nebel.jpg)

> Die Bilder zeigt die Vorschau der App. In Unreal sind Licht, Wolken und Wasser feiner.

<!-- Werte weather: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Mehr oder weniger Wolken**<br/>`CloudBias` | 0 (-1 bis 1) | Wird zum Wetter dazugezählt. Unter 0 reißt der Himmel auf, über 0 zieht er sich zu. | Sonne oder Schatten auf Schiff und Meer<br/>Ohne Wolken gibt es auch keinen Regen | Wind und Wellen<br/>Nebel |
| **Regen und Schnee**<br/>`RainAmount` | 1 (0 bis 2) | Wie stark es regnet oder schneit, wenn das Wetter es bringt. 0 heißt immer trocken. | Tropfen und Flocken<br/>Sicht<br/>Nasses oder weißes Deck und Land | Ob und wann es regnet<br/>Wolken und Wind |
| **Wind**<br/>`WindAmount` | 1 (0 bis 2) | Macht den Wind des Wetters stärker oder schwächer. | Höhe der Wellen und Schaumkronen (Meer)<br/>Schräger Regen, ziehende Wolken, Bäume<br/>Tiere bleiben bei Sturm weg | Richtung des Winds<br/>Wolken und Regen |
| **Nebel**<br/>`FogAmount` | 1 (0 bis 2) | Wie dicht der Nebel wird, wenn das Wetter ihn bringt. 0 heißt nie Nebel. | Wie weit man sieht<br/>Nebelschwaden auf dem Wasser | Dunst in der Ferne (Wolken und Luft)<br/>Wann es Nebel gibt |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Gewitter**<br/>`ThunderAmount` | 1 (0 bis 3) | Wie oft es bei Gewitter und Sturm blitzt. 0 heißt nie. | Zahl der Blitze<br/>Farbe des Himmels bei Gewitter | Regen und Wind |
| **Dauer eines Wetterwechsels**<br/>`WeatherBlendTime` | 7 s (0,1 bis 120) | So lange dauert es, bis neues Wetter da ist. | Wie schnell Wolken, Licht und Regen wechseln | Das Meer folgt langsamer, erst nach etwa 25 Sekunden<br/>Wie das Wetter am Ende aussieht |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Regen und Schnee | Gerade bringt das Wetter weder Regen noch Schnee. |
| Nebel | Gerade bringt das Wetter keinen Nebel. |
| Gewitter | Gerade bringt das Wetter kein Gewitter. |

<!-- Ende Werte weather -->

## Verbinden mit anderen Systemen

[Wetterzonen der Weltkarte](../../presets/world/details/zonen-mit-typ.md#wetter) wirken von selbst, solange `bUseZones` am `BcsLivingWorldActor` an ist. Eigene Klassen rufen `SetWeatherOverride` mit ihrem Namen auf: Je größer das Gewicht, desto mehr gilt ihr Wetter.

```mermaid
flowchart LR
    ORT[Ort, Uhrzeit] --> WETTER[Wetter]
    ZONE[Zone, Auftrag,<br/>eigene Klasse] -->|SetWeatherOverride<br/>Gewicht 0 bis 1| WETTER
    MENUE[Menü, Spielstand] -->|SetWeather| WETTER
    WETTER -->|Wind| MEER[Meer]
    WETTER -->|Wolken, Regen,<br/>Nebel, Gewitter| LUFT[Wolken und Luft]
    WETTER -->|GetWeatherState| ANDERE[Tiere, Klang,<br/>eigene Klassen]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ORT,ZONE,MENUE e
    class WETTER s
    class MEER,LUFT,ANDERE a
```

| Funktion | Wofür |
|---|---|
| `SetWeather(…)`, `GetWeatherMode()` | Automatisch oder eine feste Art |
| `SetWeatherOverride(Source, Override)` | Wetter einer Zone: Gewicht, Vorrang und die Art. Bei mehreren zählt der höhere Vorrang zuerst |
| `ClearWeatherOverride(Source)` | Zone wieder wegnehmen |
| `GetWeatherState()` | Alles in Zahlen: Wolken, Regen, Schnee, Nebel, Wind, Temperatur |
| `SkipBlend()` | Sofort das neue Wetter, zum Beispiel nach dem Laden |
| `LogSystem()` | Zustand, Werte und Hinweise ins Log |

## Selbst ansehen

Jeder Befehl nimmt als letztes einen `[ActorFilter]`.

| Befehl | Zeigt |
|---|---|
| `bcs.Weather.Kind Storm` | Feste Art, `Auto` geht zurück |
| `bcs.Weather.Override 0.5 Fog` | Probiert eine Zone mit halbem Nebel aus, ohne Zahlen endet sie |
| `bcs.LivingWorld.Zones [0\|1\|rebuild]` | Wetter und Bauten aus Zonen der Weltkarte, aus, an oder neu bauen |
| `bcs.Weather.Set WindAmount 1.8` | Dasselbe Wetter mit mehr Wind |
| `bcs.Weather.Enable <0\|1>` | Nur dieses System aus oder an |
| `bcs.Weather.Set <Name> <Zahl>` | Jeden Wert aus der Tabelle oben, ohne Namen eine Liste |
| `bcs.Weather.List` | Zustand, Werte und Hinweise ins Log |
| `bcs.Weather.Debug 1` | Zustand und Hinweise auf dem Bildschirm |

**Im Code:** `BiomeAt`, `ClimateOf`, `ComputeWeather`, `PresetWeather`, `ScaleWeather` in `LivingMath.h`, `BcsLivingWeather`. Texte und Grenzen der Werte: `Resources/settings/weather.json`, danach `pnpm living-world:settings`.
