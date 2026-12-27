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

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Time 6` | Uhrzeit setzen, nach der Sonne am Ort |
| `bcs.LivingWorld.TimeSpeed 2000` | Ein Tag in 43 Sekunden |
| `bcs.LivingWorld.Region` | Liste der Orte, zum Beispiel weit im Norden |

**Im Code:** `ComputeSky` in `LivingMath.h`, `LivingSky.cpp`, `sky.hlsl`.
