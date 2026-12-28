# 🪟 Terminal-Inhalt · Seekarte

← [Terminal-Inhalt](../README.md) · [Kontaktkarte](kontaktkarte.md)

Baustein `tc_chart`, Zusatz zur Kontaktkarte `tc_map`. Legt Land, Küste, Packeis und Zonen unter die Kontakte und zeigt Echos der Küste wie auf dem Schirm eines Erfassungssystems. Die Karte kommt vom [Weltsystem](../../world/README.md) im Level.

```mermaid
flowchart LR
    W[🌍 Weltsystem] -- "IBcsWorldService:<br/>Kacheln, Zonen, Packeis" --> C[🗺️ Seekarte<br/>tc_chart]
    D[📡 Erfassungssystem] -- Kontakte --> M[Kontaktkarte<br/>tc_map]
    C --> M

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class C self
    class W,D,M partner
```

Ohne Weltsystem im Level bleibt es die normale Kontaktkarte, statt des Messbereichs steht dort *No chart*.

## Was man sieht

| Schicht, von unten | Einstellung | Kategorie |
|---|---|---|
| Land, Küstenlinie, Packeis | `bShowChart` (an), `LandColor`, `CoastColor`, `IceColor`, `CoastLineWidth` (1,5) | *Map › Chart* |
| Zonen als Umriss: rot feindlich, grün freundlich, grau neutral, blau Wetter, orange Bauen | `bShowZones` (an), `EnemyZoneColor`, `FriendlyZoneColor`, `NeutralZoneColor`, `WeatherZoneColor`, `BuildZoneColor` | *Map › Chart* |
| Echos der Küste | `bShowEchoes` (an), `EchoColor`, `EchoDepth` (0,02) | *Map › Echoes* |
| Land verdeckt, was dahinter liegt | `bEchoShadow` (an) | *Map › Echoes* |
| Rauschen und falsche Punkte | `EchoNoise` (0,3), `0` sauber | *Map › Echoes* |
| umlaufender Strahl, Echos glimmen nach | `bSweep` (an), `SweepTime` (2,5 s) | *Map › Echoes* |
| Kontakte, Schiff, Ringe | wie bisher, siehe [Kontaktkarte](kontaktkarte.md) | *Map* |

Welche Zonen erscheinen, entscheidet der Haken *Auf den Karten im Spiel zeigen* in der [Weltkarte der App](../../world/details/zonen-mit-typ.md#wenn-zonen-übereinander-liegen).

Die Karte liegt damit immer **unter** den Echos und lässt sich mit `SetChartVisible` im Spiel an- und ausschalten.

## Bedienen

| Thema | So geht's |
|---|---|
| **Messbereich** | Mausrad, `ZoomIn`, `ZoomOut`, `SetChartRange`: 0,75 · 1,5 · 3 · 6 · 12 · 24 · 48 sm. Liste `ChartRanges`, Start `StartChartRange` (6) |
| **Mauszeiger** | zeigt Breite, Länge, Entfernung und Peilung. Aus Blueprints `GetChartCursor` |
| **Norden oben** | `bHeadingUp` aus, wie bei der Kontaktkarte |
| **stufenlos zoomen** | `ChartRanges` leeren, dann gelten `ZoomStep`, `MinMapRange`, `MaxMapRange` |

Beim Wechsel des Bereichs steht sofort die gröbere Karte da und wird scharf, sobald die feinen Kacheln geladen sind.

## Layout (optional)

| Name im Widget-Blueprint | Wird |
|---|---|
| `ChartRangeLabel` | Messbereich, Text `ChartRangeText` (`{Range} nm`) |
| `ChartCursorLabel` | Ort am Mauszeiger, Text `ChartCursorText` (`{Latitude} {Longitude} {Distance} nm {Bearing} deg`) |

Ohne diese Felder zeichnet die Karte beide Texte selbst, wenn `LabelFont` gesetzt ist. Alle Wörter stehen unter *Map › Texts*.

## Konsole

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalMap.Chart [0\|1] [Filter]` | Karte an oder aus |
| `bcs.TerminalMap.Echoes [0\|1] [Filter]` | Echos an oder aus |
| `bcs.TerminalMap.Range [sm] [Filter]` | Messbereich setzen |
| `bcs.TerminalMap.List` | mit Messbereich, Weltsystem und Zahl der Kacheln |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| *No chart* | kein [Weltsystem](../../world/README.md) im Level oder Klasse ohne `ws_core` |
| nur Wasser | Kartenpaket fehlt oder das Schiff ist weit draußen: `bcs.WorldSystem.List` |
| Küste eckig bei kleinen Bereichen | Grundkarte. [Revier genau bauen](../../world/details/kartendaten.md) |
| Entfernung stimmt nicht mit einer echten Seekarte überein | Kartenmeilen: 1 sm = 1852 m der Ebene. Für echte Meilen `bTrueNauticalMiles` am Weltsystem |
