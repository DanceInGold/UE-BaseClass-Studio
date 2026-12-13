# Socket-Achsen

← [Presets](../README.md) · [Bausteine](bausteine.md)

Eine Einstellung pro Klasse sagt, welche Achse eines Sockets **vorn** und welche **oben** ist. Sie gilt für alle Sockets der Klasse: Turmsystem (`tu_core`) und Kamera (`cam`).

```mermaid
flowchart LR
    B["Blender<br/>Empty SOCKET_…"] -- "FBX-Export" --> U["Unreal-Socket<br/>X zeigt nach oben"]
    U --> S{"SocketAxes"}
    S -- "Blender-Export<br/>(Standard)" --> F["vorn = Socket-Z<br/>oben = Socket-X"]
    S -- Unreal --> G["vorn = Socket-X<br/>oben = Socket-Z"]
    S -- Custom --> H["SocketForwardAxis<br/>SocketUpAxis"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class B,U,G,H s
    class S,F go
```

## Auswahl

| `SocketAxes` | vorn | oben | Wann |
|---|---|---|---|
| **Blender export** (Standard) | Socket-Z | Socket-X | Empties aus Blender per FBX, im Socket Manager zeigt X nach oben |
| **Unreal** | Socket-X | Socket-Z | Sockets in Unreal angelegt oder schon passend gedreht. Verhalten bis Version 4 von `tu_core` |
| **Custom** | `SocketForwardAxis` | `SocketUpAxis` | jede andere Drehung, z. B. vorn = −X |

Was davon abhängt:

| Wo | Was |
|---|---|
| Turmsystem | *Auto*-Achsen (Gier = oben, Nick und Scharnier = rechts, Rückstoß = hinten), *Forward*, Effekte, Projektile, Hülsen |
| Kamera | Blickrichtung am Socket, vor `CameraOffset` |

*Axis* und *Forward*, die am einzelnen Turm-Socket ausdrücklich gesetzt sind, bleiben Achsen des Sockets und werden nicht umgerechnet.

## Wo einstellen

| Wo | Einstellung |
|---|---|
| App, Baustein `tu_core` oder `cam` | **Socket-Achsen (gilt für alle Sockets)**, bei *Eigene Achsen* zwei weitere Dropdowns |
| Details-Panel | `SocketAxes`, `SocketForwardAxis`, `SocketUpAxis` in *Sockets* |
| Laufzeit | `SetSocketAxes(NewAxes)`, `GetSocketAxesRotation()` |

Hat eine Klasse Turmsystem **und** Kamera, gibt es die Einstellung nur einmal, der Wert aus `tu_core` gilt.

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.<Kurzname>.SocketAxes` | Einstellung loggen, pro Socket: wohin vorn und oben auf dem Mesh zeigen |
| `bcs.<Kurzname>.SocketAxes Blender\|Unreal\|Custom` | zur Laufzeit umschalten und loggen |
| `bcs.<Kurzname>.Debug 1` | Turmsystem: Achsenkreuz an jedem Socket, **rot vorn**, grün rechts, **blau oben** |
| `LogSocketAxes()` | dasselbe aus Blueprints |

Rot zeigt nicht entlang des Rohrs? Andere Einstellung probieren, bis es passt, dann im Blueprint übernehmen. Alles in `#if !UE_BUILD_SHIPPING`.
