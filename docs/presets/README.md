# Preset-Katalog

Stand: **Systembasis**, **vierzehn Themen-Presets** und **sechs allgemeine Bausteine**. Jedes Preset hat eine eigene Seite mit allen Funktionen, Properties, Ausgaben und Ideen für später.

**Schnell nachschlagen:** [Kurzreferenz](kurzreferenz.md) mit Schnittstellen aller Presets auf einer Seite und „Um X einzustellen, ändere Y“.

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
        detection[Erfassungssystem<br/><i>Scene Component</i>]
        turret[Turmsystem<br/><i>Scene Component</i>]
        nav[Navigation<br/><i>Actor Component</i>]
        drive[Antrieb<br/><i>Actor Component</i>]
        power[Energie<br/><i>Actor Component</i>]
        display[Anzeige<br/><i>User Widget</i>]
        terminal[Terminal<br/><i>User Widget</i>]
        terminal_content[Terminal-Inhalt<br/><i>User Widget</i>]
        health[Lebenspunkte und Schaden<br/><i>Actor Component</i>]
        ship[Schiffsbewegung<br/><i>Actor Component</i>]
        station[Terminal-Platz<br/><i>Scene Component</i>]
        drone[Drohnenkamera<br/><i>Scene Component</i>]
        crew[Spielfigur<br/><i>Character</i>]
        none[Leer<br/><i>Actor</i>]
    end
    subgraph MOD["Allgemeine Bausteine"]
        finder[Ziele finden]
        rotate[Auf Ziel ausrichten]
        consume[Werte lesen von …]
        decide[Entscheidung nach Werten]
        rep[Replikation]
        debug[Debug-Anzeige und Konsolenbefehle]
    end
    SYS --- THEMEN
    THEMEN --- MOD
