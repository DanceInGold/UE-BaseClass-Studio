# 🪟 Terminal-Inhalt · Anzeigen

← [Terminal-Inhalt](../README.md) · [Werteliste](werteliste.md) · [Eigene Bilder](eigene-bilder.md)

Baustein `tc_gauges`. Zeigt beliebige Ausgaben grafisch statt als Text, ganz ohne Code pro Preset. Pro Anzeige: **Wert** aus dem Dropdown, optional **Quelle**, dazu ein **Typ**.

```text
┌───────────────────────────────────────────────┐
│   ╭─────╮        ╭─────╮       FAHRT           │
│  ╱  ⛴   ╲      ╱   │   ╲      12.4 kn          │
│  ── Heel ──      ─ Ruder ─                     │
│  Heel -3.1°      Ruder +10°    ● Online        │
│  THR ███████████░░░░░░░░░ +60 %                │
└───────────────────────────────────────────────┘
```

## Typen

| Typ | Zeigt | Wichtig |
|---|---|---|
| 🔄 **Rotation** | eigene Symbole drehen mit dem Wert, ohne Symbol eine Nadel. Skala von `MinValue` bis `MaxValue` | `ZeroAngle`, `DegreesPerUnit`, `Symbols`, `bWrapAround` |
| 📊 **Bar** | Balken zwischen `MinValue` und `MaxValue`, quer oder hoch | `bVertical`, `bFromZero` |
| 🔢 **Text** | Zahl groß mit Name und Einheit, Aufzählungen mit Namen (*Online*) | `Decimals` |
| 💡 **Lamp** | an ab `Threshold`, sonst aus. Symbole werden eingefärbt | `Threshold`, `Color` |

## Drehung: Nullwinkel und Symbole

```mermaid
flowchart LR
    V["Wert<br/>z. B. Heel = -3"] -- "× Scale" --> S["Wert nach Scale"]
    S -- "auf Min…Max begrenzt<br/>(bClamp)" --> W["Winkel =<br/>ZeroAngle + Wert × DegreesPerUnit"]
    W --> Sym["jedes Symbol:<br/>AngleOffset + ZeroAngle<br/>+ Turn × Wert × DegreesPerUnit"]
    W --> L["Widget im Layout<br/>(LayoutWidget)<br/>Render Transform Angle"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class V,S,Sym,L s
    class W core
```

| Winkel | Richtung |
|---|---|
| 0° | oben |
| 90° | rechts |
| 180° | unten |
| -90° | links |

Im Uhrzeigersinn. `ZeroAngle` ist der **Center-Offset**: bei diesem Winkel steht der Wert 0. Er dreht die ganze Anzeige, auch stehende Symbole.

### Ein Symbol in `Symbols`

| Feld | Standard | Bedeutung |
|---|---|---|
| `Image` | leer | eigenes Bild, dreht um seine Mitte |
| `Size` | 0,8 | Breite als Anteil der kleineren Seite der Anzeige, Höhe folgt dem Bild |
| `Offset` | (0, 0) | Verschiebung der Mitte als Anteil der Größe |
| `Turn` | 1 | wie stark es dem Wert folgt: 1 voll, 0 steht (Skala dahinter), -1 gegenläufig, 0,5 halb |
| `AngleOffset` | 0° | wenn das Bild selbst schräg gezeichnet ist |
| `Tint` | weiß | Farbe |

Mehrere Symbole werden in der Reihenfolge der Liste gezeichnet, das erste liegt hinten.

## Beispiele

| Ich will … | `Value` | `Type` | Einstellungen |
|---|---|---|---|
| Schiff von hinten kippt mit der Krängung | `Heel` | Rotation | `ZeroAngle` 0, `MinValue` -30, `MaxValue` 30, Symbol Rumpf mit `Turn` 1 |
| Ruderblatt von oben, mittschiffs zeigt nach unten | `Rudder` | Rotation | `ZeroAngle` 180, `DegreesPerUnit` -1, `MinValue` -35, `MaxValue` 35 |
| Kompassrose dreht, Norden oben bei Kurs 0 | `Heading` | Rotation | `DegreesPerUnit` -1, `bWrapAround` an, `MinValue` 0, `MaxValue` 360, `TickStep` 30 |
| Fahrhebel als Zeiger auf einem Halbkreis | `Throttle` | Rotation | `ZeroAngle` 0, `DegreesPerUnit` 90, `MinValue` -1, `MaxValue` 1, `TickStep` 0,25 |
| Fahrhebel als Balken von der Mitte | `Throttle` | Bar | `bFromZero` an, `MinValue` -1, `MaxValue` 1 |
| Munition als Zahl | `Ammo` | Text | `Source` z. B. `Front` |
| Lampe, wenn online | `bOnline` | Lamp | `Threshold` 0,5 |

