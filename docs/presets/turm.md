# Preset: Turmsystem

Ausrichtbare Turmsysteme aus getrennten Teilen: Drehkranz, Wiege, Rohre, Klappen. Jedes Teil, das sich unabhängig bewegt, ist ein eigenes Static Mesh. Wo es sich dreht, öffnet, zurückgleitet oder wo ein Effekt entsteht, legst du in Blender mit Empties fest. Das Turmsystem richtet sich **nur auf Ziele aus der Liste des [Erfassungssystems](erfassung.md)** aus und fährt ohne Ziel in die Ruhelage zurück.

- **Standard-Grundtyp:** Scene Component
- **Standard an:** Zustand, Energie, Teile/Sockets/Ausrichtung, Auslösen, Munition, Sperrzonen, Debug
- **Braucht in der `.Build.cs`:** `Niagara` (Effekte an den Sockets). Volumen- und Actor-Effekte brauchen kein weiteres Modul.
- **Multiplayer:** 🟡 eingeschränkt. Ausrichtung und Bewegung laufen auf jedem Rechner selbst, das Ziel kommt aus dem Erfassungssystem. `Fire` vom Client braucht einen Server-RPC, den es noch nicht als Baustein gibt.
- **Ohne Possession:** läuft komplett. Das Turmsystem fragt nie nach Controller oder Spieler.

## Funktionen

| Baustein | Std. | Benötigt | Wichtigste Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Teile, Sockets und Ausrichtung** `tu_core` | ✓ | | `Sockets` (Liste, pro Socket Typ und Einstellungen), `bFollowDetectionSelection`, `DetectionSource`, `ReturnToRestDelay`, `AimTolerance` | `SetAimTarget`, `ClearAimTarget`, `ReturnToRest`, `IsTargetAllowed`, `GetAllowedTargets`, `IsAimedAtTarget`, `IsAtRest`, `GetYaw`, `GetPitch`, `SetHingeOpen`, `PlayRecoil`, `PlaySocketEffect`, Button *Create Sockets From Meshes*, Event `OnAimTargetChanged` | `AimTarget`, `bAimed`, `bAtRest`, `Yaw`, `Pitch` |
| **Auslösen** `tu_fire` | ✓ | Grundgerüst | `FireRate`, `FirePattern` (abwechselnd, alle zugleich), `bAutoFire`, `bRequireAim`, `ProjectileClass`, `Spread`, `CasingClass`, `CasingSpeed`, `CasingSpread`, `CasingLifeSpan` | `Fire`, `CanFire`, `GetFireBlockReason`, Event `OnFired(EffectPoint, PointTransform)` | |
| **Munition und Nachladen** `tu_ammo` | ✓ | Auslösen | `MaxAmmo`, `Ammo`, `ReloadTime`, `bAutoReload`, `ReloadSound`, `ReloadedSound`, `EmptySound` | `Reload`, `ConsumeAmmo` | `Ammo`, `AmmoRatio`, `bReloading` |
| **Überhitzung** `tu_heat` | | Auslösen | `HeatPerShot`, `CoolingRate`, `CooledBelow`, `OverheatEffect`, `OverheatSound`, `CooledSound` | `AddHeat` | `Heat`, `bOverheated` |
| **Sperrzonen** `tu_zones` | ✓ | Grundgerüst | `BlockZones` (Liste), `ZoneMargin` | `IsFireBlocked` | |
| **Debug und Konsolenbefehle** `tu_debug` | ✓ | Grundgerüst | `bDrawDebug` | `LogTurret`, `LogSockets`, Konsolenbefehle | |

Die allgemeinen Bausteine *Auf Ziel ausrichten* und *Ziele finden* sind im Turmsystem gesperrt. Es nimmt seine Ziele immer vom Erfassungssystem.

## Aufbau in Blender

Jedes bewegliche Teil wird ein eigenes Objekt und beim Export ein eigenes Static Mesh. Die Sockets legst du als **Empties** an, die Kinder des Meshes sind, auf dem sie sitzen. Der Name beginnt mit `SOCKET_`. Unreal importiert `SOCKET_Yaw` als Socket `Yaw` am Mesh.

```mermaid
flowchart TD
    Base["SM_Sockel (fest)<br/>SOCKET_Yaw"] --> Ring["SM_Drehkranz<br/>SOCKET_Pitch"]
    Ring --> Cradle["SM_Wiege<br/>SOCKET_Recoil_L, SOCKET_Recoil_R, SOCKET_Hatch"]
    Cradle --> BarrelL["SM_Rohr_L<br/>SOCKET_Muzzle_L"]
    Cradle --> BarrelR["SM_Rohr_R<br/>SOCKET_Muzzle_R"]
    Cradle --> Hatch["SM_Klappe"]
    Ring --> Eject["SOCKET_Eject (am Drehkranz)"]
```

