# Himmel

[Übersicht](README.md) · weiter: [Wetter](wetter.md)

> **Die Idee:** Es gibt keine Tageszeit-Kurve. Aus Datum, Uhrzeit, Breite und Länge wird gerechnet, wo Sonne, Mond und Sterne stehen, alles andere folgt daraus.

```mermaid
flowchart LR
    ZEIT[Datum und Uhrzeit] --> RECHNUNG[Rechnung wie in<br/>einem Sternatlas]
    ORT[Breite und Länge<br/>des Schiffs] --> RECHNUNG
    RECHNUNG --> SONNE[Sonne<br/>auf 0,02° genau]
    RECHNUNG --> MOND[Mond mit Phase<br/>auf 0,3° genau]
    RECHNUNG --> STERNE[Drehung des<br/>Sternhimmels]
    SONNE --> LICHT[Sonnenlicht, Dämmerung,<br/>Himmelslicht]
    MOND --> NACHT[Mondlicht]
    STERNE --> KUPPEL[Sterne und Milchstraße]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ZEIT,ORT e
    class RECHNUNG,SONNE,MOND,STERNE s
    class LICHT,NACHT,KUPPEL a
```

Die Uhr läuft mit `TimeSpeed`: Bei 40 dauert ein Tag 36 Minuten, 0 hält sie an.

## Derselbe Tag an drei Orten

![Höhe der Sonne am 21. Juni auf drei Breiten](bilder/sonnenhoehe.svg)

Mitternachtssonne, Polarnacht und lange nordische Dämmerung sind darum keine Sonderfälle. Sie kommen von selbst.

## Was bei welchem Sonnenstand passiert

![Welcher Teil des Himmels bei welcher Sonnenhöhe wirkt](bilder/sonnenstand.svg)

## Vier Quellen für Licht

| Licht | Woher | Wann |
|---|---|---|
| **Sonne** | Das Licht aus dem Level, nur gedreht und gedimmt | Verschwindet zwischen 8° und 14° unter dem Horizont |
| **Mond** | Eigenes, bläuliches Licht | Stärke nach Phase und Höhe, nur nachts |
| **Restlicht** | Schwach von schräg oben | Nächte ohne Mond, damit das Schiff kein schwarzer Umriss wird |
| **Himmel** | Himmelslicht des Levels, ständig neu aufgenommen | Mal 1,35 bis 1,6, bei fehlender Sonne bis zum 2,3-fachen davon |

## Sterne

```mermaid
flowchart LR
    KAT[Bright Star Catalogue<br/>5.044 Sterne] --> KARTE[Karte aus 6 Würfelseiten<br/>je 72 × 72 Zellen, ein Stern pro Zelle]
    KARTE --> MAT[Das Material zeichnet<br/>jeden Stern als Punkt]
    DREH[Drehung für Ort und Zeit] --> MAT
    WETTER[Dunst und Nebel] -->|blendet aus| MAT

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class KAT,WETTER e
    class KARTE,DREH s
    class MAT a
```

Die Karte speichert Orte, Helligkeit und Farbe statt eines Bildes. Darum bleiben Sterne auch groß gezoomt scharf.

## Kniffe

| Problem in der Engine | Lösung |
|---|---|
| Bei Sonne 7° unter dem Horizont ist der Himmel zu dunkel | Das Himmelsmaterial malt die blaue Stunde dazu |
| Jede Drehung der Sonne zeichnet alle Schatten neu | Die Sonne dreht sich erst, wenn sich die Richtung messbar geändert hat |
| Wolkenschatten springen weit weg vom Ursprung der Welt | `r.VolumetricCloud.ShadowMap.SnapToPixelGrid` steht auf 0 |
| Nachts spiegeln sich Wolken als grobe Blöcke im Meer | Die Spiegelung wechselt bei Sonnenuntergang auf Bildschirm-Spiegelung (`r.Water.SingleLayer.Reflection`) |

## Einstellen

Ein eigenes System: die Komponente **Sky** am `BcsLivingWorldActor`. *System › Eingeschaltet* gibt dem Level sein eigenes Licht zurück. Die Uhr läuft weiter, denn Wetter und Tiere fragen danach.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Himmel* | Laufender Himmel an drei Orten der Erde, Blick in vier Richtungen, je drei Bilder zum Vergleichen |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Uhrzeit beim Start** an der Nordsee am 1. Mai:

![Drei Bilder: 6, 12 und 21,5 Uhr](bilder/himmel-uhrzeit.jpg)

**Licht in der Nacht** um 23 Uhr bei Vollmond:

