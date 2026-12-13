# 📟 Anzeige

> Widget-Basis, die Werte einer anderen Klasse in Textfelder schreibt. Das Layout baust du im UMG-Designer.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `display` | User Widget (`Abstract`) | `StatusDisplayWidget` | `StatusDisplay` | ⚪ | `UMG`, `Slate`, `SlateCore`, `InputCore` |

⚪ Widgets laufen lokal und lesen die replizierten Daten der Quelle.

## Was es macht

- **Werte lesen:** über den allgemeinen Baustein *Werte lesen von …* aus der `Data` einer beliebigen Klasse.
- **Textfelder füllen:** ein Feld `<Wert>Text` im Widget-Blueprint wird automatisch befüllt, fehlt es, passiert nichts.
- **Extras:** Statuszeile und Warn-Animation.
- **Wofür:** einfache HUD-Elemente und Instrumente. Für Bildschirme mit Fenstern: [Terminal](../terminal/README.md).

## So funktioniert es

```mermaid
sequenceDiagram
    participant Q as Quelle (z. B. 📡)
    participant W as StatusDisplayWidget
    participant BP as WBP_Status
    W->>W: NativeConstruct: Quelle finden
    W->>Q: an OnDataChanged binden
    Q-->>W: Data
    W->>W: RefreshDisplay → ContactCountText
    W->>BP: On‹Quelle›DataReceived
```

`BindWidgetOptional`: Gibt es im Widget-Blueprint ein Textfeld mit genau dem Namen, wird es befüllt. Fehlt es, bricht nichts.

## Kompatible Presets

```mermaid
flowchart LR
    me((📟 Anzeige))
    det[📡 Erfassungssystem] -- Data --> me
    hp[❤️ Lebenspunkte] -- Data --> me
    drv[🚀 Antrieb] -- Data --> me
    any[jede Klasse<br/>mit Ausgaben] -. Data .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class det,hp,drv partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| jede Klasse mit Ausgaben | Felder der `Data`-Struct | Quelle und Felder im Baustein *Werte lesen von …* (App), im Editor `SourceActor` oder `SourceActorClass` |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | Alternative mit Fenstern, Werteliste ohne eigenen Code | – |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Werte lesen von …** `consume` | ✓ | allgemeiner Baustein: Quelle finden, Event `On<Quelle>DataReceived` |
| **Gelesene Werte anzeigen** `ui_bind` | ✓ | Textfeld pro Wert, Name `<Wert>Text`, `RefreshDisplay` |
| **Statuszeile** `ui_status` | | Textfeld `StatusText`, `SetStatus` |
| **Warn-Animation** `ui_warn` | | Animation `WarningAnim`, `SetWarning(bool)` spielt sie in Schleife |
| **Debug und Konsolenbefehle** `ui_debug` | ✓ | zeigt, was gebunden ist. `LogDisplay` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| welche Werte erscheinen | Felder im Baustein *Werte lesen von …* | App |
| woher die Werte kommen | Quelle in der App, `SourceActor` / `SourceActorClass` | App, Details-Panel *Input* |
| wie oft gelesen wird | `PollInterval` (0,2 s) | *Input* |
| wie es aussieht | Layout und Textfelder `<Wert>Text` | UMG-Designer |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.StatusDisplay.List [Filter]` | Owning Pawn, Quelle gefunden, jedes Textfeld gebunden oder `NOT BOUND` |
| `bcs.StatusDisplay.Status <Text> [Filter]` | Statuszeile setzen |
| `bcs.StatusDisplay.Warn <0\|1> [Filter]` | Warn-Animation stoppen oder spielen |
| `bcs.StatusDisplay.Debug 1` | alle Anzeigen loggen einmal pro Sekunde |

Pro Instanz `bDebugDisplay`, aus Blueprints `LogDisplay()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Widget einrichten](details/widget-einrichten.md) | Widget-Blueprint anlegen, Textfelder richtig benennen, prüfen |

<details>
<summary>💡 Ideen für später</summary>

- Fortschrittsbalken für alle `…Ratio`-Werte, Farbwechsel nach Schwellen.
- Formatierung pro Wert, Common UI als Basis.

</details>