`Rudder`, `Heel`, `Heading`, `Throttle` kommen aus der [Schiffsbewegung](../../ship_movement/README.md). Beim Auswählen übernimmt der Editor Name und Einheit, Grad bekommt °, Zentimeter werden Meter.

## Wo die Anzeige steht

```mermaid
flowchart TD
    G[Anzeige] --> Q{LayoutWidget<br/>gesetzt und gefunden?}
    Q -- ja --> M["bewegt das Widget:<br/>Image drehen, Progress Bar füllen,<br/>Text setzen, Lampe ein/aus"]
    Q -- nein --> A{Area<br/>gefunden?}
    A -- ja --> D1[zeichnet im Rechteck des Bereichs]
    A -- nein --> D2["zeichnet bei Position und Size<br/>(Anteil des Inhalts)"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class Q,A,M,D1,D2 s
    class G core
```

| Weg | Wann | Einrichtung |
|---|---|---|
| **Zeichnen** | schnell, ohne Layout | `Position` (0,5 / 0,5), `Size` (0,4 / 0,4) |
| **Bereich** | Anordnung im Designer | leeres Element (z. B. *Size Box*) im Widget-Blueprint, Name in `Area` |
| **Widget bewegen** | Optik ganz im Designer | *Image* mit Pivot 0,5 / 0,5 anlegen, Name in `LayoutWidget`. Bar braucht eine *Progress Bar*, Text einen *Text* |

## Einstellungen (*Gauges*)

| Einstellung | Standard | |
|---|---|---|
| `Gauges` | leer | die Anzeigen |
| `bDrawGauges` | an | aus: nur Widgets des Layouts bewegen sich, oder eigene Optik aus `GetGaugeStates` |
| `Decimals` | 1 | Nachkommastellen |
| `MissingText` | „-“ | wenn kein Wert da ist |
| `GaugeFont`, `TextSize` | Roboto, 14 | Schrift |
| `ScaleColor`, `TextColor`, `BackColor` | | Skala und Namen, Zahlen, leerer Balken und Lampe aus |
| `Smoothing` (pro Anzeige) | 8 | wie schnell der gezeigte Wert folgt, 0 springt |
| `Color` (pro Anzeige) | cyan | Nadel, Balken, Lampe an |

Blueprint: `GetGaugeStates`, `GetGaugeState`, `GetGaugeAngle`, Event `OnGaugesUpdated`. Zur Laufzeit: `AddGauge`, `ClearGauges`.

## Testen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalGauges.List` | jede Anzeige mit Typ, Wert, Winkel, Quelle oder `NOT FOUND in any source`, gefundene Widgets |
| `bcs.TerminalGauges.Set 0 15` | Anzeige 0 zeigt 15 statt der Quelle, z. B. Nullwinkel und Symbole prüfen im Stand |
| `bcs.TerminalGauges.Set all off` | alle zurück zur Quelle |
| `bcs.TerminalGauges.Debug 1` | Rahmen um jede Anzeige (grün gefunden, rot nicht), Nummer, Wert und Winkel |

Aus Blueprints: `SetGaugeOverride`, `ClearGaugeOverride`, `LogTerminalGauges()`.

## Fehlersuche

| Problem | Lösung |
|---|---|
| Rahmen rot, `NOT FOUND` | Wert heißt anders, oder `Source` bzw. der Filter des Fensters schließt die Komponente aus |
| Symbol dreht falsch herum | `DegreesPerUnit` negativ |
| Symbol steht bei 0 schief | `ZeroAngle` oder beim Symbol `AngleOffset` |
| Symbol dreht nicht um seine Mitte | im Layout: Pivot des Image auf 0,5 / 0,5 |
| Kompass springt bei 360 | `bWrapAround` an |
| nichts zu sehen | `bDrawGauges`, Schrift, oder `LayoutWidget` zeigt auf ein Widget, dann zeichnet die Anzeige selbst nicht |
