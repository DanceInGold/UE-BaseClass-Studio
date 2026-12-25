# 🗼 Turmsystem · Aufbau in Blender und Blueprint

← [Turmsystem](../README.md)

## In Blender

Jedes bewegliche Teil ist ein eigenes Objekt und wird ein eigenes Static Mesh. Drehpunkte und Effektstellen sind **Empties** als Kind des Meshes, auf dem sie sitzen, Name beginnt mit `SOCKET_`. Unreal importiert `SOCKET_Yaw` als Socket `Yaw`.

```mermaid
flowchart TD
    Base["SM_Sockel (fest)<br/>SOCKET_Yaw"] --> Ring["SM_Drehkranz<br/>SOCKET_Pitch, SOCKET_Eject"]
    Ring --> Cradle["SM_Wiege<br/>SOCKET_Recoil_L/R, SOCKET_Hatch, SOCKET_Camera"]
    Cradle --> BarrelL["SM_Rohr_L<br/>SOCKET_Muzzle_L"]
    Cradle --> BarrelR["SM_Rohr_R<br/>SOCKET_Muzzle_R"]
    Cradle --> Hatch["SM_Klappe"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Base,Ring,Cradle,BarrelL,BarrelR,Hatch s
```

| Regel | |
|---|---|
| Ausrichtung | Empty mit der Mündung nach vorn. Wie Unreal die Achsen nach dem Export sieht, stellt [`SocketAxes`](../../_gemeinsam/socket-achsen.md) ein (Standard Blender-Export: X oben, Z vorn). Dann passt überall *Auto*, sonst *Axis* und *Forward* pro Socket |
| Position | genau auf dem Drehpunkt bzw. an der Stelle des Effekts |
| Export | FBX mit *Empties*. Beim Import entstehen die Sockets |

## Im Blueprint

Die Turm-Meshes hängen als **Kinder unter der `TurretComponent`**, so verschachtelt wie in Blender. Die Auswahllisten zeigen nur diese Meshes, nicht den Rest des Schiffs.

```text
BP_Schiff
 ├─ SM_Rumpf                 (nicht in den Listen)
 └─ TurretComponent
     └─ SM_Sockel            SOCKET_Yaw
         └─ SM_Drehkranz     SOCKET_Pitch, SOCKET_Eject
             └─ SM_Wiege     SOCKET_Recoil_L, SOCKET_Recoil_R, SOCKET_Hatch, SOCKET_Camera
                 ├─ SM_Rohr_L   SOCKET_Muzzle_L
                 ├─ SM_Rohr_R   SOCKET_Muzzle_R
                 └─ SM_Klappe
```

| # | Schritt |
|:-:|---|
| 1 | `TurretComponent` dort ins Schiff hängen, wo der Turm sitzt |
| 2 | Meshes **unter** die Komponente ziehen und verschachteln, alle *Movable* |
| 3 | **Create Sockets From Meshes**: ein Eintrag pro Socket, Typ aus dem Namen geraten (`Yaw`, `Pitch`, `Hinge`/`Hatch`, `Recoil`, `Spin`, `Muzzle`, `Continuous`, `Eject`). `Camera…` geht an die [Kamera](kamera.md) |
| 4 | pro Eintrag **Typ** prüfen und **Moving Part** wählen, das Mesh, das sich dort bewegt |

Zur Laufzeit legt das Turmsystem an jedem beweglichen Socket einen unsichtbaren Drehpunkt an und hängt das Teil darunter. So dreht es sich genau um den Socket aus Blender, egal wo der Ursprung des Meshes liegt.

Die Meshes werden dabei [physikneutral](physik.md): kein Welding an den Rumpf, keine Simulation, Kollision nur für Abfragen.

## Socket-Typen

| Typ | Bewegliches Teil | Einstellungen |
|---|---|---|
| **Gierachse** | Drehkranz | `MinAngle`/`MaxAngle` (−180 und 180 = rundum), `Speed`, `Acceleration`, `MotorSound`, `Axis`, `Forward` |
| **Nickachse** | Wiege oder Rohr | wie Gierachse, positive Winkel = nach oben |
| **Scharnier** | Klappe, Luke | `ClosedAngle`, `OpenAngle`, `HingeSpeed`, `HingeEase`, `bStartOpen`, `bOpenWhileReloading`, beim Schuss öffnen: `bOpenOnFire` ([Ziele und Auslösen](ziele-und-ausloesen.md#klappe-beim-auslösen)) |
| **Rückstoß** | Rohr | `RecoilDistance` (cm), `RecoilTime`, `RecoilHoldTime`, `RecoilReturnTime`, `RecoilEaseOut`, `RecoilReturnEase`, `Axis` (Auto = nach hinten) |
| **Drehender Lauf** | Laufbündel | `SpinSpeed`, `SpinAcceleration`, `SpinDeceleration`, `SpinHoldTime`, `MotorSound`, `Axis` (Auto = nach vorn). Siehe [Drehender Lauf](drehender-lauf.md) |
| **Austrittspunkt** | – | `EffectActor` ([Effekte](effekte.md)), `Sound` |
| **Dauereffekt** | – | wie Austrittspunkt, aber ein Effekt über viele Auslösungen ([Dauereffekt](effekte.md#dauereffekt)) |
| **Auswurf** | – | `CasingMesh`: [Hülse](huelsen.md) pro Schuss, dazu optional Effekt und `Sound` |

> **Umstieg auf Version 5 von `tu_core`:** Standard für `SocketAxes` ist jetzt *Blender export*. Wer die Sockets in Unreal von Hand auf X vorn gedreht hat, stellt *Unreal* ein.

> **Umstieg von älteren Versionen:** Früher durften Turm-Meshes irgendwo im Schiff hängen. Jetzt müssen sie unter der `TurretComponent` hängen, sonst meldet das Log `is not attached below the turret component`. Mesh darunter ziehen, die Einträge bleiben gültig, solange der Name gleich bleibt.