- **Ausrichtung der Empties:** X zeigt nach vorn (Mündung), Z nach oben. Dann passt überall *Auto*. Zeigt ein Empty anders, stellst du *Axis* und *Forward* pro Socket ein.
- **Position:** Das Empty sitzt genau auf dem Drehpunkt (Gier, Nick, Scharnier) bzw. an der Stelle des Effekts (Mündung, Auswurf).
- **Export:** FBX mit *Empties* einschließen. Beim Import in Unreal entstehen die Sockets automatisch.

## Im Blueprint einrichten

Die Turm-Meshes hängen als **Kinder unter der `TurretComponent`**. Die Auswahllisten für Socket und bewegliches Teil zeigen nur diese Meshes und ihre Sockets, nicht die übrigen Meshes des Schiffs.

```text
BP_Schiff
 ├─ SM_Rumpf                 (nicht in den Listen)
 └─ TurretComponent
     └─ SM_Sockel            SOCKET_Yaw
         └─ SM_Drehkranz     SOCKET_Pitch, SOCKET_Eject
             └─ SM_Wiege     SOCKET_Recoil_L, SOCKET_Recoil_R, SOCKET_Hatch
                 ├─ SM_Rohr_L   SOCKET_Muzzle_L
                 ├─ SM_Rohr_R   SOCKET_Muzzle_R
                 └─ SM_Klappe
```

