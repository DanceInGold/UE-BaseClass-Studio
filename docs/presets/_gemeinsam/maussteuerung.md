# 🖱️ Maussteuerung aus der Kamerasicht

← [Allgemeine Bausteine](bausteine.md) · [Inhalt Steuerung](../terminal_content/details/steuerung.md) · [Platz: Maus an den Bildschirm](../terminal_station/details/maussteuerung.md)

Baustein `mouse_control`, für jede Klasse mit Kamera (`cam`), z. B. [Kamera](../camera/README.md), [Turmsystem](../turret/README.md) und [Erfassungssystem](../detection/README.md). Der Zeiger im Kamerabild bewegt sich frei mit der eigenen Mausempfindlichkeit, die Komponente dreht ihm so schnell nach, wie sie kann.

```mermaid
flowchart LR
    M["🖱️ Maus"] --> P["🪑 Terminal-Platz<br/>ts_control"]
    P --> C["🪟 Steuerung<br/>tc_control"]
    C -- "IBcsMouseControllable" --> K["Komponente<br/>mouse_control"]
    K -- "Tempo, Beschleunigung,<br/>Grenzen" --> A["Achsen drehen"]
    A -- "Kamera dreht mit" --> C

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class M,P,C,A s
    class K core
```

| Der Zeiger … | Die Komponente … |
|---|---|
| springt sofort dahin, wohin die Maus ihn bewegt | dreht mit ihrem Tempo hinterher |
| wandert zurück zur Bildmitte, je weiter die Komponente gedreht hat | steht, wenn der Zeiger in der Mitte ist |
| bleibt im Bild, auch bei schnellen Bewegungen | wartet an ihrer Grenze, wenn er dahinter zeigt |

## Einstellungen (*Mouse Control*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `MouseAxes` | Maus X zur Seite, Maus Y hoch und runter | welche Mausachse was dreht, eine Zeile je Achse |
| `LeftMouseAction` | *Zoom in*, mit Turmsystem *Fire* | was der Linksklick auslöst |
| `RightMouseAction` | *Zoom out*, mit Turmsystem *Largest zoom while held* | was der Rechtsklick auslöst |
| `LeftMouseFunction`, `RightMouseFunction` | leer | eigene Funktion, bei der Aktion *Call a function* |
| `bMouseReturnToRest` | aus | nach dem Steuern zurück in die Grundstellung |

### Eine Zeile in `MouseAxes`

| Feld | Standard | Wirkung |
|---|---|---|
| `Mouse` | *Mouse X* | Richtung der Maus |
| `Socket` | leer | Socket als `Mesh/Socket`, um den gedreht wird. Leer: die Komponente selbst (Actor-Klassen: der ganze Actor) |
| `MovingPart` | leer | Mesh, das sich dort dreht. Leer: das Mesh mit dem Socket |
| `TurnAxis` | *Auto* | Achse des Sockets. *Auto*: oben für Maus X, rechts für Maus Y, nach [`SocketAxes`](socket-achsen.md) |
| `bInvert` | aus | Richtung umkehren |
| `Sensitivity` | 1 | Faktor auf die eigene Mausempfindlichkeit |
| `bLimit`, `MinAngle`, `MaxAngle` | aus, −45°, 45° | Grenzen ab der Grundstellung. In der zweiten Zeile (Maus Y) von Anfang an ein |
| `Speed`, `Acceleration` | 60°/s, 180°/s² | wie schnell sie dem Zeiger folgt |

Zwei Zeilen mit demselben Teil addieren sich, die erste trägt die zweite. So entsteht ein Schwenk-Neige-Kopf: erst Maus X, dann Maus Y.

### Mit Turmsystem

| Thema | Regel |
|---|---|
| **Socket** | Auswahl unter den Gier- und Nickachsen aus *Turret › Sockets*. Leer: erste Gierachse für Maus X, erste Nickachse für Maus Y |
| **Grenzen, Tempo** | kommen aus der Turmachse, `BlockZones` gelten weiter |
| **Ziel** | während der Steuerung folgt der Turm keinem Ziel. Danach macht er von selbst weiter |
| **Auslösen** | geht ohne Ziel, solange die Taste gehalten wird. Feuerrate, Munition, Hitze und Sperrzonen zählen wie sonst. `bAutoFire` und die Aufgaben-Warteschlange brauchen weiter ein Ziel |

