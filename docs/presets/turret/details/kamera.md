# 🗼 Turmsystem · Kamera

← [Turmsystem](../README.md) · [Kamerasicht im Terminal](../../terminal_content/details/kamerasicht.md)

Mit dem allgemeinen Baustein **Kamera für Terminal** `cam` (in der App unter *Allgemeine Bausteine*, Standard aus) bekommt das Turmsystem eine Kamera, deren Bild jede [Kamerasicht](../../terminal_content/details/kamerasicht.md) zeigt.

```mermaid
flowchart LR
    S["SOCKET_Camera<br/>an der Wiege"] --> C["Kamera<br/>CameraOffset"]
    C -- "nur solange<br/>sichtbar" --> RT[(Render Target)]
    RT --> V[🪟 Kamerasicht]
    RT -. "bcs.Turret.Camera show" .-> HUD[kleines Bild<br/>oben rechts]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,C,V,HUD s
```

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | In Blender ein Empty `SOCKET_Camera` als Kind der Wiege oder eines Rohrs, mit Blick nach vorn. Mehrere: `SOCKET_Camera_Front` usw. Die Kamera schwenkt mit. Die Blickrichtung am Socket kommt aus [`SocketAxes`](../../_gemeinsam/socket-achsen.md), wie beim Turm |
| 2 | **Create Sockets From Meshes** trägt Mesh und Socket in `CameraMesh` und `CameraSocket` ein. Leer geht auch: dann der erste Socket `Camera…`, bei mehreren Meshes in der Reihenfolge im Blueprint |
| 3 | Feinjustieren mit `CameraOffset`, am einfachsten im Viewport (unten) |
| 4 | Testen mit `bcs.Turret.Camera show` |

## Im Viewport justieren

Mit dem Plugin BaseClass Studio zeichnet der Editor bei ausgewähltem Actor den **Blickkegel** jeder Kamera (hellblau, grau wenn aus).

| Aktion | Wirkung |
|---|---|
| Klick auf den Kegel | Gizmo sitzt an der Kamera |
| `W` / `E` | verschieben / drehen, lokal entlang der Blickrichtung |
| ein Zug | ein Schritt für *Rückgängig*, ändert nur `CameraOffset` |

Geht im Level und im Blueprint-Editor, nicht bei Actor-Klassen mit Kamera, dort bleibt das Details-Panel.

## Einstellungen (*Camera*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `bCameraEnabled` | an | Kamera an oder aus |
| `CameraMesh`, `CameraSocket` | leer | wo die Kamera sitzt |
| `CameraOffset` | | Versatz zum Socket, nach `SocketAxes` |
| `SocketAxes` (*Sockets*) | Blender export | welche Socket-Achse Blickrichtung ist. Mit Turmsystem in derselben Klasse gilt dessen Wert |
| `CameraFieldOfView` | 60° | Bildwinkel |
| `CameraZoomLevels`, `bCameraZoomStepless`, `CameraZoomTime` (*Camera › Zoom*) | 1, 2, 4, 8, aus, 0,2 s | [Zoomstärken](../../_gemeinsam/maussteuerung.md#zoomstärken) für Mausrad, Klick und Blueprint |
| `CameraResolution`, `CameraAspectRatio` | 512, 1,78 | Bildgröße |
| `CaptureRate` | 30/s | Bilder pro Sekunde |
| `CameraQuality` | Günstig | Aufwand des Renderns |

Den Turm aus der Kamerasicht mit der Maus drehen: Baustein `mouse_control`, siehe [Maussteuerung](../../_gemeinsam/maussteuerung.md#mit-turmsystem).

## Testen

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.Camera show` / `hide` | Bild klein oben rechts, auch ohne Terminal |
| `bcs.Turret.Camera on` / `off` | Kamera an oder aus |
| `bcs.Turret.Camera log` | Mesh, Socket, Betrachter, Auflösung, Rate, Bild, Aufnahmen, Reparaturen |
| `bcs.Turret.Camera state` | wie `log`, dazu Helligkeit und Alpha der Pixel des Bilds (`LogCameraPicture`). Langsam, nur zum Prüfen |
| `bcs.Turret.SocketAxes [Blender\|Unreal\|Custom]` | Blickrichtung und oben am Kamera-Socket loggen oder umschalten |
| `bcs.Turret.Debug 1` | Blickkegel, grün solange sie aufnimmt |
| `bcs.Camera.MaxActive <n>` | höchstens so viele Kameras gleichzeitig im Spiel (Standard 4) |

Ohne Zustand *Online* liefert die Kamera kein Bild.

## Bild flackert oder verschwindet

| Ursache | Seit `cam` v3, `tc_camera` v3 |
|---|---|
| Eine Szenenaufnahme schreibt kein verlässliches Alpha: Durchscheinendes, Effekte (Mündungsfeuer) und der zeitliche Verlauf ändern es. Mit Alpha gezeichnet flackert das Bild und wird dann unsichtbar | die *Kamerasicht* zeichnet das Bild deckend, Helligkeit des Terminals gilt weiter |
| Aufnahme abgemeldet, Bild ohne GPU-Ressource oder nicht mehr verknüpft | die Kamera richtet sich selbst neu ein und meldet das als Warnung im Log |
| `CameraResolution` oder `CameraAspectRatio` zur Laufzeit geändert | das Bild bekommt die neue Größe |

Prüfen: `bcs.Turret.Camera state`. Zeigt *see-through* über 0 %, war es das Alpha. Ein eigenes Image mit `GetCameraTexture` braucht ein Material, das das Alpha ignoriert (Opacity 1).

