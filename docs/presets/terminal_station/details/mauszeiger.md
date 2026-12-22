# 🪑 Terminal-Platz · Mauszeiger am Platz

← [Terminal-Platz](../README.md)

Baustein `ts_cursor`. Wer an einem Platz sitzt, kann Bildschirme an der Konsole (Widget Components, z. B. ein [Terminal](../../terminal/README.md)) direkt anklicken, ohne aufzustehen.

```mermaid
sequenceDiagram
    participant S as Spieler
    participant P as Platz
    participant W as Widget Interaction<br/>(am Platz)
    participant B as Bildschirm
    S->>P: Alt
    P->>P: Kamera steht, Zeiger in Bildmitte
    S->>W: Linksklick / Mausrad
    W->>B: Klick bzw. Scrollen unter dem Zeiger
    Note over S,P: W/S, A/D steuern weiter das Schiff
    S->>P: Alt oder E
    P->>P: Zeiger aus, Umsehen wieder an
```

## Tasten und Gruppen

| Gruppe | Priorität | Taste | Aktiv |
|---|:-:|---|---|
| *CursorSwitch* | 3 | linke Alt-Taste: Zeiger an/aus | am Platz |
| *Cursor* | 6 | Linksklick, Mausrad | nur im Zeiger-Modus |

Neben einem Bildschirm zoomt das Mausrad die Sicht ([Mausradzoom](zoom.md)). Ein Klick auf das Bild des Inhalts *Steuerung* übergibt die Maus an die gezeigte Komponente ([Maussteuerung](maussteuerung.md)).

Assets einmal anlegen: `bcs.TerminalStation.CreateInput` (legt `IMC_TerminalStation_CursorSwitch`, `IMC_TerminalStation_Cursor` und die Actions an). Ohne das laufen Ersatz-Assets mit Warnung. Andere Taste: in `IMC_TerminalStation_CursorSwitch` die Taste von `IA_TerminalStation_CursorMode` ändern.

## Einstellungen (*Station › Cursor*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `CursorReach` | 500 cm | wie weit der Zeiger in die Welt klickt |
| `bCursorOnEnter` | aus | Zeiger gleich beim Einsteigen an |

## Blueprint

| Funktion / Event | Wirkung |
|---|---|
| `SetCursorMode(bool)`, `ToggleCursorMode()` | Zeiger an oder aus |
| `IsCursorMode()` | ist der Zeiger an? |
| `GetCursorScreen()` | Widget Component unter dem Zeiger |
| `OnCursorModeChanged` | meldet jeden Wechsel |

Beim Verlassen geht der Zeiger von selbst aus.

## Im Stehen klicken (ohne Platz)

Dafür braucht die Spielfigur eine eigene *Widget Interaction Component* an der Kamera (*Interaction Source* = *World*, *Interaction Distance* = 300) und bei der linken Maustaste *Press Pointer Key* / *Release Pointer Key*. Am Platz übernimmt das der Platz.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Alt tut nichts | alter Stand der Klasse oder Assets fehlen: neu erzeugen, bauen, `bcs.TerminalStation.CreateInput`. `bcs.TerminalStation.Input` zeigt die aktiven Gruppen |
| Klick kommt nicht an | `bcs.TerminalStation.List` zeigt `mouse pointer on` und `screen under pointer`. Steht dort `none`: `CursorReach` zu klein oder etwas verdeckt den Bildschirm |
| Reiter reagieren nicht | Widget-Blueprint des Terminals nicht *Visible* |
