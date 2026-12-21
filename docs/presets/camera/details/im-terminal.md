# 📷 Kamera · Im Terminal anzeigen

← [Kamera](../README.md)

```mermaid
flowchart LR
    S[BP_Ship<br/>CamBow, CamStern] --> T[🖥️ Terminal am Schiff]
    B[BP_Buoy<br/>Tag Buoy<br/>CamBuoy] -- "SourceActors = Buoy" --> T
    T --> V[🪟 Kamerasicht<br/>C schaltet weiter]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,B,T,V s
```

## Kamera am eigenen Actor

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | Blueprint des Actors › *Add* | `SpotCameraComponent` (bzw. der Name deiner Klasse), umbenennen in z. B. `CamBow` |
| 2 | Viewport | an die gewünschte Stelle schieben, so drehen, dass X (roter Pfeil) in Blickrichtung zeigt |
| 3 | `WBP_Terminal` › *Windows* › Fenster › `Contents` | Eintrag mit `Content` = Kamerasicht-Widget |
| 4 | Play, Fenster mit der Kamerasicht | Bild erscheint, *C* schaltet zur nächsten Kamera. Auf einer Widget Component nur über den [Terminal-Platz](../../terminal_station/details/terminal-tasten.md) (`ts_terminal`) |

## Nur eine bestimmte Kamera

Fenster-Eintrag `Source` = Teil des Komponentennamens, z. B. `CamBow`. Die Kamerasicht zeigt dann nur Kameras, deren Komponente so heißt.

## Kamera eines anderen Actors

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | anderer Actor im Level | Kamera-Komponente einbauen wie oben, dem Actor einen Tag geben, z. B. `Buoy` (*Actor › Tags*) |
| 2 | Fenster-Eintrag der Kamerasicht | `SourceActors` = `Buoy`. Mehrere mit Komma: `Buoy,Tower` |
| 3 | Play | Kamerasicht zeigt die Kameras des eigenen Actors und der Boje |
| 4 | nur die Boje | zusätzlich `Source` = `CamBuoy` |

`SourceActors` nimmt Teile des Actor-Namens oder Tags. Ein Tag ist sicherer, weil Actor-Namen im Spiel anders lauten können als im Outliner. Fehlt der Actor noch, sucht der Inhalt höchstens einmal pro Sekunde weiter. Ohne Terminal: Property `SourceActors` am Inhalt, unter *Content*.

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalCamera.SourceActors` | welche Actors gefunden sind (Kurzname deiner Kamerasicht, z. B. `TerminalCameraContent` → `TerminalCamera`) |
| `bcs.TerminalCamera.SourceActors Buoy` | zur Laufzeit setzen, `clear` zurück |
| `bcs.TerminalCamera.List` | Zeile *source actors*: gefunden oder *NOT found* |
| `bcs.SpotCamera.Camera state` | prüft Aufnahme und Pixel der Kamera |

## Fehlersuche

| Zeichen | Ursache |
|---|---|
| *source actors … NOT found* | Tag fehlt am Actor oder Name passt nicht. `bcs.<Inhalt>.SourceActors` zeigt die Suche |
| Kamera da, Bild schwarz | Kamera aus (`bCameraEnabled`) oder `bcs.Camera.MaxActive` erreicht. `bcs.SpotCamera.Camera state` |
| Bild zeigt in die falsche Richtung | X der Komponente zeigt nicht nach vorn. Drehen oder `CameraOffset` |
| Kamera sitzt am Mesh-Socket statt an der Komponente | `CameraMesh` oder `CameraSocket` gesetzt oder `bCameraAtComponent` aus |
