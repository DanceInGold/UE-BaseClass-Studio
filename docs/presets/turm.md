# Preset: Turmsystem

Dreh- und Schwenktürme, Geschütze, Werfer. Fokus auf Zustand und Bedingungen. Das eigentliche Projektil oder der Trace kommt über das Blueprint-Event `OnFired`. Das Turmsystem richtet sich auf das Ziel aus, das das [Erfassungssystem](erfassung.md) wählt.

- **Standard-Grundtyp:** Scene Component (dreht sich auf einem Mount)
- **Empfohlene Bausteine:** Auf Ziel ausrichten, Werte lesen von … (Erfassungssystem), optional Ziele finden
- **Multiplayer:** 🟡 eingeschränkt. Munition, Hitze und Nachladen werden repliziert und auf dem Server geprüft. `Fire` vom Client aus braucht einen Server-RPC, den es noch nicht als Baustein gibt. Für KI-Türme, die nur auf dem Server feuern, reicht es schon.
- **Typische Leser:** Anzeige (Munition, Hitze), Energie-System (Last)

## Funktionen

| Baustein | Std. | Benötigt | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Munition** `t_ammo` | ✓ | | `MaxAmmo`, `Ammo` | `ConsumeAmmo` | `Ammo`, `AmmoRatio` |
| **Feuern und Feuerrate** `t_rate` | ✓ | | `FireRate` (Schuss/s) | `CanFire`, `Fire`, Event `OnFired` | |
| **Überhitzung** `t_heat` | | | `Heat`, `HeatPerShot`, `CoolingRate`, `bOverheated` | Abkühlen im Tick | `Heat`, `bOverheated` |
| **Reichweite** `t_range` | | | `Range` (cm) | `IsInRange` | |
| **Nachladen** `t_reload` | | Munition | `ReloadTime`, `bReloading` | `Reload` | `bReloading` |
| **Debug und Konsolenbefehle** `t_debug` | ✓ | | `bDrawDebug` | `LogTurret`, Konsolenbefehle `bcs.<Kurzname>.*` | ersetzt die allgemeine Debug-Anzeige. Nicht in Shipping-Builds |
| **Ausrichtungspunkt von außen** `t_aim` | | Auf Ziel ausrichten | | `SetAimTarget`, `ClearAimTarget`, `GetAimTarget`, Event `OnAimTargetChanged` | `AimTarget` |

## Wann darf gefeuert werden?

`CanFire` prüft nur die Bedingungen, deren Bausteine aktiv sind. Der Generator setzt die Prüfungen zusammen:

```mermaid
flowchart TD
    Start([CanFire]) --> R{Feuerrate:<br/>Abstand zum letzten Schuss ok?}
    R -- nein --> No([false])
    R -- ja --> S{"sys_state aktiv:<br/>IsOnline?"}
    S -- nein --> No
    S -- ja --> A{"t_ammo aktiv:<br/>Ammo > 0?"}
    A -- nein --> No
    A -- ja --> H{"t_heat aktiv:<br/>nicht überhitzt?"}
    H -- nein --> No
    H -- ja --> L{"t_reload aktiv:<br/>nicht am Nachladen?"}
    L -- nein --> No
    L -- ja --> D{"decide aktiv:<br/>Mode == Active?"}
    D -- nein --> No
    D -- ja --> Yes([true])
```

Ist ein Baustein aus, fällt seine Prüfung komplett aus dem Code.

## Auf das Ziel des Erfassungssystems ausrichten

Der allgemeine Baustein **Auf Ziel ausrichten** (`rotate`) hat den Parameter *Ziel*:

| Ziel | Wirkung |
|---|---|
| **Eigene Zielsuche** (Standard) | nimmt `GetBestTarget()` aus dem Baustein *Ziele finden* der eigenen Klasse. Ohne diesen Baustein gibt es kein Ziel und der Generator warnt |
| **Gelesenes Ziel** | nimmt das Feld `SelectedTarget` aus dem Baustein *Werte lesen von …*. Der Turm braucht dann keine eigene Suche |