## Klicks

| Aktion | Wirkung |
|---|---|
| *Nothing* | nur das Event `OnMouseControlButton` |
| *Fire* | auslösen, solange gehalten (nur mit `tu_fire`) |
| *Zoom in*, *Zoom out* | eine [Zoomstärke](#zoomstärken) weiter |
| *Largest zoom while held* | größter Zoom, beim Loslassen zurück |
| *Return to the rest position* | alle Achsen in die Grundstellung, bis die Maus sich wieder bewegt |
| *Call a function* | Funktion ohne Parameter an der Komponente oder ihrem Actor, auch aus dem Blueprint |

Das Mausrad geht immer durch die Zoomstärken.

## Zoomstärken

Einstellungen der Kamera (*Camera › Zoom*, Baustein `cam`), gelten auch ohne Maussteuerung.

| Einstellung | Standard | Wirkung |
|---|---|---|
| `CameraZoomLevels` | 1, 2, 4, 8 | Vergrößerungen. 1 = `CameraFieldOfView`, unter 1 weiter. Ein Eintrag oder keiner: kein Zoom |
| `bCameraZoomStepless` | aus | stufenlos zwischen kleinster und größter Stärke |
| `CameraZoomTime` | 0,2 s | Dauer bis zur neuen Stärke |

Herangezoomt wird die Maus von selbst feiner. Blueprint: `StepCameraZoom`, `SetCameraZoomFactor`, `ResetCameraZoom`, `GetCameraZoomFactor`, `GetCameraZoomRange`, Event `OnCameraZoomChanged`.

## Blueprint

| Funktion / Event | Wirkung |
|---|---|
| `BeginMouseControl(Controller)`, `EndMouseControl(Controller)` | Steuerung nehmen und zurückgeben, immer nur einer |
| `AddMouseControlInput(Controller, Degrees)` | Zeiger bewegen, X rechts, Y hoch |
| `PressMouseControlButton(Controller, bRightButton, bPressed)` | Klick |
| `ReturnMouseAxesToRest()` | Grundstellung |
| `IsMouseControlled()`, `GetMouseAxisAngle(Row)`, `GetMouseControlLead()` | Zustand, Winkel, Abstand des Zeigers |
| `OnMouseControlButton`, `OnMouseControlChanged` | Klick, Steuerung an oder aus |

Ausgabe `bMouseControlled` für andere Klassen.

## Testen

| Befehl | Wirkung |
|---|---|
| `bcs.<Kurzname>.Mouse on\|off` | Steuerung ohne Terminal nehmen und zurückgeben |
| `bcs.<Kurzname>.Mouse move <rechts> <hoch>` | Zeiger um Grad bewegen, z. B. `move 20 5` |
| `bcs.<Kurzname>.Mouse left\|right\|rest` | Klick, Grundstellung |
| `bcs.<Kurzname>.Mouse log` | wer steuert, jede Zeile mit Winkel, Zeiger und Grenzen |
| `bcs.<Kurzname>.Camera zoom <in\|out\|Faktor>` | Zoomstärke |
| `bcs.<Kurzname>.Debug 1` | Zeile an der Kamera mit Zeiger und Zoom |

Alle nehmen am Ende einen Actor-Filter. Aus Blueprints: `LogMouseControl()`.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| nichts dreht sich | `Mouse log` zeigt `NOTHING`: Socket oder `MovingPart` nicht gefunden, beim Turm fehlt die Gier- oder Nickachse |
| Teil dreht, das Bild nicht | die Kamera sitzt nicht auf dem drehenden Teil. `CameraSocket` am `MovingPart` wählen |
| loses Physik-Objekt fällt durch das drehende Teil | gewollt: das Teil steht auf *Query Only*, damit es ein simuliertes Schiff nicht aufhält. Strahlen und Figur treffen es weiter |
| dreht um die falsche Achse | `SocketAxes` oder `TurnAxis` |
| *Auf Ziel ausrichten* lässt sich nicht dazuschalten | schließt sich aus, beide drehen dieselbe Komponente |
| auf anderen Rechnern dreht nichts | die Winkel werden nicht repliziert |
