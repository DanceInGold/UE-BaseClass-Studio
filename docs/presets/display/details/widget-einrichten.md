# 📟 Anzeige · Widget einrichten

← [Anzeige](../README.md)

Beispiel: `DetectionDisplayWidget` zeigt die Kontakte eines [Erfassungssystems](../../detection/README.md), ähnlich wie im Beispielprojekt `examples/spacegame` (dort mit mehr Feldern und Warn-Animation).

| # | Schritt | Wo |
|:-:|---|---|
| 1 | Klasse mit Preset *Anzeige*, im Baustein *Werte lesen von …* Quelle = Erfassungssystem, Felder `ContactCount`, `NearestDistance` | App |
| 2 | schreiben, `UMG`, `Slate`, `SlateCore`, `InputCore` in die `.Build.cs`, bauen | IDE |
| 3 | Widget Blueprint `WBP_Detection`, Elternklasse `DetectionDisplayWidget` | Editor |
| 4 | zwei *Text* anlegen: `ContactCountText`, `NearestDistanceText` | UMG-Designer |
| 5 | Widget anzeigen, z. B. *Create Widget* + *Add to Viewport* in der Spielfigur | Blueprint |
| 6 | spielen, `bcs.DetectionDisplay.List` | Konsole |

## Namen der Textfelder

| Wert in der Quelle | Textfeld im Widget |
|---|---|
| `ContactCount` | `ContactCountText` |
| `NearestDistance` | `NearestDistanceText` |
| beliebig `X` | `XText` |
| Statuszeile | `StatusText` |
| Warn-Animation | Animation `WarningAnim` |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Feld bleibt leer, `List` zeigt `NOT BOUND` | Name im Widget-Blueprint stimmt nicht genau |
| `List` zeigt keine Quelle | die Quelle hängt nicht am Owning Pawn. `SourceActor` oder `SourceActorClass` setzen |