1. Die `TurretComponent` dort ins Schiff hängen, wo der Turm sitzt.
2. Die Meshes **unter** die `TurretComponent` ziehen und so verschachteln wie in Blender: `SM_Sockel` direkt darunter, `SM_Drehkranz` unter `SM_Sockel`, `SM_Wiege` unter `SM_Drehkranz` und so weiter. Alle auf *Movable*. Auch tiefer verschachtelte Meshes zählen.
3. In den Details der Komponente **Create Sockets From Meshes** drücken. Für jeden Socket der Meshes unter dem Turm entsteht ein Eintrag, der Typ wird aus dem Namen geraten (`Yaw`, `Pitch`, `Hinge`/`Hatch`, `Recoil`, `Muzzle`, `Eject`). Sockets, deren Name mit `Camera` beginnt, gehören der Kamera und bekommen keinen Eintrag (siehe [Kamera](#kamera)). Findet die Komponente keine, steht im Output Log, dass die Meshes nicht darunter hängen.
4. Pro Eintrag den **Typ** prüfen und das **bewegliche Teil** (*Moving Part*) wählen, also das Mesh, das sich an diesem Socket bewegt.

> **Umstieg von früheren Versionen:** Bisher zeigten die Listen alle Meshes des Schiffs, und die Turm-Meshes durften irgendwo hängen. Jetzt müssen sie unter der `TurretComponent` hängen. Ein Eintrag mit einem Mesh außerhalb meldet beim Start im Output Log `is not attached below the turret component`. Mesh unter die Komponente ziehen, die Einträge bleiben gültig, solange der Mesh-Name gleich bleibt.

| Socket-Typ | Bewegliches Teil | Einstellungen |
|---|---|---|
| **Gierachse** (links/rechts) | Drehkranz | `MinAngle`/`MaxAngle` (−180 und 180 = rundum), `Speed`, `Acceleration`, `MotorSound`, `Axis`, `Forward` |
| **Nickachse** (hoch/runter) | Wiege oder Rohr | wie Gierachse, positive Winkel = nach oben |
| **Scharnier** | Klappe, Luke | `ClosedAngle`, `OpenAngle`, `HingeSpeed`, `bStartOpen`, `bOpenWhileReloading` |
| **Rückstoß** | Rohr | `RecoilDistance` (cm), `RecoilTime`, `RecoilHoldTime`, `RecoilReturnTime`, `Axis` (Auto = −X, also nach hinten) |
| **Austrittspunkt** | – | `EffectType` und der passende Effekt (siehe unten), `Sound` |
| **Auswurf** | – | wie Austrittspunkt. Dazu an der Komponente `CasingClass` usw. |

Zur Laufzeit legt das Turmsystem an jedem beweglichen Socket einen unsichtbaren Drehpunkt an und hängt das Teil darunter. So dreht sich das Teil genau um den Socket aus Blender, egal wo der Ursprung des Meshes liegt. Ein Socket kann am beweglichen Teil selbst oder am Teil darunter sitzen.

## Kamera

Mit dem allgemeinen Baustein **Kamera für Terminal** `cam` (in der App unter *Allgemeine Bausteine*, Standard aus) bekommt das Turmsystem eine Kamera, die jedes Terminal im Inhalt [Kamerasicht](terminal.md#kamerasicht) zeigt.

- **In Blender** ein Empty `SOCKET_Camera` als Kind der Wiege oder eines Rohrs anlegen, X nach vorn, Z nach oben. Mehrere Kameras: `SOCKET_Camera_Front` usw. Weil die Wiege zur Laufzeit unter ihrem Drehpunkt hängt, schwenkt die Kamera mit.
- **Create Sockets From Meshes** legt für `Camera…` keinen Socket-Eintrag an, sondern trägt Mesh und Socket in `CameraMesh` und `CameraSocket` ein. Leer lassen geht auch: Dann nimmt die Kamera beim Start den ersten Socket `Camera…`, zuerst am Mesh, an dem die Komponente hängt, dann an den Meshes darunter.
- **Feinjustieren** mit `CameraOffset`, am einfachsten im Viewport: Mit dem Plugin BaseClass Studio zeichnet der Editor bei ausgewähltem Actor den Blickkegel jeder Kamera (hellblau, grau wenn aus). Ein Klick auf den Kegel setzt den Gizmo an die Kamera, `W` verschiebt, `E` dreht, mit lokalem Koordinatensystem entlang der Blickrichtung. Das ändert nur `CameraOffset` relativ zum Socket, ein Zug ist ein Schritt für *Rückgängig*. Geht im Level und im Blueprint-Editor, nicht bei Actor-Klassen mit Kamera, dort bleibt das Details-Panel.
- **Testen:** `bcs.Turret.Camera show` legt das Bild klein oben rechts auf den Bildschirm, auch ohne Terminal. `bcs.Turret.Debug 1` zeichnet zusätzlich den Blickkegel (grün, solange sie aufnimmt). `bcs.Turret.Camera log` nennt Mesh, Socket, Betrachter, Auflösung und Rate.

Ohne Zustand *Online* (Baustein Zustand) liefert die Kamera kein Bild.

## Effekte: Niagara, Volumen (VDB) oder Actor

Jeder Austrittspunkt und jeder Auswurf hat ein Dropdown **`EffectType`**. Je nach Wahl zeigt der Eintrag nur die passenden Felder.

| Effektart | Wofür | Felder |
|---|---|---|
| **Niagara system** (Standard) | Mündungsfeuer, Funken, Rauch als Partikel | `Effect` |
| **Volume (VDB as Sparse Volume Texture)** | Gebackene Volumen-Simulation aus Houdini, EmberGen, Blender usw. als `.vdb`-Sequenz, z. B. Mündungsrauch oder Feuerball | `VolumeMaterial`, `VolumeFrameRate`, `VolumeStartFrame`, `VolumeEndFrame`, `VolumeDuration`, `bVolumeLoop`, `VolumeTransform` |
| **Actor** | Jede andere gebackene Simulation, z. B. ein Blueprint mit *Geometry Cache* (Alembic), ein Flipbook oder eine Kombination | `EffectActor`, `bAttachEffectActor`, `EffectActorLifeSpan` |
| **No effect (sound only)** | nur der Sound | – |

`Sound` spielt bei jeder Effektart.

**Volumen einrichten (UE 5.8):**

1. Die `.vdb`-Sequenz in den Content Browser ziehen. Unreal legt eine *Sparse Volume Texture* (animiert) an.
2. Ein Material mit *Material Domain* = **Volume** anlegen. Darin einen *Sparse Volume Texture Sample*-Knoten mit der Textur, Dichte nach *Extinction*, Farbe nach *Albedo* bzw. *Emissive*. Eine Vorlage ist das Material, das Unreal beim Ziehen der Textur in die Szene anlegt (*Heterogeneous Volume*).
3. Am Socket `EffectType` = *Volume*, `VolumeMaterial` = dieses Material. `VolumeEndFrame` auf die letzte Frame-Nummer der Sequenz, `VolumeFrameRate` auf die Bildrate der Simulation.
4. `VolumeTransform` verschiebt, dreht und skaliert das Volumen relativ zum Socket, falls die Simulation nicht am Ursprung beginnt.

Zur Laufzeit legt das Turmsystem pro Socket beim ersten Auslösen einen *Heterogeneous Volume Component* an und spielt die Frames ab. Bei jeder Auslösung beginnt es von vorn. Nach `VolumeDuration` Sekunden (0 = einmal vom Start- bis zum End-Frame) wird das Volumen wieder ausgeblendet. Der Component wird über seinen Namen gefunden und seine Felder per Reflection gesetzt, darum braucht das Modul keine zusätzliche Abhängigkeit. Gibt es ihn in der Engine nicht, steht das im Output Log.

**Actor einrichten:** Einen Blueprint-Actor anlegen, der seinen Effekt bei *BeginPlay* abspielt, z. B. einen *Geometry Cache Component* mit *Auto Play* oder einen *Heterogeneous Volume Component* mit eigener Logik. Das Turmsystem spawnt ihn am Socket, hängt ihn standardmäßig daran (`bAttachEffectActor`) und entfernt ihn nach `EffectActorLifeSpan` Sekunden.

> Der Effekt bei Überhitzung (`OverheatEffect`, Baustein *Überhitzung*) ist weiter ein Niagara-System.

**Rückstoß und Rohre:** Ein Rückstoß gehört zu den Austrittspunkten, die auf seinem Rohr liegen. Bei *abwechselnd* gleitet also nur das Rohr zurück, das gerade auslöst. Ein Rückstoß ohne Austrittspunkt auf seinem Rohr spielt bei jeder Auslösung.

## Ziele: nur aus dem Erfassungssystem

```mermaid
flowchart TD
    A[Tick] --> L["Liste des Erfassungssystems lesen<br/>(DetectedActors[].Actor)"]
    L --> X{"Ziel von SetAimTarget<br/>noch in der Liste?"}
    X -- nein --> R[Ziel verwerfen]
    X -- ja --> T[auf dieses Ziel ausrichten]
    R --> F{"bFollowDetectionSelection<br/>und Auswahl in der Liste?"}
    F -- ja --> S[auf die Auswahl ausrichten]
    F -- nein --> W{"länger als ReturnToRestDelay<br/>ohne Ziel?"}
    W -- ja --> Rest[zurück in die Ruhelage]
```

- **Welches Erfassungssystem:** `DetectionSource`, wenn gesetzt. Sonst eines, das **unter dem Turmsystem hängt** (ein eigener Sensor am Turm), sonst das erste am Actor. Hat der Turm ein eigenes, zählt nur dessen Liste.
- **`SetAimTarget`** nimmt nur Actors aus dieser Liste an und gibt sonst `false` zurück. Das Terminal zählt eine Ablehnung nicht als Übergabe.
- **`ClearAimTarget`** (auch `ReturnToRest` und `bcs.Turret.AimClear`) fährt **sofort** in die Ruhelage und bleibt dort, bis ein neues Ziel kommt oder das Erfassungssystem etwas anderes auswählt.
- Die **Ruhelage** ist die Stellung der Teile im Blueprint.
- **Offline** (Baustein Zustand) bewegt sich nichts.

## Sperrzonen

Eine Sperrzone ist ein Bereich aus Gier (`YawFrom` im Uhrzeigersinn bis `YawTo`) und Nick (`PitchFrom` bis `PitchTo`), gemessen an der Ruhelage. Typisch: die Brücke hinter dem Turm.

| Modus | Wirkung |
|---|---|
| **Kein Auslösen** | Das Turmsystem darf hindurchschwenken, löst dort aber nicht aus. |
| **Keine Ausrichtung** | Das Turmsystem zeigt nie hinein. Liegt das Ziel in der Zone, hebt es sich über die Zone, wenn die Nickachse das kann, sonst bleibt es an der nächsten Kante. Liegt die Zone auf dem Weg, hebt es sich erst darüber, nimmt sonst bei einem Rundum-Turm den anderen Weg herum oder wartet an der Kante. |

Mit `bcs.Turret.Debug 1` siehst du die Zonenkanten als Linien im Viewport (rot = keine Ausrichtung, orange = kein Auslösen).

## Auslösen

```mermaid
flowchart TD
    F["Fire()"] --> R{Feuerrate}
    R -- zu früh --> X[nein]
    R -- ok --> O{online?}
    O -- nein --> X
    O -- ja --> A{"Munition da, nicht am Nachladen?"}
    A -- nein --> X
    A -- ja --> H{nicht überhitzt?}
    H -- nein --> X
    H -- ja --> Z{nicht in einer Sperrzone?}
    Z -- nein --> X
    Z -- ja --> Aim{"bRequireAim: ausgerichtet?"}
    Aim -- nein --> X
    Aim -- ja --> Y["Effekt und Sound am Austrittspunkt,<br/>Rückstoß, Hülse am Auswurf,<br/>Projektil, OnFired"]
```

`GetFireBlockReason` und `bcs.Turret.Fire` nennen den Grund, warum nicht ausgelöst wurde. Mit `bAutoFire` löst das Turmsystem selbst aus, sobald es ausgerichtet ist.

## Zur Laufzeit testen

`<Kurzname>` ist der Klassenname ohne `Component`, bei `TurretComponent` also `Turret`. Jeder Befehl nimmt am Ende einen optionalen Filter auf den Actor-Namen.

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.Debug 1` | Sockets, Achsgrenzen (cyan Gier, gelb Nick), Blickrichtung, Austrittspunkte (rot), Auswurf (orange), Sperrzonen und Linie zum Ziel |
| `bcs.Turret.List` | Ziel, Winkel, ausgerichtet, Ruhelage, Zustand, Munition, Hitze, Grund für Auslösesperre |
| `bcs.Turret.Sockets` | Erst die Meshes unter der Komponente mit Anzahl ihrer Sockets, dann jeder Socket-Eintrag mit Typ, Effektart und ob Mesh, Socket und bewegliches Teil gefunden wurden |
| `bcs.Turret.Targets` | Welches Erfassungssystem genutzt wird und welche Actors erlaubt sind |
| `bcs.Turret.Aim <Name>` | Ausrichten auf einen **erfassten** Actor, dessen Name `<Name>` enthält. Andere werden abgelehnt |
| `bcs.Turret.AimClear` / `bcs.Turret.Rest` | Ziel frei, sofort zurück in die Ruhelage |
| `bcs.Turret.Fire` | Einmal auslösen, sonst der Grund |
| `bcs.Turret.Reload` | Nachladen |
| `bcs.Turret.Hinge <Socket> <0\|1>` | Scharnier schließen oder öffnen |
| `bcs.Turret.Recoil` | Rückstoß aller Rohre einmal abspielen, ohne auszulösen |
| `bcs.Turret.Camera <on\|off\|show\|hide\|log>` | Nur mit dem Baustein Kamera: Kamera an oder aus, Bild klein auf den Bildschirm legen oder wieder weg, Zustand loggen |
| `bcs.Turret.Effect <Socket\|all>` | Effekt und Sound eines Austrittspunkts oder Auswurfs (oder aller) abspielen, ohne auszulösen. Gut zum Prüfen von Volumen und Actors |

## Typische Fehler

| Problem | Ursache und Abhilfe |
|---|---|
| Dropdown für Socket oder bewegliches Teil leer | Die Meshes hängen nicht unter der `TurretComponent`. Darunter ziehen, dann den Blueprint kompilieren |
| Log: `is not attached below the turret component` | Ein Eintrag nennt ein Mesh, das woanders im Schiff hängt. Unter die Komponente ziehen |
| `bcs.Turret.Sockets` zeigt `socket found 0` | Socket-Name falsch oder die Empties wurden nicht mit exportiert. Im Static-Mesh-Editor unter *Socket Manager* nachsehen |
| `pivot 0` bei einer Achse | Kein bewegliches Teil gewählt, oder das Teil ist die Root-Komponente des Actors. Das Teil unter eine andere Komponente hängen |
| Dreht sich falsch herum oder um die falsche Achse | Empty in Blender anders ausgerichtet als X vorn, Z oben. *Axis* und *Forward* am Socket einstellen |
| `bcs.Turret.Aim` lehnt ab | Der Actor ist nicht in der Liste des Erfassungssystems. `bcs.Turret.Targets` zeigt die erlaubten |
| Keine Effekte | `EffectType` passt nicht zum gefüllten Feld, `Effect` am Austrittspunkt leer, oder `Niagara` fehlt in der `.Build.cs` (dann baut das Projekt gar nicht). `bcs.Turret.Effect all` spielt alle Effekte zum Prüfen ab |
| Volumen unsichtbar | Material nicht in *Material Domain* Volume, `VolumeEndFrame` kleiner als `VolumeStartFrame` (dann sofort wieder aus), oder das Volumen ist zu klein bzw. liegt woanders: `VolumeTransform` prüfen. Log `has no HeterogeneousVolumeComponent` oder `has no float field`: Engine-Version passt nicht |
