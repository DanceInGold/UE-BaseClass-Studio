# 🪟 Terminal-Inhalt · Steuerung mit der Maus

← [Terminal-Inhalt](../README.md) · [Kamerasicht](kamerasicht.md) · [Maussteuerung am Baustein](../../_gemeinsam/maussteuerung.md)

Baustein `tc_control`. Eine [Kamerasicht](kamerasicht.md), aus der man die gezeigte Komponente mit der Maus dreht, zoomt und auslöst. Er bringt `tc_camera` mit, alle Einstellungen der Kamerasicht gelten auch hier.

```mermaid
sequenceDiagram
    participant S as Spieler
    participant P as 🪑 Platz
    participant T as 🪟 Steuerung
    participant K as Kamera, Turm …
    S->>P: Alt (Zeiger), Klick auf das Bild, oder F
    P->>T: StartMouseControl
    T->>K: BeginMouseControl
    loop solange gesteuert wird
        S->>K: Maus, Klicks, Mausrad
        K->>T: dreht nach, Zeiger wandert zur Mitte
    end
    S->>P: F, Alt oder E
    P->>K: Steuerung zurück
```

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | an der [Kamera](../../camera/README.md) oder am [Turmsystem](../../turret/README.md) *Maussteuerung aus der Kamerasicht* `mouse_control` einschalten (am Turm auch *Kamera für Terminal*), erzeugen, bauen |
| 2 | `TerminalControlContent` anlegen (Schnellstart *Steuerung mit der Maus*, oder *Kontaktkarte* aus und *Inhalt: Steuerung mit der Maus* an), `WBP_Control`, `InfoFont` setzen |
| 3 | im Terminal `WBP_Control` als Inhalt eines Fensters eintragen, `Source` = Name der Kamera |
| 4 | am [Terminal-Platz](../../terminal_station/details/maussteuerung.md) *Komponenten vom Bildschirm aus mit der Maus steuern* und *Mausradzoom am Platz* einschalten (bei bestehenden Klassen von Hand), neu erzeugen, bauen, `bcs.TerminalStation.CreateInput` |
| 5 | spielen, hinsetzen, `F` drücken |

## Einstellungen (*Mouse Control*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `bClickStartsControl` | an | Klick auf das Bild startet die Steuerung |
| `ControlCursorColor`, `ControlCursorSize` | gelb, 3 % | Zeiger im Bild |
| `bShowControlLine` | an | Linie von der Bildmitte zum Zeiger: wie weit noch gedreht wird |
| `ControlStartText`, `ControlActiveText`, `ControlUnavailableText` (*Mouse Control › Texts*) | *Click to steer {Camera}* … | Hinweis unten im Bild, mit `InfoFont` |

Achsen, Grenzen und Klicks stehen an der [Komponente](../../_gemeinsam/maussteuerung.md), nicht am Inhalt. Layout optional: Text `ControlInfoText`.

## Verhalten

| Fall | Was passiert |
|---|---|
| Kamera gewechselt (*C*, Knöpfe) | die Maus steuert die neue Kamera, wenn sie das kann, sonst endet die Steuerung |
| Fenster zeigt einen anderen Inhalt | Steuerung endet |
| Komponente aus oder offline | Steuerung endet |
| zwei Bildschirme, eine Komponente | der erste behält sie, der zweite zeigt *No control* |

## Datenaustausch

| Kanal | gibt | nimmt |
|---|---|---|
| `Controlled` | Actor der gesteuerten Komponente, nur solange gesteuert wird | zeigt die Kameras dieses Actors, bereit zum Steuern. *None*: zurück zum Terminal |

Alle Kanäle: [Datenaustausch](datenaustausch.md).

## Ohne Terminal-Platz

Die Maus kommt sonst vom Platz. In einem Widget direkt auf dem Bildschirm (*Add to Viewport*) gibt ein Blueprint sie weiter: Event `OnMouseControlRequested` → `StartMouseControl`, dann `MoveMouseControl`, `PressMouseControl`, `ZoomMouseControl`, am Ende `StopMouseControl`.

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalControl.Control on\|off\|left\|right\|log` | steuern ohne Maus |
| `bcs.TerminalControl.Control move <rechts> <hoch>` | Zeiger um Grad bewegen |
| `bcs.TerminalControl.Zoom <in\|out>` | Zoomstärke der gezeigten Kamera |
| `bcs.TerminalControl.List` | ob die gezeigte Kamera steuerbar ist, sonst der Grund |
| `bcs.TerminalControl.Debug 1` | Statuszeile mit `mouse STEERS`, `ready` oder `no control` |
