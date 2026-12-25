# 🧩 Systembasis und allgemeine Bausteine

← [Alle Presets](../README.md)

Bausteine, die nicht zu einem Thema gehören und in (fast) jedem Preset dazugeschaltet werden können.

Legende: **Std.** = beim Wählen des Presets standardmäßig aktiv. **Ausgaben** landen in der Daten-Struct `Data` der Klasse und sind für andere Klassen lesbar. **Ideen für später** sind vorgedacht, aber noch nicht umgesetzt.

## Systembasis

Gilt für jedes Schiffssystem (alle Grundtypen außer Widget). Erzeugt den gemeinsamen Enum `EShipSystemState` und das Delegate `FOnSystemStateChanged`.

| Baustein | Std. | Properties | Funktionen und Events | Ausgaben |
|---|---|---|---|---|
| **Zustand und Event** `sys_state` | ✓ | `State` (Offline, Online, Beschädigt) | `SetState`, `IsOnline`, Event `OnStateChanged` | `bOnline` |
| **Energiebedarf** `sys_power` | ✓ | `PowerDraw` (kW), `PowerPriority` | | |
| **Schaden** `sys_health` | | `MaxHealth`, `Health` | `ApplySystemDamage`, Event `OnSystemDamaged`. Bei 0 → Zustand Beschädigt | `HealthRatio` |

```mermaid
stateDiagram-v2
    [*] --> Offline
    Offline --> Online: BeginPlay / SetState(Online)
    Online --> Offline: SetState(Offline)
    Online --> Damaged: Health ≤ 0
    Damaged --> Online: Reparatur (SetState)
    note right of Online
        Andere Bausteine prüfen IsOnline():
        Turmsystem feuert nicht, Antrieb schiebt nicht,
        Energie liefert 0
    end note
```

**Ideen für später:** Reparatur über Zeit, Wartungsintervall und Verschleiß, Abhängigkeit von anderem System („Turmsystem braucht Energiekern online“), Hitze als gemeinsame Größe aller Systeme, Crew-Besetzung.

## Allgemeine Bausteine

In jedem Preset nutzbar, soweit der Grundtyp passt.

