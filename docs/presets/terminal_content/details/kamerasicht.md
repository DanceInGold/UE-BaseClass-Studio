# 🪟 Terminal-Inhalt · Kamerasicht

← [Terminal-Inhalt](../README.md) · [Kamera am Turmsystem](../../turret/details/kamera.md)

Baustein `tc_camera`. Zeigt das Bild einer Kamera am Actor des Terminals. Eine Kamera ist jede Klasse mit dem allgemeinen Baustein **Kamera für Terminal** `cam`: zuerst gedacht für das [Turmsystem](../../turret/README.md), geht aber auch am Erfassungssystem, an eigenen Scene Components oder einem Actor.

```mermaid
flowchart LR
    subgraph Actor["Schiff"]
        T1["🗼 TurretFront<br/>SOCKET_Camera"]
        T2["🗼 TurretRear"]
    end
    subgraph Terminal["🖥️ Terminal"]
        W1["Fenster TopRight<br/>Kamerasicht, Source: Front"]
        W2["Fenster Left<br/>Karte | Kamerasicht"]
    end
    W1 -- "nimmt auf, solange sichtbar" --> T1
    W2 -- "Taste C: nächste" --> T1 & T2
    T1 == "Render Target" ==> W1

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class T1,T2,W1,W2 s
    classDef grp fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    class Actor,Terminal grp
```

| Thema | Regel |
|---|---|
| **Welche Kamera** | alle Kameras am Actor in Reihenfolge der Komponenten, mit `SourceActors` auch die anderer Actors ([Kamera-Preset](../../camera/README.md)). `Source` im Fenster-Eintrag (z. B. `Front`) nimmt nur passende. Durchschalten mit `NextCameraKey` (C), Knöpfen im Bild, `NextCamera()` / `PreviousCamera()`, `bcs.TerminalCamera.NextCamera` / `.PreviousCamera` |
| **Kosten** | eine Kamera nimmt nur auf, solange ein sichtbarer Inhalt sie zeigt. Zwei Fenster mit derselben Kamera teilen ein Bild. Dazu `CaptureRate` (30/s), `CameraQuality` (Günstig), `bcs.Camera.MaxActive` (4 im ganzen Spiel) |
| **Overlay** | Mittelmarkierung, Eckklammern um den gewählten Kontakt, außerhalb des Bildes ein Strich am Rand. Mit `InfoFont` oben links Kameraname, Nummer, Entfernung |
| **Knöpfe** | ab zwei Kameras: Pfeile links und rechts im Bild für vorige und nächste, mit `InfoFont` unten ein Knopf je Kamera (die gezeigte in `CrosshairColor`). Klick mit der Maus oder am Terminal-Platz mit Mauszeiger (*Alt*). Prüfen: `bcs.TerminalCamera.List` zeigt *camera buttons on screen* |
| **Zoom** | Mausrad über dem Bild, am Terminal-Platz mit Mauszeiger (*Alt*). Geht durch `CameraZoomLevels` der Kamera ([Zoomstärken](../../_gemeinsam/maussteuerung.md#zoomstärken)), oben links steht z. B. `x4`. Blueprint `ZoomShownCamera`, Aktionen `ZoomIn` und `ZoomOut`, `bcs.TerminalCamera.Zoom` |
| **Steuern** | Kamera oder Turm mit der Maus drehen: Inhalt [Steuerung](steuerung.md) statt der reinen Kamerasicht |
| **Auswahl** | kommt aus dem Terminal: wer ihn in der Karte wählt, sieht ihn sofort in der Kamera |
| **Tasten** | das Terminal gibt Tasten, die keine `SwitchKey` sind, an sichtbare Inhalte weiter. Auf einer Widget Component kommt *C* vom [Terminal-Platz](../../terminal_station/details/terminal-tasten.md) am selben Actor (Baustein `ts_terminal`). Prüfen: `bcs.Terminal.Action NextCamera` |
| **Deckend** | das Bild wird ohne sein Alpha gezeichnet. Eine Szenenaufnahme schreibt kein verlässliches Alpha, sonst flackert das Bild und verschwindet (behoben ab `tc_camera` v3) |
| **Eigene Optik** | `GetShownCameraTexture` in ein eigenes Image, dafür ein Material mit Opacity 1. `GetTargetPicturePosition` für eigene Marker |

## Einstellungen (*Camera View*)

| Einstellung | Standard | |
|---|---|---|
| `bShowCrosshair`, `bShowTargetMarker`, `bShowInfo` | an | Teile des Overlays |
| `NextCameraKey` | C | nächste Kamera |
| `bShowCameraButtons`, `CameraButtonColor` | an | klickbare Knöpfe im Bild |
| `bWheelZoomsCamera` | an | Mausrad über dem Bild zoomt |
| `CameraZoomText` (*Camera › Texts*) | `x{Zoom}` | Zoom hinter dem Kameranamen, nicht bei 1 |
| `CrosshairColor`, `TargetMarkerColor`, `NoSignalColor` | | Farben |
| `InfoFont`, `InfoSize` | | Schrift oben links |

Layout optional: Bereich `CameraView`, Text `CameraInfoText`.

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | im Turmsystem *Kamera für Terminal* einschalten, in Blender `SOCKET_Camera` an die Wiege ([Kamera](../../turret/details/kamera.md)) |
| 2 | `TerminalCameraContent` anlegen (*Kontaktkarte* aus, *Kamerasicht* an), `WBP_Camera` |
| 3 | im Terminal `WBP_Camera` als Inhalt eines Fensters eintragen |
| 4 | spielen, `bcs.Terminal.Show Right Camera`, `bcs.Terminal.Cameras` |

Bild flackert oder fehlt: `bcs.TerminalCamera.List` loggt den Zustand der gezeigten Kamera mit, `bcs.Turret.Camera state` prüft ihre Pixel. Siehe [Kamera › Bild flackert](../../turret/details/kamera.md#bild-flackert-oder-verschwindet).
