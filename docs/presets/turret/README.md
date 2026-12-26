# 🗼 Turmsystem

> Richtet bewegliche Teile (Drehkranz, Wiege, Rohre, Klappen) auf ein erfasstes Ziel aus und löst aus, mit Reichweite, Munition, Hitze, Sperrzonen und optionaler Kamera.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `turret` | Scene Component | `TurretComponent` | `Turret` | 🟡 | – |

🟡 Ausrichtung läuft auf jedem Rechner, das Ziel kommt aus dem Erfassungssystem. `Fire` vom Client braucht noch einen Server-RPC. Läuft ganz ohne Possession.

## Was es macht

- **Teile aus Blender:** jedes bewegliche Teil ein Static Mesh, Drehpunkte und Effektstellen als `SOCKET_…`-Empties. Eine Einstellung [Socket-Achsen](../_gemeinsam/socket-achsen.md) für alle Sockets, Standard Blender-Export.
- **Physikneutral:** die drehenden Teile bewegen das Schiff nie, siehe [Physik](details/physik.md).
- **Ausrichten:** Gier- und Nickachse mit Grenzen, Tempo und Beschleunigung, ohne Ziel zurück in die Ruhelage.
- **Nur erfasste Ziele:** nimmt ausschließlich Actors aus der Liste eines [Erfassungssystems](../detection/README.md).
- **Für Gegner:** ein Häkchen `bUsedByAI`, und die [KI für Schiffe](../ship_ai/README.md) benutzt den Turm. Siehe [Turm für die KI](details/ki.md).
- **Auslösen:** Feuerrate, Muster, Rückstoß, [drehende Läufe](details/drehender-lauf.md), Klappen, [Hülsen](details/huelsen.md) als Static Mesh am Auswurf, [Effekte](details/effekte.md) als Blueprint-Actors, auf Wunsch als [Dauereffekt](details/effekte.md#dauereffekt) über viele Auslösungen, Munition, Überhitzung.
- **Projektil und Trefferchance:** ein Mesh, ein Effekt (z. B. [Leuchtspur](details/projektil-und-trefferchance.md#leuchtspur-nur-ein-effekt)) oder beides fliegt zum Kontakt, Treffer oder Fehlschuss nur per Wahrscheinlichkeit (stehend, bewegt mit exponentiellem Abfall, besser mit jedem Schuss), Einschlag mit Effekt, Meldung ans Terminal. Siehe [Projektil und Trefferchance](details/projektil-und-trefferchance.md).
- **Reichweite:** einstellbare `MaxRange`, Ziele weiter weg ignoriert es oder verfolgt sie ohne auszulösen. Die Nickachse hebt sich im ballistischen Bogen, siehe [Reichweite](details/reichweite.md).
- **Sperrzonen:** Bereiche, in die es nicht zeigt oder in denen es nicht auslöst.
- **Kamera:** mit dem Baustein `cam` ein Bild für die [Kamerasicht](../terminal_content/details/kamerasicht.md).
- **Von Hand steuern:** mit `mouse_control` dreht und löst man mit der Maus aus der Kamerasicht aus, Grenzen und Sperrzonen gelten weiter.

## So funktioniert es

```mermaid
flowchart LR
    L["Liste des<br/>Erfassungssystems"] --> X{"Ziel von<br/>SetAimTarget<br/>in der Liste?"}
    X -- ja --> A[ausrichten]
    X -- nein --> F{"Auswahl folgen?<br/>bFollowDetectionSelection"}
    F -- ja --> A
    F -- nein --> R["nach ReturnToRestDelay<br/>zurück in Ruhelage"]
    A --> M{"in Reichweite?<br/>MaxRange"}
    M -- nein --> R
    M -- ja --> Z{Sperrzone?}
    Z -- frei --> Fire["Fire: Effekt, Rückstoß,<br/>Hülse, Projektil"]
    Fire --> P{"Trefferchance<br/>würfeln"}
    P -- Treffer --> H["Einschlag am Kontakt"]
    P -- Fehlschuss --> MS["fliegt daneben vorbei"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class L,X,F,R,M,Z,P,MS s
    class A,Fire,H go
```

Ziele, Sperrzonen und die ganze Auslöse-Kette: [Ziele und Auslösen](details/ziele-und-ausloesen.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((🗼 Turmsystem))
    det[📡 Erfassungssystem] -- "DetectedActors,<br/>SelectedTarget" --> me
    term[🖥️ Terminal] -- SetAimTarget --> me
    me -- "OnShotReport,<br/>Activations" --> term
    me -- "Kamerabild (cam)" --> cam[🪟 Kamerasicht]
    me -- "Ammo, Heat, HitChance …" --> val[🪟 Werteliste, Live-Status]
    me -. "Projektil, HitDamage" .-> hp[❤️ Lebenspunkte]
    pow[⚡ Energie] -. PowerDraw .-> me
    ai[🧠 Schiffs-KI] -. "TargetActor<br/>(bUsedByAI)" .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class det,term,cam,val partner
    class hp,pow,ai optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [📡 Erfassungssystem](../detection/README.md) | **Pflicht**: liefert die erlaubten Ziele und die Auswahl | `DetectionSource`, sonst eines unter dem Turm, sonst [alle am Actor](details/ziele-und-ausloesen.md#mehrere-erfassungssysteme-am-schiff) |
| [🖥️ Terminal](../terminal/README.md) | gibt einen Kontakt per `SetAimTarget`, bekommt jeden Treffer und Fehlschuss zurück (`OnShotReport`). Die [Aufgaben-Warteschlange](../terminal/details/aufgaben-warteschlange.md) löst per `Fire` aus und zählt `Activations` | `bAutoHandOver`, `TurretFilter`, `ShotReportEvent`, `bQueueTriggers` am Terminal |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | Kamerasicht zeigt das Bild, [Steuerung](../terminal_content/details/steuerung.md) richtet es mit der Maus aus, Werteliste und Live-Status die Werte | Baustein `cam`, `Source` = Name des Turms |
| [❤️ Lebenspunkte](../health/README.md) | Treffer mit Unreal-Punktschaden treffen Zonen | `HitDamage` (`tu_shot`) oder `ProjectileClass`, ohne beides `AIHitDamage`, wenn eine Seite zur [Gegner-KI](details/ki.md) gehört |
| [⚡ Energie](../power/README.md) | Last über die Systembasis | `PowerDraw` |
| [🧠 KI für Schiffe](../ship_ai/README.md) | gibt dem Turm eines Gegners das Ziel, er löst selbst aus. Ist das Schiff zerstört (`bDead`), steht der Turm still | `bUsedByAI` am Turm |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Teile, Sockets und Ausrichtung** `tu_core` | ✓ | `Sockets`, Knopf *Create Sockets From Meshes*, `SocketAxes`, `SetSocketAxes`, `bPhysicsNeutralParts`, `PartCollision`, `ApplyPartPhysics`, `SetAimTarget`, `ClearAimTarget`, `ReturnToRest`, `SetHingeOpen`, `PlayRecoil`, `SpinBarrels`, `GetSpinSpeed`, `PlaySocketEffect`, `StopEffects`, `GetRunningEffectCount`, `SetEffectFallsBack`, `bUsedByAI`, `SetUsedByAI`, `GetAISystem`, `IsAITargetInSight`, `IsShipDestroyed`, Event `OnAimTargetChanged` |
| **Auslösen** `tu_fire` | ✓ | `FireRate`, `FirePattern`, `bAutoFire`, `bRequireAim`, Projektil, Hülsen (`CasingMesh` pro Auswurf, `CasingClass`, `CasingEjectDelay`, `CasingCollisionDelay`, `MaxCasings`). `Fire`, `CanFire`, `GetFireBlockReason`, `GetActivationCount` (Ausgabe `Activations`), `EjectCasing`, `GetPendingEjectionCount`, `PlayFireHinges`, Event `OnFired` |
| **Projektil und Trefferchance** `tu_shot` | ✓ | `ProjectileMesh`, `ProjectileTrailEffect`, `ProjectileMeshEvery`, `ProjectileTrailEvery`, `ProjectileSpeed`, `HitChanceStationary`, `HitChanceMoving`, `SpeedFalloff`, `HitChanceGainPerShot`, `HitEffect`, `MissEffect`, `HitDamage`. `GetHitDamage`, `GetHitChance`, `ComputeHitChance`, `PlayImpactEffect`, `LogShots`, Events `OnShotResolved`, `OnShotReport` |
| **Munition und Nachladen** `tu_ammo` | ✓ | `MaxAmmo`, `ReloadTime`, `bAutoReload`, Sounds. `Reload` |
| **Überhitzung** `tu_heat` | | `HeatPerShot`, `CoolingRate`, `CooledBelow`, `OverheatedEffect`, Sounds |
| **Sperrzonen** `tu_zones` | ✓ | `BlockZones`, `ZoneMargin`, `IsFireBlocked` |
| **Reichweite** `tu_range` | ✓ | `MaxRange`, `RangeElevation`, `OutOfRangeMode`, `IsInRange`, `IsTargetInRange`, `GetRangeTo`, `GetElevationLift`, `GetLaunchSpeed`, `GetReach`, `LogRange` |
| **Debug und Konsolenbefehle** `tu_debug` | ✓ | Sockets mit Achsenkreuz, Achsgrenzen, Zonen, Reichweite, Ziellinie im Viewport. `LogTurret`, `LogSockets`, `LogSocketAxes`, `LogPartPhysics`, `LogEffects` |
| **Kamera für Terminal** `cam` | | allgemeiner Baustein, siehe [Kamera](details/kamera.md) |
| **Maussteuerung aus der Kamerasicht** `mouse_control` | | allgemeiner Baustein, schaltet `cam` mit ein. `MouseAxes` wählt Gier- und Nickachse, Linksklick löst aus, Rechtsklick zoomt. Siehe [Maussteuerung](../_gemeinsam/maussteuerung.md#mit-turmsystem) |

Gesperrt: *Auf Ziel ausrichten* und *Ziele finden*, das Turmsystem nimmt seine Ziele immer vom Erfassungssystem.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Sockets anlegen | Knopf **Create Sockets From Meshes** | *Turret › Sockets* |
| Sockets aus Blender richtig drehen | `SocketAxes` (Blender export: X oben, Z vorn), sonst *Unreal* oder *Custom* | *Sockets* |
| Turm soll das Schiff nie bewegen | `bPhysicsNeutralParts` (an), `PartCollision` (Query only) | *Turret › Physics* |
| Drehbereich und Tempo links/rechts | Socket *Gierachse*: `MinAngle`, `MaxAngle` (−180/180 = rundum), `Speed`, `Acceleration` | *Turret › Sockets* |
| Höhenbereich | Socket *Nickachse*, gleiche Felder, positiv = nach oben | *Turret › Sockets* |
| Rückstoß | Socket *Rückstoß*: `RecoilDistance`, `RecoilTime`, `RecoilHoldTime`, `RecoilReturnTime`, Glättung `RecoilEaseOut`, `RecoilReturnEase` (je 2) | *Turret › Sockets* |
| Lauf dreht sich beim Auslösen | Socket *Spinning barrel*: `Axis` (Auto = nach vorn), `SpinSpeed` (1800 °/s), `SpinAcceleration` (3600), `SpinDeceleration` (900), `SpinHoldTime` (1 s) | *Turret › Sockets* › *Spin* |
| Klappe | Socket *Scharnier*: `ClosedAngle`, `OpenAngle`, `HingeSpeed`, Glättung `HingeEase` (2), `bOpenWhileReloading` | *Turret › Sockets* |
| Klappe öffnet bei jedem Schuss | Socket *Scharnier*: `bOpenOnFire`, `FireOpenDelay` (0 s), `FireOpenTime` (0,1 s), `FireHoldTime` (0,3 s), `FireCloseTime` (0,3 s) | *Turret › Sockets* › *Hinge* |
| Effekt am Austrittspunkt | `EffectActor` (Blueprint), `Sound` | *Turret › Sockets* › *Effect* |
| ein Effekt läuft über viele Auslösungen durch | Socket *Continuous effect point*: `EffectActor`, `EffectActorLifeSpan` ab dem letzten Auslösen, `EffectLingerTime` | *Turret › Sockets* › *Effect* |
| Effekt läuft länger oder klingt länger aus, auch wenn der Turm weg ist | `EffectActorLifeSpan` (3 s), `EffectLingerTime` (2 s) | *Turret › Sockets* › *Effect* |
| nicht zu viele teure Effekte zugleich | `MaxEffectActors` (0 = unbegrenzt) | *Turret › Sockets* › *Effect* |
| Mündungseffekt löst sich vom Turm und fällt hinter dem Schiff zurück | `bEffectFallsBack`, `EffectHoldTime` (0,1 s), `EffectInheritSpeed` (1), `EffectSpeedLoss` (3 /s, exponentiell) | *Turret › Sockets* › *Effect* |
| welches Erfassungssystem | `DetectionSource` | *Turret › Target* |
| nicht der Auswahl folgen | `bFollowDetectionSelection` aus | *Turret › Target* |
| den Turm der Gegner-KI geben | `bUsedByAI` an | *Turret › AI* |
| Reichweite und Schaden für Gegner | `AIMinRange` (80000 cm), `AIHitDamage` (5, gilt nur bei `HitDamage` 0) | *Turret › AI* |
| schneller zurück in Ruhelage | `ReturnToRestDelay` (2 s) | *Turret › Target* |
| Hülsen auswerfen | Socket *Ejection point*: `CasingMesh`. `CasingEjectDelay` (0 s), `CasingCollisionDelay` (0,15 s), `MaxCasings` (40) | *Turret › Sockets*, *Turret › Ejection* |
| Feuerrate und Muster | `FireRate` (2/s), `FirePattern` (abwechselnd pro Socket, alle zugleich). Einträge auf einem Socket lösen zusammen aus | *Turret › Fire* |
| mit der Maus steuern, Klicks belegen | `MouseAxes`, `LeftMouseAction` (*Fire*), `RightMouseAction` (*Largest zoom while held*) | *Mouse Control* |
| selbst auslösen | `bAutoFire` an | *Turret › Fire* |
| Mesh fliegt zum Kontakt | `ProjectileMesh`, `ProjectileScale`, `ProjectileRotation`, `ProjectileTrailEffect`, `ProjectileSpeed` (20000 cm/s) | *Turret › Projectile* |
| nur ein Effekt fliegt zum Kontakt, z. B. Niagara-Ribbon | `ProjectileTrailEffect`, `ProjectileMesh` leer | *Turret › Projectile* |
| Mesh oder Effekt nicht bei jedem Schuss | `ProjectileMeshEvery` (1), `ProjectileTrailEvery` (1), 2 = jeder zweite | *Turret › Projectile* |
| Trefferchance stehend / bewegt | `HitChanceStationary` (0,9), `HitChanceMoving` (0,6), `StationarySpeed` (50 cm/s) | *Turret › Hit Chance* |
| schnelle Kontakte schwerer treffen | `SpeedFalloff` (1, exponentiell), `FalloffSpeed` (2000 cm/s) | *Turret › Hit Chance* |
| besser mit jedem Schuss auf denselben Kontakt | `HitChanceGainPerShot` (0,1), `MaxHitChance` (0,95) | *Turret › Hit Chance* |
| Einschlag und Fehlschuss | `HitEffect`, `MissEffect` (`EffectActor`, `EffectActorLifeSpan`, `EffectLingerTime`), `HitSpread` (0,3), `MissDistanceMin` (100 cm), `MissDistanceMax` (600 cm), `MissFlyOn` (5000 cm), `HitDamage` (0) | *Turret › Impact* |
| Magazin und Nachladen | `MaxAmmo` (30), `ReloadTime` (3 s), `bAutoReload` | *Turret › Ammo* |
| Hitze | `HeatPerShot` (0,08), `CoolingRate` (0,25), `CooledBelow` (0,3), `OverheatedEffect` | *Turret › Heat* |
| maximale Reichweite | `MaxRange` (10000 cm, 0 = unbegrenzt) | *Turret › Range* |
| Nickachse an Entfernung anpassen | `RangeElevation`: *Ballistic* (Standard, Bogen) oder *Direct* | *Turret › Range* |
| Ziel außer Reichweite | `OutOfRangeMode`: *Ignore* (Ruhelage) oder *Track* (verfolgen, nicht auslösen) | *Turret › Range* |
| Bereich sperren (z. B. Brücke) | `BlockZones`: `YawFrom`, `YawTo`, `PitchFrom`, `PitchTo`, Modus | *Turret › Zones* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.List` | Ziel, Winkel, ausgerichtet, Ruhelage, Zustand, Munition, Hitze, Sperrgrund |
| `bcs.Turret.Sockets` | Meshes unter der Komponente, jeder Socket mit Typ, Effekt, Drehtempo, gefunden ja/nein |
| `bcs.Turret.SocketAxes [Blender\|Unreal\|Custom]` | Socket-Achsen loggen oder umschalten, pro Socket vorn und oben auf dem Mesh |
| `bcs.Turret.Physics [neutral]` | pro Turm-Mesh welded, simuliert, Kollision, Masse des Schiffs / sofort physikneutral |
| `bcs.Turret.Targets` | welche Erfassungssysteme, wessen Auswahl zählt, welche Actors erlaubt |
| `bcs.Turret.AI <0\|1>` | Turm im Spiel der KI geben oder wieder nehmen |
| `bcs.Turret.Aim <Name>` / `.AimClear` / `.Rest` | auf erfassten Actor ausrichten / frei, sofort Ruhelage |
| `bcs.Turret.Fire` / `.Reload` | einmal auslösen (sonst der Grund) / nachladen |
| `bcs.Turret.Mouse on\|off\|log\|left\|right\|rest` | mit `mouse_control`: von Hand steuern ohne Terminal, `Mouse move 20 5` bewegt den Zeiger um Grad |
| `bcs.Turret.Hinge <Socket> <0\|1>` / `.Recoil` | Klappe / Rückstoß testen |
| `bcs.Turret.HingeFire <Socket\|all>` | Klappen mit `bOpenOnFire` öffnen und schließen wie beim Schuss |
| `bcs.Turret.Spin [Socket\|all] [Sekunden]` | Läufe drehen, ohne auszulösen, `0` lässt sie auslaufen |
| `bcs.Turret.Shots` | Trefferchance des nächsten Schusses, Tempo des Ziels, Schüsse darauf, Treffer, Fehlschüsse, im Flug |
| `bcs.Turret.ShotEvery <mesh\|effect\|all> <N>` | Mesh oder Effekt nur bei jedem N-ten Schuss zeigen |
| `bcs.Turret.Chance <0..1\|off>` | Trefferchance für Tests festsetzen / Regel wieder an |
| `bcs.Turret.Impact <hit\|miss>` | `HitEffect` am Ziel / `MissEffect` daneben, ohne auszulösen |
| `bcs.Turret.Effect <Socket\|all>` | Effekt und Sound abspielen, ohne auszulösen |
| `bcs.Turret.FallBack <on\|off\|log> [Socket\|all]` | Zurückfallen der Effekte umschalten, Werte zeigen |
| `bcs.Turret.Effects` | pro Austrittspunkt und Auswurf: ausgelöst, gestartet, verpasst, gerade in der Welt, Zeiten, beim Dauereffekt ob er läuft und wie lange noch. Nennt auch Effekte aus alten Versionen |
| `bcs.Turret.StopEffects` | laufende Effekte an den Sockets stoppen, sie klingen aus |
| `bcs.Turret.Eject <Socket\|all>` | Hülse auswerfen, ohne auszulösen |
| `bcs.Turret.Range [cm\|arc\|direct\|ignore\|track]` | Reichweite setzen oder umschalten, dann pro erfasstem Actor Entfernung, in Reichweite, Winkel |
| `bcs.Turret.Camera <on\|off\|show\|hide\|log\|state>` | Kamera (mit `cam`), `state` prüft die Pixel des Bilds |
| `bcs.Turret.Debug 1` | Sockets mit Achsenkreuz (rot vorn, grün rechts, blau oben), Achsgrenzen (cyan Gier, gelb Nick), Austrittspunkte rot, laufender Dauereffekt magenta, Auswurf orange, Achse des drehenden Laufs (orange, solange er dreht), Sperrzonen, Reichweitenkreis und Flugbogen, Ziellinie, Projektile im Flug (grün Treffer, rot Fehlschuss) und Chance über dem Ziel |

Jeder Befehl nimmt am Ende `[Filter]`. Pro Instanz `bDrawDebug`, aus Blueprints `LogTurret()`, `LogRange()` und `LogShots()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Aufbau in Blender und Blueprint](details/aufbau.md) | Empties, Hierarchie, Socket-Typen, Umstieg von älteren Versionen |
| [Socket-Achsen](../_gemeinsam/socket-achsen.md) | Blender-Export, Unreal oder eigene Achsen, gilt für alle Sockets und die Kamera |
| [Physik](details/physik.md) | warum der Turm das Schiff nicht bewegt, Einstellungen, Lösung im Editor |
| [Ziele und Auslösen](details/ziele-und-ausloesen.md) | Zielregeln, Sperrzonen, Auslöse-Kette, Rückstoß pro Rohr |
| [Drehender Lauf](details/drehender-lauf.md) | Achse, Tempo, Hoch- und Auslaufen, Aufbau mit Rückstoß |
| [Projektil und Trefferchance](details/projektil-und-trefferchance.md) | Mesh zum Kontakt, Wahrscheinlichkeit, Einschlag, Meldung ans Terminal |
| [Reichweite](details/reichweite.md) | `MaxRange`, Nickachse im ballistischen Bogen, Ziel außer Reichweite, Mündungsgeschwindigkeit |
| [Turm für die KI](details/ki.md) | ein Häkchen am Gegner, Schaden, Reichweite, Prüfliste |
| [Hülsen am Auswurf](details/huelsen.md) | Static Mesh pro Auswurf, erst ohne Kollision, dann aufs Deck |
| [Effekte](details/effekte.md) | Blueprint-Actor an Mündung und Auswurf, Laufzeit, Dauereffekt, Zurückfallen |
| [Kamera](details/kamera.md) | `SOCKET_Camera`, Gizmo im Viewport, Kamerasicht im Terminal |
| [Fehlersuche](details/fehlersuche.md) | typische Fehler und wie man sie findet |