Mit dem Baustein **Ausrichtungspunkt von außen** (`t_aim`) kann zusätzlich jemand anderes dem Turm einen Actor als Ziel geben, zum Beispiel das [Terminal](terminal.md), wenn dort ein Kontakt auf der Karte angeklickt wird. Solange ein solcher Punkt gesetzt ist, hat er Vorrang vor beiden Zielen oben. `ClearAimTarget` gibt ihn frei, dann gilt wieder die eingestellte Zielquelle. Mit `t_aim` braucht der Turm gar keine eigene Zielquelle mehr, der Generator warnt dann nicht.

Einrichten für das zweite: Im Turm *Werte lesen von …* einschalten, als Quelle das Erfassungssystem wählen (z. B. am selben Schiff), den Wert `SelectedTarget` anhaken und bei *Auf Ziel ausrichten* das Ziel auf *Gelesenes Ziel* stellen. Der Turm dreht sich dann zu dem Actor, den das Erfassungssystem gewählt hat. Wechselt die Auswahl (automatisch oder per `SelectTarget`), folgt der Turm. Ohne Auswahl, bei gestörtem oder ausgeschaltetem Erfassungssystem bleibt er stehen.

```mermaid
flowchart LR
    E[Erfassungssystem] --> D[(FDetectionData)]
    D -- SelectedTarget --> R[Werte lesen von …]
    R --> A[Auf Ziel ausrichten<br/>Drehgeschwindigkeit, Gier-Limit]
    A --> T[Turm dreht sich<br/>relativ zur Ruhelage]
    R --> N[Entscheidung<br/>z. B. HostileCount > 0 → Aktiv]
    N -. "nur im Modus Aktiv" .-> A
```

## Debuggen und Testen zur Laufzeit

Mit `t_debug` (Standard an) lässt sich der Turm im laufenden Spiel über die Konsole prüfen. `<Kurzname>` ist der Klassenname ohne `Component`, bei `TurretComponent` also `Turret`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.List [Filter]` | schreibt den Zustand ins Output Log: online, Munition, Feuerbereitschaft, Hitze, Nachladen, Modus, aktuelles Ziel (je nachdem, welche Bausteine aktiv sind) |
| `bcs.Turret.Fire [Filter]` | feuert einmal und meldet, ob `CanFire` es erlaubt hat (mit *Feuern und Feuerrate*) |
| `bcs.Turret.Reload [Filter]` | startet das Nachladen (mit *Nachladen*) |
| `bcs.Turret.Aim <ActorName> [Filter]` | richtet auf den ersten Actor der Welt aus, dessen Name den Text enthält (mit *Ausrichtungspunkt von außen*) |
| `bcs.Turret.AimClear [Filter]` | gibt den Ausrichtungspunkt wieder frei (mit *Ausrichtungspunkt von außen*) |
| `bcs.Turret.Debug 1` | zeichnet für alle Reichweite, Zielrichtung (grün) und die Linie zum Ziel (rot). `0` schaltet ab |

Pro Instanz gibt es die Anzeige über das Häkchen `bDrawDebug` im Details-Panel und das Loggen aus Blueprints über `LogTurret`. Befehle, CVar und Anzeige werden in Shipping-Builds nicht mitgebaut. `Fire` aus der Konsole wirkt nur, wo der Rechner Authority hat.

## Ideen für später

- Feuermodi: Einzel, Salve, Dauerfeuer.
- Streuung und Rückstoß, Streuung steigt mit Hitze.
- Mehrere Mündungen (Sockets) im Wechsel.
- Schadenstypen (kinetisch, Energie, explosiv) als Enum für das Schadenssystem.
- Projektil-Klasse als Property, optional Hitscan per Trace.
- Ladezeit vor dem Schuss (Railgun), Energieverbrauch pro Schuss statt Munition.
- Zielerfassung mit Lock-on-Zeit für Raketen.
- Munitionsarten mit Umschalten.
