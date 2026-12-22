# 📷 Kamera

> Einfache Kamera als Komponente: in einen beliebigen Actor ziehen, platzieren, fertig. Sie erscheint in der [Kamerasicht](../terminal_content/details/kamerasicht.md) jedes Terminals, das den Actor liest.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `camera` | Scene Component | `SpotCameraComponent` | `SpotCamera` | ⚪ | – |

## Was es macht

- **Sitzt, wo man sie platziert:** X der Komponente ist die Blickrichtung, kein Socket nötig.
- **Name als Source:** Der Komponentenname (z. B. `CamBow`) taugt als `Source` im Fenster-Eintrag des Terminals.
- **Auch an anderen Actors:** Mit `SourceActors` zeigt ein Terminal die Kameras anderer Actors, z. B. einer Boje.
- **Zoomt und schwenkt:** Zoomstärken per Mausrad, mit `mouse_control` auch Schwenken mit der Maus aus dem Terminal.
- **Günstig:** Nimmt nur auf, solange ein sichtbares Fenster sie zeigt, wie jede Kamera mit Baustein `cam`.

## So funktioniert es

```mermaid
flowchart LR
    A[Actor] --> C[📷 Kamera-Komponente<br/>cm_core + cam]
    C -- "IBcsCameraSource" --> V[🪟 Kamerasicht]
    T[🖥️ Terminal<br/>Source, SourceActors] -- Quellen --> V
    V -- "sichtbar: aufnehmen" --> C

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class A,V,T s
    class C core
```

Die Kamerasicht sammelt alle Komponenten mit `IBcsCameraSource` aus ihren Quellen. `Source` filtert nach Komponentennamen, `SourceActors` nimmt andere Actors dazu.

## Kompatible Presets

```mermaid
flowchart LR
    me((📷 Kamera))
    me -- Kamerabild --> cont[🪟 Terminal-Inhalt<br/>Kamerasicht]
    term[🖥️ Terminal] -- "Source, SourceActors" --> cont
    me -. "am selben Actor" .-> any[jeder Actor]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class cont,term partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | Kamerasicht zeigt das Bild, `NextCamera` schaltet weiter. [Steuerung](../terminal_content/details/steuerung.md) dreht und zoomt sie mit der Maus | `bShowCrosshair`, `NextCameraKey`, `MouseAxes` |
| [🖥️ Terminal](../terminal/README.md) | welche Kameras ein Fenster zeigt | Fenster-Eintrag `Source`, `SourceActors` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Kamera an der Komponente** `cm_core` | ✓ | `bCameraAtComponent` (an): Kamera sitzt an der Komponente. Aus, oder mit `CameraMesh`/`CameraSocket`: Socket wie bei anderen Kameras |
| **Kamera für Terminal** `cam` | ✓ | Bild, Blickwinkel, Auflösung, Bildrate, Qualität, `CameraLabel`, `CameraOffset`, `CameraZoomLevels`, `SetCameraEnabled`, `SetCameraZoom`, `StepCameraZoom`. Alles: [Bausteine](../_gemeinsam/bausteine.md) |
| **Maussteuerung aus der Kamerasicht** `mouse_control` | | `MouseAxes` (Mausachse, Socket, Grenzen, Tempo), `LeftMouseAction`, `RightMouseAction`. Alles: [Maussteuerung](../_gemeinsam/maussteuerung.md) |
| **Debug und Konsolenbefehle** `debug` | ✓ | `Log<Kurzname>()`, Befehle unten, CVar `bcs.<Kurzname>.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Name im Terminal | `CameraLabel` (leer = Komponentenname) | *Camera* |
| Blickrichtung ändern | Komponente im Viewport drehen, fein mit `CameraOffset` | *Transform*, *Camera* |
| doch an einem Socket | `CameraMesh`, `CameraSocket` oder `bCameraAtComponent` aus | *Camera* |
| Blickwinkel, Auflösung | `CameraFieldOfView` (60°), `CameraResolution` (512) | *Camera* |
| Zoomstärken | `CameraZoomLevels` (1, 2, 4, 8), `bCameraZoomStepless`, `CameraZoomTime` (0,2 s) | *Camera › Zoom* |
| mit der Maus schwenken | `mouse_control` an, Grenzen und Tempo in `MouseAxes` | *Mouse Control* |
| Links- und Rechtsklick | `LeftMouseAction` (*Zoom in*), `RightMouseAction` (*Zoom out*) | *Mouse Control* |
| Bildrate, Kosten | `CaptureRate` (30), `CameraQuality` (*Cheap*) | *Camera* |
| nur diese Kamera in einem Fenster | Fenster-Eintrag `Source` = Komponentenname, z. B. `CamBow` | Terminal › *Windows* |
| Kamera eines anderen Actors | Fenster-Eintrag `SourceActors` = Actor-Name oder Tag | Terminal › *Windows* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.SpotCamera.List [Filter]` | Zustand ins Output Log |
| `bcs.SpotCamera.Camera on\|off\|show\|hide\|log\|state` | Kamera schalten, Bild auf dem Bildschirm zeigen, prüfen |
| `bcs.SpotCamera.Camera zoom <in\|out\|Faktor>` | Zoomstärke wechseln oder setzen |
| `bcs.SpotCamera.Mouse on\|off\|log\|left\|right\|rest` | mit der Maus steuern ohne Terminal, `Mouse move 20 5` bewegt den Zeiger um Grad |
| `bcs.SpotCamera.Debug 1` | Blickkegel im Viewport, `0` aus |
| `bcs.<Inhalt>.SourceActors [Namen\|clear]` | welche anderen Actors eine Kamerasicht liest, oder setzen |

Pro Instanz `bDrawDebug`, aus Blueprints `Log<Kurzname>()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Im Terminal anzeigen](details/im-terminal.md) | Schritt für Schritt: Kamera platzieren, per Name auswählen, Kamera eines anderen Actors |
| [Maussteuerung](../_gemeinsam/maussteuerung.md) | Achsen, Grenzen, Klicks, Zoomstärken, Fehlersuche |
| [Kamerasicht](../terminal_content/details/kamerasicht.md) | Overlay, Kosten, Tasten |

<details>
<summary>💡 Ideen für später</summary>

- Gemerkte Blickrichtungen, die man per Knopf anfährt

</details>
