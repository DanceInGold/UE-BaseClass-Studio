# Preset-Katalog

Stand der ersten Version: **Systembasis**, **sieben Themen-Presets** und **sechs allgemeine Bausteine**. Jedes Preset hat eine eigene Seite mit allen Funktionen, Properties, Ausgaben und Ideen für später.

Legende in den Tabellen:

- **Std.**: beim Wählen des Presets standardmäßig aktiv.
- **Ausgaben**: landen in der Daten-Struct der Klasse und sind für andere Klassen lesbar.
- **Ideen für später**: vorgedacht, noch nicht umgesetzt. Kandidaten für neue Bausteine. Vorschläge gern als Issue mit der Vorlage „Preset oder Funktionsbaustein vorschlagen“.

## Überblick

```mermaid
flowchart TB
    subgraph SYS["Systembasis (alle Nicht-Widgets)"]
        sys_state[Zustand und Event]
        sys_power[Energiebedarf]
        sys_health[Schaden]
    end
    subgraph THEMEN["Themen-Presets"]
        radar[Radar<br/><i>Scene Component</i>]
        weapon[Waffe<br/><i>Scene Component</i>]
        nav[Navigation<br/><i>Actor Component</i>]
        drive[Antrieb<br/><i>Actor Component</i>]
        power[Energie<br/><i>Actor Component</i>]
        display[Anzeige<br/><i>User Widget</i>]
        none[Leer<br/><i>Actor</i>]
    end
    subgraph MOD["Allgemeine Bausteine"]
        finder[Ziele mit Tag finden]
        rotate[Auf Ziel ausrichten]
        consume[Werte lesen von …]
        decide[Entscheidung nach Werten]
        rep[Replikation]
        debug[Debug-Anzeige]
    end
    SYS --- THEMEN
    THEMEN --- MOD
```

| Preset | Standard-Grundtyp | Funktionen | Empfohlene Bausteine | Seite |
|---|---|---|---|---|
| Radar | Scene Component | Kontakte, Freund-Feind, Sweep, Störbarkeit | Ziele finden | [radar.md](radar.md) |
| Waffe | Scene Component | Munition, Feuerrate, Überhitzung, Reichweite, Nachladen | Ziele finden, Ausrichten | [waffe.md](waffe.md) |
| Navigation | Actor Component | Wegpunkte, Kurs, Autopilot, Kollisionswarnung | | [navigation.md](navigation.md) |
| Antrieb | Actor Component | Schub, Treibstoff, Boost | | [antrieb.md](antrieb.md) |
| Energie | Actor Component | Leistung, Verbraucher-Last, Überlast-Abschaltung | | [energie.md](energie.md) |
| Anzeige | User Widget | Werte anzeigen, Statuszeile, Warn-Animation | Werte lesen | [anzeige.md](anzeige.md) |
| Leer | Actor | keine, nur Systembasis und allgemeine Bausteine | | [leer.md](leer.md) |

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
        Waffe feuert nicht, Antrieb schiebt nicht,
        Energie liefert 0
    end note
```

**Ideen für später:** Reparatur über Zeit, Wartungsintervall und Verschleiß, Abhängigkeit von anderem System („Waffe braucht Energiekern online“), Hitze als gemeinsame Größe aller Systeme, Crew-Besetzung.

## Allgemeine Bausteine

In jedem Preset nutzbar, soweit der Grundtyp passt.

| Baustein | Grundtypen | Benötigt | Parameter | Erzeugt |
|---|---|---|---|---|
| **Ziele mit Tag finden** `finder` | alle außer Widget | | Ziel-Tag (aus Workspace), Radius, Intervall | `TargetTag`, `ScanRadius`, `ScanInterval`, Timer mit `ScanForTargets`, `GetBestTarget` (nächstes Ziel) |
| **Auf Ziel ausrichten** `rotate` | Actor, Scene Component | Ziele finden | Drehgeschwindigkeit, max. Gier aus Ruhelage | `TurnSpeed`, `MaxYawFromRest`, `UpdateAim` im Tick, `IsAimedAt`. Bei Scene Components im Raum des Eltern-Components, damit das Limit mit dem Schiff mitfährt |
| **Werte lesen von …** `consume` | alle | | Quelle (aus Workspace), Quelle finden (gleicher Actor, Tag, Klasse, Referenz), Felder | Referenz auf die Quelle, Bindung an deren Event oder Timer, `Last<Quelle>Data`, Event `On<Quelle>DataReceived` |
| **Entscheidung nach Werten** `decide` | alle | | Wert (eigene Ausgabe oder gelesener Wert), Vergleich, Schwelle | Enum `E<Name>Mode` (Idle, Active), `Mode`, `EvaluateDecision`, Event `OnModeChanged`. Andere Bausteine wie „Ausrichten“ oder „Feuern“ prüfen den Modus |
| **Replikation** `rep` | alle außer Widget | | | `bReplicates` bzw. `SetIsReplicatedByDefault`, `GetLifetimeReplicatedProps` mit allen als repliziert markierten Properties, `OnRep_State`. Zielsuche nur auf dem Server |
| **Debug-Anzeige** `debug` | alle außer Widget | Ziele finden | | `bDrawDebug`, Suchradius und Linie zum Ziel per `DrawDebug*`, nur in Builds mit `ENABLE_DRAW_DEBUG` |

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