| Baustein | Grundtypen | Benötigt | Parameter | Erzeugt |
|---|---|---|---|---|
| **Ziele finden** `finder` | alle außer Widget | | Nach Tag filtern, Ziel-Tag (aus Workspace), nach Klasse filtern, Radius, Intervall | `TargetTag` und/oder `TargetClass`, `ScanRadius`, `ScanInterval`, Timer mit `ScanForTargets` (Besitzer und Zerstörte ausgenommen, nach Entfernung sortiert), `bIgnoreDestroyed`, `IsTargetDestroyed`, `GetBestTarget` (gewähltes, sonst nächstes Ziel), `GetNearestTarget` |
| **Auf Ziel ausrichten** `rotate` | Actor, Scene Component | | Ziel (eigene Zielsuche oder gelesenes Ziel), Drehgeschwindigkeit, max. Gier aus Ruhelage | `TurnSpeed`, `MaxYawFromRest`, `UpdateAim` im Tick, `IsAimedAt`. Bei Scene Components im Raum des Eltern-Components, damit das Limit mit dem Schiff mitfährt |
| **Kamera für Terminal** `cam` | Actor, Scene Component | | Kamera beim Start an, Blickwinkel, Auflösung, Seitenverhältnis, Bilder pro Sekunde, Qualität, Socket-Achsen, Zoom stufenlos, Zoomdauer | `IBcsCameraSource`, `bCameraEnabled`, `CameraLabel`, `CameraMesh` und `CameraSocket` (Dropdowns, leer = erster Socket `Camera…`), `CameraOffset`, `SocketAxes` ([Socket-Achsen](socket-achsen.md), Standard Blender-Export, mit Turmsystem gilt dessen Wert), `CameraFieldOfView`, `CameraResolution`, `CameraAspectRatio`, `CaptureRate`, `CameraQuality`, `CameraExposure`, Zoomstärken `CameraZoomLevels`, `bCameraZoomStepless`, `CameraZoomTime` mit `StepCameraZoom` und `SetCameraZoomFactor`, `SetCameraEnabled`, `GetCameraTexture`, `GetCameraTransform`, `SetCameraZoom`, `IsCameraCapturing`, `LogCamera`, `LogCameraPicture`, `SetCameraOnScreen`, Events `OnCameraEnabledChanged`, `OnCameraZoomChanged`, Konsole `bcs.<Kurzname>.Camera on\|off\|show\|hide\|log\|state\|zoom` und `bcs.<Kurzname>.SocketAxes`, CVar `bcs.Camera.MaxActive`. Nimmt nur auf, solange ein sichtbarer Inhalt *Kamerasicht* zusieht, richtet Aufnahme und Bild selbst neu ein, wenn sie verloren gehen. Siehe [Kamerasicht](../terminal_content/details/kamerasicht.md) |
| **Maussteuerung aus der Kamerasicht** `mouse_control` | Actor, Scene Component | `cam` | Drehgeschwindigkeit, Beschleunigung, kleinster und größter Winkel, zurück in die Grundstellung | `IBcsMouseControllable`, `MouseAxes` (Mausachse, Socket, Grenzen, Tempo, mit Turmsystem dessen Achsen), `LeftMouseAction`, `RightMouseAction`, `BeginMouseControl`, `EndMouseControl`, `AddMouseControlInput`, `LogMouseControl`, Events `OnMouseControlButton`, `OnMouseControlChanged`, Ausgabe `bMouseControlled`, Konsole `bcs.<Kurzname>.Mouse`. Schließt *Auf Ziel ausrichten* aus. Siehe [Maussteuerung](maussteuerung.md) |
| **Werte lesen von …** `consume` | alle | | Quelle (aus Workspace), Quelle finden (gleicher Actor, Tag, Klasse, Referenz), Felder | Referenz auf die Quelle, Bindung an deren Event oder Timer, `Last<Quelle>Data`, Event `On<Quelle>DataReceived` |
| **Entscheidung nach Werten** `decide` | alle | | Wert (eigene Ausgabe oder gelesener Wert), Vergleich, Schwelle | Enum `E<Name>Mode` (Idle, Active), `Mode`, `EvaluateDecision`, Event `OnModeChanged`. Andere Bausteine wie „Ausrichten“ oder „Feuern“ prüfen den Modus |
| **Replikation** `rep` | alle außer Widget | | | `bReplicates` bzw. `SetIsReplicatedByDefault`, `GetLifetimeReplicatedProps` mit allen als repliziert markierten Properties, `OnRep_State`. Zielsuche nur auf dem Server |
| **Debug-Anzeige und Konsolenbefehle** `debug` | alle außer Widget | | Anzeige beim Start an | `bDrawDebug`, Name, Zustand und Lebenspunkte im Viewport, mit *Ziele finden* auch Suchradius und Linie zum Ziel, `LogState`, Konsolenbefehle `bcs.<Kurzname>.List`, `.State`, `.Damage` und CVar `bcs.<Kurzname>.Debug`. Nicht in Shipping-Builds. Jedes Themen-Preset außer Leer bringt einen eigenen Debug-Baustein mit, der diesen ersetzt |

```mermaid
flowchart LR
    T((Timer<br/>ScanInterval)) --> S[ScanForTargets<br/>Actors mit TargetTag<br/>im ScanRadius]
    S --> L[(Targets)]
    L --> B[GetBestTarget<br/>nächstes Ziel]
    B --> A[UpdateAim<br/>im Tick]
    D{Mode == Active?} -- nein --> X[nicht ausrichten]
    D -- ja --> A
    O{IsOnline?} -- nein --> X
    O -- ja --> D
```

**Ideen für später:**

- *Ziele finden:* Zielauswahl nach Priorität statt Entfernung (Bedrohung, Tag-Gewichtung, zuletzt angegriffen), Sichtlinienprüfung, Overlap-Query oder Registry-Subsystem statt `GetAllActorsWithTag` für große Szenen, Filter nach Klasse oder Interface.
- *Ausrichten:* Nick-Limit (Pitch), getrennte Achsen für Drehkranz und Rohr, Vorhalt für bewegte Ziele, Rückkehr in Ruhelage ohne Ziel.
- *Entscheidung:* mehr als zwei Modi, Hysterese gegen Flackern, Kombination mehrerer Bedingungen (UND, ODER).
- *Werte lesen:* mehrere Quellen, Glättung von Werten, Timeout „Quelle weg“.
- *Allgemein:* Gameplay-Tags statt Actor-Tags, Speichern und Laden (SaveGame-Flags), Audio- und VFX-Hooks als Blueprint-Events, Gameplay Ability System als optionaler Anschluss.
