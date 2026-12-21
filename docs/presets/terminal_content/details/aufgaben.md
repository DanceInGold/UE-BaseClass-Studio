# 🪟 Terminal-Inhalt · Aufgaben

← [Terminal-Inhalt](../README.md)

Baustein `tc_queue`. Bedienfeld der [Aufgaben-Warteschlange](../../terminal/details/aufgaben-warteschlange.md) des Terminals. Das Terminal braucht dafür den Baustein `tm_queue`.

```text
┌──────────────────────────────────────────────┐
│ New task: Target_B                           │
│ [Take entry] [-] 5 [+] [Confirm] [x]         │
│                                              │
│ Task 1 of 3: Target_A 2/4 (reloading)        │
│ 1. Target_A        2/4 running   [^][v][x]   │
│ 2. Target_C        0/6 waiting   [^][v][x]   │
│ 3. Target_D        3/3 done      [^][v][x]   │
│                                              │
│ [Stop] [Clear done]                          │
└──────────────────────────────────────────────┘
```

## Knöpfe

| Knopf | Wirkung | Blueprint |
|---|---|---|
| *Take entry* | gewählten Eintrag in die neue Aufgabe übernehmen | `TakeSelectedEntry` |
| *-* / *+* | Anzahl Aktivierungen um `ActivationStep` | `ChangeDraftActivations`, `SetDraftActivations` |
| *Confirm* | Aufgabe ans Ende der Warteschlange. Ohne *Take entry* nimmt sie die aktuelle Auswahl | `ConfirmTask` |
| *x* neben *Confirm* | neue Aufgabe verwerfen | `CancelDraft` |
| *^* / *v* | Aufgabe nach oben / unten | `MoveTaskUp`, `MoveTaskDown` |
| *x* in der Zeile | Aufgabe entfernen | `RemoveTask` |
| *Run* / *Stop* | abarbeiten / anhalten | `RunQueue`, `StopQueue` |
| *Clear done* | fertige und übersprungene Aufgaben entfernen | `ClearFinishedTasks` |

Nach *Confirm* bleibt die Anzahl stehen, der nächste Eintrag kommt aus der nächsten Auswahl. Anzahl einer vorhandenen Aufgabe ändern: `SetTaskActivations(Index, Anzahl)`.

## Farben der Zeilen

| Zustand | Farbe |
|---|---|
| *waiting* | `TextColor` |
| *running* | `RunningColor` (orange) |
| *done* | `DoneColor` (grün) |
| *skipped* | `DimColor`, Grund in `Note` |

## Einstellungen (*Queue*)

| Einstellung | Standard | |
|---|---|---|
| `DefaultActivations` | 5 | Anzahl einer neuen Aufgabe |
| `ActivationStep` | 1 | Schritt von *-* und *+* |
| `bDrawQueue` | an | selbst zeichnen. Aus: nur `QueueListText` und eigene Knöpfe per Blueprint |
| `QueueFont`, `QueueFontSize` | Roboto, 14 | Schrift |
| `TextColor`, `DimColor`, `ButtonColor`, `RunningColor`, `DoneColor` | | *Queue › Colors* |
| `TakeEntryText`, `ConfirmText`, `RunText`, `StopText`, `ClearDoneText` | englisch | *Queue › Texts* |
| `NewTaskText`, `SelectEntryText`, `SelectEntryOnFormat`, `SourceNotFoundFormat`, `SelectedFormat`, `NoQueueText`, `MoreFormat` (`{Name}`, `{Count}`), `TaskStateTexts` pro Zustand | englisch | *Queue › Texts* |
| `SelectionSourceTag`, `SelectionSourceName` | leer | Auswahl von einem anderen Terminal, *Queue › Selection*. Leer: eigenes Terminal |
| `bSyncSameTag` | an | Aufgaben-Inhalte desselben Blueprints auf Bildschirmen mit gleichem Tag teilen eine Aufgabenliste: die des Terminals mit dem ältesten Inhalt ([mehr](datenaustausch.md#mehrere-bildschirme-mit-demselben-tag)), *Content › Exchange* |

Eigenes Layout: ein Text `QueueListText` bekommt neue Aufgabe, Status und eine Zeile pro Aufgabe. Eigene Liste: `GetQueueTasks` oder Event `OnQueueUpdated`.

## Im Terminal einrichten

| Schritt | |
|---|---|
| 1 | Klasse mit Preset *Terminal-Inhalt*, *Kontaktkarte* aus, *Aufgaben-Warteschlange* an, z. B. `TerminalTasksContent` |
| 2 | im Terminal `tm_queue` an (Standard) |
| 3 | `Windows` › Fenster mit dem Live-Status › `Contents`: Widget Blueprint der neuen Klasse dazu, er wird ein Reiter *Tasks* |

Wählen geht wie immer auf der Kontaktkarte oder per `bcs.Terminal.Select`. Mit Terminal-Platz klickt der Spieler die Knöpfe mit dem Mauszeiger.

Karte auf einem anderen Bildschirm: [Auswahl von einem anderen Terminal](aufgaben-auswahl-anderes-terminal.md).

## Testen

```text
bcs.TerminalTasks.Confirm 4      gewählten Eintrag mit 4 Aktivierungen bestätigen
bcs.TerminalTasks.List           neue Aufgabe, Liste, Zahl der Knöpfe, Quelle der Auswahl
bcs.TerminalTasks.Source         woher die Auswahl kommt
bcs.TerminalTasks.Debug 1        Statuszeile
```

`NO task queue in the terminal` heißt: Das Terminal hat `tm_queue` nicht.