```

| Preset | Standard-Grundtyp | Funktionen | Empfohlene Bausteine | Multiplayer | Seite |
|---|---|---|---|---|---|
| Erfassungssystem | Scene Component | Liste in Reichweite (Tag oder Klasse, nach Entfernung), Auswahl, Status, Kontakte, Freund-Feind, Abtastwinkel, Störbarkeit | Ziele finden | 🟢 ja | [erfassung.md](erfassung.md) |
| Turmsystem | Scene Component | Munition, Feuerrate, Überhitzung, Reichweite, Nachladen, richtet sich auf das Ziel des Erfassungssystems oder einen übergebenen Ausrichtungspunkt aus | Ausrichten, Werte lesen | 🟡 eingeschränkt | [turm.md](turm.md) |
| Navigation | Actor Component | Wegpunkte, Kurs, Autopilot, Kollisionswarnung | | 🟢 ja | [navigation.md](navigation.md) |
| Antrieb | Actor Component | Schub, Treibstoff, Boost | | 🟡 eingeschränkt | [antrieb.md](antrieb.md) |
| Energie | Actor Component | Leistung, Verbraucher-Last, Überlast-Abschaltung | | 🟢 ja | [energie.md](energie.md) |
| Anzeige | User Widget | Werte anzeigen, Statuszeile, Warn-Animation | Werte lesen | ⚪ lokal | [anzeige.md](anzeige.md) |
| Terminal | User Widget | Bedienpult wie ein Computer: feste Fenster mit wechselbaren Inhalten (Reiter, Taste, Blueprint, Konsole), gemeinsame Auswahl eines Kontakts, Übergabe an das Turmsystem | Inhalte aus *Terminal-Inhalt* | 🟡 eingeschränkt | [terminal.md](terminal.md) |
| Terminal-Inhalt | User Widget | Ein Inhalt für ein Terminal-Fenster: Kontaktkarte, Lageanzeige, Live-Status oder HELM (einer pro Klasse) | | 🟡 eingeschränkt | [terminal.md](terminal.md#inhalte) |
| Lebenspunkte und Schaden | Actor Component | Trefferzonen pro Mesh, Panzerung, Schadensstufen mit Mesh-Tausch, Ersatz-Kollision, Reaktionen bei Zerstörung, Unreal-Schaden, Reparatur | Replikation (optional) | 🟢 ja | [health.md](health.md) |
| Schiffsbewegung | Actor Component | Maschine, Ruder, Fahrt, Drehkreis, Krängung, mit Wasserphysik oder kinematisch, Tasten als Input Actions | | 🟡 eingeschränkt | [schiff-und-figur.md](schiff-und-figur.md#schiffsbewegung) |
| Terminal-Platz (possessbar) | Scene Component | Platz mit fester Kameraposition, weicher Kamerafahrt, Steuerung übergeben, sicheres Verlassen bei Fahrt | | 🔴 nein | [schiff-und-figur.md](schiff-und-figur.md#terminal-platz-possessbar) |
| Drohnenkamera | Scene Component | Startflug, Orbit mit Zoom, freier Flug in einem Bereich | | ⚪ lokal | [schiff-und-figur.md](schiff-und-figur.md#drohnenkamera) |
| Spielfigur (Ego-Perspektive) | Character | Laufen, Umsehen, Springen, Sprinten, Interaktion, ruhig auf bewegtem Deck | | 🟡 eingeschränkt | [schiff-und-figur.md](schiff-und-figur.md#spielfigur-ego-perspektive) |
| Leer | Actor | keine, nur Systembasis und allgemeine Bausteine | | 🟢 ja | [leer.md](leer.md) |

## Multiplayer-Tauglichkeit

Multiplayer ist vorerst nicht geplant. Damit später klar ist, was ohne Umbau geht, ist jedes Preset und jeder Baustein gekennzeichnet (Format: [Preset-System › Multiplayer-Kennzeichnung](../04-preset-system.md#multiplayer-kennzeichnung)).

| Symbol | Bedeutung |
|---|---|
| 🟢 ja | Mit dem Baustein „Replikation“ direkt multiplayerfähig: Logik auf dem Server, Werte repliziert. |
| 🟡 eingeschränkt | Zustand wird repliziert, aber Eingaben vom Client (Feuern, Gashebel) brauchen noch einen Server-RPC oder Vorhersage. |
| 🔴 nein | Nicht für Multiplayer gedacht. Im aktuellen Katalog nur der Terminal-Platz. |
| ⚪ lokal | Läuft nur auf dem eigenen Rechner (Widgets, Debug). Verträgt sich mit Multiplayer. |

Was für 🟡 fehlt, ist überall dasselbe Muster: Der Client ruft eine Funktion auf, die auf dem Server laufen muss. Das wird später ein allgemeiner Baustein „Server-Aufrufe“, der für markierte Funktionen einen `UFUNCTION(Server, Reliable)`-Wrapper erzeugt. Damit würden Turmsystem und Navigation-Autopilot 🟢. Der Antrieb bleibt 🟡, weil flüssige Bewegung im Netz Vorhersage auf dem Client braucht; das übernimmt besser eine Movement Component.

| Baustein | Status | Hinweis |
|---|---|---|
| Zustand und Event | 🟢 | `State` repliziert, `OnRep_State` sendet das Event auf Clients |
| Energiebedarf | 🟢 | nur Konfigurationswerte |
| Schaden | 🟢 | `Health` repliziert, `ApplySystemDamage` nur mit Authority |
| Ziele mit Tag finden | 🟢 | Suche nur auf dem Server |
| Auf Ziel ausrichten | 🟢 | Server dreht, Rotation wird über die Component-Replikation übertragen |
| Werte lesen von … | 🟢 | liest replizierte `Data`, Events kommen per `OnRep_Data` auch auf Clients |
| Entscheidung nach Werten | 🟢 | läuft auf dem Server, `Mode` repliziert |
| Replikation | 🟢 | der Baustein, der alles oben einschaltet |
| Debug-Anzeige | ⚪ | zeichnet lokal |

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
| **Ziele finden** `finder` | alle außer Widget | | Nach Tag filtern, Ziel-Tag (aus Workspace), nach Klasse filtern, Radius, Intervall | `TargetTag` und/oder `TargetClass`, `ScanRadius`, `ScanInterval`, Timer mit `ScanForTargets` (Besitzer ausgenommen, nach Entfernung sortiert), `GetBestTarget` (gewähltes, sonst nächstes Ziel), `GetNearestTarget` |
| **Auf Ziel ausrichten** `rotate` | Actor, Scene Component | | Ziel (eigene Zielsuche oder gelesenes Ziel), Drehgeschwindigkeit, max. Gier aus Ruhelage | `TurnSpeed`, `MaxYawFromRest`, `UpdateAim` im Tick, `IsAimedAt`. Bei Scene Components im Raum des Eltern-Components, damit das Limit mit dem Schiff mitfährt |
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
