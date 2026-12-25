# 🖥️ Terminal · Fenster

← [Terminal](../README.md)

## Ein Fenster-Eintrag

Liste `Windows` im Details-Panel (*Terminal › Windows*). Pro Eintrag vier Felder, pro Inhalt fünf.

| Feld | Bedeutung |
|---|---|
| `Slot` | Dropdown: **Standardposition** (`Full`, `Left`, `Right`, `Top`, `Bottom`, `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight`, `Center`), oder der Name eines **Bereichs im eigenen Layout** (Border, Overlay, Canvas Panel, Size Box …) |
| `Contents` | Inhalte, zwischen denen das Fenster wechselt. **Der erste ist der Standard** |
| `SwitchKey` | optional, z. B. `F1`: nächster Inhalt |
| `bShowTabs` | Reiterleiste über dem Fenster |

Felder pro Inhalt in `Contents`, nur das erste ist Pflicht:

| Feld | Bedeutung |
|---|---|
| `Content` | Widget-Klasse des Inhalts |
| `Source` | nur Komponenten, deren Name den Text enthält, z. B. `Front` |
| `SourceActors` | liest **zusätzlich** andere Actors: Namen oder Tags mit Komma |
| *Only These Actors (Classes)* `OnlyActorClasses` | zeigt **nur** Actors dieser Klassen, z. B. `BP_CargoPlane` ([mehr](../../terminal_content/details/nur-diese-actors.md)) |
| *Only These Actors (Names or Tags)* `OnlyActors` | dasselbe per Name oder Tag |

Für alle Fenster: `WindowGap`, `FrameColor`, `ActiveTabColor`.

```text
Windows
 ├─ [0] Slot: Left        Contents: [WBP_Map]                SwitchKey: F1   Show Tabs: ✓
 └─ [1] Slot: Right       Contents: [WBP_Status], [WBP_Map]  SwitchKey: F2   Show Tabs: ✓
```

```text
┌──────────────┬──────────────┐      ┌──────────┬───────────┐
│              │              │      │ TopLeft  │ TopRight  │
│     Left     │    Right     │      ├──────────┼───────────┤
│              │              │      │BottomLeft│BottomRight│
└──────────────┴──────────────┘      └──────────┴───────────┘
```

## Layout

| Fall | Verhalten |
|---|---|
| Widget-Blueprint leer | Terminal legt ein Canvas Panel als Wurzel an |
| Wurzel ist ein Canvas Panel | Terminal nimmt es |
| andere Wurzel (Overlay, Panel) | Terminal hängt sein Canvas hinein |
| Mischung | Standardpositionen und eigene Bereiche gehen zusammen |

## Wechseln

| Weg | Wie |
|---|---|
| Reiter | Klick auf den Reiter. Ein Klick **in** den Inhalt gehört dem Inhalt |
| Taste | `SwitchKey`, wenn das Terminal Fokus hat. Auf einer Widget Component über den [Terminal-Platz](../../terminal_station/details/terminal-tasten.md) (`PressTerminalAction(NextContent)`) |
| Blueprint | `SetWindowContent(Slot, Index)`, `SetWindowContentByLabel(Slot, Name)`, `NextWindowContent(Slot)`, `ResetWindows()`, `GetWindowContent`, `GetWindowContentIndex`, Event `OnWindowContentChanged` |
| aus einem Inhalt | `RequestWindowContent(Slot, Name)`, z. B. ein Knopf in der Karte |
| Konsole | `bcs.Terminal.Show <Slot> <Name\|Index\|next\|default>` |

## Tasten ohne Fokus

Ein Terminal auf einer Widget Component hat keinen Tastaturfokus. Die Tasten kommen dann vom [Terminal-Platz](../../terminal_station/details/terminal-tasten.md) am selben Actor (Baustein `ts_terminal`).

| Aktion für `PressTerminalAction` | Wirkung |
|---|---|
| `NextContent` | Fenster mit `SwitchKey` zeigen den nächsten Inhalt. Hat keins eine `SwitchKey`: jedes Fenster mit mehr als einem Inhalt |
| andere, z. B. `NextCamera` | geht an die sichtbaren Inhalte |

Prüfen: `bcs.Terminal.Action NextCamera`, `bcs.Terminal.Key` zeigt die Tasten, `bcs.Terminal.Key C` drückt *C* wie mit Fokus. Aus Blueprints: `PressTerminalAction`, `GetTerminalKeys`, `HandleTerminalKey`.

Alle Inhalte eines Fensters entstehen einmal beim Erstellen. Unsichtbare sind *Collapsed* und pausiert, Zoom und Auswahl bleiben erhalten. Derselbe Inhaltstyp darf in mehreren Fenstern stehen, jedes hat dann eine eigene Instanz. Tasten, die keine `SwitchKey` sind, gehen an die sichtbaren Inhalte (z. B. `C` für die nächste Kamera).