![Drei Bilder: Licht in der Nacht 0,3, 1 und 4](bilder/himmel-nachtlicht.jpg)

<details>
<summary>Bilder zu den Feinheiten</summary>

**Tag im Jahr beim Start** immer um 19 Uhr:

![Drei Bilder: 1. Januar, 21. März und 21. Juni](bilder/himmel-jahreszeit.jpg)

</details>

> Die Bilder zeigt die Vorschau der App. In Unreal sind Licht, Wolken und Wasser feiner.

<!-- Werte sky: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Tempo der Zeit**<br/>`TimeSpeed` | 40 fach (0 bis 2000) | Wie viel schneller als in Wirklichkeit die Zeit läuft. 1 ist Echtzeit, bei 40 dauert ein Tag 36 Minuten, 0 hält sie an. | Wie schnell Sonne, Mond und Schatten wandern<br/>Wie schnell sich das automatische Wetter ändert<br/>Wolken ziehen etwas schneller | Wellen, Schiffe und Tiere bewegen sich wie immer |
| **Uhrzeit beim Start**<br/>`StartHour` | 9,5 Uhr (0 bis 24) | Uhrzeit nach der Sonne am Ort des Schiffs, wenn das Spiel startet. 12 ist der höchste Stand der Sonne. | Stand der Sonne, Licht und Farben<br/>Lichter in den Orten am Abend | Datum und Jahreszeit<br/>Wie schnell die Zeit läuft |
| **Licht in der Nacht**<br/>`NightLight` | 1 (0 bis 5) | Wie hell Mond und Restlicht sind. Höher sieht man das Schiff nachts besser, 0 ist stockdunkel. | Schiff, Küste und Meer bei Nacht | Tag und Dämmerung<br/>Sterne und der Mond selbst |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Tag im Jahr beim Start**<br/>`StartDay` | 0 (0 bis 366) | 1 ist der 1. Januar, 172 der längste Tag im Norden. 0 nimmt das heutige Datum. | Wie hoch die Sonne steigt und wie lang der Tag ist<br/>Temperatur, Schnee und Farbe der Wälder | Uhrzeit beim Start |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Licht in der Nacht | Wirkt nur nachts, wenn die Sonne mehr als 5° unter dem Horizont steht. |

<!-- Ende Werte sky -->

## Verbinden mit anderen Systemen

```mermaid
flowchart LR
    WELT[Weltsystem] -->|Breite, Länge| HIMMEL[Himmel]
    MENUE[Menü, Spielstand] -->|SetHour,<br/>SetUnixTime| HIMMEL
    HIMMEL -->|Sonnenhöhe| LUFT[Wolken und Luft]
    HIMMEL -->|Uhrzeit| WETTER[Wetter, Tiere]
    HIMMEL -->|GetHour,<br/>GetSunHeight| ANDERE[Lampen, Uhren,<br/>eigene Klassen]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class WELT,MENUE e
    class HIMMEL s
    class LUFT,WETTER,ANDERE a
```

| Funktion | Wofür |
|---|---|
| `SetHour(Hour)`, `GetHour()` | Uhrzeit nach der Sonne am Ort, 0 bis 24 |
| `GetSunHeight()` | Höhe der Sonne in Grad, unter 0 ist sie untergegangen |
| `GetUnixTime()`, `SetUnixTime(…)` | Datum und Uhrzeit in einer Zahl, zum Speichern und Laden |
| `LogSystem()` | Zustand, Werte und Hinweise ins Log |

`SetHour` und `GetHour` gibt es weiter auch direkt am Actor.

## Selbst ansehen

Jeder Befehl nimmt als letztes einen `[ActorFilter]`.

| Befehl | Zeigt |
|---|---|
| `bcs.Sky.Time 6` | Uhrzeit setzen, nach der Sonne am Ort |
| `bcs.Sky.Speed 2000` | Ein Tag in 43 Sekunden |
| `bcs.LivingWorld.Region` | Liste der Orte, zum Beispiel weit im Norden |
| `bcs.Sky.Enable <0\|1>` | Nur Sonne, Mond, Sterne und Himmelslicht aus oder an |
| `bcs.Sky.Set <Name> <Zahl>` | Jeden Wert aus der Tabelle oben, ohne Namen eine Liste |
| `bcs.Sky.List` | Zustand, Werte und Hinweise ins Log |
| `bcs.Sky.Debug 1` | Zustand und Hinweise auf dem Bildschirm |

**Im Code:** `ComputeSky` in `LivingMath.h`, `BcsLivingSky`, Shader `sky.hlsl`. Texte und Grenzen der Werte: `Resources/settings/sky.json`, danach `pnpm living-world:settings`.
