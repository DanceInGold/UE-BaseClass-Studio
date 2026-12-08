# Preset: Waffe

Geschütze, Raketenwerfer, Strahlenwaffen. Fokus auf Zustand und Bedingungen. Das eigentliche Projektil oder der Trace kommt über das Blueprint-Event `OnFired`.

- **Standard-Grundtyp:** Scene Component (dreht sich auf einem Mount)
- **Empfohlene Bausteine:** Ziele mit Tag finden, Auf Ziel ausrichten
- **Multiplayer:** 🟡 eingeschränkt. Munition, Hitze und Nachladen werden repliziert und auf dem Server geprüft. `Fire` vom Client aus braucht einen Server-RPC, den es noch nicht als Baustein gibt. Für KI-Geschütze, die nur auf dem Server feuern, reicht es schon.
- **Typische Leser:** Waffen-HUD (Anzeige), Energie-System (Last)

## Funktionen

| Baustein | Std. | Benötigt | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Munition** `w_ammo` | ✓ | | `MaxAmmo`, `Ammo` | `ConsumeAmmo` | `Ammo`, `AmmoRatio` |
| **Feuern und Feuerrate** `w_rate` | ✓ | | `FireRate` (Schuss/s) | `CanFire`, `Fire`, Event `OnFired` | |
| **Überhitzung** `w_heat` | | | `Heat`, `HeatPerShot`, `CoolingRate`, `bOverheated` | Abkühlen im Tick | `Heat`, `bOverheated` |
| **Reichweite** `w_range` | | | `Range` (cm) | `IsInRange` | |
| **Nachladen** `w_reload` | | Munition | `ReloadTime`, `bReloading` | `StartReload` | `bReloading` |

## Wann darf gefeuert werden?

`CanFire` prüft nur die Bedingungen, deren Bausteine aktiv sind. Der Generator setzt die Prüfungen zusammen:

```mermaid
flowchart TD
    Start([CanFire]) --> R{Feuerrate:<br/>Abstand zum letzten Schuss ok?}
    R -- nein --> No([false])
    R -- ja --> S{"sys_state aktiv:<br/>IsOnline?"}
    S -- nein --> No
    S -- ja --> A{"w_ammo aktiv:<br/>Ammo > 0?"}
    A -- nein --> No
    A -- ja --> H{"w_heat aktiv:<br/>nicht überhitzt?"}
    H -- nein --> No
    H -- ja --> L{"w_reload aktiv:<br/>nicht am Nachladen?"}
    L -- nein --> No
    L -- ja --> D{"decide aktiv:<br/>Mode == Active?"}
    D -- nein --> No
    D -- ja --> Yes([true])
```

Ist ein Baustein aus, fällt seine Prüfung komplett aus dem Code.

## Ideen für später

- Feuermodi: Einzel, Salve, Dauerfeuer.
- Streuung und Rückstoß, Streuung steigt mit Hitze.
- Mehrere Mündungen (Sockets) im Wechsel.
- Schadenstypen (kinetisch, Energie, explosiv) als Enum für das Schadenssystem.
- Projektil-Klasse als Property, optional Hitscan per Trace.
- Ladezeit vor dem Schuss (Railgun), Energieverbrauch pro Schuss statt Munition.
- Zielerfassung mit Lock-on-Zeit für Raketen.
- Munitionsarten mit Umschalten.
