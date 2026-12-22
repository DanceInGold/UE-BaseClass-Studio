# 🪑 Terminal-Platz · Komponenten vom Bildschirm aus mit der Maus steuern

← [Terminal-Platz](../README.md) · [Inhalt Steuerung](../../terminal_content/details/steuerung.md) · [Achsen und Klicks einstellen](../../_gemeinsam/maussteuerung.md)

Baustein `ts_control`. Gibt die Maus an einen Bildschirm mit dem Inhalt *Steuerung* weiter. Die Kamera des Platzes steht dann still.

> **Klasse gab es schon vorher?** Neue Bausteine bleiben beim Aktualisieren aus. In der App an der Terminal-Platz-Klasse *Komponenten vom Bildschirm aus mit der Maus steuern* einschalten, dann schreiben, bauen und `bcs.TerminalStation.CreateInput`.

```mermaid
stateDiagram-v2
    direction LR
    Umsehen --> Steuern: F
    Zeiger --> Steuern: Klick auf das Bild, F
    Steuern --> Umsehen: F (kam von dort)
    Steuern --> Zeiger: Alt, F (kam von dort)
    Steuern --> [*]: E (aufstehen)
```

## Tasten und Gruppen

| Gruppe | Priorität | Taste | Aktiv |
|---|:-:|---|---|
| *ControlSwitch* | 3 | F: Steuerung an/aus | am Platz |
| *MouseControl* | 7 | Maus, Linksklick, Rechtsklick, Mausrad | nur beim Steuern |

F nimmt den Bildschirm, der der Blickmitte am nächsten ist, im Zeiger-Modus den unter dem Zeiger. Assets einmal anlegen: `bcs.TerminalStation.CreateInput`. Die Tasten fürs Schiff bleiben aktiv.

## Einstellungen (*Station › Mouse Control*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `bControlOnEnter` | aus | gleich beim Einsteigen steuern, z. B. für einen eigenen Platz am Turmsystem |
| `ControlSensitivity` | 1 | Faktor auf `LookSensitivity`. 1 = Zeiger so schnell wie Umsehen |
| `bInvertControlY` | aus | hoch und runter tauschen |

## Blueprint

| Funktion / Event | Wirkung |
|---|---|
| `StartStationControl(Screen)`, `StopStationControl()` | wie F, `Screen` leer: selbst suchen |
| `IsStationControlling()`, `GetControlledContent()`, `GetControlContents()` | Zustand, Bildschirme, die steuern können |
| `OnMouseControlModeChanged` | Steuerung an oder aus |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Bild zeigt *Click to steer*, aber F, Klick und Mausrad tun nichts | dem Platz fehlt der Baustein `ts_control` (und `ts_zoom`). Log nach einem Klick: `nobody passes the mouse on` |
| F tut nichts | `bcs.TerminalStation.Control log` listet die Bildschirme: *ready* oder *cannot steer now*. Steht dort `0 content(s)`, zeigt kein Bildschirm dieses Actors den Inhalt *Steuerung* |
| *cannot steer now* | der gezeigten Kamera fehlt `mouse_control`, sie ist aus oder ein anderer steuert sie |
| Bildschirm an einem anderen Actor | mit dem Zeiger anklicken, F sucht nur am eigenen Actor |
| alte Tasten | Klasse neu erzeugen, bauen, `bcs.TerminalStation.CreateInput` |
